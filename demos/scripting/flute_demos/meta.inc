#if defined _flute_demos_meta_included
	#endinput
#endif
#define _flute_demos_meta_included

// Recording lifecycle and per-match metadata (flute-cs2 docs/demos/reference.md; differences in docs/demos/README.md).
// Finished rounds are appended to <uuid>.rounds as JSON text; <uuid>.json is re-assembled from it (streamed,
// .tmp + rename) at every round start and at stop, so memory stays flat on long maps.

#define EVENT_BLOCK 1024
#define PARTICIPANT_REFRESH_SEC 2
#define TASK_START 9100
#define TASK_SETTLE 9200
#define SETTLE_TIMEOUT_SEC 180

enum _:Participant
{
	P_Key[64],        // steamid64, or authid:name for non-Steam clients
	P_Steam[24],
	P_Auth[35],
	P_Name[64],
	P_Slot,
	P_Team[4],
	P_First,
	P_Last
};

enum
{
	STAT_KILLS = 0,
	STAT_DEATHS,
	STAT_DAMAGE,
	STAT_HS,
	STAT_COUNT
};

new bool:g_Recording;
new g_Uuid[24];
new g_Map[64];
new g_FastDL[256];
new g_MapSize;
new g_MapCrc[16];
new g_StartTime;
new g_UuidCounter;
new g_RoundsWritten;
new bool:g_HltvWarned;
new bool:g_HltvFailed;
new g_MatchId[65];             // sync.match id of the Flute link plugin at record start; "" = none
new bool:g_MatchIdRetry;

new Array:g_Events;
new Array:g_Chat;
new bool:g_RoundEnded;
new g_RoundWinner[4];
new g_ScoreCT;
new g_ScoreT;

new Trie:g_Stats;            // participant key -> STAT_COUNT cells, since recording start
new Array:g_Participants;
new g_LastSeen[33];

MetaInit()
{
	g_Events = ArrayCreate(EVENT_BLOCK);
	g_Chat = ArrayCreate(EVENT_BLOCK);
	g_Stats = TrieCreate();
	g_Participants = ArrayCreate(Participant);
	g_UuidCounter = random(1000000); // fewer collisions between servers sharing one backend

	register_logevent("OnRoundStart", 2, "1=Round_Start");
	register_event("SendAudio", "OnTWin", "a", "2&%!MRAD_terwin");
	register_event("SendAudio", "OnCTWin", "a", "2&%!MRAD_ctwin");
	register_event("SendAudio", "OnDraw", "a", "2&%!MRAD_rounddraw");
	register_event("TeamScore", "OnTeamScore", "a");
	register_event("DeathMsg", "OnDeath", "a");
	register_event("Damage", "OnDamage", "b", "2!0", "3=0", "4!0");
	register_event("30", "OnIntermission", "a"); // SVC_INTERMISSION: the map is over
	register_clcmd("say", "OnSay");
	register_clcmd("say_team", "OnSayTeam");
	register_forward(FM_Voice_SetClientListening, "OnSetClientListening");
}

bool:IsRealPlayer(id)
{
	return id >= 1 && id <= 32 && is_user_connected(id) && !is_user_bot(id) && !is_user_hltv(id);
}

TeamName(id, output[], maxlen)
{
	new team = get_user_team(id);
	copy(output, maxlen, team == 1 ? "T" : (team == 2 ? "CT" : ""));
}

// steamid64 ("0" for non-Steam/bots/world) + raw GoldSrc authid.
PlayerIds(id, steam[], steamLen, auth[], authLen)
{
	auth[0] = 0;
	if (id >= 1 && id <= 32 && is_user_connected(id))
	{
		get_user_authid(id, auth, authLen);
	}
	if (!IsRealPlayer(id) || !DemosSteam2To64(auth, steam, steamLen))
	{
		copy(steam, steamLen, "0");
	}
}

ParticipantKey(id, output[], maxlen)
{
	new steam[24], auth[35], name[64];
	PlayerIds(id, steam, charsmax(steam), auth, charsmax(auth));
	if (!equal(steam, "0"))
	{
		copy(output, maxlen, steam);
		return;
	}
	get_user_name(id, name, charsmax(name));
	formatex(output, maxlen, "%s:%s", auth, name); // STEAM_ID_LAN is shared by every LAN client
}

