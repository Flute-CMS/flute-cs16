#if defined _flute_stats_included
	#endinput
#endif
#define _flute_stats_included

// player.stats and the first_blood tag of player.death. Shots, hits and damage need hamsandwich (optional: without it
// those three are not counted at all, so a hit rate never reads 0 %). Bombs and hostages come from the game's log
// lines, which AMXX parses whether or not the server writes a log.

new g_stats[FLUTE_MAX_PLAYERS + 1][FluteStat_Count];
new g_statsHealth[FLUTE_MAX_PLAYERS + 1];
new g_statsSpan;
new g_bombPlanter;
new bool:g_firstBloodPending;

stock FluteStatsInit()
{
	register_logevent("FluteStatsRoundStart", 2, "1=Round_Start");
	register_logevent("FluteStatsRoundEnd", 2, "1=Round_End");
	register_logevent("FluteStatsBombPlanted", 3, "2=Planted_The_Bomb");
	register_logevent("FluteStatsBombDefused", 3, "2=Defused_The_Bomb");
	register_logevent("FluteStatsHostageRescued", 3, "2=Rescued_A_Hostage");
	register_logevent("FluteStatsBombExploded", 6, "3=Target_Bombed");
	if (LibraryExists("hamsandwich", LibType_Library))
	{
		RegisterHamPlayer(Ham_TakeDamage, "FluteStatsTakeDamagePre");
		RegisterHamPlayer(Ham_TakeDamage, "FluteStatsTakeDamagePost", 1);
		register_forward(FM_PlaybackEvent, "FluteStatsPlaybackEvent");
	}
}

stock FluteStatsCount(index, stat, amount)
{
	if (index >= 1 && index <= FLUTE_MAX_PLAYERS && g_steam[index][0] && get_pcvar_num(g_cvar[CVAR_STATS]) > 0)
	{
		FluteStatAdd(g_stats[index], stat, amount);
	}
}

stock FluteStatsReset(index)
{
	for (new i = 0; i < FluteStat_Count; i++)
	{
		g_stats[index][i] = 0;
	}
	if (g_bombPlanter == index)
	{
		g_bombPlanter = 0;
	}
}

// One span: a player.stats for everyone with something new, or only for index.
stock FluteStatsCut(index = 0)
{
	g_statsSpan++;
	new last = index ? index : FLUTE_MAX_PLAYERS;
	for (new i = index ? index : 1; i <= last; i++)
	{
		FluteStatsSend(i);
	}
}

stock FluteStatsSend(index)
{
	if (!g_steam[index][0])
	{
		return;
	}
	new words;
	new EzJSON:data = FluteStatsData(g_stats[index], words);
	if (!words)
	{
		ezjson_free(data);
		return;
	}
	new id[65], name[64];
	FluteStatsEventId(g_runId, g_statsSpan, g_steam[index], id, charsmax(id));
	get_user_name(index, name, charsmax(name));
	FluteEventPush("player.stats", g_idType[index], g_steam[index], name, data, id);
}

// Counts a suicide or a teamkill; true when this is the first kill of an enemy in the round.
stock bool:FluteStatsOnDeath(killer, victim)
{
	if (killer == victim)
	{
		FluteStatsCount(victim, FluteStat_Suicides, 1);
		return false;
	}
	if (killer < 1 || killer > FLUTE_MAX_PLAYERS || !is_user_connected(killer))
	{
		return false;
	}
	if (get_user_team(killer) == get_user_team(victim))
	{
		FluteStatsCount(killer, FluteStat_Teamkills, 1);
		return false;
	}
	new bool:first = g_firstBloodPending;
	g_firstBloodPending = false;
	return first;
}

public FluteStatsRoundStart()
{
	g_firstBloodPending = true;
	g_bombPlanter = 0;
}

public FluteStatsRoundEnd()
{
	g_firstBloodPending = false;
	// While the site is down the deltas keep adding up here instead of crowding the event buffer.
	if (g_failures == 0)
	{
		FluteStatsCut();
	}
}

stock FluteStatsLogPlayer()
{
	new text[128], name[64], userid;
	read_logargv(0, text, charsmax(text));
	parse_loguser(text, name, charsmax(name), userid);
	return find_player("k", userid);
}

public FluteStatsBombPlanted()
{
	g_bombPlanter = FluteStatsLogPlayer();
	FluteStatsCount(g_bombPlanter, FluteStat_BombsPlanted, 1);
}

public FluteStatsBombDefused()
{
	FluteStatsCount(FluteStatsLogPlayer(), FluteStat_BombsDefused, 1);
}

public FluteStatsHostageRescued()
{
	FluteStatsCount(FluteStatsLogPlayer(), FluteStat_Hostages, 1);
}

// The game logs only the team; the explosion is credited to whoever planted.
public FluteStatsBombExploded()
{
	FluteStatsCount(g_bombPlanter, FluteStat_BombsExploded, 1);
	g_bombPlanter = 0;
}

public FluteStatsTakeDamagePre(victim)
{
	g_statsHealth[victim] = get_user_health(victim);
	return HAM_IGNORED;
}

// Health actually lost, so armour and overkill are not counted. A bullet comes with the shooter as the inflictor (a
// grenade does not); a knife does too, and is not a hit, as its swing is not a shot.
public FluteStatsTakeDamagePost(victim, inflictor, attacker)
{
	if (attacker < 1 || attacker > FLUTE_MAX_PLAYERS || attacker == victim || !is_user_connected(attacker)
		|| get_user_team(attacker) == get_user_team(victim))
	{
		return HAM_IGNORED;
	}
	new lost = g_statsHealth[victim] - max(get_user_health(victim), 0);
	if (lost <= 0)
	{
		return HAM_IGNORED;
	}
	FluteStatsCount(attacker, FluteStat_Damage, lost);
	if (inflictor == attacker && get_user_weapon(attacker) != CSW_KNIFE)
	{
		FluteStatsCount(attacker, FluteStat_Hits, 1);
	}
	return HAM_IGNORED;
}

// Every gun plays its fire event once per bullet (a burst plays one per bullet, a shotgun one per shot) with the
// shooter as the invoker; grenades and the bomb play none, the knife does and is left out.
public FluteStatsPlaybackEvent(flags, invoker)
{
	if (invoker >= 1 && invoker <= FLUTE_MAX_PLAYERS && is_user_connected(invoker)
		&& get_user_weapon(invoker) != CSW_KNIFE)
	{
		FluteStatsCount(invoker, FluteStat_Shots, 1);
	}
	return FMRES_IGNORED;
}
