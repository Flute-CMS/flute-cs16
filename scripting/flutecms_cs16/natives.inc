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
	register_library("flutecms_cs16_bridge");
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
}

public Native_IsReady(plugin, params)
{
	return g_ready;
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

public Native_ReloadUser(plugin, params)
{
	new index = get_param(1);
	if (!FluteIsValidClient(index) || !g_ready)
	{
		return false;
	}

	FluteRequestAccess(index);
	FluteRequestActiveBlock(index);
	return true;
}
