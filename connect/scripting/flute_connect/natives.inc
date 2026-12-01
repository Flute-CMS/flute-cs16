#if defined _flute_natives_included
	#endinput
#endif
#define _flute_natives_included

stock bool:FluteNativeIndexValid(index)
{
	return index >= 1 && index <= FLUTE_MAX_PLAYERS;
}

public plugin_natives()
{
	// Old library name kept so plugins written for the bridge keep working.
	register_library("flutecms_cs16_bridge");
	register_library("flute_cs16_connect");
	set_native_filter("FluteNativeFilter");
	set_module_filter("FluteModuleFilter");
	register_native("flute_is_ready", "Native_IsReady");
	register_native("flute_get_server_id", "Native_GetServerId");
	register_native("flute_get_user_id", "Native_GetUserId");
	register_native("flute_get_admin_level", "Native_GetAdminLevel");
	register_native("flute_user_has_service", "Native_UserHasService");
	register_native("flute_is_user_blocked", "Native_IsUserBlocked");
	register_native("flute_is_chat_blocked", "Native_IsChatBlocked");
	register_native("flute_is_voice_blocked", "Native_IsVoiceBlocked");
	register_native("flute_can_send_chat", "Native_CanSendChat");
	register_native("flute_can_use_voice", "Native_CanUseVoice");
	register_native("flute_get_user_block_type", "Native_GetUserBlockType");
	register_native("flute_get_user_block_id", "Native_GetUserBlockId");
	register_native("flute_get_user_block_expire", "Native_GetUserBlockExpire");
	register_native("flute_get_user_block_length", "Native_GetUserBlockLength");
	register_native("flute_get_user_block_reason", "Native_GetUserBlockReason");
	register_native("flute_get_user_block_admin", "Native_GetUserBlockAdmin");
	register_native("flute_block_user", "Native_BlockUser");
	register_native("flute_unblock_user", "Native_UnblockUser");
	register_native("flute_reload_user", "Native_ReloadUser");
	register_native("flute_block_user_ex", "Native_BlockUserEx");
	register_native("flute_update_user_block_ex", "Native_UpdateBlockEx");
	register_native("flute_unblock_user_ex", "Native_UnblockUserEx");
	register_native("flute_unblock_user_type", "Native_UnblockUserType");
	register_native("flute_get_user_block_info", "Native_GetUserBlockInfo");
	register_native("flute_can_receive_comms", "Native_CanReceiveComms");
	register_native("flute_get_personal_mute", "Native_GetPersonalMute");
	register_native("flute_set_personal_mute", "Native_SetPersonalMute");
	register_native("flute_get_match_id", "Native_GetMatchId");
}

// Optional: ReAPI (steam.inc asks ReUnion only when the library is there) and hamsandwich (stats.inc counts shots,
// hits and damage only when it is loaded).
public FluteModuleFilter(const library[], LibType:type)
{
	return equal(library, "hamsandwich") ? PLUGIN_HANDLED : PLUGIN_CONTINUE;
}

public FluteNativeFilter(const name[], index, trap)
{
	if (!trap && (equal(name, "has_reunion") || equal(name, "REU_GetAuthtype") || equal(name, "RegisterHam")))
	{
		return PLUGIN_HANDLED;
	}
	return PLUGIN_CONTINUE;
}

public Native_IsReady(plugin, params)
{
	return g_ready;
}

public Native_GetMatchId(plugin, params)
{
	set_string(1, g_matchId, get_param(2));
	return g_matchId[0] != 0;
}

public Native_GetServerId(plugin, params)
{
	return g_serverId;
}

public Native_GetUserId(plugin, params)
{
	new index = get_param(1);
	return FluteNativeIndexValid(index) ? g_fluteUserId[index] : 0;
}

public Native_GetAdminLevel(plugin, params)
{
	new index = get_param(1);
	return FluteNativeIndexValid(index) ? g_adminLevel[index] : 0;
}

public Native_UserHasService(plugin, params)
{
	new service[64];
	get_string(2, service, charsmax(service));
	return FluteHasService(get_param(1), service);
}

public Native_IsUserBlocked(plugin, params)
{
	new id = get_param(1);
	new type = get_param(2);
	return FluteIsBlocked(id, type);
}

public Native_IsChatBlocked(plugin, params)
{
	return FluteIsBlocked(get_param(1), _:FluteBlock_Chat);
}

public Native_IsVoiceBlocked(plugin, params)
{
	return FluteIsBlocked(get_param(1), _:FluteBlock_Voice);
}

public Native_CanSendChat(plugin, params)
{
	return !FluteIsBlocked(get_param(1), _:FluteBlock_Chat);
}

public Native_CanUseVoice(plugin, params)
{
	return !FluteIsBlocked(get_param(1), _:FluteBlock_Voice);
}

public Native_GetUserBlockType(plugin, params)
{
	new index = get_param(1);
	return FluteNativeIndexValid(index) ? g_blockType[index] : 0;
}

public Native_GetUserBlockId(plugin, params)
{
	new index = get_param(1);
	return FluteNativeIndexValid(index) ? g_blockId[index] : 0;
}

public Native_GetUserBlockExpire(plugin, params)
{
	new index = get_param(1);
	return FluteNativeIndexValid(index) ? g_blockExpired[index] : 0;
}

