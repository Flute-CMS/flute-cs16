#if defined _flute_comms_included
	#endinput
#endif
#define _flute_comms_included

stock FluteBlockTypeFromString(const type[])
{
	if (equali(type, "chat"))
	{
		return _:FluteBlock_Chat;
	}
	if (equali(type, "voice"))
	{
		return _:FluteBlock_Voice;
	}
	return _:FluteBlock_Both;
}

stock FluteNormalizeBlockType(type)
{
	return type & FluteBlock_Both;
}

stock bool:FluteExpiresNotBefore(existingExpired, nextExpired)
{
	if (existingExpired == 0)
	{
		return true;
	}
	if (nextExpired == 0)
	{
		return false;
	}
	return existingExpired >= nextExpired;
}

stock FluteGetChannelExpired(index, type)
{
	new expired = g_blockChannelExpired[index][type];
	if (expired <= 0 && g_blockExpired[index] > 0 && (g_blockType[index] & type))
	{
		expired = g_blockExpired[index];
		g_blockChannelExpired[index][type] = expired;
	}
	return expired;
}

stock FluteSetChannelExpired(index, type, expired)
{
	if (type & FluteBlock_Chat)
	{
		g_blockChannelExpired[index][FluteBlock_Chat] = expired;
	}
	if (type & FluteBlock_Voice)
	{
		g_blockChannelExpired[index][FluteBlock_Voice] = expired;
	}
}

stock FluteClearChannelExpired(index, type)
{
	if (type & FluteBlock_Chat)
	{
		g_blockChannelExpired[index][FluteBlock_Chat] = 0;
	}
	if (type & FluteBlock_Voice)
	{
		g_blockChannelExpired[index][FluteBlock_Voice] = 0;
	}
}

stock FluteRefreshAggregateExpired(index)
{
	if (!g_blockType[index])
	{
		g_blockExpired[index] = 0;
		return;
	}

	new latest, bool:permanent;
	if (g_blockType[index] & FluteBlock_Chat)
	{
		new chatExpired = FluteGetChannelExpired(index, FluteBlock_Chat);
		if (chatExpired <= 0)
		{
			permanent = true;
		}
		else if (chatExpired > latest)
		{
			latest = chatExpired;
		}
	}
	if (g_blockType[index] & FluteBlock_Voice)
	{
		new voiceExpired = FluteGetChannelExpired(index, FluteBlock_Voice);
		if (voiceExpired <= 0)
		{
			permanent = true;
		}
		else if (voiceExpired > latest)
		{
			latest = voiceExpired;
		}
	}
	g_blockExpired[index] = permanent ? 0 : latest;
}

stock bool:FluteExpireBlockChannels(index, admin, bool:persist)
{
	if (!FluteIsValidClient(index) || !g_blockType[index])
	{
		return false;
	}

	new now = get_systime();
	new expiredType;
	if ((g_blockType[index] & FluteBlock_Chat) && FluteGetChannelExpired(index, FluteBlock_Chat) > 0 && FluteGetChannelExpired(index, FluteBlock_Chat) <= now)
	{
		expiredType |= FluteBlock_Chat;
	}
	if ((g_blockType[index] & FluteBlock_Voice) && FluteGetChannelExpired(index, FluteBlock_Voice) > 0 && FluteGetChannelExpired(index, FluteBlock_Voice) <= now)
	{
		expiredType |= FluteBlock_Voice;
	}

	if (!expiredType)
	{
		return false;
	}
	if (FluteNormalizeBlockType(expiredType) == FluteNormalizeBlockType(g_blockType[index]))
	{
		return FluteRemoveBlockEx(index, admin, persist, FluteBlockAction_Expired);
	}
	g_commsQuiet = true;
	new bool:removed = FluteRemoveBlockType(index, admin, expiredType, persist);
	g_commsQuiet = false;
	return removed;
}

stock bool:FluteIsBlocked(index, type)
{
	if (!FluteIsValidClient(index) || !g_blockType[index])
	{
		return false;
	}

	if (FluteExpireBlockChannels(index, 0, true))
	{
		return (g_blockType[index] & type) != 0;
	}

	return (g_blockType[index] & type) != 0;
}

