#if defined _flute_utils_included
	#endinput
#endif
#define _flute_utils_included

stock FluteGetStringCvar(FluteCvar:key, buffer[], maxlen)
{
	get_pcvar_string(g_cvar[key], buffer, maxlen);
}

stock bool:FluteDebugEnabled()
{
	return get_pcvar_num(g_cvar[CVAR_DEBUG]) > 0;
}

stock FluteLog(const message[], any:...)
{
	new output[256];
	vformat(output, charsmax(output), message, 2);
	log_amx("[FluteCMS] %s", output);
}

stock FluteDebug(const message[], any:...)
{
	if (!FluteDebugEnabled())
	{
		return;
	}

	new output[256];
	vformat(output, charsmax(output), message, 2);
	log_amx("[FluteCMS:debug] %s", output);
}

stock FluteChat(index, const message[], any:...)
{
	new prefix[32], output[192], body[160];
	FluteGetStringCvar(CVAR_PREFIX, prefix, charsmax(prefix));
	vformat(body, charsmax(body), message, 3);
	formatex(output, charsmax(output), "^1%s ^4%s", prefix, body);

	if (index > 0)
	{
		client_print_color(index, print_team_default, output);
	}
	else
	{
		client_print_color(0, print_team_default, output);
	}
}

stock FluteEscapeJson(const input[], output[], maxlen)
{
	new pos;
	for (new i = 0; input[i] != 0 && pos < maxlen; i++)
	{
		switch (input[i])
		{
			case '"':
			{
				if (pos + 2 >= maxlen) break;
				output[pos++] = 92;
				output[pos++] = '"';
			}
			case 92:
			{
				if (pos + 2 >= maxlen) break;
				output[pos++] = 92;
				output[pos++] = 92;
			}
			case 10:
			{
				if (pos + 2 >= maxlen) break;
				output[pos++] = 92;
				output[pos++] = 'n';
			}
			case 13:
			{
				if (pos + 2 >= maxlen) break;
				output[pos++] = 92;
				output[pos++] = 'r';
			}
			case 9:
			{
				if (pos + 2 >= maxlen) break;
				output[pos++] = 92;
				output[pos++] = 't';
			}
			default:
			{
				output[pos++] = input[i];
			}
		}
	}
	output[pos] = 0;
}

stock FluteEscapeServerArg(const input[], output[], maxlen)
{
	new pos;
	for (new i = 0; input[i] != 0 && pos < maxlen; i++)
	{
		switch (input[i])
		{
			case '"', ';', 10, 13:
			{
				continue;
			}
			default:
			{
				output[pos++] = input[i];
			}
		}
	}
	output[pos] = 0;
	trim(output);
}

stock FluteUrlEncode(const input[], output[], maxlen)
{
	new pos;
	for (new i = 0; input[i] != 0 && pos < maxlen; i++)
	{
		new c = input[i];
		if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '~')
		{
			output[pos++] = c;
			continue;
		}

		if (pos + 3 >= maxlen)
		{
			break;
		}

		static const hex[] = "0123456789ABCDEF";
		output[pos++] = '%';
		output[pos++] = hex[(c >> 4) & 0x0F];
		output[pos++] = hex[c & 0x0F];
	}
	output[pos] = 0;
}

stock FluteAppendJsonString(buffer[], maxlen, const key[], const value[], bool:comma = true)
{
	new escaped[256];
	FluteEscapeJson(value, escaped, charsmax(escaped));
	format(buffer, maxlen, "%s^"%s^":^"%s^"%s", buffer, key, escaped, comma ? "," : "");
}

stock FluteAppendJsonNumber(buffer[], maxlen, const key[], value, bool:comma = true)
{
	format(buffer, maxlen, "%s^"%s^":%d%s", buffer, key, value, comma ? "," : "");
}

stock FluteBuildEndpoint(const endpoint[], url[], maxlen)
{
	new base[FLUTE_MAX_URL];
	FluteGetStringCvar(CVAR_API_BASE, base, charsmax(base));
	trim(base);

	new len = strlen(base);
	if (len > 0 && base[len - 1] == '/')
	{
		base[len - 1] = 0;
	}

	formatex(url, maxlen, "%s%s", base, endpoint);
}