public Native_GetUserBlockLength(plugin, params)
{
	new index = get_param(1);
	return FluteNativeIndexValid(index) ? g_blockLength[index] : 0;
}

public Native_GetUserBlockReason(plugin, params)
{
	new index = get_param(1);
	if (!FluteNativeIndexValid(index))
	{
		set_string(2, "", get_param(3));
		return false;
	}
	set_string(2, g_blockReason[index], get_param(3));
	return g_blockReason[index][0] != 0;
}

public Native_GetUserBlockAdmin(plugin, params)
{
	new index = get_param(1);
	if (!FluteNativeIndexValid(index))
	{
		set_string(2, "", get_param(3));
		return false;
	}
	set_string(2, g_blockAdminNick[index], get_param(3));
	return g_blockAdminNick[index][0] != 0;
}

public Native_BlockUser(plugin, params)
{
	new reason[FLUTE_MAX_REASON];
	get_string(5, reason, charsmax(reason));
	return FluteApplyBlock(get_param(1), get_param(2), get_param(3), get_param(4), reason, true);
}

public Native_UnblockUser(plugin, params)
{
	return FluteRemoveBlock(get_param(1), get_param(2), true);
}

public Native_BlockUserEx(plugin, params)
{
	new index = get_param(1);
	new admin = get_param(2);
	new result = FluteValidateBlockChange(index, admin, false);
	if (result != FluteResult_Ok)
	{
		return result;
	}

	new reason[FLUTE_MAX_REASON];
	get_string(5, reason, charsmax(reason));
	return FluteApplyBlock(index, admin, get_param(3), get_param(4), reason, bool:get_param(6)) ? FluteResult_Ok : FluteResult_Error;
}

public Native_UnblockUserEx(plugin, params)
{
	new index = get_param(1);
	new admin = get_param(2);
	new result = FluteValidateBlockChange(index, admin, true);
	if (result != FluteResult_Ok)
	{
		return result;
	}

	return FluteRemoveBlock(index, admin, bool:get_param(3)) ? FluteResult_Ok : FluteResult_Error;
}

public Native_UpdateBlockEx(plugin, params)
{
	new index = get_param(1);
	new admin = get_param(2);
	new result = FluteValidateBlockChange(index, admin, true);
	if (result != FluteResult_Ok)
	{
		return result;
	}

	new type = FluteNormalizeBlockType(get_param(4));
	if (!type)
	{
		return FluteResult_Error;
	}

	new reason[FLUTE_MAX_REASON];
	get_string(5, reason, charsmax(reason));
	return FluteUpdateBlock(index, admin, get_param(3), type, reason, bool:get_param(6)) ? FluteResult_Ok : FluteResult_Error;
}

public Native_UnblockUserType(plugin, params)
{
	new index = get_param(1);
	new admin = get_param(2);
	new result = FluteValidateBlockChange(index, admin, true);
	if (result != FluteResult_Ok)
	{
		return result;
	}

	new type = FluteNormalizeBlockType(get_param(3));
	if (!type || !(g_blockType[index] & type))
	{
		return FluteResult_NotBlocked;
	}

	return FluteRemoveBlockType(index, admin, type, bool:get_param(4)) ? FluteResult_Ok : FluteResult_Error;
}

public Native_GetUserBlockInfo(plugin, params)
{
	new index = get_param(1);
	if (!FluteNativeIndexValid(index) || !g_blockType[index])
	{
		set_param_byref(2, 0);
		set_param_byref(3, FluteBlock_None);
		set_param_byref(4, 0);
		set_param_byref(5, 0);
		set_param_byref(6, 0);
		set_param_byref(7, 0);
		set_param_byref(8, 0);
		set_string(9, "", get_param(10));
		set_string(11, "", get_param(12));
		return false;
	}

	set_param_byref(2, g_blockId[index]);
	set_param_byref(3, g_blockType[index]);
	set_param_byref(4, g_blockCreated[index]);
	set_param_byref(5, g_blockExpired[index]);
	set_param_byref(6, g_blockLength[index]);
	set_param_byref(7, g_blockAdminId[index]);
	set_param_byref(8, g_blockAdminLevel[index]);
	set_string(9, g_blockAdminNick[index], get_param(10));
	set_string(11, g_blockReason[index], get_param(12));
	return true;
}

public Native_CanReceiveComms(plugin, params)
{
	return FluteCanReceiveComms(get_param(1), get_param(2), get_param(3), bool:get_param(4));
}

public Native_GetPersonalMute(plugin, params)
{
	new receiver = get_param(1);
	new sender = get_param(2);
	if (!FluteNativeIndexValid(receiver) || !FluteNativeIndexValid(sender))
	{
		return FluteBlock_None;
	}

	return g_personalMuteType[receiver][sender];
}

public Native_SetPersonalMute(plugin, params)
{
	new receiver = get_param(1);
	new sender = get_param(2);
	if (!FluteNativeIndexValid(receiver) || !FluteNativeIndexValid(sender))
	{
		return false;
	}

	g_personalMuteType[receiver][sender] = get_param(3) & FluteBlock_Both;
	return true;
}

public Native_ReloadUser(plugin, params)
{
	new index = get_param(1);
	if (!FluteIsValidClient(index))
	{
		return false;
	}

	FluteCommsLoad(index);
	FluteReapplyFlags(index);
	FluteRequestAccess(index, true);
	return true;
}