stock bool:FluteCanManageBlock(admin, target)
{
	if (!FluteIsValidClient(admin))
	{
		return true;
	}

	new bool:highAdmin = FluteUserHasCvarFlags(admin, CVAR_GAG_HIGH_ACCESS);
	if (!highAdmin && !FluteUserHasCvarFlags(admin, CVAR_GAG_ACCESS))
	{
		return false;
	}

	if (FluteUserHasCvarFlags(target, CVAR_GAG_IMMUNITY) && !highAdmin)
	{
		return false;
	}

	if (get_pcvar_num(g_cvar[CVAR_GAG_LEVEL_ONLY]) <= 0)
	{
		return true;
	}

	if (g_blockAdminLevel[target] <= 0)
	{
		return true;
	}

	return highAdmin || g_adminLevel[admin] >= g_blockAdminLevel[target];
}

stock FluteValidateBlockChange(index, admin, bool:requireExisting)
{
	if (!FluteIsValidClient(index))
	{
		return FluteResult_InvalidPlayer;
	}

	if (get_pcvar_num(g_cvar[CVAR_COMMS_ENABLED]) <= 0)
	{
		return FluteResult_Disabled;
	}

	if (requireExisting && !g_blockType[index])
	{
		return FluteResult_NotBlocked;
	}

	if (!FluteCanManageBlock(admin, index))
	{
		return FluteResult_NoAccess;
	}

	return FluteResult_Ok;
}

stock FluteEmitCommsChanged(index, admin, action, type, blockId, expire, const reason[])
{
	new ret;
	ExecuteForward(g_forwardCommsChanged, ret, index, admin, action, type, blockId, expire, reason);
}

// by / ref: who a block without an in-game admin is booked on ("Console" when empty) and the site's handle of it.
stock bool:FluteApplyBlock(index, admin, lengthSeconds, type, const reason[], bool:persist, const by[] = "", const ref[] = "")
{
	type = FluteNormalizeBlockType(type);
	if (!FluteIsValidClient(index) || get_pcvar_num(g_cvar[CVAR_COMMS_ENABLED]) <= 0)
	{
		return false;
	}
	if (!type)
	{
		return false;
	}

	if (!FluteCanManageBlock(admin, index))
	{
		if (admin > 0)
		{
			FluteChat(admin, "%L", admin, "FLUTE_NO_ACCESS");
		}
		return false;
	}

	new now = get_systime();
	new oldType = FluteNormalizeBlockType(g_blockType[index]);
	new bool:wasBlocked = bool:oldType;
	new nextExpired = lengthSeconds > 0 ? now + lengthSeconds : 0;
	new bool:keepExistingMeta = bool:(wasBlocked && !(oldType & type) && FluteExpiresNotBefore(g_blockExpired[index], nextExpired));
	g_blockType[index] = oldType | type;
	FluteSetChannelExpired(index, type, nextExpired);
	if (!keepExistingMeta)
	{
		g_blockCreated[index] = now;
		g_blockLength[index] = lengthSeconds;
		g_blockExpired[index] = nextExpired;
		g_blockAdminId[index] = admin > 0 ? g_fluteUserId[admin] : 0;
		g_blockAdminLevel[index] = admin > 0 ? g_adminLevel[admin] : get_pcvar_num(g_cvar[CVAR_DEFAULT_ADMIN_LEVEL]);
		copy(g_blockReason[index], charsmax(g_blockReason[]), reason[0] ? reason : FLUTE_DEFAULT_REASON);
		copy(g_blockRef[index], charsmax(g_blockRef[]), ref);

		if (admin > 0 && is_user_connected(admin))
		{
			get_user_name(admin, g_blockAdminNick[index], charsmax(g_blockAdminNick[]));
		}
		else
		{
			copy(g_blockAdminNick[index], charsmax(g_blockAdminNick[]), by[0] ? by : "Console");
		}
	}
	FluteRefreshAggregateExpired(index);

	FluteSetVoiceState(index);

	new ret;
	ExecuteForward(g_forwardBlockAction, ret, index, admin, type, true);
	FluteEmitCommsChanged(index, admin, wasBlocked ? FluteBlockAction_Updated : FluteBlockAction_Created, g_blockType[index], g_blockId[index], g_blockExpired[index], g_blockReason[index]);
	FluteCommsEvent(index, admin, type, false, lengthSeconds, reason);

	if (persist)
	{
		FlutePersistBlock(index);
	}

	return true;
}

