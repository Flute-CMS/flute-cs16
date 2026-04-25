#if defined _flutecms_cs16_compat_included
	#endinput
#endif
#define _flutecms_cs16_compat_included

#include <flutecms_cs16_bridge>

// Adapter include for third-party chat, voice, menu, vote, and admin plugins.
// New code can use flute_* directly; these wrappers keep integrations stable.

#define FLUTE_COMM_CHAT		FluteBlock_Chat
#define FLUTE_COMM_VOICE	FluteBlock_Voice
#define FLUTE_COMM_BOTH		FluteBlock_Both

#define CS16LINK_BLOCK_CHAT	FluteBlock_Chat
#define CS16LINK_BLOCK_VOICE	FluteBlock_Voice
#define CS16LINK_BLOCK_BOTH	FluteBlock_Both
#define CS16LINK_OK		FluteResult_Ok

stock bool:cs16link_ready()
{
	return flute_is_ready();
}

stock bool:cs16link_can_chat(index)
{
	return flute_can_send_chat(index);
}

stock bool:cs16link_can_voice(index)
{
	return flute_can_use_voice(index);
}

stock bool:cs16link_can_receive_chat(receiver, sender, bool:team_only = false)
{
	return flute_can_receive_comms(receiver, sender, FluteBlock_Chat, team_only);
}

stock bool:cs16link_can_receive_voice(receiver, sender)
{
	return flute_can_receive_comms(receiver, sender, FluteBlock_Voice, false);
}

stock bool:cs16link_is_blocked(index, FluteBlockType:type = FluteBlock_Both)
{
	return flute_is_user_blocked(index, type);
}

stock bool:cs16link_block(index, admin, length_seconds, FluteBlockType:type, const reason[])
{
	return flute_block_user(index, admin, length_seconds, type, reason);
}

stock FluteResult:cs16link_block_ex(index, admin, length_seconds, FluteBlockType:type, const reason[], bool:persist = true)
{
	return flute_block_user_ex(index, admin, length_seconds, type, reason, persist);
}

stock FluteResult:cs16link_update_block(index, admin, length_seconds, FluteBlockType:type, const reason[], bool:persist = true)
{
	return flute_update_user_block_ex(index, admin, length_seconds, type, reason, persist);
}

stock bool:cs16link_unblock(index, admin)
{
	return flute_unblock_user(index, admin);
}

stock FluteResult:cs16link_unblock_ex(index, admin, bool:persist = true)
{
	return flute_unblock_user_ex(index, admin, persist);
}

stock FluteResult:cs16link_unblock_type(index, admin, FluteBlockType:type, bool:persist = true)
{
	return flute_unblock_user_type(index, admin, type, persist);
}

stock cs16link_block_expire(index)
{
	return flute_get_user_block_expire(index);
}

stock cs16link_block_length(index)
{
	return flute_get_user_block_length(index);
}

stock cs16link_block_id(index)
{
	return flute_get_user_block_id(index);
}

stock FluteBlockType:cs16link_block_type(index)
{
	return FluteBlockType:flute_get_user_block_type(index);
}

stock bool:cs16link_block_reason(index, reason[], maxlen)
{
	return flute_get_user_block_reason(index, reason, maxlen);
}

stock bool:cs16link_block_admin(index, admin[], maxlen)
{
	return flute_get_user_block_admin(index, admin, maxlen);
}

stock bool:cs16link_block_info(index, &block_id, &FluteBlockType:type, &created, &expired, &length, admin[], admin_len, reason[], reason_len)
{
	new admin_id, admin_level;
	return flute_get_user_block_info(index, block_id, type, created, expired, length, admin_id, admin_level, admin, admin_len, reason, reason_len);
}

stock bool:cs16link_reload_user(index)
{
	return flute_reload_user(index);
}

stock FluteBlockType:cs16link_get_personal_mute(receiver, sender)
{
	return flute_get_personal_mute(receiver, sender);
}

stock bool:cs16link_set_personal_mute(receiver, sender, FluteBlockType:type)
{
	return flute_set_personal_mute(receiver, sender, type);
}
