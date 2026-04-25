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

stock FluteBuildPlayerUserData(index, const authid[], data[], maxlen)
{
	formatex(data, maxlen, "%d|%s", index, authid);
}

stock FluteParsePlayerUserData(const data[], &index, authid[], maxlen)
{
	new indexText[8];
	copyc(indexText, charsmax(indexText), data, '|');
	index = str_to_num(indexText);
	authid[0] = 0;

	new split = contain(data, "|");
	if (split >= 0)
	{
		copy(authid, maxlen, data[split + 1]);
	}
}

stock bool:FluteClientMatchesAuth(index, const authid[])
{
	if (!authid[0] || !FluteIsValidClient(index))
	{
		return false;
	}

	new current[35];
	FluteGetAuthId(index, current, charsmax(current));
	return FluteAuthEquals(current, authid);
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
	return FluteRemoveBlockType(index, admin, expiredType, persist);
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
	if (!g_ready)
	{
		return FluteResult_NotReady;
	}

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

stock bool:FluteShouldPersistBlock(lengthSeconds)
{
	if (lengthSeconds <= 0)
	{
		return true;
	}

	new minSeconds = get_pcvar_num(g_cvar[CVAR_COMMS_PERSIST_MIN]);
	if (minSeconds >= 0)
	{
		return bool:(lengthSeconds >= minSeconds);
	}

	new timeleft = get_timeleft();
	if (timeleft <= 0)
	{
		return true;
	}

	return bool:(lengthSeconds > timeleft);
}

stock bool:FluteApplyBlock(index, admin, lengthSeconds, type, const reason[], bool:persist)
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

		if (admin > 0 && is_user_connected(admin))
		{
			get_user_name(admin, g_blockAdminNick[index], charsmax(g_blockAdminNick[]));
		}
		else
		{
			copy(g_blockAdminNick[index], charsmax(g_blockAdminNick[]), "Console");
		}
	}
	FluteRefreshAggregateExpired(index);

	FluteSetVoiceState(index);

	new ret;
	ExecuteForward(g_forwardBlockAction, ret, index, admin, type, true);
	FluteEmitCommsChanged(index, admin, wasBlocked ? FluteBlockAction_Updated : FluteBlockAction_Created, g_blockType[index], g_blockId[index], g_blockExpired[index], g_blockReason[index]);

	if (persist && FluteShouldPersistBlock(lengthSeconds))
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

	if (persist && FluteShouldPersistBlock(lengthSeconds))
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

	if (persist && FluteShouldPersistBlock(g_blockLength[index]))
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

	FluteSetVoiceState(index);

	new ret;
	ExecuteForward(g_forwardBlockAction, ret, index, admin, oldType, false);
	FluteEmitCommsChanged(index, admin, action, oldType, blockId, oldExpire, oldReason);

	if (persist && blockId > 0)
	{
		FluteDeleteBlock(blockId, admin);
	}

	return true;
}

stock FlutePersistBlock(index)
{
	new name[32], authid[35], ip[64], eName[96], eReason[160], eAdmin[64], body[1024], endpoint[96], method[8], data[48];
	get_user_name(index, name, charsmax(name));
	FluteGetAuthId(index, authid, charsmax(authid));
	get_user_ip(index, ip, charsmax(ip), 1);
	FluteEscapeJson(name, eName, charsmax(eName));
	FluteEscapeJson(g_blockReason[index], eReason, charsmax(eReason));
	FluteEscapeJson(g_blockAdminNick[index], eAdmin, charsmax(eAdmin));

	formatex(body, charsmax(body),
		"{^"server_id^":%d,^"authid^":^"%s^",^"ip^":^"%s^",^"name^":^"%s^",^"type^":%d,^"length^":%d,^"reason^":^"%s^",^"admin_id^":%d,^"admin_nick^":^"%s^",^"admin_level^":%d}",
		g_serverId, authid, ip, eName, g_blockType[index], g_blockLength[index], eReason, g_blockAdminId[index], eAdmin, g_blockAdminLevel[index]
	);

	if (g_blockId[index] > 0)
	{
		formatex(endpoint, charsmax(endpoint), "/comms/%d", g_blockId[index]);
		copy(method, charsmax(method), "PATCH");
	}
	else
	{
		copy(endpoint, charsmax(endpoint), "/comms");
		copy(method, charsmax(method), "POST");
	}

	FluteBuildPlayerUserData(index, authid, data, charsmax(data));
	FluteApiRequest(method, endpoint, "FluteOnPersistBlock", body, data);
}

public FluteOnPersistBlock(EzHttpRequest:request_id)
{
	if (!FluteHttpOk(request_id, "comms create"))
	{
		return PLUGIN_HANDLED;
	}

	new body[1024], authid[35], data[48], requestAuth[35], requestIndex;
	ezhttp_get_user_data(request_id, data);
	FluteParsePlayerUserData(data, requestIndex, requestAuth, charsmax(requestAuth));
	ezhttp_get_data(request_id, body, charsmax(body));
	new JSON:root = json_parse(body);
	if (root == Invalid_JSON)
	{
		return PLUGIN_HANDLED;
	}

	json_object_get_string(root, "authid", authid, charsmax(authid));
	if (!authid[0])
	{
		copy(authid, charsmax(authid), requestAuth);
	}

	new target = FluteFindPlayer(authid);
	if (!target && requestIndex > 0 && FluteClientMatchesAuth(requestIndex, authid))
	{
		target = requestIndex;
	}
	if (target)
	{
		new blockId = json_object_get_number(root, "id");
		if (blockId > 0)
		{
			g_blockId[target] = blockId;
		}
		new expired = json_object_get_number(root, "expired");
		if (expired > 0)
		{
			g_blockExpired[target] = expired;
		}
	}

	json_free(root);
	return PLUGIN_HANDLED;
}