stock bool:FluteUpdateBlock(index, admin, lengthSeconds, type, const reason[], bool:persist)
{
	type = FluteNormalizeBlockType(type);
	if (!FluteIsValidClient(index) || !g_blockType[index] || get_pcvar_num(g_cvar[CVAR_COMMS_ENABLED]) <= 0)
	{
		return false;
	}
	if (!type)
	{
		return FluteRemoveBlockEx(index, admin, persist, FluteBlockAction_Removed);
	}

	if (!FluteCanManageBlock(admin, index))
	{
		if (admin > 0)
		{
			FluteChat(admin, "%L", admin, "FLUTE_NO_ACCESS");
		}
		return false;
	}

	new now = get_systime();
	new dropped = g_blockType[index] & ~type;
	g_blockType[index] = type;
	g_blockCreated[index] = now;
	g_blockLength[index] = lengthSeconds;
	g_blockExpired[index] = lengthSeconds > 0 ? now + lengthSeconds : 0;
	FluteClearChannelExpired(index, FluteBlock_Both);
	FluteSetChannelExpired(index, type, g_blockExpired[index]);
	g_blockAdminId[index] = admin > 0 ? g_fluteUserId[admin] : 0;
	g_blockAdminLevel[index] = admin > 0 ? g_adminLevel[admin] : get_pcvar_num(g_cvar[CVAR_DEFAULT_ADMIN_LEVEL]);
	copy(g_blockReason[index], charsmax(g_blockReason[]), reason[0] ? reason : FLUTE_DEFAULT_REASON);

	if (admin > 0 && is_user_connected(admin))
	{
		get_user_name(admin, g_blockAdminNick[index], charsmax(g_blockAdminNick[]));
	}
	else
	{
		copy(g_blockAdminNick[index], charsmax(g_blockAdminNick[]), "Console");
	}

	FluteSetVoiceState(index);
	FluteEmitCommsChanged(index, admin, FluteBlockAction_Updated, type, g_blockId[index], g_blockExpired[index], g_blockReason[index]);
	FluteCommsEvent(index, admin, dropped, true, 0, "");
	FluteCommsEvent(index, admin, type, false, lengthSeconds, reason);

	if (persist)
	{
		FlutePersistBlock(index);
	}

	return true;
}

stock bool:FluteRemoveBlockType(index, admin, type, bool:persist)
{
	type = FluteNormalizeBlockType(type);
	if (!FluteIsValidClient(index) || !g_blockType[index] || !(g_blockType[index] & type))
	{
		return false;
	}

	if (!FluteCanManageBlock(admin, index))
	{
		if (admin > 0)
		{
			FluteChat(admin, "%L", admin, "FLUTE_NO_ACCESS");
		}
		return false;
	}

	new remainingType = FluteNormalizeBlockType(g_blockType[index] & ~type);
	if (!remainingType)
	{
		return FluteRemoveBlockEx(index, admin, persist, FluteBlockAction_Removed);
	}

	g_blockType[index] = remainingType;
	FluteClearChannelExpired(index, type);
	FluteRefreshAggregateExpired(index);
	FluteSetVoiceState(index);

	new ret;
	ExecuteForward(g_forwardBlockAction, ret, index, admin, type, false);
	FluteEmitCommsChanged(index, admin, FluteBlockAction_Updated, remainingType, g_blockId[index], g_blockExpired[index], g_blockReason[index]);
	FluteCommsEvent(index, admin, type, true, 0, "");

	if (persist)
	{
		FlutePersistBlock(index);
	}

	return true;
}

stock bool:FluteRemoveBlock(index, admin, bool:persist)
{
	return FluteRemoveBlockEx(index, admin, persist, FluteBlockAction_Removed);
}

stock bool:FluteRemoveBlockEx(index, admin, bool:persist, action)
{
	if (!FluteIsValidClient(index))
	{
		return false;
	}

	if (!g_blockType[index])
	{
		return false;
	}

	if (!FluteCanManageBlock(admin, index))
	{
		if (admin > 0)
		{
			FluteChat(admin, "%L", admin, "FLUTE_NO_ACCESS");
		}
		return false;
	}

	new oldType = g_blockType[index];
	new blockId = g_blockId[index];
	new oldExpire = g_blockExpired[index];
	new oldReason[FLUTE_MAX_REASON];
	copy(oldReason, charsmax(oldReason), g_blockReason[index]);
	g_blockId[index] = 0;
	g_blockType[index] = 0;
	FluteClearChannelExpired(index, FluteBlock_Both);
	g_blockCreated[index] = 0;
	g_blockExpired[index] = 0;
	g_blockLength[index] = 0;
	g_blockAdminId[index] = 0;
	g_blockAdminLevel[index] = 0;
	g_blockAdminNick[index][0] = 0;
	g_blockReason[index][0] = 0;
	g_blockRef[index][0] = 0;

	FluteSetVoiceState(index);

	new ret;
	ExecuteForward(g_forwardBlockAction, ret, index, admin, oldType, false);
	FluteEmitCommsChanged(index, admin, action, oldType, blockId, oldExpire, oldReason);
	if (action != FluteBlockAction_Expired)
	{
		FluteCommsEvent(index, admin, oldType, true, 0, "");
	}

	if (persist)
	{
		FlutePersistBlock(index);
	}

	return true;
}

