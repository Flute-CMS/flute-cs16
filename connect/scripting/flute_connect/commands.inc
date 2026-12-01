#if defined _flute_commands_included
	#endinput
#endif
#define _flute_commands_included

// Command delivery (PROTOCOL §4): dedupe ids for 24 h, echo claim_token, honour delay / expires_at /
// require_online. Offline players: ack `deferred` and keep NO local copy — the site stays the source of
// truth and re-delivers the command at the early sync that follows the join, so a command cancelled or
// expired on the site meanwhile never runs. require_online deferrals carry no retry_in (the site gates them
// by the player list); other player-bound deferrals send retry_in FLUTE_DEFER_RETRY.

// From the sync response. cmd is a child of the response tree (copied when stored).
stock FluteReceiveCommand(EzJSON:cmd)
{
	new id = ezjson_object_get_number(cmd, "id");
	new claim[128];
	ezjson_object_get_string(cmd, "claim_token", claim, charsmax(claim));
	if (id <= 0)
	{
		return;
	}

	if (FluteStateIsDone(id))
	{
		FluteStateAddAck(id, claim, "done");
		return;
	}

	new pending = FluteArrayFindNumber(g_stPending, "cmd.id", id);
	if (pending >= 0)
	{
		// Re-delivered after the site's claim timeout: keep our copy, take the new claim token.
		new EzJSON:item = ezjson_array_get_value(g_stPending, pending);
		ezjson_object_set_string(item, "cmd.claim_token", claim, true);
		ezjson_free(item);
		FluteStateDirty();
		return;
	}

	new expiresText[40];
	ezjson_object_get_string(cmd, "expires_at", expiresText, charsmax(expiresText));
	new expires = FluteParseIso8601(expiresText);
	if (expires > 0 && expires <= get_systime())
	{
		FluteCompleteCommand(id, claim, FluteOut_Failed, "expired");
		return;
	}

	new delay = ezjson_object_get_number(cmd, "delay");
	if (delay > 0)
	{
		if (ezjson_array_get_count(g_stPending) >= FLUTE_MAX_PENDING)
		{
			// Not acked: the site re-offers it after its claim timeout.
			FluteLog("delayed command queue is full, command #%d left for re-delivery", id);
			return;
		}
		new EzJSON:item = ezjson_init_object();
		ezjson_object_set_value(item, "cmd", cmd);
		ezjson_object_set_number(item, "due", get_systime() + delay);
		ezjson_array_append_value(g_stPending, item);
		ezjson_free(item);
		FluteStateDirty();
		return;
	}

	FluteRunCommand(cmd);
}

// Every second: delayed commands whose time has come.
public FluteDueTick()
{
	new now = get_systime();
	for (new i = 0; i < ezjson_array_get_count(g_stPending); )
	{
		new EzJSON:item = ezjson_array_get_value(g_stPending, i);
		if (ezjson_object_get_number(item, "due") > now)
		{
			ezjson_free(item);
			i++;
			continue;
		}
		new EzJSON:cmd = ezjson_object_get_value(item, "cmd");
		new EzJSON:clone = ezjson_deep_copy(cmd);
		ezjson_free(cmd);
		ezjson_free(item);
		ezjson_array_remove(g_stPending, i);
		FluteStateDirty();

		new expiresText[40];
		ezjson_object_get_string(clone, "expires_at", expiresText, charsmax(expiresText));
		new expires = FluteParseIso8601(expiresText);
		if (expires > 0 && expires <= now)
		{
			new claim[128];
			ezjson_object_get_string(clone, "claim_token", claim, charsmax(claim));
			FluteCompleteCommand(ezjson_object_get_number(clone, "id"), claim, FluteOut_Failed, "expired");
		}
		else
		{
			FluteRunCommand(clone);
		}
		ezjson_free(clone);
	}

	static ticks;
	if (++ticks % 600 == 0)
	{
		FluteStatePruneDone();
		FluteGrantsPrune();
	}
}

