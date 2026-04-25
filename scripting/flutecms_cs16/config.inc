#if defined _flute_config_included
	#endinput
#endif
#define _flute_config_included

stock FluteRegisterCvars()
{
	g_cvar[CVAR_API_BASE] = create_cvar("flute_api_base", "", FCVAR_PROTECTED);
	g_cvar[CVAR_SERVER_TOKEN] = create_cvar("flute_server_token", "", FCVAR_PROTECTED);
	g_cvar[CVAR_SERVER_ID] = create_cvar("flute_server_id", "0", FCVAR_PROTECTED);
	g_cvar[CVAR_POLL_INTERVAL] = create_cvar("flute_poll_interval", "30.0");
	g_cvar[CVAR_HTTP_TIMEOUT] = create_cvar("flute_http_timeout_ms", "8000");
	g_cvar[CVAR_CONNECT_TIMEOUT] = create_cvar("flute_connect_timeout_ms", "3000");
	g_cvar[CVAR_FAIL_BACKOFF] = create_cvar("flute_fail_backoff_seconds", "120.0");
	g_cvar[CVAR_QUEUE_ENABLED] = create_cvar("flute_queue_enabled", "1");
	g_cvar[CVAR_QUEUE_ALLOW_RAW] = create_cvar("flute_queue_allow_raw", "0");
	g_cvar[CVAR_QUEUE_ALLOW_PREFIXES] = create_cvar("flute_queue_allow_prefixes", "flute_kick,flute_gag,flute_ungag,amx_gag,amx_ungag,amx_mute,amx_unmute,amx_ban,amx_unban");
	g_cvar[CVAR_ACCESS_ENABLED] = create_cvar("flute_access_enabled", "1");
	g_cvar[CVAR_ACCESS_CACHE] = create_cvar("flute_access_cache_seconds", "300");
	g_cvar[CVAR_DEFAULT_ADMIN_LEVEL] = create_cvar("flute_default_admin_level", "0");
	g_cvar[CVAR_DELETE_EXPIRED_ACCESS] = create_cvar("flute_delete_expired_access", "0");
	g_cvar[CVAR_COMMS_ENABLED] = create_cvar("flute_comms_enabled", "1");
	g_cvar[CVAR_COMMS_PERSIST_MIN] = create_cvar("flute_comms_persist_min_seconds", "-1");
	g_cvar[CVAR_GAG_TIMES] = create_cvar("flute_gag_times", "1i,5i,10i,30i,1h,1d,1w,1m");
	g_cvar[CVAR_GAG_REASONS] = create_cvar("flute_gag_reasons", "Flood/Spam,Insults,Microphone spam,Advertising,Admin decision");
	g_cvar[CVAR_GAG_IMMUNITY] = create_cvar("flute_gag_immunity_flags", "a");
	g_cvar[CVAR_GAG_HIGH_ACCESS] = create_cvar("flute_gag_high_access", "l");
	g_cvar[CVAR_GAG_ACCESS] = create_cvar("flute_gag_access", "d");
	g_cvar[CVAR_GAG_LEVEL_ONLY] = create_cvar("flute_gag_manage_own_level_only", "1");
	g_cvar[CVAR_TEAMVOICE_ENABLED] = create_cvar("flute_teamvoice_enabled", "1");
	g_cvar[CVAR_INFO_GRACE_SECONDS] = create_cvar("flute_dead_info_grace_seconds", "5");
	g_cvar[CVAR_CHAT_INTERCEPT] = create_cvar("flute_chat_intercept", "1");
	g_cvar[CVAR_VOICE_ENABLED] = create_cvar("flute_voice_enabled", "1");
	g_cvar[CVAR_VOICE_SPAM_WINDOW] = create_cvar("flute_voice_spam_window", "8.0");
	g_cvar[CVAR_VOICE_SPAM_MAX_STARTS] = create_cvar("flute_voice_spam_max_starts", "8");
	g_cvar[CVAR_VOICE_SPAM_BLOCK_SECONDS] = create_cvar("flute_voice_spam_block_seconds", "300");
	g_cvar[CVAR_SORRY_COOLDOWN] = create_cvar("flute_sorry_cooldown", "60");
	g_cvar[CVAR_PREFIX] = create_cvar("flute_prefix", "[Flute]");
	g_cvar[CVAR_DEBUG] = create_cvar("flute_debug", "0");

	AutoExecConfig(true, "flutecms_cs16_bridge", "FluteCMS");
}

stock bool:FluteConfigLooksReady()
{
	new base[FLUTE_MAX_URL], token[FLUTE_MAX_TOKEN];
	FluteGetStringCvar(CVAR_API_BASE, base, charsmax(base));
	FluteGetStringCvar(CVAR_SERVER_TOKEN, token, charsmax(token));
	trim(base);
	trim(token);

	if (!base[0] || equali(base, "https://example.com/api/cs16") || equali(base, "https://your-site.example/api/cs16"))
	{
		FluteLog("flute_api_base is not configured");
		return false;
	}

	if (!token[0] || equali(token, "change-me"))
	{
		FluteLog("flute_server_token is not configured");
		return false;
	}

	return true;
}