// --- local persistence (state.inc "comms"), keyed by FluteIdentityKey: blocks survive reconnects and map changes ---

stock FlutePersistBlock(index)
{
	if (!g_steam[index][0])
	{
		return;
	}
	new key[FLUTE_MAX_STEAM];
	FlutePlayerKey(index, key, charsmax(key));
	if (!g_blockType[index])
	{
		ezjson_object_remove(g_stComms, key);
		FluteStateDirty();
		return;
	}
	new EzJSON:record = ezjson_init_object();
	ezjson_object_set_number(record, "type", g_blockType[index]);
	ezjson_object_set_number(record, "chat", (g_blockType[index] & FluteBlock_Chat) ? FluteGetChannelExpired(index, FluteBlock_Chat) : 0);
	ezjson_object_set_number(record, "voice", (g_blockType[index] & FluteBlock_Voice) ? FluteGetChannelExpired(index, FluteBlock_Voice) : 0);
	ezjson_object_set_number(record, "created", g_blockCreated[index]);
	ezjson_object_set_number(record, "length", g_blockLength[index]);
	ezjson_object_set_number(record, "admin_id", g_blockAdminId[index]);
	ezjson_object_set_number(record, "admin_level", g_blockAdminLevel[index]);
	FluteSetString(record, "admin", g_blockAdminNick[index]);
	FluteSetString(record, "reason", g_blockReason[index]);
	if (g_blockRef[index][0])
	{
		ezjson_object_set_string(record, "ref", g_blockRef[index]);
	}
	ezjson_object_set_value(g_stComms, key, record);
	ezjson_free(record);
	FluteStateDirty();
}

// On join: restore a stored block that has not expired yet.
stock FluteCommsLoad(index)
{
	new key[FLUTE_MAX_STEAM];
	FlutePlayerKey(index, key, charsmax(key));
	if (!key[0] || !ezjson_object_has_value(g_stComms, key))
	{
		return;
	}
	new EzJSON:record = ezjson_object_get_value(g_stComms, key);
	new now = get_systime();
	new type = FluteNormalizeBlockType(ezjson_object_get_number(record, "type"));
	new chat = ezjson_object_get_number(record, "chat");
	new voice = ezjson_object_get_number(record, "voice");
	if ((type & FluteBlock_Chat) && chat > 0 && chat <= now)
	{
		type &= ~FluteBlock_Chat;
	}
	if ((type & FluteBlock_Voice) && voice > 0 && voice <= now)
	{
		type &= ~FluteBlock_Voice;
	}
	if (!type)
	{
		ezjson_free(record);
		ezjson_object_remove(g_stComms, key);
		FluteStateDirty();
		return;
	}

	g_blockType[index] = type;
	FluteClearChannelExpired(index, FluteBlock_Both);
	FluteSetChannelExpired(index, type & FluteBlock_Chat, chat);
	FluteSetChannelExpired(index, type & FluteBlock_Voice, voice);
	g_blockCreated[index] = ezjson_object_get_number(record, "created");
	g_blockLength[index] = ezjson_object_get_number(record, "length");
	g_blockAdminId[index] = ezjson_object_get_number(record, "admin_id");
	g_blockAdminLevel[index] = ezjson_object_get_number(record, "admin_level");
	ezjson_object_get_string(record, "admin", g_blockAdminNick[index], charsmax(g_blockAdminNick[]));
	ezjson_object_get_string(record, "reason", g_blockReason[index], charsmax(g_blockReason[]));
	ezjson_object_get_string(record, "ref", g_blockRef[index], charsmax(g_blockRef[]));
	ezjson_free(record);
	FluteRefreshAggregateExpired(index);
	FluteSetVoiceState(index);
}

