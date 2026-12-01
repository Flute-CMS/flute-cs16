#if defined _flute_sync_included
	#endinput
#endif
#define _flute_sync_included

// POST /link/sync loop (PROTOCOL §3): report state, deliver acks and events, receive commands.
// The site's next_sync is clamped to [flute_sync_min, flute_sync_max]. Back-off: network errors and 5xx
// double from 5 s up to flute_sync_max, 429 waits Retry-After, any other 4xx waits flute_sync_max (a bad
// token or malformed body will not fix itself, so no fast loop).

new g_syncAcksSent;
new g_syncEventsSent;
new bool:g_ackFlushInFlight;
new g_ackFlushCount;

stock FluteScheduleSync(seconds)
{
	if (seconds < 1)
	{
		seconds = 1;
	}
	remove_task(FLUTE_TASK_SYNC);
	set_task(float(seconds), "FluteSyncTask", FLUTE_TASK_SYNC);
	g_nextSyncAt = get_systime() + seconds;
}

stock FluteRequestEarlySync()
{
	if (!g_syncInFlight && g_nextSyncAt - get_systime() > 1)
	{
		FluteScheduleSync(1);
	}
}

public FluteSyncTask()
{
	FluteSyncNow();
}

stock FluteSyncNow()
{
	if (g_syncInFlight)
	{
		return;
	}
	if (!FluteConfigured())
	{
		// Cheap local check: pick up flute_setup / a late config quickly.
		FluteScheduleSync(5);
		return;
	}

	new EzJSON:body = FluteBuildSyncBody();
	new ud[FLUTE_UD_SIZE];
	ud[0] = FluteReq_Sync;
	g_syncInFlight = FluteApiRequest("POST", "/sync", "FluteOnSync", body, ud, sizeof(ud));
	ezjson_free(body);
	if (!g_syncInFlight)
	{
		FluteScheduleSync(get_pcvar_num(g_cvar[CVAR_SYNC_MAX]));
	}
}

stock EzJSON:FluteBuildSyncBody()
{
	new EzJSON:body = ezjson_init_object();

	new EzJSON:platform = ezjson_init_object();
	new amxx[32], software[64], plugin[64];
	get_amxx_verstring(amxx, charsmax(amxx));
	formatex(software, charsmax(software), "AMX Mod X %s", amxx);
	formatex(plugin, charsmax(plugin), "FluteCS16Connect/%s", FLUTE_PLUGIN_VERSION);
	ezjson_object_set_string(platform, "game", "cs16");
	ezjson_object_set_string(platform, "software", software);
	ezjson_object_set_string(platform, "plugin", plugin);

	new EzJSON:caps = ezjson_init_object();
	new EzJSON:actions = FluteCapabilityActions();
	ezjson_object_set_value(caps, "actions", actions);
	ezjson_free(actions);
	ezjson_object_set_bool(caps, "link", true);
	new EzJSON:groups = FluteServerGroups();
	if (groups != EzInvalid_JSON)
	{
		ezjson_object_set_value(caps, "groups", groups);
		ezjson_free(groups);
	}
	new EzJSON:menu = ezjson_init_object();
	ezjson_object_set_bool(menu, "images", false);
	ezjson_object_set_bool(menu, "descriptions", false);
	ezjson_object_set_bool(menu, "html", false);
	ezjson_object_set_bool(menu, "qr", false);
	ezjson_object_set_bool(menu, "colors", true);
	ezjson_object_set_bool(menu, "input", false);
	ezjson_object_set_number(menu, "max_items_per_page", FLUTE_MENU_PER_PAGE);
	ezjson_object_set_number(menu, "max_title_len", FLUTE_MENU_TITLE_LEN);
	ezjson_object_set_value(caps, "menu", menu);
	ezjson_free(menu);
	ezjson_object_set_value(platform, "capabilities", caps);
	ezjson_free(caps);
	ezjson_object_set_value(body, "platform", platform);
	ezjson_free(platform);

	// Always the full list: at most 32 players, cheaper than tracking changes.
	ezjson_object_set_bool(body, "full", true);
	ezjson_object_set_number(body, "uptime", get_systime() - g_bootTime);
	ezjson_object_set_number(body, "max_players", get_maxplayers());

	new EzJSON:metrics = ezjson_init_object();
	new map[64], hostname[128], version[64];
	get_mapname(map, charsmax(map));
	get_cvar_string("hostname", hostname, charsmax(hostname));
	if (cvar_exists("sv_version"))
	{
		get_cvar_string("sv_version", version, charsmax(version));
	}
	ezjson_object_set_string(metrics, "map", map);
	FluteSetString(metrics, "hostname", hostname);
	if (version[0])
	{
		FluteSetString(metrics, "version", version);
	}
	ezjson_object_set_value(body, "metrics", metrics);
	ezjson_free(metrics);

	// Every full sync carries it: one without it would clear the match on the site.
	if (g_matchId[0])
	{
		new EzJSON:match = FluteMatchData(g_matchId, map, g_matchStartedAt, FluteCurrentRound(), g_scoreT, g_scoreCT);
		ezjson_object_set_value(body, "match", match);
		ezjson_free(match);
	}

	new EzJSON:players = FluteBuildPlayers();
	ezjson_object_set_value(body, "players", players);
	ezjson_free(players);

	g_syncAcksSent = 0;
	if (!g_ackFlushInFlight)
	{
		new EzJSON:acks = FluteStateTakeAcks(100, g_syncAcksSent);
		ezjson_object_set_value(body, "acks", acks);
		ezjson_free(acks);
	}
	g_syncEventsSent = 0;
	if (!g_eventsFlushInFlight)
	{
		new EzJSON:events = FluteTakeEvents(100, g_syncEventsSent);
		ezjson_object_set_value(body, "events", events);
		ezjson_free(events);
	}
	return body;
}

