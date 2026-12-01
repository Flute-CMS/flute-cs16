#if defined _flute_config_included
	#endinput
#endif
#define _flute_config_included

#define FLUTE_CFG_FOLDER	"FluteConnect"
#define FLUTE_CFG_NAME		"flute_connect"

stock FluteRegisterCvars()
{
	g_cvar[CVAR_URL] = create_cvar("flute_url", "", FCVAR_PROTECTED, "Flute site root, e.g. https://example.com (the plugin appends /api/v1/link)");
	g_cvar[CVAR_TOKEN] = create_cvar("flute_token", "", FCVAR_PROTECTED, "Server token flute_srv_... from Admin -> Servers -> server -> GameLink. Never share it.");
	g_cvar[CVAR_ALLOW_HTTP] = create_cvar("flute_allow_http", "0", _, "1 = allow an http:// flute_url (only for a site on this machine or a network you control)", true, 0.0, true, 1.0);
	g_cvar[CVAR_SYNC_MIN] = create_cvar("flute_sync_min", "3", _, "Lower clamp for the site's next_sync, seconds", true, 1.0);
	g_cvar[CVAR_SYNC_MAX] = create_cvar("flute_sync_max", "120", _, "Upper clamp for next_sync and for error back-off, seconds", true, 10.0);
	g_cvar[CVAR_HTTP_TIMEOUT] = create_cvar("flute_http_timeout_ms", "8000");
	g_cvar[CVAR_CONNECT_TIMEOUT] = create_cvar("flute_connect_timeout_ms", "3000");
	g_cvar[CVAR_ALLOW_RAW] = create_cvar("flute_allow_raw", "0", _, "1 = run raw console commands queued by the site (see flute_command_blacklist)", true, 0.0, true, 1.0);
	g_cvar[CVAR_BLACKLIST] = create_cvar("flute_command_blacklist", "sv_password,quit,exit,restart,_restart,killserver,writeid,writeip,writecfg,log,logaddress,sv_upload", _, "Comma-separated command prefixes the site may never run, on top of the built-in list (rcon, exec, alias, amx_rcon, amx_cvar...)");
	g_cvar[CVAR_EVENTS] = create_cvar("flute_events", "player.join,player.quit,player.death,round.end,map.start", _, "Game events sent to the site");
	g_cvar[CVAR_ACCESS_ENABLED] = create_cvar("flute_access_enabled", "1", _, "1 = load site roles on join and map them to flags (flute_groups.ini)");
	g_cvar[CVAR_ACCESS_CACHE] = create_cvar("flute_access_cache_seconds", "300");
	g_cvar[CVAR_DEFAULT_ADMIN_LEVEL] = create_cvar("flute_default_admin_level", "0");
	g_cvar[CVAR_BAN_CMD] = create_cvar("flute_ban_cmd", "amx_ban #{userid} {minutes} '{reason}'", _, "ban.apply for an online player ('' = quote)");
	g_cvar[CVAR_BAN_OFFLINE_CMD] = create_cvar("flute_ban_offline_cmd", "amx_addban '{steam2}' {minutes} '{reason}'", _, "ban.apply for an offline player");
	g_cvar[CVAR_UNBAN_CMD] = create_cvar("flute_unban_cmd", "amx_unban '{steam2}'", _, "ban.lift");
	g_cvar[CVAR_VIP_ADD_CMD] = create_cvar("flute_group_vip_add_cmd", "", _, "group.add for groups 'vip:<name>' (empty = not supported)");
	g_cvar[CVAR_VIP_REMOVE_CMD] = create_cvar("flute_group_vip_remove_cmd", "");
	g_cvar[CVAR_ADMIN_ADD_CMD] = create_cvar("flute_group_admin_add_cmd", "", _, "group.add for groups 'admin:<name>' (empty = not supported)");
	g_cvar[CVAR_ADMIN_REMOVE_CMD] = create_cvar("flute_group_admin_remove_cmd", "");
	g_cvar[CVAR_ECONOMY_DEPOSIT_CMD] = create_cvar("flute_economy_deposit_cmd", "", _, "economy.deposit (empty = not offered to the site)");
	g_cvar[CVAR_ECONOMY_WITHDRAW_CMD] = create_cvar("flute_economy_withdraw_cmd", "");
	g_cvar[CVAR_ADMIN_RELOAD_CMD] = create_cvar("flute_admin_reload_cmd", "amx_reloadadmins");
	g_cvar[CVAR_VIP_RELOAD_CMD] = create_cvar("flute_vip_reload_cmd", "", _, "vip.reload (empty = not offered to the site)");
	g_cvar[CVAR_COMMS_ENABLED] = create_cvar("flute_comms_enabled", "1");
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
	g_cvar[CVAR_STATS] = create_cvar("flute_stats", "1", _, "1 = send player.stats (shots, hits, damage, bombs, hostages, teamkills, suicides) at round end, on leave and on map change", true, 0.0, true, 1.0);
	g_cvar[CVAR_REPORT_COMMAND] = create_cvar("flute_report_command", "report", _, "Player report command: !<name>, /<name> and <name> in the console (empty = off)");
	g_cvar[CVAR_REPORT_REASONS] = create_cvar("flute_report_reasons", "cheat,aim,abuse,grief,other", _, "Report reason codes sent to the site; the menu shows FLUTE_REPORT_REASON_<CODE> from the lang file, or the code itself");
	g_cvar[CVAR_REPORT_SAME_TARGET] = create_cvar("flute_report_same_target_seconds", "300", _, "One report about the same player per this many seconds", true, 0.0);
	g_cvar[CVAR_REPORT_MAX] = create_cvar("flute_report_max", "3", _, "At most this many reports from one player...", true, 1.0);
	g_cvar[CVAR_REPORT_WINDOW] = create_cvar("flute_report_window_seconds", "600", _, "...per this many seconds", true, 0.0);
	g_cvar[CVAR_GROUP_FORBIDDEN_FLAGS] = create_cvar("flute_group_forbidden_flags", "lh", _, "AMXX flags the site may never grant through group.add or site roles ('' = allow all); l = rcon, h = amx_cfg");
	g_cvar[CVAR_GROUP_FORBIDDEN_NAMES] = create_cvar("flute_group_forbidden_names", "root,rcon,owner,superadmin", _, "Group names (also after vip: / admin:) group.add refuses ('' = allow all)");
	g_cvar[CVAR_TRUST_STEAM_IDS] = create_cvar("flute_trust_steam_ids", "1", _, "Without ReUnion: 1 = a STEAM_ id is a real Steam account, 0 = the server also admits non-Steam clients (every id goes to the site as steam_offline)", true, 0.0, true, 1.0);

	// Legacy FluteCMS CS16 Bridge cvars: only read for the migration warning.
	// The old API and its token do not work with GameLink.
	g_cvar[CVAR_LEGACY_API_BASE] = create_cvar("flute_api_base", "", FCVAR_PROTECTED, "DEPRECATED (bridge 0.x). Use flute_url.");
	g_cvar[CVAR_LEGACY_TOKEN] = create_cvar("flute_server_token", "", FCVAR_PROTECTED, "DEPRECATED (bridge 0.x). Use flute_token.");

	AutoExecConfig(true, FLUTE_CFG_NAME, FLUTE_CFG_FOLDER);
}