stock FluteReadRestArgs(startArg, buffer[], maxlen)
{
	buffer[0] = 0;

	new argc = read_argc();
	new part[96];
	for (new i = startArg; i < argc; i++)
	{
		read_argv(i, part, charsmax(part));
		remove_quotes(part);
		if (!part[0])
		{
			continue;
		}

		format(buffer, maxlen, "%s%s%s", buffer, buffer[0] ? " " : "", part);
	}
}

stock bool:FluteHttpOk(EzHttpRequest:request_id, const context[])
{
	if (ezhttp_get_error_code(request_id) != EZH_OK)
	{
		new error[128];
		ezhttp_get_error_message(request_id, error, charsmax(error));
		FluteLog("%s request failed: %s", context, error);
		g_lastFailureTime = get_systime();
		return false;
	}

	new code = ezhttp_get_http_code(request_id);
	if (code < 200 || code >= 300)
	{
		FluteLog("%s request returned HTTP %d", context, code);
		g_lastFailureTime = get_systime();
		return false;
	}

	return true;
}

stock FluteApiRequest(const method[], const endpoint[], const callback[], const body[] = "", const userData[] = "")
{
	new url[FLUTE_MAX_URL], token[FLUTE_MAX_TOKEN];
	FluteBuildEndpoint(endpoint, url, charsmax(url));
	FluteGetStringCvar(CVAR_SERVER_TOKEN, token, charsmax(token));

	new EzHttpOptions:options = ezhttp_create_options();
	new authHeader[224], userAgent[64];
	formatex(authHeader, charsmax(authHeader), "Bearer %s", token);
	formatex(userAgent, charsmax(userAgent), "flutecms-cs16-bridge/%s", FLUTE_PLUGIN_VERSION);

	ezhttp_option_set_header(options, "Authorization", authHeader);
	ezhttp_option_set_header(options, "Content-Type", "application/json");
	ezhttp_option_set_header(options, "X-Flute-Plugin", "flutecms-cs16-bridge");
	ezhttp_option_set_user_agent(options, userAgent);
	ezhttp_option_set_timeout(options, get_pcvar_num(g_cvar[CVAR_HTTP_TIMEOUT]));
	ezhttp_option_set_connect_timeout(options, get_pcvar_num(g_cvar[CVAR_CONNECT_TIMEOUT]));

	if (body[0])
	{
		ezhttp_option_set_body(options, body);
	}
	if (userData[0])
	{
		ezhttp_option_set_user_data(options, userData, strlen(userData) + 1);
	}

	if (equal(method, "POST"))
	{
		ezhttp_post(url, callback, options);
	}
	else if (equal(method, "PATCH"))
	{
		ezhttp_patch(url, callback, options);
	}
	else if (equal(method, "DELETE"))
	{
		ezhttp_delete(url, callback, options);
	}
	else
	{
		ezhttp_get(url, callback, options);
	}
}

stock FlutePostEvent(const level[], const code[], const message[])
{
	if (!g_ready)
	{
		return;
	}

	new eLevel[32], eCode[64], eMessage[192], body[384];
	FluteEscapeJson(level, eLevel, charsmax(eLevel));
	FluteEscapeJson(code, eCode, charsmax(eCode));
	FluteEscapeJson(message, eMessage, charsmax(eMessage));
	formatex(body, charsmax(body),
		"{^"server_id^":%d,^"level^":^"%s^",^"code^":^"%s^",^"message^":^"%s^"}",
		g_serverId, eLevel, eCode, eMessage
	);
	FluteApiRequest("POST", "/events", "FluteOnEvent", body);
}

public FluteOnEvent(EzHttpRequest:request_id)
{
	FluteHttpOk(request_id, "event");
	return PLUGIN_HANDLED;
}

stock bool:FluteIsValidClient(index)
{
	return index >= 1 && index <= FLUTE_MAX_PLAYERS && is_user_connected(index) && !is_user_bot(index) && !is_user_hltv(index);
}

