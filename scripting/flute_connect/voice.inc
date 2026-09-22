#if defined _flute_voice_included
	#endinput
#endif
#define _flute_voice_included

#if defined FLUTE_USE_REAPI_VTC
	#include <reapi_vtc>
#elseif defined FLUTE_USE_VTC_API
	native VTC_MuteClient(const index);
	native VTC_UnmuteClient(const index);
	native bool:VTC_IsClientMuted(const index);
#endif

stock FluteVoiceMute(index)
{
	if (!FluteIsValidClient(index) || get_pcvar_num(g_cvar[CVAR_VOICE_ENABLED]) <= 0)
	{
		return;
	}

	#if defined FLUTE_USE_REAPI_VTC
		VTC_MuteClient(index);
	#elseif defined FLUTE_USE_VTC_API
		VTC_MuteClient(index);
	#else
		set_speak(index, SPEAK_MUTED);
	#endif
}

stock FluteVoiceUnmute(index)
{
	if (!FluteIsValidClient(index) || get_pcvar_num(g_cvar[CVAR_VOICE_ENABLED]) <= 0)
	{
		return;
	}

	#if defined FLUTE_USE_REAPI_VTC
		VTC_UnmuteClient(index);
	#elseif defined FLUTE_USE_VTC_API
		VTC_UnmuteClient(index);
	#else
		set_speak(index, SPEAK_NORMAL);
	#endif
}

stock bool:FluteVoiceIsMuted(index)
{
	if (!FluteIsValidClient(index))
	{
		return false;
	}

	#if defined FLUTE_USE_REAPI_VTC
		return VTC_IsClientMuted(index);
	#elseif defined FLUTE_USE_VTC_API
		return VTC_IsClientMuted(index);
	#else
		return (get_speak(index) & SPEAK_MUTED) != 0;
	#endif
}

stock FluteVoiceBackendName(buffer[], maxlen)
{
	#if defined FLUTE_USE_REAPI_VTC
		copy(buffer, maxlen, "reapi_vtc");
	#elseif defined FLUTE_USE_VTC_API
		copy(buffer, maxlen, "vtc_api");
	#else
		copy(buffer, maxlen, "engine");
	#endif
}

stock FluteSetVoiceState(index)
{
	if (!FluteIsValidClient(index) || get_pcvar_num(g_cvar[CVAR_VOICE_ENABLED]) <= 0)
	{
		return;
	}

	if (g_blockType[index] & FluteBlock_Voice)
	{
		FluteVoiceMute(index);
	}
	else
	{
		FluteVoiceUnmute(index);
	}
}