// Called once configs are executed.
stock FluteCheckConfig()
{
	new url[FLUTE_MAX_URL], token[FLUTE_MAX_TOKEN], legacy[FLUTE_MAX_URL];
	FluteGetStringCvar(CVAR_URL, url, charsmax(url));
	FluteGetStringCvar(CVAR_TOKEN, token, charsmax(token));
	FluteGetStringCvar(CVAR_LEGACY_API_BASE, legacy, charsmax(legacy));

	new oldCfg[160];
	get_configsdir(oldCfg, charsmax(oldCfg));
	format(oldCfg, charsmax(oldCfg), "%s/plugins/FluteCMS/flutecms_cs16_bridge.cfg", oldCfg);

	if (!url[0] || !token[0])
	{
		if (legacy[0] || file_exists(oldCfg))
		{
			FluteLog("MIGRATION: FluteCMS CS16 Bridge settings found (flute_api_base / flute_server_token / %s).", oldCfg);
			FluteLog("MIGRATION: the old API and token do not work with GameLink. Get a flute_srv_ token in Admin -> Servers -> server -> GameLink and run: flute_setup <site url> <token>");
		}
		else
		{
			FluteLog("not configured: run flute_setup <site url> <token> in the server console");
		}
		return;
	}
	if (!equal(token, "flute_srv_", 10))
	{
		FluteLog("flute_token does not look like a GameLink token (flute_srv_...); requests will be refused");
	}
	new problem[128];
	if (!FluteUrlAllowed(url, get_pcvar_num(g_cvar[CVAR_ALLOW_HTTP]) > 0, problem, charsmax(problem)))
	{
		FluteLog("not connecting: flute_url: %s", problem);
	}
}

