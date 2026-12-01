#if defined _flute_events_included
	#endinput
#endif
#define _flute_events_included

// Game events (PROTOCOL §6), buffered in memory and sent inside the next sync (≤ 100) or, when the buffer
// grows past that between syncs, through POST /link/events. Not persisted: events are informational.
// ponytail: lost on map change if the site was unreachable; persist them if a site module ever needs that.

#define FLUTE_MAX_EVENTS	500


stock FluteEventsInit()
{
	g_events = ezjson_init_array();
	g_echo = TrieCreate();
	formatex(g_runId, charsmax(g_runId), "%x%04x", get_systime(), random_num(0, 0xFFFF));
	register_logevent("FluteOnRoundStart", 2, "1=Round_Start");
}

public FluteOnRoundStart()
{
	g_roundLive = true;
}

stock FluteCurrentRound()
{
	return FluteMatchRound(g_scoreT, g_scoreCT, g_roundLive);
}

stock bool:FluteEventEnabled(const type[])
{
	new list[256];
	FluteGetStringCvar(CVAR_EVENTS, list, charsmax(list));
	return FluteCsvContains(list, type);
}

// data is adopted (freed here). idValue may be "" for events without a player.
stock FluteEvent(const type[], const idType[], const idValue[], const name[], EzJSON:data)
{
	if (!FluteEventEnabled(type))
	{
		ezjson_free(data);
		return;
	}
	FluteEventPush(type, idType, idValue, name, data);
}

// Not filtered by flute_events. data is adopted (freed here). eventId "" = the next "<run>-<n>".
stock FluteEventPush(const type[], const idType[], const idValue[], const name[], EzJSON:data, const eventId[] = "")
{
	if (!FluteConfigured())
	{
		ezjson_free(data);
		return;
	}
	// Set once: a batch that got no answer is sent again as is, and the site drops what it already has.
	new id[65];
	if (eventId[0])
	{
		copy(id, charsmax(id), eventId);
	}
	else
	{
		formatex(id, charsmax(id), "%s-%d", g_runId, ++g_eventSeq);
	}
	new EzJSON:event = FluteEventJson(type, id, get_systime(), idType, idValue, name, data);
	ezjson_array_append_value(g_events, event);
	ezjson_free(event);

	new count = ezjson_array_get_count(g_events);
	while (count > FLUTE_MAX_EVENTS && !g_eventsFlushInFlight)
	{
		ezjson_array_remove(g_events, 0);
		count--;
	}
	if (count >= 100 && g_ready)
	{
		FluteFlushEvents();
	}
}

stock EzJSON:FluteTakeEvents(max, &count)
{
	new EzJSON:out = ezjson_init_array();
	count = min(max, ezjson_array_get_count(g_events));
	for (new i = 0; i < count; i++)
	{
		new EzJSON:event = ezjson_array_get_value(g_events, i);
		ezjson_array_append_value(out, event);
		ezjson_free(event);
	}
	return out;
}

stock FluteFlushEvents()
{
	if (g_eventsFlushInFlight || g_syncInFlight)
	{
		return;
	}
	new EzJSON:body = ezjson_init_object();
	new EzJSON:events = FluteTakeEvents(100, g_eventsFlushCount);
	ezjson_object_set_value(body, "events", events);
	ezjson_free(events);
	new ud[FLUTE_UD_SIZE];
	ud[0] = FluteReq_Events;
	g_eventsFlushInFlight = FluteApiRequest("POST", "/events", "FluteOnEvents", body, ud, sizeof(ud));
	ezjson_free(body);
}

// The buffer dies with the plugin on a map change: easy_http completes a forgotten request after that. Whatever a
// sync in flight carries goes again, and the site drops the repeats by id.
stock FluteFlushEventsOnUnload()
{
	if (!ezjson_array_get_count(g_events))
	{
		return;
	}
	new count;
	new EzJSON:body = ezjson_init_object();
	new EzJSON:events = FluteTakeEvents(100, count);
	ezjson_object_set_value(body, "events", events);
	ezjson_free(events);
	new ud[FLUTE_UD_SIZE];
	ud[0] = FluteReq_Events;
	FluteApiRequest("POST", "/events", "FluteOnEvents", body, ud, sizeof(ud), true);
	ezjson_free(body);
}