// Players with an identity (steam or steam_offline); LAN, PENDING, HLTV and bots have none.
stock EzJSON:FluteBuildPlayers()
{
	new EzJSON:list = ezjson_init_array();
	new players[32], count, name[64], ping, loss;
	get_players(players, count, "ch");
	for (new i = 0; i < count; i++)
	{
		new id = players[i];
		if (!g_steam[id][0])
		{
			continue;
		}
		get_user_name(id, name, charsmax(name));
		get_user_ping(id, ping, loss);

		new EzJSON:player = ezjson_init_object();
		FluteSetIdentity(player, "identity", g_idType[id], g_steam[id]);
		FluteSetString(player, "name", name);
		ezjson_object_set_number(player, "ping", ping);
		new EzJSON:groups = ezjson_init_array();
		FluteAppendPlayerGroups(id, groups);
		ezjson_object_set_value(player, "groups", groups);
		ezjson_free(groups);
		new EzJSON:extra = ezjson_init_object();
		ezjson_object_set_number(extra, "frags", get_user_frags(id));
		ezjson_object_set_number(extra, "deaths", get_user_deaths(id));
		ezjson_object_set_number(extra, "team", get_user_team(id));
		ezjson_object_set_value(player, "extra", extra);
		ezjson_free(extra);
		ezjson_array_append_value(list, player);
		ezjson_free(player);
	}
	return list;
}

