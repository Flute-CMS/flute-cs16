#if defined _flutecms_cs16_bridge_included
	#endinput
#endif
#define _flutecms_cs16_bridge_included

enum FluteBlockType
{
	FluteBlock_None = 0,
	FluteBlock_Chat = 1,
	FluteBlock_Voice = 2,
	FluteBlock_Both = 3
};

native bool:flute_is_ready();
native flute_get_server_id();
native flute_get_user_id(index);
native flute_get_admin_level(index);
native bool:flute_user_has_service(index, const service[]);
native bool:flute_is_user_blocked(index, FluteBlockType:type = FluteBlock_Both);
native bool:flute_is_chat_blocked(index);
native bool:flute_is_voice_blocked(index);
native bool:flute_can_send_chat(index);
native bool:flute_can_use_voice(index);
native flute_get_user_block_type(index);
native flute_get_user_block_id(index);
native flute_get_user_block_expire(index);
native flute_get_user_block_length(index);
native bool:flute_get_user_block_reason(index, reason[], maxlen);
native bool:flute_get_user_block_admin(index, admin[], maxlen);
native bool:flute_block_user(index, admin, length_seconds, FluteBlockType:type, const reason[]);
native bool:flute_unblock_user(index, admin);
native bool:flute_reload_user(index);

forward OnFluteReady(server_id);
forward OnFluteAccessLoaded(index, user_id, admin_level, const flags[], const services[]);
forward OnFluteUserBlockAction(index, admin, FluteBlockType:type, bool:created);