// {"name":..,"steamid64":..,"authid":.. — left open so callers can add keys; close with "}".
PlayerRefOpen(id, output[], maxlen)
{
	new name[64], qname[160], steam[24], auth[35], qauth[80];
	if (id >= 1 && id <= 32 && is_user_connected(id))
	{
		get_user_name(id, name, charsmax(name));
	}
	PlayerIds(id, steam, charsmax(steam), auth, charsmax(auth));
	DemosJsonQuote(name, qname, charsmax(qname));
	DemosJsonQuote(auth, qauth, charsmax(qauth));
	formatex(output, maxlen, "{^"name^":%s,^"steamid64^":^"%s^",^"authid^":%s", qname, steam, qauth);
}

PlayerRef(id, output[], maxlen)
{
	PlayerRefOpen(id, output, maxlen);
	add(output, maxlen, "}");
}

RememberParticipant(id, bool:force)
{
	if (!g_Recording || !IsRealPlayer(id))
	{
		return;
	}
	new now = get_systime();
	if (!force && now - g_LastSeen[id] < PARTICIPANT_REFRESH_SEC)
	{
		return;
	}
	g_LastSeen[id] = now;

	new auth[35];
	get_user_authid(id, auth, charsmax(auth));
	if (equal(auth, "STEAM_ID_PENDING"))
	{
		return; // the next refresh picks the player up
	}

	new p[Participant], old[Participant];
	ParticipantKey(id, p[P_Key], charsmax(p[P_Key]));
	PlayerIds(id, p[P_Steam], charsmax(p[P_Steam]), p[P_Auth], charsmax(p[P_Auth]));
	get_user_name(id, p[P_Name], charsmax(p[P_Name]));
	TeamName(id, p[P_Team], charsmax(p[P_Team]));
	p[P_Slot] = id - 1; // engine client slot, as in CS2
	p[P_Last] = now;

	new count = ArraySize(g_Participants);
	for (new i = 0; i < count; i++)
	{
		ArrayGetArray(g_Participants, i, old);
		if (equal(old[P_Key], p[P_Key]))
		{
			p[P_First] = old[P_First];
			ArraySetArray(g_Participants, i, p);
			return;
		}
	}
	p[P_First] = now;
	ArrayPushArray(g_Participants, p);
}

CaptureParticipants()
{
	for (new id = 1; id <= 32; id++)
	{
		RememberParticipant(id, true);
	}
}

AddStat(id, stat, amount)
{
	if (!g_Recording || !IsRealPlayer(id))
	{
		return;
	}
	new key[64], stats[STAT_COUNT];
	ParticipantKey(id, key, charsmax(key));
	TrieGetArray(g_Stats, key, stats, STAT_COUNT);
	stats[stat] += amount;
	TrieSetArray(g_Stats, key, stats, STAT_COUNT);
}

DemoPath(const uuid[], const ext[], output[], maxlen)
{
	formatex(output, maxlen, "%s/%s%s", g_Dir, uuid, ext);
}

// HLTV names the file "<uuid>-<date>-<map>.dem"; returns false when there is none yet.
bool:FindHltvFile(const uuid[], output[], maxlen)
{
	new name[128], found[24];
	new dir = open_dir(g_Dir, name, charsmax(name));
	if (!dir)
	{
		return false;
	}
	new bool:ok = false;
	do
	{
		if (DemosParseHltvFile(name, found, charsmax(found)) && equal(found, uuid))
		{
			formatex(output, maxlen, "%s/%s", g_Dir, name);
			ok = true;
			break;
		}
	}
	while (next_file(dir, name, charsmax(name)));
	close_dir(dir);
	return ok;
}

// Optional: without the Flute link plugin the native is unbound (see NativeFilter) and the field is omitted.
bool:CaptureMatchId()
{
	g_MatchId[0] = 0;
	if (LibraryExists("flute_cs16_connect", LibType_Library) && flute_get_match_id(g_MatchId, charsmax(g_MatchId)) != 1)
	{
		g_MatchId[0] = 0;
	}
	return g_MatchId[0] != 0;
}

// ---------------------------------------------------------------------------------------------------------
// Start / stop
// ---------------------------------------------------------------------------------------------------------