// comms.gag / comms.mute from the site, booked on the site moderator (`by`). Offline players get the stored record.
stock FluteCommsBlockSteam(const steam[], index, type, seconds, const reason[], const by[], const ref[])
{
	if (index)
	{
		// The engine reports the block while it is being applied.
		FluteEchoExpectComms(steam, type, false, ref);
		if (!FluteApplyBlock(index, 0, seconds, type, reason, true, by, ref))
		{
			FluteEchoForget(steam, type);
		}
		return;
	}

	new now = get_systime(), until = seconds > 0 ? now + seconds : 0;
	new EzJSON:record;
	if (ezjson_object_has_value(g_stComms, steam))
	{
		record = ezjson_object_get_value(g_stComms, steam);
	}
	else
	{
		record = ezjson_init_object();
	}
	new oldType = ezjson_object_get_number(record, "type");
	ezjson_object_set_number(record, "type", FluteNormalizeBlockType(oldType | type));
	if (type & FluteBlock_Chat)
	{
		ezjson_object_set_number(record, "chat", until);
	}
	if (type & FluteBlock_Voice)
	{
		ezjson_object_set_number(record, "voice", until);
	}
	ezjson_object_set_number(record, "created", now);
	ezjson_object_set_number(record, "length", seconds);
	ezjson_object_set_number(record, "admin_level", get_pcvar_num(g_cvar[CVAR_DEFAULT_ADMIN_LEVEL]));
	FluteSetString(record, "admin", by);
	FluteSetString(record, "reason", reason);
	if (ref[0])
	{
		ezjson_object_set_string(record, "ref", ref);
	}
	else
	{
		ezjson_object_remove(record, "ref");
	}
	ezjson_object_set_value(g_stComms, steam, record);
	ezjson_free(record);
	FluteStateDirty();
}

stock FluteCommsUnblockSteam(const steam[], index, type, const ref[])
{
	if (index)
	{
		FluteEchoExpectComms(steam, g_blockType[index] & type, true, ref);
		if (FluteNormalizeBlockType(g_blockType[index] & ~type))
		{
			FluteRemoveBlockType(index, 0, type, true);
		}
		else
		{
			FluteRemoveBlock(index, 0, true);
		}
		return;
	}
	if (!ezjson_object_has_value(g_stComms, steam))
	{
		return;
	}
	new EzJSON:record = ezjson_object_get_value(g_stComms, steam);
	new remaining = FluteNormalizeBlockType(ezjson_object_get_number(record, "type") & ~type);
	ezjson_object_set_number(record, "type", remaining);
	ezjson_free(record);
	if (!remaining)
	{
		ezjson_object_remove(g_stComms, steam);
	}
	FluteStateDirty();
}


public CmdGag(id, level, cid)
{
	if (!cmd_access(id, level, cid, 4))
	{
		return PLUGIN_HANDLED;
	}

	new targetArg[64], minutesArg[16], typeArg[16], reason[FLUTE_MAX_REASON];
	read_argv(1, targetArg, charsmax(targetArg));
	read_argv(2, minutesArg, charsmax(minutesArg));
	read_argv(3, typeArg, charsmax(typeArg));
	FluteReadRestArgs(4, reason, charsmax(reason));

	new target = FluteFindPlayer(targetArg);
	if (!target)
	{
		console_print(id, "%L", id, "FLUTE_PLAYER_NOT_FOUND");
		return PLUGIN_HANDLED;
	}

	new minutes = str_to_num(minutesArg);
	new blockType = FluteBlockTypeFromString(typeArg);
	if (minutes < 0)
	{
		minutes = 0;
	}

	if (!reason[0])
	{
		copy(reason, charsmax(reason), FLUTE_DEFAULT_REASON);
	}

	if (FluteApplyBlock(target, id, minutes * 60, blockType, reason, true))
	{
		new name[32];
		get_user_name(target, name, charsmax(name));
		console_print(id, "%L", id, "FLUTE_GAG_ADDED", name);
	}

	return PLUGIN_HANDLED;
}

public CmdUngag(id, level, cid)
{
	if (!cmd_access(id, level, cid, 2))
	{
		return PLUGIN_HANDLED;
	}

	new targetArg[64];
	read_argv(1, targetArg, charsmax(targetArg));
	new target = FluteFindPlayer(targetArg);
	if (!target)
	{
		console_print(id, "%L", id, "FLUTE_PLAYER_NOT_FOUND");
		return PLUGIN_HANDLED;
	}

	if (!FluteRemoveBlockType(target, id, FluteBlock_Chat, true))
	{
		console_print(id, "%L", id, "FLUTE_NOT_BLOCKED_TYPE");
	}

	return PLUGIN_HANDLED;
}

