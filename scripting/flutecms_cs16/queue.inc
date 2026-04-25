#if defined _flute_queue_included
	#endinput
#endif
#define _flute_queue_included

public FlutePoll()
{
	if (!g_ready || g_requestInFlight)
	{
		return;
	}

	new now = get_systime();
	if (g_lastFailureTime > 0 && float(now - g_lastFailureTime) < get_pcvar_float(g_cvar[CVAR_FAIL_BACKOFF]))
	{
		return;
	}

	FluteSendHeartbeat();

	if (get_pcvar_num(g_cvar[CVAR_QUEUE_ENABLED]) > 0)
	{
		g_requestInFlight = true;
		new endpoint[128];
		formatex(endpoint, charsmax(endpoint), "/commands/queue?server_id=%d", g_serverId);
		FluteApiRequest("GET", endpoint, "FluteOnQueue");
	}
}

stock FluteSendHeartbeat()
{
	static players[FLUTE_MAX_JSON], body[FLUTE_MAX_JSON];
	new map[64], hostname[96], eHostname[160];
	FluteBuildPlayersArray(players, charsmax(players));
	get_mapname(map, charsmax(map));
	get_cvar_string("hostname", hostname, charsmax(hostname));
	FluteEscapeJson(hostname, eHostname, charsmax(eHostname));

	formatex(body, charsmax(body),
		"{^"server_id^":%d,^"plugin_version^":^"%s^",^"map^":^"%s^",^"hostname^":^"%s^",^"players^":%s}",
		g_serverId, FLUTE_PLUGIN_VERSION, map, eHostname, players
	);
	FluteApiRequest("POST", "/server/heartbeat", "FluteOnHeartbeat", body);
}

public FluteOnHeartbeat(EzHttpRequest:request_id)
{
	FluteHttpOk(request_id, "heartbeat");
	return PLUGIN_HANDLED;
}

public FluteOnQueue(EzHttpRequest:request_id)
{
	g_requestInFlight = false;

	if (!FluteHttpOk(request_id, "queue"))
	{
		return PLUGIN_HANDLED;
	}

	static body[FLUTE_MAX_JSON];
	ezhttp_get_data(request_id, body, charsmax(body));
	new JSON:root = json_parse(body);
	if (root == Invalid_JSON)
	{
		FluteLog("queue response contains invalid JSON");
		return PLUGIN_HANDLED;
	}

	new JSON:data = json_object_get_value(root, "data");
	if (data == Invalid_JSON)
	{
		json_free(root);
		return PLUGIN_HANDLED;
	}

	new count = json_array_get_count(data);
	for (new i = 0; i < count; i++)
	{
		new JSON:item = json_array_get_value(data, i);
		if (item == Invalid_JSON)
		{
			continue;
		}
		FluteExecuteQueueItem(item);
		json_free(item);
	}

	json_free(data);
	json_free(root);
	return PLUGIN_HANDLED;
}

stock FluteExecuteQueueItem(JSON:item)
{
	new commandId = json_object_get_number(item, "id");
	new name[32], status[32] = "success", message[96] = "executed";
	json_object_get_string(item, "name", name, charsmax(name));

	if (name[0])
	{
		if (!FluteExecuteStructuredCommand(item, name))
		{
			copy(status, charsmax(status), "error");
			copy(message, charsmax(message), "unsupported command");
		}
	}
	else if (get_pcvar_num(g_cvar[CVAR_QUEUE_ALLOW_RAW]) > 0)
	{
		FluteExecuteRawCommands(item);
	}
	else
	{
		copy(status, charsmax(status), "error");
		copy(message, charsmax(message), "raw commands disabled");
	}

	if (commandId > 0)
	{
		if (!equal(status, "success"))
		{
			FlutePostEvent("warning", "queue_command_failed", message);
		}
		FluteCompleteCommand(commandId, status, message);
	}
}