public FluteOnEvents(EzHttpRequest:request)
{
	new error[64], EzJSON:root, EzJSON:data;
	new status = FluteReadResponse(request, root, data, error, charsmax(error));
	FluteFreeResponse(root, data);
	g_eventsFlushInFlight = false;
	// Delivered, or refused as malformed (4xx other than 401/429): either way never resend these.
	if (!error[0] || (status >= 400 && status < 500 && status != 401 && status != 429))
	{
		FluteStateDropFirst(g_events, g_eventsFlushCount);
	}
	if (error[0])
	{
		FluteDebug("events flush failed: %s", error);
	}
}

// --- game hooks ---

stock FluteEventPlayer(index, const type[])
{
	if (!g_steam[index][0])
	{
		return;
	}
	new name[64];
	get_user_name(index, name, charsmax(name));
	new EzJSON:data = ezjson_init_object();
	if (equal(type, "player.quit") && g_joinedAt[index] > 0)
	{
		ezjson_object_set_number(data, "seconds", get_systime() - g_joinedAt[index]);
	}
	FluteEvent(type, g_idType[index], g_steam[index], name, data);
}

public FluteOnDeathMsg()
{
	new killer = read_data(1);
	new victim = read_data(2);
	if (victim < 1 || victim > FLUTE_MAX_PLAYERS)
	{
		return;
	}
	g_deadAt[victim] = get_systime();
	// Before the checks below: a teamkill of a bot counts, and the first kill of a round ends first blood either way.
	new bool:firstBlood = FluteStatsOnDeath(killer, victim);
	if (!g_steam[victim][0] || !FluteEventEnabled("player.death"))
	{
		return;
	}

	new weapon[32], name[64], killerName[64], killerType[16], killerValue[FLUTE_MAX_STEAM];
	read_data(4, weapon, charsmax(weapon));
	get_user_name(victim, name, charsmax(name));
	new bool:hasKiller = killer >= 1 && killer <= FLUTE_MAX_PLAYERS && killer != victim && is_user_connected(killer);
	if (hasKiller)
	{
		get_user_name(killer, killerName, charsmax(killerName));
		copy(killerType, charsmax(killerType), g_idType[killer]);
		copy(killerValue, charsmax(killerValue), g_steam[killer]);
	}
	new EzJSON:data = FluteDeathData(weapon, read_data(3) != 0, killerName, killerType, killerValue, firstBlood);
	FluteEvent("player.death", g_idType[victim], g_steam[victim], name, data);
}

public FluteOnRoundWinT()
{
	FluteRoundEnd(1);
}

public FluteOnRoundWinCT()
{
	FluteRoundEnd(2);
}

public FluteOnRoundDraw()
{
	FluteRoundEnd(0);
}

// A moment later: the game sends the new team scores after the round-end radio line.
stock FluteRoundEnd(winner)
{
	g_roundLive = false;
	set_task(0.2, "FluteRoundEndTask", FLUTE_TASK_ROUND + winner);
}

public FluteRoundEndTask(taskId)
{
	static const keys[][] = { "draw", "t", "ct" };
	new map[64];
	get_mapname(map, charsmax(map));
	new EzJSON:data = ezjson_init_object();
	ezjson_object_set_string(data, "winner", keys[taskId - FLUTE_TASK_ROUND]);
	new EzJSON:scores = ezjson_init_object();
	ezjson_object_set_number(scores, "t", g_scoreT);
	ezjson_object_set_number(scores, "ct", g_scoreCT);
	ezjson_object_set_value(data, "scores", scores);
	ezjson_free(scores);
	ezjson_object_set_string(data, "map", map);
	FluteEvent("round.end", "", "", "", data);
}

public FluteOnTeamScore()
{
	new team[16];
	read_data(1, team, charsmax(team));
	if (team[0] == 'T')
	{
		g_scoreT = read_data(2);
	}
	else if (team[0] == 'C')
	{
		g_scoreCT = read_data(2);
	}
}

stock FluteMapStart()
{
	FluteRandomHex(g_matchId, 16);
	g_matchStartedAt = get_systime();
	new map[64];
	get_mapname(map, charsmax(map));
	new EzJSON:data = ezjson_init_object();
	ezjson_object_set_string(data, "map", map);
	FluteEvent("map.start", "", "", "", data);
}