// Runs one command now.
stock FluteRunCommand(EzJSON:cmd)
{
	new id = ezjson_object_get_number(cmd, "id");
	new claim[128], kind[16], steam[FLUTE_MAX_STEAM], key[FLUTE_MAX_STEAM], identityValue[64], identityType[24];
	ezjson_object_get_string(cmd, "claim_token", claim, charsmax(claim));
	ezjson_object_get_string(cmd, "kind", kind, charsmax(kind));
	ezjson_object_get_string(cmd, "player.identity.type", identityType, charsmax(identityType), true);
	ezjson_object_get_string(cmd, "player.identity.value", identityValue, charsmax(identityValue), true);
	// steam or steam_offline; any other type addresses no player (an empty one would mean "classify it" here).
	new type[16];
	if (identityType[0])
	{
		FluteResolveIdentity(identityType, identityValue, type, charsmax(type), steam, charsmax(steam));
	}
	FluteIdentityKey(type, steam, key, charsmax(key));
	new index = FluteFindByKey(key);

	new reason[64], outcome;
	new bool:requireOnline = ezjson_object_get_bool(cmd, "require_online");
	if (requireOnline && !index)
	{
		outcome = steam[0] ? FluteOut_Offline : FluteOut_Failed;
		copy(reason, charsmax(reason), "invalid_args");
	}
	else if (equal(kind, "raw"))
	{
		new command[512];
		ezjson_object_get_string(cmd, "command", command, charsmax(command));
		outcome = FluteRunRaw(id, command, reason, charsmax(reason));
	}
	else if (equal(kind, "action"))
	{
		new action[64];
		ezjson_object_get_string(cmd, "action", action, charsmax(action));
		new EzJSON:args = ezjson_object_get_value(cmd, "args");
		new name[64];
		ezjson_object_get_string(cmd, "player.name", name, charsmax(name), true);
		outcome = FluteRunAction(action, args, steam, key, name, index, reason, charsmax(reason));
		if (args != EzInvalid_JSON)
		{
			ezjson_free(args);
		}
	}
	else
	{
		outcome = FluteOut_Failed;
		copy(reason, charsmax(reason), "unsupported_action");
	}

	if (outcome == FluteOut_Offline)
	{
		FluteStateAddAck(id, claim, "deferred", "player_offline", requireOnline ? 0 : FLUTE_DEFER_RETRY);
		FluteDebug("command #%d deferred: %s is offline", id, steam);
		return;
	}
	FluteCompleteCommand(id, claim, outcome, reason);
}

stock FluteCompleteCommand(id, const claim[], outcome, const reason[])
{
	if (outcome == FluteOut_Done)
	{
		FluteStateAddAck(id, claim, "done");
		FluteStateMarkDone(id);
		return;
	}

	FluteStateAddAck(id, claim, "failed", reason);
	// Only terminal failures are remembered; a plain failure is retried by the site and must run again.
	if (equal(reason, "unsupported_action") || equal(reason, "expired") || equal(reason, "invalid_args"))
	{
		FluteStateMarkDone(id);
	}
	FluteLog("command #%d failed: %s", id, reason);
}

stock FluteRunRaw(id, const command[], reason[], maxlen)
{
	if (get_pcvar_num(g_cvar[CVAR_ALLOW_RAW]) <= 0 || !command[0])
	{
		copy(reason, maxlen, "unsupported_action");
		return FluteOut_Failed;
	}

	new rule[64];
	if (FluteRawCommandBlocked(command, rule, charsmax(rule)))
	{
		FluteLog("command #%d refused (%s): %s", id, rule, command);
		copy(reason, maxlen, "invalid_args");
		return FluteOut_Failed;
	}

	FluteDebug("command #%d: %s", id, command);
	server_cmd("%s", command);
	return FluteOut_Done;
}

stock bool:FluteRawCommandBlocked(const command[], rule[], maxlen)
{
	new list[512];
	FluteGetStringCvar(CVAR_BLACKLIST, list, charsmax(list));
	return FluteCommandBlocked(command, FLUTE_RAW_ALWAYS_BLOCKED, rule, maxlen) || FluteCommandBlocked(command, list, rule, maxlen);
}