stock bool:FluteExecuteStructuredCommand(JSON:item, const name[])
{
	new JSON:args = json_object_get_value(item, "args");
	if (args == Invalid_JSON)
	{
		return false;
	}

	new targetArg[64], reason[FLUTE_MAX_REASON], typeArg[16];
	json_object_get_string(args, "target", targetArg, charsmax(targetArg));
	json_object_get_string(args, "reason", reason, charsmax(reason));
	json_object_get_string(args, "type", typeArg, charsmax(typeArg));
	new target = FluteFindPlayer(targetArg);
	new length = json_object_get_number(args, "length");

	if (equali(name, "kick"))
	{
		if (!target)
		{
			json_free(args);
			return false;
		}
		new safeReason[FLUTE_MAX_REASON];
		FluteEscapeServerArg(reason[0] ? reason : "Kicked by Flute CMS", safeReason, charsmax(safeReason));
		server_cmd("kick #%d ^"%s^"", get_user_userid(target), safeReason);
		json_free(args);
		return true;
	}

	if (equali(name, "gag") || equali(name, "mute"))
	{
		if (!target)
		{
			json_free(args);
			return false;
		}
		FluteApplyBlock(target, 0, length, typeArg[0] ? FluteBlockTypeFromString(typeArg) : (equali(name, "mute") ? FluteBlock_Voice : FluteBlock_Both), reason, true);
		json_free(args);
		return true;
	}

	if (equali(name, "ungag") || equali(name, "unmute") || equali(name, "unblock"))
	{
		if (!target)
		{
			json_free(args);
			return false;
		}
		new removeType = FluteBlock_Both;
		if (typeArg[0])
		{
			removeType = FluteBlockTypeFromString(typeArg);
		}
		else if (equali(name, "unmute"))
		{
			removeType = FluteBlock_Voice;
		}

		if (removeType == FluteBlock_Both)
		{
			FluteRemoveBlock(target, 0, true);
		}
		else
		{
			FluteRemoveBlockType(target, 0, removeType, true);
		}
		json_free(args);
		return true;
	}

	json_free(args);
	return false;
}

stock FluteExecuteRawCommands(JSON:item)
{
	new JSON:commands = json_object_get_value(item, "commands");
	if (commands == Invalid_JSON)
	{
		return;
	}

	new count = json_array_get_count(commands);
	for (new i = 0; i < count; i++)
	{
		new command[192];
		json_array_get_string(commands, i, command, charsmax(command));

		if (FluteRawCommandAllowed(command))
		{
			server_cmd("%s", command);
		}
		else
		{
			FluteLog("blocked queue command by allowlist: %s", command);
		}
	}

	json_free(commands);
}

stock bool:FluteRawCommandAllowed(const command[])
{
	new allowed[256], prefix[64], prefixLen;
	FluteGetStringCvar(CVAR_QUEUE_ALLOW_PREFIXES, allowed, charsmax(allowed));

	if (FluteRawCommandUnsafe(command))
	{
		return false;
	}

	for (new i = 0; ; i++)
	{
		if (allowed[i] == ',' || allowed[i] == 0)
		{
			prefix[prefixLen] = 0;
			trim(prefix);
			if (prefix[0] && containi(command, prefix) == 0)
			{
				return true;
			}
			prefixLen = 0;

			if (allowed[i] == 0)
			{
				break;
			}
			continue;
		}

		if (prefixLen < charsmax(prefix))
		{
			prefix[prefixLen++] = allowed[i];
		}
	}

	return false;
}

stock bool:FluteRawCommandUnsafe(const command[])
{
	if (!command[0] || contain(command, ";") != -1 || contain(command, "^n") != -1 || contain(command, "^r") != -1)
	{
		return true;
	}

	static const deny[][] =
	{
		"quit",
		"exit",
		"restart",
		"exec",
		"alias",
		"rcon_password",
		"sv_password",
		"writeid",
		"writeip",
		"hostname"
	};

	new first[64], firstLen, start;
	while (command[start] && command[start] <= ' ')
	{
		start++;
	}

	if (!command[start])
	{
		return true;
	}

	for (new i = start; command[i] && command[i] > ' ' && firstLen < charsmax(first); i++)
	{
		first[firstLen++] = command[i];
	}
	first[firstLen] = 0;

	for (new i = 0; i < sizeof(deny); i++)
	{
		if (equali(first, deny[i]))
		{
			return true;
		}
	}

	return false;
}

stock FluteCompleteCommand(commandId, const status[], const message[])
{
	new endpoint[96], body[256], eMessage[128];
	FluteEscapeJson(message, eMessage, charsmax(eMessage));
	formatex(endpoint, charsmax(endpoint), "/commands/%d/complete", commandId);
	formatex(body, charsmax(body), "{^"server_id^":%d,^"status^":^"%s^",^"message^":^"%s^"}", g_serverId, status, eMessage);
	FluteApiRequest("POST", endpoint, "FluteOnCompleteCommand", body);
}

public FluteOnCompleteCommand(EzHttpRequest:request_id)
{
	FluteHttpOk(request_id, "command complete");
	return PLUGIN_HANDLED;
}