RecorderStart()
{
	if (g_Recording)
	{
		server_print("[Demos] Demo recording already in progress.");
		return;
	}
	if (g_HltvFailed)
	{
		return;
	}
	if (!HltvFindClient())
	{
		if (!g_HltvWarned)
		{
			log_amx("[Demos] no HLTV connected to this server — recording skipped (start hltv and connect it here)");
			g_HltvWarned = true; // once per map, every round start retries
		}
		return;
	}
	if (!EnsureDemoDir())
	{
		return;
	}

	new uuid[24], name[160], response[256];
	DemosFormatUuid(get_systime(), ++g_UuidCounter, uuid, charsmax(uuid));
	if (get_pcvar_num(g_cvVoice))
	{
		HltvCommand("blockvoice 0");
	}
	HltvCommand("stoprecording");
	formatex(name, charsmax(name), "record %s/%s", g_Dir, uuid);
	HltvCommandReply(name, response, charsmax(response));
	if (!response[0])
	{
		// empty reply: wrong password, or HLTV's stray-zero reply bug (see hltv.inc) — ask its status
		HltvCommandReply("status", response, charsmax(response));
		if (contain(response, "Recording to") != -1)
		{
			copy(response, charsmax(response), "Recording initialized");
		}
	}
	if (contain(response, "Recording initialized") == -1)
	{
		log_amx("[Demos] HLTV did not start recording (reply: ^"%s^") — check demos_hltv_address/demos_hltv_password; no retry until the next map", response);
		g_HltvFailed = true; // each attempt can block up to ~1 s on rcon timeouts, do not repeat it every round
		return;
	}

	copy(g_Uuid, charsmax(g_Uuid), uuid);
	get_mapname(g_Map, charsmax(g_Map));
	MapSourceBegin();
	g_StartTime = get_systime();
	g_RoundsWritten = 0;
	g_RoundEnded = false;
	ArrayClear(g_Events);
	ArrayClear(g_Chat);
	TrieClear(g_Stats);
	ArrayClear(g_Participants);
	arrayset(g_LastSeen, 0, sizeof(g_LastSeen));
	g_Recording = true;
	g_MatchIdRetry = !CaptureMatchId();

	new rounds[160];
	DemoPath(g_Uuid, ".rounds", rounds, charsmax(rounds));
	delete_file(rounds);
	CaptureParticipants();
	server_print("[Demos] Starting demo recording %s", g_Uuid);

	// resumable from this moment on, even if the server never reaches stop
	MetaWriteJson(false);
}

RecorderStop()
{
	if (!g_Recording)
	{
		return;
	}
	CaptureParticipants();
	FlushRound();
	HltvCommand("stoprecording");

	new json[160], dem[160], rounds[160], raw[160];
	DemoPath(g_Uuid, ".json", json, charsmax(json));
	DemoPath(g_Uuid, ".dem", dem, charsmax(dem));
	DemoPath(g_Uuid, ".rounds", rounds, charsmax(rounds));

	// Give the file its canonical <uuid>.dem name now: on Linux a rename is safe while HLTV still has it open,
	// and after a map change this plugin instance is gone. Crash leftovers are renamed by the next scan.
	if (FindHltvFile(g_Uuid, raw, charsmax(raw)) && !rename_file(raw, dem, 1))
	{
		log_amx("[Demos] cannot rename %s to %s", raw, dem);
	}

	// Nobody played = nothing worth keeping (the cs2-demos idle-server rule).
	if (ArraySize(g_Participants) == 0)
	{
		server_print("[Demos] discarding %s — no players connected during the recording", g_Uuid);
		g_Recording = false;
		delete_file(json);
		delete_file(rounds);
		delete_file(dem); // Linux: HLTV keeps writing into the unlinked file, then it is gone
		return;
	}

	new bool:written = MetaWriteJson(true);
	g_Recording = false;
	delete_file(rounds);
	if (!written)
	{
		log_amx("[Demos] failed to write %s", json);
	}
	if (!g_Site[0])
	{
		log_amx("[Demos] upload skipped (URL not configured) — kept %s and .dem on disk", json);
		return;
	}
	UploadWhenClosed(g_Uuid);
}

// ---------------------------------------------------------------------------------------------------------
// JSON
// ---------------------------------------------------------------------------------------------------------

