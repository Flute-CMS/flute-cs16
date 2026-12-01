#if defined _flute_event_data_included
	#endinput
#endif
#define _flute_event_data_included

// JSON of the game events the plugin builds itself, without game natives, so the selftest checks the exact output.

enum
{
	FluteStat_Shots = 0,
	FluteStat_Hits,
	FluteStat_Damage,
	FluteStat_BombsPlanted,
	FluteStat_BombsDefused,
	FluteStat_BombsExploded,
	FluteStat_Hostages,
	FluteStat_Teamkills,
	FluteStat_Suicides,
	FluteStat_Count
};

stock const FLUTE_STAT_WORDS[FluteStat_Count][] =
{
	"shots", "hits", "damage", "bombs_planted", "bombs_defused", "bombs_exploded", "hostages", "teamkills", "suicides"
};

#define FLUTE_STAT_MAX	999999999	// the site takes a counter below 10^9

stock FluteStatAdd(counters[], stat, amount)
{
	if (amount > 0)
	{
		counters[stat] = amount >= FLUTE_STAT_MAX - counters[stat] ? FLUTE_STAT_MAX : counters[stat] + amount;
	}
}

// {"counters": {...}} with only the counters that moved, which are then reset; words = how many were written.
stock EzJSON:FluteStatsData(counters[], &words)
{
	new EzJSON:moved = ezjson_init_object();
	words = 0;
	for (new i = 0; i < FluteStat_Count; i++)
	{
		if (counters[i] > 0)
		{
			ezjson_object_set_number(moved, FLUTE_STAT_WORDS[i], counters[i]);
			counters[i] = 0;
			words++;
		}
	}
	new EzJSON:data = ezjson_init_object();
	ezjson_object_set_value(data, "counters", moved);
	ezjson_free(moved);
	return data;
}

// "s-<run>-<span>-<authid>": the span is a number never reused within a run, so a batch sent again keeps its ids
// and two spans of one player never share one.
stock FluteStatsEventId(const run[], span, const authid[], output[], maxlen)
{
	formatex(output, maxlen, "s-%s-%d-%s", run, span, authid);
}

stock EzJSON:FluteDeathData(const weapon[], bool:headshot, const attackerName[], const attackerType[],
	const attackerValue[], bool:firstBlood)
{
	new EzJSON:data = ezjson_init_object();
	ezjson_object_set_string(data, "weapon", weapon);
	ezjson_object_set_bool(data, "headshot", headshot);
	if (attackerName[0])
	{
		FluteSetString(data, "attacker_name", attackerName);
	}
	if (attackerValue[0])
	{
		FluteSetIdentity(data, "attacker", attackerType, attackerValue);
	}
	if (firstBlood)
	{
		new EzJSON:tags = ezjson_init_array();
		ezjson_array_append_string(tags, "first_blood");
		ezjson_object_set_value(data, "tags", tags);
		ezjson_free(tags);
	}
	return data;
}

// The sync's match block. round 0 = before the first round start of the map, left out.
stock EzJSON:FluteMatchData(const matchId[], const map[], startedAt, round, scoreT, scoreCT)
{
	new EzJSON:match = ezjson_init_object();
	new started[24];
	FluteFormatIso8601(startedAt, started, charsmax(started));
	ezjson_object_set_string(match, "id", matchId);
	ezjson_object_set_string(match, "map", map);
	ezjson_object_set_string(match, "started_at", started);
	if (round > 0)
	{
		ezjson_object_set_number(match, "round", round);
	}
	new EzJSON:teams = ezjson_init_array();
	FluteAppendTeam(teams, "ct", "Counter-Terrorists", scoreCT);
	FluteAppendTeam(teams, "t", "Terrorists", scoreT);
	ezjson_object_set_value(match, "teams", teams);
	ezjson_free(teams);
	return match;
}

stock FluteAppendTeam(EzJSON:teams, const key[], const name[], score)
{
	new EzJSON:team = ezjson_init_object();
	ezjson_object_set_string(team, "key", key);
	ezjson_object_set_string(team, "name", name);
	ezjson_object_set_number(team, "score", score);
	ezjson_array_append_value(teams, team);
	ezjson_free(team);
}

// data is adopted (freed here). idValue may be "" for events without a player.
stock EzJSON:FluteEventJson(const type[], const eventId[], at, const idType[], const idValue[], const name[], EzJSON:data)
{
	new EzJSON:event = ezjson_init_object();
	ezjson_object_set_string(event, "type", type);
	ezjson_object_set_string(event, "id", eventId);
	ezjson_object_set_number(event, "at", at);
	if (idValue[0])
	{
		FluteSetIdentity(event, "identity", idType, idValue);
		if (name[0])
		{
			FluteSetString(event, "name", name);
		}
	}
	ezjson_object_set_value(event, "data", data);
	ezjson_free(data);
	return event;
}