public CmdMute(id, level, cid)
{
	if (!cmd_access(id, level, cid, 3))
	{
		return PLUGIN_HANDLED;
	}

	new targetArg[64], minutesArg[16], reason[FLUTE_MAX_REASON];
	read_argv(1, targetArg, charsmax(targetArg));
	read_argv(2, minutesArg, charsmax(minutesArg));
	FluteReadRestArgs(3, reason, charsmax(reason));

	new target = FluteFindPlayer(targetArg);
	if (!target)
	{
		console_print(id, "%L", id, "FLUTE_PLAYER_NOT_FOUND");
		return PLUGIN_HANDLED;
	}

	new minutes = str_to_num(minutesArg);
	if (minutes < 0)
	{
		minutes = 0;
	}

	if (!reason[0])
	{
		copy(reason, charsmax(reason), FLUTE_DEFAULT_REASON);
	}

	if (FluteApplyBlock(target, id, minutes * 60, FluteBlock_Voice, reason, true))
	{
		new name[32];
		get_user_name(target, name, charsmax(name));
		console_print(id, "%L", id, "FLUTE_GAG_ADDED", name);
	}

	return PLUGIN_HANDLED;
}

public CmdUnmute(id, level, cid)
{
	if (!cmd_access(id, level, cid, 2))
	{
		return PLUGIN_HANDLED;
	}

	new targetArg[64];
	read_argv(1, targetArg, charsmax(targetArg));
	new target = FluteFindPlayer(targetArg);
	if (!target)
	{
		console_print(id, "%L", id, "FLUTE_PLAYER_NOT_FOUND");
		return PLUGIN_HANDLED;
	}

	if (!FluteRemoveBlockType(target, id, FluteBlock_Voice, true))
	{
		console_print(id, "%L", id, "FLUTE_NOT_BLOCKED_TYPE");
	}

	return PLUGIN_HANDLED;
}

public FluteCheckExpiredBlocks()
{
	for (new id = 1; id <= FLUTE_MAX_PLAYERS; id++)
	{
		if (FluteIsValidClient(id) && g_blockType[id])
		{
			FluteExpireBlockChannels(id, 0, false);
		}
	}
}

public VTC_OnClientStartSpeak(const id)
{
	if (!FluteIsValidClient(id) || get_pcvar_num(g_cvar[CVAR_VOICE_ENABLED]) <= 0)
	{
		return;
	}

	if (FluteIsBlocked(id, FluteBlock_Voice))
	{
		FluteChat(id, "%L", id, "FLUTE_BLOCKED_VOICE", g_blockReason[id]);
		return;
	}

	new Float:now = get_gametime();
	new Float:window = get_pcvar_float(g_cvar[CVAR_VOICE_SPAM_WINDOW]);
	if (window <= 0.0)
	{
		return;
	}

	if (g_voiceWindowStarted[id] <= 0.0 || now - g_voiceWindowStarted[id] > window)
	{
		g_voiceWindowStarted[id] = now;
		g_voiceStartCount[id] = 0;
	}

	g_voiceStartCount[id]++;
	new maxStarts = get_pcvar_num(g_cvar[CVAR_VOICE_SPAM_MAX_STARTS]);
	if (maxStarts > 0 && g_voiceStartCount[id] > maxStarts)
	{
		g_commsQuiet = true;
		FluteApplyBlock(id, 0, get_pcvar_num(g_cvar[CVAR_VOICE_SPAM_BLOCK_SECONDS]), FluteBlock_Voice, "Voice spam", true);
		g_commsQuiet = false;
		g_voiceStartCount[id] = 0;
		g_voiceWindowStarted[id] = now;
	}
}

public CmdTeamVoiceOn(id)
{
	if (!FluteIsValidClient(id))
	{
		return PLUGIN_HANDLED;
	}

	g_teamVoice[id] = true;
	return PLUGIN_HANDLED;
}

public CmdTeamVoiceOff(id)
{
	if (!FluteIsValidClient(id))
	{
		return PLUGIN_HANDLED;
	}

	g_teamVoice[id] = false;
	return PLUGIN_HANDLED;
}

public VTC_OnClientStopSpeak(const id)
{
	if (FluteIsValidClient(id))
	{
		g_teamVoice[id] = false;
	}
}

public VTC_OnClientEndSpeak(const id)
{
	if (FluteIsValidClient(id))
	{
		g_teamVoice[id] = false;
	}
}