WritePlayersSnapshot(file)
{
	new ref[400], team[4], key[64], buf[600], stats[STAT_COUNT], bool:first = true;
	for (new id = 1; id <= 32; id++)
	{
		if (!IsRealPlayer(id))
		{
			continue;
		}
		TeamName(id, team, charsmax(team));
		if (!team[0])
		{
			continue; // spectators / unassigned
		}
		ParticipantKey(id, key, charsmax(key));
		arrayset(stats, 0, STAT_COUNT);
		TrieGetArray(g_Stats, key, stats, STAT_COUNT);
		PlayerRefOpen(id, ref, charsmax(ref));
		formatex(buf, charsmax(buf), "%s%s,^"team^":^"%s^",^"data^":{^"kills^":%d,^"deaths^":%d,^"damage^":%d,^"headshot_kills^":%d}}",
			first ? "" : ",", ref, team, stats[STAT_KILLS], stats[STAT_DEATHS], stats[STAT_DAMAGE], stats[STAT_HS]);
		fputs(file, buf);
		first = false;
		RememberParticipant(id, false);
	}
}

WriteList(file, Array:list)
{
	new item[EVENT_BLOCK], count = ArraySize(list);
	for (new i = 0; i < count; i++)
	{
		if (i > 0)
		{
			fputs(file, ",");
		}
		ArrayGetString(list, i, item, charsmax(item));
		fputs(file, item);
	}
}

// cs2-demos appends a round only when it has kill events; a round with chat but no kills is kept too.
FlushRound()
{
	if (ArraySize(g_Events) == 0 && ArraySize(g_Chat) == 0)
	{
		return;
	}
	new path[160], buf[256];
	DemoPath(g_Uuid, ".rounds", path, charsmax(path));
	new file = fopen(path, "ab");
	if (!file)
	{
		log_amx("[Demos] cannot append to %s", path);
		return;
	}
	fputs(file, g_RoundsWritten > 0 ? ",{" : "{");
	if (g_RoundEnded)
	{
		// round_num = rounds won by both teams so far (CS 1.6 has no played-rounds counter, nor warmup)
		formatex(buf, charsmax(buf), "^"round_num^":%d,^"warmup^":false,^"winner^":^"%s^",", g_ScoreCT + g_ScoreT, g_RoundWinner);
		fputs(file, buf);
	}
	formatex(buf, charsmax(buf), "^"time^":%d", get_systime());
	fputs(file, buf);
	if (ArraySize(g_Events) > 0)
	{
		fputs(file, ",^"events^":[");
		WriteList(file, g_Events);
		fputs(file, "]");
	}
	if (ArraySize(g_Chat) > 0)
	{
		fputs(file, ",^"chat^":[");
		WriteList(file, g_Chat);
		fputs(file, "]");
	}
	fputs(file, ",^"players^":[");
	WritePlayersSnapshot(file);
	fputs(file, "]}");
	fclose(file);

	g_RoundsWritten++;
	ArrayClear(g_Events);
	ArrayClear(g_Chat);
	g_RoundEnded = false;
}

WriteVoice(file)
{
	new buf[512];
	if (get_pcvar_num(g_cvVoice))
	{
		fputs(file, "^"voice^":{^"enabled^":true,^"storage^":^"embedded_in_hltv_demo^",^"capture_source^":^"HLTV^",^"sourcetv_listen_all^":true,");
		fputs(file, "^"server_auto_config^":[^"blockvoice 0 (HLTV rcon)^"],");
		fputs(file, "^"separation^":{^"stage^":^"postprocess_demo^",^"speaker_key^":^"voice packet sender slot mapped through participants[].slot/steamid64^",^"timing_key^":^"demo tick mapped to match timeline by the demo parser^",^"recommended_output^":^"voice_segments[] grouped by steamid64 with start_tick/end_tick/start_seconds/end_seconds and audio path^"},");
		formatex(buf, charsmax(buf), "^"privacy_notice_required^":%s,", get_pcvar_num(g_cvPrivacy) ? "true" : "false");
		fputs(file, buf);
	}
	else
	{
		fputs(file, "^"voice^":{^"enabled^":false,^"storage^":^"none^",^"reason^":^"disabled_by_config^",");
	}

	// Kept with voice off too: it is the roster the empty-recording rule and the backend rely on.
	fputs(file, "^"participants^":[");
	new p[Participant], name[160], auth[80], count = ArraySize(g_Participants);
	for (new i = 0; i < count; i++)
	{
		ArrayGetArray(g_Participants, i, p);
		DemosJsonQuote(p[P_Name], name, charsmax(name));
		DemosJsonQuote(p[P_Auth], auth, charsmax(auth));
		formatex(buf, charsmax(buf), "%s{^"steamid64^":^"%s^",^"authid^":%s,^"name^":%s,^"slot^":%d,^"team^":^"%s^",^"first_seen_time^":%d,^"last_seen_time^":%d}",
			i > 0 ? "," : "", p[P_Steam], auth, name, p[P_Slot], p[P_Team], p[P_First], p[P_Last]);
		fputs(file, buf);
	}
	fputs(file, "]}");
}

