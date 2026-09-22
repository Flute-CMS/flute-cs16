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
}

stock bool:FluteEventEnabled(const type[])
{
	new list[256];
	FluteGetStringCvar(CVAR_EVENTS, list, charsmax(list));
	return FluteCsvContains(list, type);
}

// data is adopted (freed here). steam2 may be "" for events without a player.
stock FluteEvent(const type[], const steam2[], const name[], EzJSON:data)
{
	if (!FluteEventEnabled(type) || !FluteConfigured())
	{
		ezjson_free(data);
		return;
	}
	new EzJSON:event = ezjson_init_object();
	ezjson_object_set_string(event, "type", type);
	ezjson_object_set_number(event, "at", get_systime());
	if (steam2[0])
	{
		FluteSetIdentity(event, "identity", steam2);
		FluteSetString(event, "name", name);
	}
	ezjson_object_set_value(event, "data", data);
	ezjson_free(data);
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
		ezjson_object_set_number(data, "duration", get_systime() - g_joinedAt[index]);
	}
	FluteEvent(type, g_steam[index], name, data);
}

public FluteOnDeathMsg()
{
	new killer = read_data(1);
	new victim = read_data(2);
	if (victim >= 1 && victim <= FLUTE_MAX_PLAYERS)
	{
		g_deadAt[victim] = get_systime();
	}
	if (victim < 1 || victim > FLUTE_MAX_PLAYERS || !g_steam[victim][0] || !FluteEventEnabled("player.death"))
	{
		return;
	}

	new weapon[32], name[64];
	read_data(4, weapon, charsmax(weapon));
	get_user_name(victim, name, charsmax(name));
	new EzJSON:data = ezjson_init_object();
	ezjson_object_set_string(data, "weapon", weapon);
	ezjson_object_set_bool(data, "headshot", read_data(3) != 0);
	if (killer >= 1 && killer <= FLUTE_MAX_PLAYERS && killer != victim && is_user_connected(killer))
	{
		new killerName[64];
		get_user_name(killer, killerName, charsmax(killerName));
		FluteSetString(data, "killer_name", killerName);
		if (g_steam[killer][0])
		{
			FluteSetIdentity(data, "killer", g_steam[killer]);
		}
	}
	FluteEvent("player.death", g_steam[victim], name, data);
}

public FluteOnRoundWinT()
{
	FluteRoundEnd("T");
}

public FluteOnRoundWinCT()
{
	FluteRoundEnd("CT");
}

public FluteOnRoundDraw()
{
	FluteRoundEnd("draw");
}

stock FluteRoundEnd(const winner[])
{
	new map[64];
	get_mapname(map, charsmax(map));
	new EzJSON:data = ezjson_init_object();
	ezjson_object_set_string(data, "winner", winner);
	ezjson_object_set_string(data, "map", map);
	FluteEvent("round.end", "", "", data);
}

stock FluteMapStart()
{
	new map[64];
	get_mapname(map, charsmax(map));
	new EzJSON:data = ezjson_init_object();
	ezjson_object_set_string(data, "map", map);
	FluteEvent("map.start", "", "", data);
}