public FluteOnSync(EzHttpRequest:request)
{
	g_syncInFlight = false;
	new error[64], EzJSON:root, EzJSON:data;
	new status = FluteReadResponse(request, root, data, error, charsmax(error));
	new syncMax = get_pcvar_num(g_cvar[CVAR_SYNC_MAX]);

	if (error[0])
	{
		FluteFreeResponse(root, data);
		g_failures++;
		FluteNoteError(error);

		new delay;
		if (status == 429)
		{
			delay = FluteRetryAfter(request);
		}
		if (status >= 400 && status < 500 && status != 429)
		{
			// Our body was refused as a whole: drop the events it carried so one bad event cannot wedge the loop.
			if (status == 400 || status == 422)
			{
				FluteStateDropFirst(g_events, g_syncEventsSent);
			}
			delay = syncMax;
		}
		if (delay <= 0)
		{
			delay = min(5 << min(g_failures - 1, 6), syncMax);
		}
		FluteScheduleSync(delay);
		return;
	}

	if (g_failures > 0 || g_lastError[0])
	{
		FluteLog("sync restored after %d failed attempt(s)", g_failures);
	}
	g_failures = 0;
	g_lastError[0] = 0;
	g_lastSyncAt = get_systime();

	FluteStateDropFirst(g_stAcks, g_syncAcksSent);
	FluteStateDropFirst(g_events, g_syncEventsSent);

	new serverId = ezjson_object_get_number(data, "server_id");
	new version[64];
	ezjson_object_get_string(data, "menu_version", version, charsmax(version));
	if (!equal(version, g_menuVersion))
	{
		copy(g_menuVersion, charsmax(g_menuVersion), version);
		FluteMenuForgetAll();
	}

	if (ezjson_object_has_value(data, "menu_enabled"))
	{
		g_menuEnabled = ezjson_object_get_bool(data, "menu_enabled");
	}

	new EzJSON:commands = ezjson_object_get_value(data, "commands");
	if (ezjson_is_array(commands))
	{
		for (new i = 0, n = ezjson_array_get_count(commands); i < n; i++)
		{
			new EzJSON:cmd = ezjson_array_get_value(commands, i);
			if (ezjson_is_object(cmd))
			{
				FluteReceiveCommand(cmd);
			}
			ezjson_free(cmd);
		}
	}
	if (commands != EzInvalid_JSON)
	{
		ezjson_free(commands);
	}

	new next = ezjson_object_get_number(data, "next_sync");
	FluteFreeResponse(root, data);

	next = clamp(next > 0 ? next : 10, get_pcvar_num(g_cvar[CVAR_SYNC_MIN]), syncMax);
	// Acks produced right now should not wait a full minute.
	if (ezjson_array_get_count(g_stAcks) > 0)
	{
		next = min(next, 5);
	}
	FluteScheduleSync(next);

	if (ezjson_array_get_count(g_stAcks) > 100)
	{
		FluteFlushAcks();
	}

	if (!g_ready || serverId != g_serverId)
	{
		g_serverId = serverId;
		if (!g_ready)
		{
			g_ready = true;
			FluteLog("connected to Flute, server id %d", g_serverId);
			new ret;
			ExecuteForward(g_forwardReady, ret, g_serverId);
			for (new id = 1; id <= FLUTE_MAX_PLAYERS; id++)
			{
				FluteRequestAccess(id);
			}
		}
	}
}

stock FluteNoteError(const error[])
{
	if (equal(error, g_lastError))
	{
		FluteDebug("sync failed again: %s", error);
		return;
	}
	copy(g_lastError, charsmax(g_lastError), error);
	if (equal(error, "unauthorized"))
	{
		FluteLog("sync refused: unauthorized — the site does not know this token: reset it in Admin -> Servers -> GameLink and run flute_setup again");
	}
	else if (equal(error, "invalid_signature"))
	{
		FluteLog("sync refused: invalid_signature — check the server clock (±60 s)");
	}
	else if (equal(error, "unsigned_answer"))
	{
		FluteLog("sync refused: the answer is not signed by the site — something sits between it and this server, or the site is outdated; nothing from it was run");
	}
	else
	{
		FluteLog("sync failed: %s", error);
	}
}

// Large ack backlog (e.g. after a long outage): deliver it between syncs.
stock FluteFlushAcks()
{
	if (g_ackFlushInFlight || g_syncInFlight)
	{
		return;
	}
	new EzJSON:body = ezjson_init_object();
	new EzJSON:acks = FluteStateTakeAcks(100, g_ackFlushCount);
	ezjson_object_set_value(body, "acks", acks);
	ezjson_free(acks);
	new ud[FLUTE_UD_SIZE];
	ud[0] = FluteReq_Ack;
	g_ackFlushInFlight = FluteApiRequest("POST", "/commands/ack", "FluteOnAckFlush", body, ud, sizeof(ud));
	ezjson_free(body);
}

public FluteOnAckFlush(EzHttpRequest:request)
{
	g_ackFlushInFlight = false;
	new error[64], EzJSON:root, EzJSON:data;
	FluteReadResponse(request, root, data, error, charsmax(error));
	FluteFreeResponse(root, data);
	if (error[0])
	{
		FluteDebug("ack flush failed: %s", error);
		return;
	}
	FluteStateDropFirst(g_stAcks, g_ackFlushCount);
	if (ezjson_array_get_count(g_stAcks) > 100)
	{
		FluteFlushAcks();
	}
}