// Streams <uuid>.json(.tmp): header, voice, then the rounds file verbatim; final adds end_time and scores
// (the provisional snapshot has none, like cs2-demos — the recovery scan relies on that).
bool:MetaWriteJson(bool:final)
{
	new path[160], tmp[160], rounds[160], map[160], buf[512];
	DemoPath(g_Uuid, ".json", path, charsmax(path));
	DemoPath(g_Uuid, ".json.tmp", tmp, charsmax(tmp));
	DemoPath(g_Uuid, ".rounds", rounds, charsmax(rounds));

	new file = fopen(tmp, "wb");
	if (!file)
	{
		return false;
	}
	DemosJsonQuote(g_Map, map, charsmax(map));
	formatex(buf, charsmax(buf), "{^"demo_uuid^":%s,^"platform^":^"goldsrc^",^"game^":^"%s^",^"map^":%s,^"start_time^":%d,",
		g_Uuid, g_ModDir, map, g_StartTime);
	fputs(file, buf);
	if (g_MatchId[0])
	{
		new id[400];
		DemosJsonQuote(g_MatchId, id, charsmax(id));
		formatex(buf, charsmax(buf), "^"match_id^":%s,", id);
		fputs(file, buf);
	}
	if (g_FastDL[0])
	{
		new url[600];
		DemosJsonQuote(g_FastDL, url, charsmax(url));
		fputs(file, "^"map_source^":{^"fastdl^":");
		fputs(file, url);
		if (g_MapSize > 0)
		{
			formatex(buf, charsmax(buf), ",^"size^":%d", g_MapSize);
			fputs(file, buf);
		}
		if (g_MapCrc[0])
		{
			formatex(buf, charsmax(buf), ",^"crc32^":^"%s^"", g_MapCrc);
			fputs(file, buf);
		}
		fputs(file, "},");
	}
	if (final)
	{
		formatex(buf, charsmax(buf), "^"end_time^":%d,^"ct_score^":%d,^"t_score^":%d,", get_systime(), g_ScoreCT, g_ScoreT);
		fputs(file, buf);
	}
	WriteVoice(file);
	fputs(file, ",^"rounds^":[");

	new src = fopen(rounds, "rb");
	if (src)
	{
		static block[4096];
		new n;
		while ((n = fread_blocks(src, block, sizeof(block), BLOCK_CHAR)) > 0)
		{
			fwrite_blocks(file, block, n, BLOCK_CHAR);
		}
		fclose(src);
	}
	fputs(file, "]}");
	fclose(file);

	// rename(2) replaces atomically on Linux; Windows refuses to overwrite, so delete first there.
	if (!rename_file(tmp, path, 1) && !(delete_file(path) && rename_file(tmp, path, 1)))
	{
		delete_file(tmp);
		return false;
	}
	return true;
}

// ---------------------------------------------------------------------------------------------------------
// Game events
// ---------------------------------------------------------------------------------------------------------

public OnRoundStart()
{
	if (g_Recording)
	{
		if (g_MatchIdRetry)
		{
			g_MatchIdRetry = false;
			CaptureMatchId();
		}
		CaptureParticipants();
		FlushRound();
		// Refreshed every round: a crash mid-match still leaves the roster and played rounds on disk.
		MetaWriteJson(false);
	}
	else if (!task_exists(TASK_START))
	{
		set_task(0.1, "TaskStartRecord", TASK_START);
	}
}

public TaskStartRecord()
{
	RecorderStart();
}

public OnTWin()
{
	copy(g_RoundWinner, charsmax(g_RoundWinner), "T");
	g_RoundEnded = true;
}

public OnCTWin()
{
	copy(g_RoundWinner, charsmax(g_RoundWinner), "CT");
	g_RoundEnded = true;
}

public OnDraw()
{
	g_RoundWinner[0] = 0;
	g_RoundEnded = true;
}

