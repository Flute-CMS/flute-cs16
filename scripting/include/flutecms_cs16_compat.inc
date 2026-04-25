#if defined _flutecms_cs16_compat_included
	#endinput
#endif
#define _flutecms_cs16_compat_included

#include <flutecms_cs16_bridge>

// Small adapter include for third-party chat, voice, menu, and vote plugins.
// Prefer the flute_* natives in new code. These wrappers keep integration code short.

#define FLUTE_COMM_CHAT		FluteBlock_Chat
#define FLUTE_COMM_VOICE	FluteBlock_Voice
#define FLUTE_COMM_BOTH		FluteBlock_Both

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

stock bool:cs16link_is_blocked(index, FluteBlockType:type = FluteBlock_Both)
{
	return flute_is_user_blocked(index, type);
}

stock bool:cs16link_block(index, admin, length_seconds, FluteBlockType:type, const reason[])
{
	return flute_block_user(index, admin, length_seconds, type, reason);
}

stock bool:cs16link_unblock(index, admin)
{
	return flute_unblock_user(index, admin);
}

stock cs16link_block_expire(index)
{
	return flute_get_user_block_expire(index);
}

stock bool:cs16link_block_reason(index, reason[], maxlen)
{
	return flute_get_user_block_reason(index, reason, maxlen);
}