stock FluteFindPlayer(const search[])
{
	if (!search[0])
	{
		return 0;
	}

	if (search[0] == '#')
	{
		new userid = str_to_num(search[1]);
		new byUserId = find_player("k", userid);
		if (FluteIsValidClient(byUserId))
		{
			return byUserId;
		}
	}

	new players[32], count;
	new name[32], authid[35], ip[64];
	get_players(players, count, "ch");

	for (new i = 0; i < count; i++)
	{
		new id = players[i];
		get_user_name(id, name, charsmax(name));
		FluteGetAuthId(id, authid, charsmax(authid));
		get_user_ip(id, ip, charsmax(ip), 1);

		if (equali(name, search) || FluteAuthEquals(authid, search) || equali(ip, search))
		{
			return id;
		}
	}

	for (new i = 0; i < count; i++)
	{
		new id = players[i];
		get_user_name(id, name, charsmax(name));
		if (containi(name, search) != -1)
		{
			return id;
		}
	}

	return 0;
}

stock bool:FluteHasService(index, const service[])
{
	if (!FluteIsValidClient(index) || !service[0])
	{
		return false;
	}

	new needle[64];
	formatex(needle, charsmax(needle), ",%s,", service);
	return containi(g_services[index], needle) != -1;
}

stock bool:FluteUserHasCvarFlags(index, FluteCvar:key)
{
	if (!FluteIsValidClient(index))
	{
		return false;
	}

	new flags[32];
	FluteGetStringCvar(key, flags, charsmax(flags));
	return (get_user_flags(index) & read_flags(flags)) != 0;
}

stock FluteGetCsvToken(const source[], tokenIndex, output[], maxlen)
{
	new current, len;
	output[0] = 0;

	for (new i = 0; ; i++)
	{
		if (source[i] == ',' || source[i] == 0)
		{
			if (current == tokenIndex)
			{
				output[len] = 0;
				trim(output);
				return output[0] != 0;
			}

			current++;
			len = 0;
			if (source[i] == 0)
			{
				return 0;
			}
			continue;
		}

		if (current == tokenIndex && len < maxlen)
		{
			output[len++] = source[i];
		}
	}

	return 0;
}

stock FluteParseDurationToken(const token[])
{
	new value = str_to_num(token);
	new len = strlen(token);
	if (value <= 0 || len <= 0)
	{
		return 0;
	}

	switch (token[len - 1])
	{
		case 'i', 'I': return value * 60;
		case 'h', 'H': return value * 3600;
		case 'd', 'D': return value * 86400;
		case 'w', 'W': return value * 604800;
		case 'm', 'M': return value * 2592000;
		case 'y', 'Y': return value * 31536000;
	}

	return value;
}

stock FluteGetDefaultReason(output[], maxlen)
{
	new reasons[256];
	FluteGetStringCvar(CVAR_GAG_REASONS, reasons, charsmax(reasons));
	if (!FluteGetCsvToken(reasons, 0, output, maxlen))
	{
		copy(output, maxlen, FLUTE_DEFAULT_REASON);
	}
}

stock FluteClearPlayerState(index)
{
	g_joinedAt[index] = 0;
	g_fluteUserId[index] = 0;
	g_adminLevel[index] = 0;
	g_accessLoadedAt[index] = 0;
	g_accessFlags[index][0] = 0;
	g_services[index][0] = 0;

	g_blockId[index] = 0;
	g_blockType[index] = 0;
	g_blockChannelExpired[index][FluteBlock_Chat] = 0;
	g_blockChannelExpired[index][FluteBlock_Voice] = 0;
	g_blockCreated[index] = 0;
	g_blockExpired[index] = 0;
	g_blockLength[index] = 0;
	g_blockAdminId[index] = 0;
	g_blockAdminLevel[index] = 0;
	g_blockAdminNick[index][0] = 0;
	g_blockReason[index][0] = 0;
	g_teamVoice[index] = false;
	g_deadAt[index] = 0;
	g_voiceWindowStarted[index] = 0.0;
	g_voiceStartCount[index] = 0;
	g_sorryNextAt[index] = 0;

	for (new i = 1; i <= FLUTE_MAX_PLAYERS; i++)
	{
		g_personalMuteType[index][i] = FluteBlock_None;
		g_personalMuteType[i][index] = FluteBlock_None;
	}
}