stock FluteDeleteBlock(blockId, admin)
{
	new endpoint[96], adminName[32], eAdmin[64], body[256];
	if (admin > 0 && is_user_connected(admin))
	{
		get_user_name(admin, adminName, charsmax(adminName));
	}
	else
	{
		copy(adminName, charsmax(adminName), "Console");
	}

	FluteEscapeJson(adminName, eAdmin, charsmax(eAdmin));
	formatex(endpoint, charsmax(endpoint), "/comms/%d", blockId);
	formatex(body, charsmax(body), "{^"server_id^":%d,^"admin_id^":%d,^"admin_nick^":^"%s^"}", g_serverId, admin > 0 ? g_fluteUserId[admin] : 0, eAdmin);
	FluteApiRequest("DELETE", endpoint, "FluteOnDeleteBlock", body);
}

public FluteOnDeleteBlock(EzHttpRequest:request_id)
{
	FluteHttpOk(request_id, "comms delete");
	return PLUGIN_HANDLED;
}

stock FluteRequestActiveBlock(index)
{
	if (!FluteIsValidClient(index) || get_pcvar_num(g_cvar[CVAR_COMMS_ENABLED]) <= 0)
	{
		return;
	}

	new authid[35], ip[64], endpoint[256], qAuth[96], qIp[96], data[48];
	FluteGetAuthId(index, authid, charsmax(authid));
	get_user_ip(index, ip, charsmax(ip), 1);
	FluteUrlEncode(authid, qAuth, charsmax(qAuth));
	FluteUrlEncode(ip, qIp, charsmax(qIp));
	FluteBuildPlayerUserData(index, authid, data, charsmax(data));
	formatex(endpoint, charsmax(endpoint), "/comms/active?server_id=%d&steamid=%s&ip=%s", g_serverId, qAuth, qIp);
	FluteApiRequest("GET", endpoint, "FluteOnActiveBlock", "", data);
}

public FluteOnActiveBlock(EzHttpRequest:request_id)
{
	if (!FluteHttpOk(request_id, "comms active"))
	{
		return PLUGIN_HANDLED;
	}

	new body[2048], authid[35], data[48], requestAuth[35], requestIndex;
	ezhttp_get_user_data(request_id, data);
	FluteParsePlayerUserData(data, requestIndex, requestAuth, charsmax(requestAuth));
	ezhttp_get_data(request_id, body, charsmax(body));

	new JSON:root = json_parse(body);
	if (root == Invalid_JSON)
	{
		return PLUGIN_HANDLED;
	}

	json_object_get_string(root, "authid", authid, charsmax(authid));
	if (!authid[0])
	{
		copy(authid, charsmax(authid), requestAuth);
	}
	new target = FluteFindPlayer(authid);
	if (!target && requestIndex > 0 && FluteClientMatchesAuth(requestIndex, authid))
	{
		target = requestIndex;
	}
	if (!target)
	{
		json_free(root);
		return PLUGIN_HANDLED;
	}

	if (!json_object_get_bool(root, "active"))
	{
		if (g_blockId[target] > 0)
		{
			FluteRemoveBlockEx(target, 0, false, FluteBlockAction_Removed);
		}
		json_free(root);
		return PLUGIN_HANDLED;
	}

	new JSON:block = json_object_get_value(root, "block");
	if (block != Invalid_JSON)
	{
		new blockType = FluteNormalizeBlockType(json_object_get_number(block, "type"));
		if (!blockType)
		{
			json_free(block);
			json_free(root);
			return PLUGIN_HANDLED;
		}

		g_blockId[target] = json_object_get_number(block, "id");
		g_blockType[target] = blockType;
		g_blockCreated[target] = json_object_get_number(block, "created");
		g_blockExpired[target] = json_object_get_number(block, "expired");
		FluteClearChannelExpired(target, FluteBlock_Both);
		FluteSetChannelExpired(target, blockType, g_blockExpired[target]);
		g_blockLength[target] = json_object_get_number(block, "length");
		g_blockAdminId[target] = json_object_get_number(block, "admin_id");
		g_blockAdminLevel[target] = json_object_get_number(block, "admin_level");
		json_object_get_string(block, "admin_nick", g_blockAdminNick[target], charsmax(g_blockAdminNick[]));
		json_object_get_string(block, "reason", g_blockReason[target], charsmax(g_blockReason[]));
		FluteSetVoiceState(target);
		json_free(block);
	}

	json_free(root);
	return PLUGIN_HANDLED;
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
		FluteApplyBlock(id, 0, get_pcvar_num(g_cvar[CVAR_VOICE_SPAM_BLOCK_SECONDS]), FluteBlock_Voice, "Voice spam", true);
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