// flute_setup <url> <token>: sets the cvars and rewrites the cfg file so they survive restarts.
public CmdSetup(id, level, cid)
{
	// Server console and RCON only: an in-game admin could point the plugin at a site of their own.
	if (id != 0)
	{
		console_print(id, "[FluteConnect] flute_setup runs only in the server console or over RCON");
		return PLUGIN_HANDLED;
	}
	if (!cmd_access(id, level, cid, 3))
	{
		return PLUGIN_HANDLED;
	}

	new url[FLUTE_MAX_URL], token[FLUTE_MAX_TOKEN];
	read_argv(1, url, charsmax(url));
	read_argv(2, token, charsmax(token));
	trim(url);
	trim(token);

	new problem[128];
	if (!FluteUrlAllowed(url, get_pcvar_num(g_cvar[CVAR_ALLOW_HTTP]) > 0, problem, charsmax(problem)))
	{
		console_print(id, "[FluteConnect] %s", problem);
		return PLUGIN_HANDLED;
	}
	for (new i = 0; token[i]; i++)
	{
		if (!isalnum(token[i]) && token[i] != '_')
		{
			console_print(id, "[FluteConnect] the token may only contain letters, digits and '_'");
			return PLUGIN_HANDLED;
		}
	}
	if (!equal(token, "flute_srv_", 10))
	{
		console_print(id, "[FluteConnect] warning: GameLink tokens start with flute_srv_");
	}

	new len = strlen(url);
	while (len > 0 && url[len - 1] == '/')
	{
		url[--len] = 0;
	}
	set_pcvar_string(g_cvar[CVAR_URL], url);
	set_pcvar_string(g_cvar[CVAR_TOKEN], token);

	if (FluteWriteCfgValues(url, token))
	{
		console_print(id, "[FluteConnect] saved to configs/plugins/%s/%s.cfg, connecting...", FLUTE_CFG_FOLDER, FLUTE_CFG_NAME);
	}
	else
	{
		console_print(id, "[FluteConnect] could not write the cfg file: values are set until the next restart");
	}

	g_failures = 0;
	g_lastError[0] = 0;
	FluteScheduleSync(1);
	return PLUGIN_HANDLED;
}

// Replaces the flute_url / flute_token lines of the cfg (appends them when missing).
stock bool:FluteWriteCfgValues(const url[], const token[])
{
	new path[192], tmp[200];
	get_configsdir(path, charsmax(path));
	format(path, charsmax(path), "%s/plugins/%s/%s.cfg", path, FLUTE_CFG_FOLDER, FLUTE_CFG_NAME);
	formatex(tmp, charsmax(tmp), "%s.tmp", path);

	new out = fopen(tmp, "wt");
	if (!out)
	{
		return false;
	}

	new bool:urlDone, bool:tokenDone, line[512], key[64];
	new in = fopen(path, "rt");
	if (in)
	{
		while (!feof(in))
		{
			line[0] = 0;
			fgets(in, line, charsmax(line));
			if (!line[0])
			{
				continue;
			}
			parse(line, key, charsmax(key));
			if (equal(key, "flute_url"))
			{
				fprintf(out, "flute_url ^"%s^"^n", url);
				urlDone = true;
			}
			else if (equal(key, "flute_token"))
			{
				fprintf(out, "flute_token ^"%s^"^n", token);
				tokenDone = true;
			}
			else
			{
				fputs(out, line);
			}
		}
		fclose(in);
	}
	if (!urlDone)
	{
		fprintf(out, "^nflute_url ^"%s^"^n", url);
	}
	if (!tokenDone)
	{
		fprintf(out, "flute_token ^"%s^"^n", token);
	}
	fclose(out);

	delete_file(path);
	return bool:rename_file(tmp, path, 1);
}

public CmdStatus(id, level, cid)
{
	if (!cmd_access(id, level, cid, 1))
	{
		return PLUGIN_HANDLED;
	}

	new url[FLUTE_MAX_URL], token[FLUTE_MAX_TOKEN], backend[32];
	FluteGetStringCvar(CVAR_URL, url, charsmax(url));
	FluteGetStringCvar(CVAR_TOKEN, token, charsmax(token));
	FluteVoiceBackendName(backend, charsmax(backend));
	new now = get_systime();

	console_print(id, "FluteCS16Connect %s", FLUTE_PLUGIN_VERSION);
	console_print(id, "  site: %s  token: %s", url[0] ? url : "(not set)", token[0] ? "set" : "(not set)");
	console_print(id, "  connected: %s  server id: %d  last sync: %s%d s ago  next in %d s",
		g_ready ? "yes" : "no", g_serverId, g_lastSyncAt ? "" : "never / ", g_lastSyncAt ? now - g_lastSyncAt : 0, max(0, g_nextSyncAt - now));
	console_print(id, "  last error: %s  failures in a row: %d", g_lastError[0] ? g_lastError : "-", g_failures);
	console_print(id, "  unsent acks: %d  delayed commands: %d  buffered events: %d",
		ezjson_array_get_count(g_stAcks), ezjson_array_get_count(g_stPending), ezjson_array_get_count(g_events));
	console_print(id, "  group mappings: %d  voice backend: %s", g_groupCount, backend);
	return PLUGIN_HANDLED;
}

public CmdSync(id, level, cid)
{
	if (!cmd_access(id, level, cid, 1))
	{
		return PLUGIN_HANDLED;
	}
	if (g_syncInFlight)
	{
		console_print(id, "[FluteConnect] a sync is already running");
		return PLUGIN_HANDLED;
	}
	FluteSyncNow();
	console_print(id, "[FluteConnect] sync started, see flute_status");
	return PLUGIN_HANDLED;
}