public OnTeamScore()
{
	new team[16];
	read_data(1, team, charsmax(team));
	if (equal(team, "CT"))
	{
		g_ScoreCT = read_data(2);
	}
	else if (equal(team, "TERRORIST"))
	{
		g_ScoreT = read_data(2);
	}
}

public OnIntermission()
{
	if (g_Recording)
	{
		server_print("[Demos] map over — stopping demo recording");
		RecorderStop();
	}
}

public OnDeath()
{
	if (!g_Recording)
	{
		return;
	}
	new killer = read_data(1), victim = read_data(2), headshot = read_data(3);
	new weapon[32], qweapon[80], vic[256], att[256], buf[EVENT_BLOCK];
	read_data(4, weapon, charsmax(weapon));
	DemosJsonQuote(weapon, qweapon, charsmax(qweapon));
	PlayerRef(victim, vic, charsmax(vic));
	PlayerRef(killer, att, charsmax(att));
	formatex(buf, charsmax(buf), "{^"time^":%d,^"event^":^"player_death^",^"data^":{^"victim^":%s,^"attacker^":%s,^"assister^":null,^"weapon^":%s,^"headshot^":%s}}",
		get_systime(), vic, att, qweapon, headshot ? "true" : "false");
	ArrayPushString(g_Events, buf);

	if (killer != victim)
	{
		AddStat(killer, STAT_KILLS, 1);
		if (headshot)
		{
			AddStat(killer, STAT_HS, 1);
		}
	}
	AddStat(victim, STAT_DEATHS, 1);
}

public OnDamage(victim)
{
	if (!g_Recording)
	{
		return;
	}
	new attacker = get_user_attacker(victim);
	if (attacker != victim)
	{
		AddStat(attacker, STAT_DAMAGE, read_data(2));
	}
}

public OnSay(id)
{
	ChatMessage(id, false);
	return PLUGIN_CONTINUE;
}

public OnSayTeam(id)
{
	ChatMessage(id, true);
	return PLUGIN_CONTINUE;
}

ChatMessage(id, bool:team)
{
	if (!g_Recording || !IsRealPlayer(id))
	{
		return;
	}
	new text[192];
	read_args(text, charsmax(text));
	remove_quotes(text);
	if (!text[0] || text[0] == '!' || text[0] == '/')
	{
		return; // admin-style commands are not chat (cs2-demos rule)
	}
	new ref[400], msg[500], buf[EVENT_BLOCK];
	PlayerRefOpen(id, ref, charsmax(ref));
	DemosJsonQuote(text, msg, charsmax(msg));
	formatex(buf, charsmax(buf), "%s,^"message^":%s,^"time^":%d,^"team^":%s}", ref, msg, get_systime(), team ? "true" : "false");
	ArrayPushString(g_Chat, buf);
	RememberParticipant(id, false);
}

// HLTV hears every real player while we record — the GoldSrc twin of the CS2 SetClientListening hook.
public OnSetClientListening(receiver, sender, bool:listen)
{
	if (!g_Recording || listen || !get_pcvar_num(g_cvVoice) || receiver < 1 || receiver > 32 || !is_user_connected(receiver)
		|| !is_user_hltv(receiver) || !IsRealPlayer(sender))
	{
		return FMRES_IGNORED;
	}
	RememberParticipant(sender, false);
	engfunc(EngFunc_SetClientListening, receiver, sender, true);
	forward_return(FMV_CELL, true);
	return FMRES_SUPERCEDE;
}

public client_putinserver(id)
{
	RememberParticipant(id, true);
}

// Where the site's platform can fetch a custom map to draw its radar: sv_downloadurl with the map file's size and
// crc32. 1.6 maps are a few MB, hashing one at record start is quick.
MapSourceBegin()
{
	g_FastDL[0] = 0;
	g_MapSize = 0;
	g_MapCrc[0] = 0;
	get_cvar_string("sv_downloadurl", g_FastDL, charsmax(g_FastDL));
	trim(g_FastDL);
	if (!equal(g_FastDL, "http://", 7) && !equal(g_FastDL, "https://", 8))
	{
		g_FastDL[0] = 0;
		return;
	}
	new path[96];
	formatex(path, charsmax(path), "maps/%s.bsp", g_Map);
	g_MapSize = file_size(path, FSOPT_BYTES_COUNT);
	if (g_MapSize > 0)
	{
		hash_file(path, Hash_Crc32, g_MapCrc, charsmax(g_MapCrc));
		strtolower(g_MapCrc);
	}
}
