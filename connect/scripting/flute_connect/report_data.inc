#if defined _flute_report_data_included
	#endinput
#endif
#define _flute_report_data_included

// The pure part of chat.report (PROTOCOL §6.2): round number, report limits, the chat ring and the event data.
// No game natives, so the selftest checks the exact output.

#define FLUTE_CHAT_LINES	10
#define FLUTE_CHAT_SECONDS	300
#define FLUTE_CHAT_TEXT		128
#define FLUTE_REPORT_KEY	64
#define FLUTE_REPORT_LOG	128

// The round number FluteCS16Demos writes as round_num: rounds won by both teams so far, plus the one being played.
// A round that ends in a draw differs: the demo gives it the previous round's number.
stock FluteMatchRound(scoreT, scoreCT, bool:live)
{
	return scoreT + scoreCT + (live ? 1 : 0);
}

// Seconds the reporter must wait, 0 = allowed. target "" checks only the window limit. sameTarget tells which
// limit answered. Empty slots have at 0.
stock FluteReportWait(const at[], const by[][], const on[][], size, const reporter[], const target[], now,
	sameSeconds, maxReports, windowSeconds, &bool:sameTarget)
{
	new last, oldest = cellmax, count;
	for (new i = 0; i < size; i++)
	{
		if (!at[i] || !equal(by[i], reporter))
		{
			continue;
		}
		if (target[0] && equal(on[i], target) && now - at[i] < sameSeconds && at[i] > last)
		{
			last = at[i];
		}
		if (now - at[i] < windowSeconds)
		{
			count++;
			oldest = min(oldest, at[i]);
		}
	}
	sameTarget = last > 0;
	if (sameTarget)
	{
		return max(1, sameSeconds - (now - last));
	}
	return count >= max(1, maxReports) ? max(1, windowSeconds - (now - oldest)) : 0;
}

// ponytail: a fixed log that overwrites its oldest entry; 128 covers 32 players at the default limits.
stock FluteReportRecord(at[], by[][], on[][], size, &next, const reporter[], const target[], now)
{
	at[next] = now;
	copy(by[next], FLUTE_REPORT_KEY - 1, reporter);
	copy(on[next], FLUTE_REPORT_KEY - 1, target);
	next = (next + 1) % size;
}

stock FluteChatPush(at[], text[][], bool:team[], &count, &next, now, const line[], bool:teamOnly)
{
	copy(text[next], FLUTE_CHAT_TEXT - 1, line);
	FluteUtf8Cut(text[next], strlen(text[next]));
	at[next] = now;
	team[next] = teamOnly;
	next = (next + 1) % FLUTE_CHAT_LINES;
	count = min(count + 1, FLUTE_CHAT_LINES);
}

// recent_chat: the lines younger than maxAge, oldest first.
stock EzJSON:FluteRecentChatJson(const at[], const text[][], const bool:team[], count, next, now, maxAge)
{
	new EzJSON:list = ezjson_init_array();
	new stamp[24];
	for (new k = 0; k < count; k++)
	{
		new i = (next - count + k + FLUTE_CHAT_LINES) % FLUTE_CHAT_LINES;
		if (now - at[i] >= maxAge)
		{
			continue;
		}
		new EzJSON:line = ezjson_init_object();
		FluteFormatIso8601(at[i], stamp, charsmax(stamp));
		ezjson_object_set_string(line, "at", stamp);
		FluteSetString(line, "text", text[i]);
		ezjson_object_set_bool(line, "team", team[i]);
		ezjson_array_append_value(list, line);
		ezjson_free(line);
	}
	return list;
}

// recentChat is adopted (freed here). matchId "" / round 0 leave them out.
stock EzJSON:FluteReportData(const targetType[], const targetValue[], const targetName[], const reason[], const map[],
	const matchId[], round, kills, deaths, EzJSON:recentChat)
{
	new EzJSON:data = ezjson_init_object();
	FluteSetIdentity(data, "target", targetType, targetValue);
	FluteSetString(data, "target_name", targetName);
	FluteSetString(data, "reason", reason);
	if (map[0])
	{
		ezjson_object_set_string(data, "map", map);
	}
	if (matchId[0])
	{
		ezjson_object_set_string(data, "match_id", matchId);
	}
	if (round > 0)
	{
		ezjson_object_set_number(data, "round", round);
	}
	new EzJSON:stats = ezjson_init_object();
	ezjson_object_set_number(stats, "kills", kills);
	ezjson_object_set_number(stats, "deaths", deaths);
	ezjson_object_set_value(data, "target_stats", stats);
	ezjson_free(stats);
	ezjson_object_set_value(data, "recent_chat", recentChat);
	ezjson_free(recentChat);
	return data;
}
