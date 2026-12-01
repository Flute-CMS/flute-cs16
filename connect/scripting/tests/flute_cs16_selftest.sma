// FluteCS16Connect self-test: pure helpers the link depends on (SHA-256/HMAC signature, JSON, time,
// Steam ids, command guard). Install next to the plugin, run `flute_selftest` in the server console
// (it also runs once on load). Prints PASS/FAIL per check and a summary line. Needs easy_http.

#include <amxmodx>
#include <amxmisc>
#include <easy_http>

#pragma dynamic 65536

#include "../flute_connect/constants.inc"
#include "../flute_connect/globals.inc"
#include "../flute_connect/sha256.inc"
#include "../flute_connect/utils.inc"
#include "../flute_connect/steam.inc"
#include "../flute_connect/state.inc"
#include "../flute_connect/http.inc"
#include "../flute_connect/menu_text.inc"
#include "../flute_connect/event_data.inc"
#include "../flute_connect/report_data.inc"

new g_pass;
new g_fail;

// Plugin globals the helpers under test do not touch.
#pragma unused g_bootTime, g_events, g_eventsFlushCount, g_eventsFlushInFlight, g_failures, g_forwardAccessLoaded
#pragma unused g_forwardBlockAction, g_forwardCommsChanged, g_forwardReady, g_groupCount, g_groupFlags, g_groupName
#pragma unused g_lastError, g_lastSyncAt, g_menuConfirmValue, g_menuPage, g_menuPendingOpen, g_menuRoot, g_menuVersion
#pragma unused g_nextSyncAt, g_ready, g_serverId, g_syncInFlight, g_menuEnabled
#pragma unused g_runId, g_eventSeq, g_echo, g_scoreT, g_scoreCT, g_matchId, g_matchStartedAt, g_roundLive

stock FluteMenuForget(index)
{
	#pragma unused index
}

public plugin_init()
{
	register_plugin("FluteCS16Connect selftest", FLUTE_PLUGIN_VERSION, FLUTE_PLUGIN_AUTHOR);
	register_srvcmd("flute_selftest", "CmdSelftest");
}

public plugin_cfg()
{
	RunAll();
}

public CmdSelftest()
{
	RunAll();
	return PLUGIN_HANDLED;
}

Check(bool:ok, const name[], const got[] = "", const want[] = "")
{
	if (ok)
	{
		g_pass++;
		server_print("[flute_selftest] PASS %s", name);
	}
	else
	{
		g_fail++;
		server_print("[flute_selftest] FAIL %s: got '%s' want '%s'", name, got, want);
	}
}

CheckStr(const name[], const got[], const want[])
{
	Check(bool:equal(got, want), name, got, want);
}

CheckNum(const name[], got, want)
{
	new a[16], b[16];
	num_to_str(got, a, charsmax(a));
	num_to_str(want, b, charsmax(b));
	Check(got == want, name, a, b);
}

RunAll()
{
	g_pass = 0;
	g_fail = 0;
	TestSha();
	TestSignature();
	TestJson();
	TestTime();
	TestSteam();
	TestStorage();
	TestHelpers();
	TestMenuText();
	TestStats();
	TestMatch();
	TestReport();
	server_print("[flute_selftest] %s: %d passed, %d failed", g_fail ? "FAILED" : "ALL PASSED", g_pass, g_fail);
}

TestSha()
{
	new hex[65];
	Sha256HexString("", hex);
	CheckStr("sha256 empty", hex, "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
	Sha256HexString("{}", hex);
	CheckStr("sha256 {} (PROTOCOL bodyHash)", hex, "44136fa355b3678a1146ad16f7e8649e94fb4fc21fe77e8310c060f61caaff8a");
	Sha256HexString("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq", hex);
	CheckStr("sha256 56-byte (two blocks)", hex, "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");

	static long[1001];
	for (new i = 0; i < 1000; i++)
	{
		long[i] = 'a';
	}
	long[1000] = 0;
	Sha256HexString(long, hex);
	CheckStr("sha256 1000 x 'a'", hex, "41edece42d63e8d9bf515a9ba6932e1c20cbc9f5a5d134645adb5db1b9737ea3");

	Sha256HexString("Привет, мир", hex);
	CheckStr("sha256 UTF-8", hex, "2a2e76364df5ab8f0441d9c88bf7688f7f565f0f6b92a877cc94263e123021e3");

	// Cross-check against the AMXX core implementation on every length 0..130 (block boundaries).
	static text[131];
	new core[65], bool:same = true, failedAt = -1;
	for (new len = 0; len <= 130 && same; len++)
	{
		for (new i = 0; i < len; i++)
		{
			text[i] = 'A' + (i * 7 + len) % 58;
		}
		text[len] = 0;
		Sha256HexString(text, hex);
		hash_string(text, Hash_Sha256, core, charsmax(core));
		strtolower(core);
		if (!equal(hex, core))
		{
			same = false;
			failedAt = len;
		}
	}
	new at[8];
	num_to_str(failedAt, at, charsmax(at));
	Check(same, "sha256 == hash_string(Hash_Sha256) for lengths 0..130", at, "-1");

	HmacSha256HexString("Jefe", "what do ya want for nothing?", hex);
	CheckStr("hmac RFC 4231 #2", hex, "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843");
}

TestSignature()
{
	// Request-signature vector shared with the site's LinkSignatureTest.
	new key[65], body[65], sig[65];
	Sha256HexString("flute_srv_000000000000000000000000000000000000000000000000", key);
	CheckStr("signature K", key, "cbe3cc46f0b79ea16de4264ea3ab137794211a5c110fe019f61da62e1bc91e6c");
	Sha256HexString("{}", body);
	FluteRequestSignature(key, "1790000000000", "POST", "/api/v1/link/sync", body, "0123456789abcdef0123456789abcdef", sig);
	CheckStr("signature", sig, "509dbb33cb45c3632c295cbc3d9aed2784d5184729aa4210a11be4aa8aa88a29");

	new keyId[33];
	FluteKeyId("flute_srv_000000000000000000000000000000000000000000000000", keyId);
	CheckStr("key id", keyId, "198d655d2b718c74ee009a316dccfb17");

	// PROTOCOL §1.5 vector.
	new answer[72], other[72];
	FluteAnswerSignature(key, "0123456789abcdef0123456789abcdef", 200, "{^"ok^":true,^"data^":{}}", answer);
	CheckStr("answer signature", answer, "sha256=62e84f9e7f19ab2ae80abdd78c0f2841f5f5571eedec5f5091028e4b16a20edd");
	FluteAnswerSignature(key, "0123456789abcdef0123456789abcdef", 401, "{^"ok^":true,^"data^":{}}", other);
	Check(!FluteSameString(answer, other), "answer signature covers the status");
	Check(FluteSameString(answer, "sha256=62e84f9e7f19ab2ae80abdd78c0f2841f5f5571eedec5f5091028e4b16a20edd"), "same string");
	Check(!FluteSameString(answer, "sha256=62e84f9e7f19ab2ae80abdd78c0f2841f5f5571eedec5f5091028e4b16a20ede"), "same string: one char off");
	Check(!FluteSameString(answer, "sha256="), "same string: prefix");

	// A signed body longer than AMXX's 16 KB native string buffer still has to parse.
	static long[20000];
	new pos = copy(long, charsmax(long), "{^"a^":^"");
	while (pos < 18000)
	{
		long[pos++] = 'x';
	}
	copy(long[pos], charsmax(long) - pos, "^",^"b^":7}");
	new EzJSON:parsed = FluteParseLong(long);
	Check(parsed != EzInvalid_JSON && ezjson_object_get_number(parsed, "b") == 7, "long body parses");
	if (parsed != EzInvalid_JSON)
	{
		ezjson_free(parsed);
	}
	new whole[65], edited[65];
	Sha256HexString(long, whole);
	long[FluteLength(long) - 1] = ']';
	Sha256HexString(long, edited);
	Check(!equal(whole, edited), "long body hash covers every byte");

	new a[24], b[24];
	FluteNextTimestamp(a, charsmax(a));
	FluteNextTimestamp(b, charsmax(b));
	Check(strlen(a) == 13 && strcmp(b, a) > 0, "timestamp ms, strictly increasing", b, a);
}

TestJson()
{
	// Strings travel through easy_http's JSON (parson): escaping must round-trip exactly.
	new const tricky[] = "q^"b\s/l^nt^tc^1 Привет";
	new EzJSON:obj = ezjson_init_object();
	ezjson_object_set_string(obj, "v", tricky);
	new text[256], back[128];
	ezjson_serial_to_string(obj, text, charsmax(text));
	ezjson_free(obj);
	new EzJSON:parsed = ezjson_parse(text);
	ezjson_object_get_string(parsed, "v", back, charsmax(back));
	ezjson_free(parsed);
	Check(bool:equal(back, tricky), "json escape round-trip", text, "");

	// Invalid UTF-8 (cp1251 name) would make parson drop the value; the sanitizer keeps it.
	new name[16];
	name[0] = 'A'; name[1] = 0xCF; name[2] = 0xF0; name[3] = 'B'; name[4] = 0;
	FluteSanitizeUtf8(name);
	CheckStr("utf-8 sanitize", name, "A??B");
	new EzJSON:o2 = ezjson_init_object();
	Check(ezjson_object_set_string(o2, "n", name), "sanitized string accepted by parson");
	ezjson_free(o2);

	new cut[16];
	copy(cut, charsmax(cut), "abПри");
	FluteTruncate(cut, 3);
	CheckStr("utf-8 truncate counts characters", cut, "abП");
	new utf[16];
	utf[0] = 'a'; utf[1] = 0xD0; utf[2] = 0;
	FluteUtf8Cut(utf, 2);
	CheckStr("utf-8 cut drops a partial character", utf, "a");
}

TestTime()
{
	CheckNum("iso Z", FluteParseIso8601("2026-09-23T12:00:00Z"), 1790164800);
	CheckNum("iso +00:00", FluteParseIso8601("2026-09-23T12:00:00+00:00"), 1790164800);
	CheckNum("iso +03:00", FluteParseIso8601("2026-09-23T15:00:00+03:00"), 1790164800);
	CheckNum("iso fraction", FluteParseIso8601("2026-09-23T12:00:00.123456+00:00"), 1790164800);
	CheckNum("iso leap day", FluteParseIso8601("2024-02-29T00:00:00Z"), 1709164800);
	CheckNum("iso garbage", FluteParseIso8601("tomorrow"), 0);
	CheckNum("iso past 2038 clamps", FluteParseIso8601("2099-01-01T00:00:00Z"), cellmax);

	CheckNum("duration 5i", FluteParseDurationToken("5i"), 300);
	CheckNum("duration 2h", FluteParseDurationToken("2h"), 7200);
	CheckNum("duration 1d", FluteParseDurationToken("1d"), 86400);
	CheckNum("duration 90", FluteParseDurationToken("90"), 90);
}

TestSteam()
{
	new out[FLUTE_MAX_STEAM], s64[24];
	Check(FluteNormalizeSteam("76561197960287930", out, charsmax(out)) && equal(out, "STEAM_0:0:11101"), "steam64 -> steam2", out, "STEAM_0:0:11101");
	Check(FluteNormalizeSteam("STEAM_1:0:11101", out, charsmax(out)) && equal(out, "STEAM_0:0:11101"), "STEAM_1 -> STEAM_0", out, "STEAM_0:0:11101");
	Check(FluteNormalizeSteam("[U:1:22202]", out, charsmax(out)) && equal(out, "STEAM_0:0:11101"), "[U:1:N]", out, "STEAM_0:0:11101");
	Check(FluteNormalizeSteam("steam:U:1:22203", out, charsmax(out)) && equal(out, "STEAM_0:1:11101"), "steam:U:1:N", out, "STEAM_0:1:11101");
	// Account id above 2^31 (does not fit a cell).
	Check(FluteNormalizeSteam("76561200107749377", out, charsmax(out)) && equal(out, "STEAM_0:1:1073741824"), "steam64 account > 2^31", out, "STEAM_0:1:1073741824");
	Check(FluteSteam2To64("STEAM_0:1:1073741824", s64, charsmax(s64)) && equal(s64, "76561200107749377"), "steam2 -> steam64", s64, "76561200107749377");
	Check(!FluteNormalizeSteam("STEAM_ID_LAN", out, charsmax(out)), "LAN rejected");
	Check(!FluteNormalizeSteam("VALVE_0:1:123", out, charsmax(out)), "VALVE rejected");
	Check(!FluteNormalizeSteam("STEAM_ID_PENDING", out, charsmax(out)), "PENDING rejected");

	new q[96];
	FluteIdentityQuery(FLUTE_ID_STEAM, "STEAM_0:1:123", q, charsmax(q));
	CheckStr("identity url-encoded", q, "steam%3ASTEAM_0%3A1%3A123");
	FluteIdentityQuery(FLUTE_ID_OFFLINE, "STEAM_0:1:12345", q, charsmax(q));
	CheckStr("steam_offline url-encoded", q, "steam_offline%3ASTEAM_0%3A1%3A12345");

	new EzJSON:identity = FluteIdentityJson(FLUTE_ID_OFFLINE, "VALVE_0:0:777"), text[96];
	ezjson_serial_to_string(identity, text, charsmax(text));
	ezjson_free(identity);
	CheckStr("steam_offline identity json", text, "{^"type^":^"steam_offline^",^"value^":^"VALVE_0:0:777^"}");

	new key[FLUTE_MAX_STEAM];
	FluteIdentityKey(FLUTE_ID_STEAM, "STEAM_0:1:5", key, charsmax(key));
	CheckStr("steam state key is the bare id", key, "STEAM_0:1:5");
	FluteIdentityKey(FLUTE_ID_OFFLINE, "STEAM_0:1:5", key, charsmax(key));
	CheckStr("steam_offline state key is typed", key, "steam_offline:STEAM_0:1:5");

	Check(FluteNormalizeOfflineId(" valve_0:1:777 ", out, charsmax(out)) && equal(out, "VALVE_0:1:777"), "offline id uppercased", out, "VALVE_0:1:777");
	Check(FluteNormalizeOfflineId("STEAM_1:0:007", out, charsmax(out)) && equal(out, "STEAM_1:0:007"), "offline id verbatim", out, "STEAM_1:0:007");
	Check(!FluteNormalizeOfflineId("STEAM_ID_LAN", out, charsmax(out)), "offline: LAN rejected");
	Check(!FluteNormalizeOfflineId("VALVE_ID_LAN", out, charsmax(out)), "offline: VALVE_ID_LAN rejected");
	Check(!FluteNormalizeOfflineId("STEAM_ID_PENDING", out, charsmax(out)), "offline: PENDING rejected");
	Check(!FluteNormalizeOfflineId("STEAM_6:0:1", out, charsmax(out)), "offline: universe 6 rejected");
	Check(!FluteNormalizeOfflineId("STEAM_0:2:1", out, charsmax(out)), "offline: Y=2 rejected");
	Check(!FluteNormalizeOfflineId("STEAM_0:1:", out, charsmax(out)), "offline: no account rejected");
	Check(!FluteNormalizeOfflineId("HLTV", out, charsmax(out)), "offline: HLTV rejected");

	TestClassify();
}

// authid, authtype (FLUTE_AUTH_UNKNOWN without ReUnion), ReUnion present, flute_trust_steam_ids -> type, value.
CheckClassify(const name[], const authid[], authtype, bool:reunion, bool:trust, const wantType[], const wantValue[])
{
	new type[16], value[FLUTE_MAX_STEAM], got[64], want[64];
	new bool:ok = FluteClassifyId(authid, authtype, reunion, trust, type, charsmax(type), value, charsmax(value));
	formatex(got, charsmax(got), "%s %s", ok ? type : "none", value);
	formatex(want, charsmax(want), "%s %s", wantType[0] ? wantType : "none", wantValue);
	Check(bool:equal(got, want), name, got, want);
}

TestClassify()
{
	// ReUnion: only CA_TYPE_STEAM is Steam; 1 = dproto, 3 = SteamEmu, 4 = RevEmu.
	CheckClassify("reunion steam", "STEAM_0:1:123", FLUTE_AUTH_STEAM, true, true, "steam", "STEAM_0:1:123");
	CheckClassify("reunion steam, trust off", "STEAM_1:1:123", FLUTE_AUTH_STEAM, true, false, "steam", "STEAM_0:1:123");
	CheckClassify("reunion emulator STEAM_", "STEAM_0:1:123", 3, true, true, "steam_offline", "STEAM_0:1:123");
	CheckClassify("reunion dproto VALVE_", "valve_0:0:777", 1, true, true, "steam_offline", "VALVE_0:0:777");
	CheckClassify("reunion revemu verbatim", "STEAM_1:0:0042", 4, true, true, "steam_offline", "STEAM_1:0:0042");
	CheckClassify("reunion hltv", "HLTV", FLUTE_AUTH_HLTV, true, true, "", "");
	CheckClassify("reunion hltv with an id", "STEAM_0:1:123", FLUTE_AUTH_HLTV, true, true, "", "");
	CheckClassify("reunion steam pending", "STEAM_ID_PENDING", FLUTE_AUTH_STEAM, true, true, "", "");
	CheckClassify("reunion emulator lan", "STEAM_ID_LAN", 3, true, true, "", "");
	CheckClassify("reunion emulator VALVE_ID_LAN", "VALVE_ID_LAN", 1, true, true, "", "");
	// No ReUnion: the cvar decides.
	CheckClassify("trusted STEAM_", "STEAM_1:0:11101", FLUTE_AUTH_UNKNOWN, false, true, "steam", "STEAM_0:0:11101");
	CheckClassify("trusted VALVE_ dropped", "VALVE_0:1:2", FLUTE_AUTH_UNKNOWN, false, true, "", "");
	CheckClassify("untrusted STEAM_", "STEAM_1:0:11101", FLUTE_AUTH_UNKNOWN, false, false, "steam_offline", "STEAM_1:0:11101");
	CheckClassify("untrusted VALVE_", "VALVE_0:1:2", FLUTE_AUTH_UNKNOWN, false, false, "steam_offline", "VALVE_0:1:2");
	CheckClassify("untrusted lan", "STEAM_ID_LAN", FLUTE_AUTH_UNKNOWN, false, false, "", "");
	CheckClassify("bot", "BOT", FLUTE_AUTH_UNKNOWN, false, true, "", "");
}

TestStorage()
{
	// A command as the site sends it: dot-notation reads used by commands.inc.
	new EzJSON:cmd = ezjson_parse("{^"id^":18,^"claim_token^":^"4c^",^"kind^":^"action^",^"player^":{^"identity^":{^"type^":^"steam^",^"value^":^"76561197960287930^"},^"name^":^"P^"},^"require_online^":true,^"expires_at^":null}");
	new value[64], steam[FLUTE_MAX_STEAM];
	ezjson_object_get_string(cmd, "player.identity.value", value, charsmax(value), true);
	FluteNormalizeSteam(value, steam, charsmax(steam));
	CheckStr("command player identity (dot notation)", steam, "STEAM_0:0:11101");
	Check(ezjson_object_get_bool(cmd, "require_online"), "command require_online");
	ezjson_object_get_string(cmd, "expires_at", value, charsmax(value));
	CheckNum("expires_at null -> no expiry", FluteParseIso8601(value), 0);

	// State file round-trip through the same natives and paths state.inc uses.
	new EzJSON:root = ezjson_init_object();
	new EzJSON:list = ezjson_init_array();
	new EzJSON:item = ezjson_init_object();
	ezjson_object_set_value(item, "cmd", cmd);
	ezjson_array_append_value(list, item);
	ezjson_free(item);
	ezjson_object_set_value(root, "deferred", list);
	ezjson_free(list);
	ezjson_free(cmd);

	new dir[96], path[128], tmp[140];
	get_datadir(dir, charsmax(dir));
	formatex(path, charsmax(path), "%s/flute_selftest_state.json", dir);
	formatex(tmp, charsmax(tmp), "%s.tmp", path);
	delete_file(path);
	Check(ezjson_serial_to_file(root, tmp), "state write (tmp)");
	ezjson_free(root);
	Check(bool:rename_file(tmp, path, 1) && file_exists(path), "state atomic rename");

	new EzJSON:back = ezjson_parse(path, true);
	Check(back != EzInvalid_JSON, "state read back");
	if (back != EzInvalid_JSON)
	{
		new EzJSON:deferred = ezjson_object_get_value(back, "deferred");
		CheckNum("state: find by cmd.id", FluteArrayFindNumber(deferred, "cmd.id", 18), 0);
		CheckNum("state: missing id", FluteArrayFindNumber(deferred, "cmd.id", 19), -1);
		ezjson_free(deferred);
		ezjson_free(back);
	}
	delete_file(path);
}

TestHelpers()
{
	new rule[64];
	new const list[] = "quit,exec,rcon,flute_";
	Check(!FluteCommandBlocked("amx_addban STEAM_0:1:2 0 x", list, rule, charsmax(rule)), "raw allowed");
	Check(FluteCommandBlocked("say hi; quit", list, rule, charsmax(rule)), "raw ';' refused");
	Check(FluteCommandBlocked("  EXEC server.cfg", list, rule, charsmax(rule)), "raw blacklist case-insensitive");
	Check(FluteCommandBlocked("rcon_password x", list, rule, charsmax(rule)), "raw blacklist prefix");
	Check(FluteCommandBlocked("flute_allow_raw 1", list, rule, charsmax(rule)), "raw own cvars refused");
	Check(FluteCommandBlocked("say hi^nquit", list, rule, charsmax(rule)), "raw line break refused");
	Check(FluteCommandBlocked("rcon_password^x0B;foo", "quit", rule, charsmax(rule)), "raw vertical tab refused");
	Check(FluteCommandBlocked("quit^r", "exec", rule, charsmax(rule)), "raw trailing carriage return refused");
	Check(FluteCommandBlocked("say hi^x7F;", "exec", rule, charsmax(rule)), "raw DEL refused");
	Check(FluteCommandBlocked("say hi^rquit", list, rule, charsmax(rule)), "raw carriage return refused");
	Check(FluteCommandBlocked("^texec server.cfg", list, rule, charsmax(rule)), "raw tab refused");
	Check(FluteCommandBlocked("^"exec^" server.cfg", list, rule, charsmax(rule)), "raw quoted first word");
	Check(FluteCommandBlocked("  ^" EXEC ^" server.cfg", list, rule, charsmax(rule)), "raw quoted first word with spaces");
	Check(FluteCommandBlocked("^"^" quit", list, rule, charsmax(rule)), "raw empty quoted first word");
	Check(FluteCommandBlocked("say ^"a;b^"", list, rule, charsmax(rule)), "raw ';' inside quotes refused");
	Check(FluteCommandBlocked("say hi", "x,,say", rule, charsmax(rule)), "raw list with an empty entry");
	Check(!FluteCommandBlocked("say hi", "x,,", rule, charsmax(rule)), "raw list with trailing commas");
	new nbsp[24];
	nbsp[0] = 0xC2;
	nbsp[1] = 0xA0;
	copy(nbsp[2], charsmax(nbsp) - 2, "exec server.cfg");
	Check(FluteCommandBlocked(nbsp, list, rule, charsmax(rule)), "raw non-ASCII refused");
	Check(FluteCommandBlocked("amx_rcon quit", FLUTE_RAW_ALWAYS_BLOCKED, rule, charsmax(rule)), "raw amx_rcon built in");
	Check(FluteCommandBlocked("bind f1 quit", FLUTE_RAW_ALWAYS_BLOCKED, rule, charsmax(rule)), "raw bind built in");
	Check(FluteCommandBlocked("sv_cheats 1", FLUTE_RAW_ALWAYS_BLOCKED, rule, charsmax(rule)), "raw sv_cheats built in");
	Check(FluteCommandBlocked("execifexists x.cfg", FLUTE_RAW_ALWAYS_BLOCKED, rule, charsmax(rule)), "raw exec* built in");
	Check(FluteCommandBlocked("meta load x.so", FLUTE_RAW_ALWAYS_BLOCKED, rule, charsmax(rule)), "raw meta built in");
	Check(FluteCommandBlocked("amxx load x.amxx", FLUTE_RAW_ALWAYS_BLOCKED, rule, charsmax(rule)), "raw amxx built in");
	Check(FluteCommandBlocked("amx_cvar rcon_password x", FLUTE_RAW_ALWAYS_BLOCKED, rule, charsmax(rule)), "raw amx_cvar built in");
	Check(FluteCommandBlocked("Rcon_Password x", FLUTE_RAW_ALWAYS_BLOCKED, rule, charsmax(rule)), "raw rcon_password built in");
	Check(FluteCommandBlocked("amx_execall kill", FLUTE_RAW_ALWAYS_BLOCKED, rule, charsmax(rule)), "raw amx_execall built in");
	Check(FluteCommandBlocked("motdfile server.cfg", FLUTE_RAW_ALWAYS_BLOCKED, rule, charsmax(rule)), "raw motdfile built in");
	Check(FluteCommandBlocked("localinfo amxx_plugins x", FLUTE_RAW_ALWAYS_BLOCKED, rule, charsmax(rule)), "raw localinfo built in");
	Check(FluteCommandBlocked("servercfgfile x.cfg", FLUTE_RAW_ALWAYS_BLOCKED, rule, charsmax(rule)), "raw servercfgfile built in");
	Check(!FluteCommandBlocked("amx_ban #3 10 ^"cheat^"", FLUTE_RAW_ALWAYS_BLOCKED, rule, charsmax(rule)), "raw amx_ban allowed");
	Check(!FluteCommandBlocked("changelevel de_dust2", FLUTE_RAW_ALWAYS_BLOCKED, rule, charsmax(rule)), "raw changelevel allowed");

	Check(!FluteGrantForbidden("VIP", read_flags("t"), read_flags("lh"), "root,rcon,owner,superadmin"), "group.add: vip granted");
	Check(FluteGrantForbidden("Head", read_flags("abcl"), read_flags("lh"), "root,rcon,owner,superadmin"), "group.add: rcon flag refused");
	Check(FluteGrantForbidden("ROOT", 0, read_flags("lh"), "root,rcon,owner,superadmin"), "group.add: root name refused");
	Check(!FluteGrantForbidden("Head", read_flags("abcl"), 0, ""), "group.add: allowed when the owner clears both lists");
	new problem[128];
	Check(FluteUrlAllowed("https://example.com", false, problem, charsmax(problem)), "url https");
	Check(!FluteUrlAllowed("http://example.com", false, problem, charsmax(problem)), "url http refused by default");
	Check(FluteUrlAllowed("HTTP://127.0.0.1:8088", true, problem, charsmax(problem)), "url http with flute_allow_http");
	Check(!FluteUrlAllowed("ftp://example.com", true, problem, charsmax(problem)), "url other scheme refused");
	Check(!FluteUrlAllowed("https://exa mple.com", false, problem, charsmax(problem)), "url with a space refused");
	Check(!FluteUrlAllowed("https://example.com^"x", false, problem, charsmax(problem)), "url with a quote refused");

	new out[256];
	FluteRenderTemplate("amx_addban '{steam2}' {minutes} '{reason}'", out, charsmax(out), 0, "STEAM_0:1:2", "", "bad^"; quit", 90);
	CheckStr("template quotes + sanitize + minutes round up", out, "amx_addban ^"STEAM_0:1:2^" 2 ^"bad quit^"");
	FluteRenderTemplate("ban '{steam2}' '{admin}' '{ref}'", out, charsmax(out), 0, "STEAM_0:1:2", "", "", 0, "", "", "", "Mod; quit", "b-17");
	CheckStr("template admin + ref", out, "ban ^"STEAM_0:1:2^" ^"Mod quit^" ^"b-17^"");
	FluteRenderTemplate("amx_ban #1 {minutes} '{reason}'", out, charsmax(out), 0, "", "", "x^"^nquit^r^n^"y^x7F;", 60);
	CheckStr("template reason: line breaks, quotes and DEL cut", out, "amx_ban #1 1 ^"xquity^"");
	FluteRenderTemplate("amx_ban #{userid} {minutes} '{reason}' {steamid}", out, charsmax(out), 0, "STEAM_0:1:2", "{steamid}", "{name}{reason}", 60);
	CheckStr("template: placeholders inside values are not expanded", out, "amx_ban #0 1 ^"namereason^" STEAM_0:1:2");
	FluteRenderTemplate("kick '{name}'", out, charsmax(out), 0, "STEAM_0:1:2", "{steamid}");
	CheckStr("template: a player named {steamid}", out, "kick ^"steamid^"");
	new longReason[300];
	for (new i = 0; i < 200; i++)
	{
		longReason[i] = 'r';
	}
	FluteRenderTemplate("{reason}", out, charsmax(out), 0, "", "", longReason);
	CheckNum("template reason capped at 128", strlen(out), 128);
	FluteRenderTemplate("{name}|{admin}", out, charsmax(out), 0, "", longReason, "", 0, "", "", "", longReason);
	CheckNum("template name and admin capped at 64", strlen(out), 129);
	FluteRenderTemplate("ban '{admin}' '{ref}'", out, charsmax(out));
	CheckStr("template admin + ref defaults", out, "ban ^"Flute^" ^"^"");
}

TestMenuText()
{
	new text[1024], nav[3][32] = { "Back", "Next", "Exit" };
	new labels[3][32] = { "VIP", "Skins", "Knife" }, sides[3][32] = { "\R\y[150 ₽]", "\R\d»", "" };
	new bool:offs[3] = { false, false, true };
	new keys = FluteMenuText(text, charsmax(text), "Shop", "\R\d1/2", "\wBalance: 150^n", labels, sides, offs, 3, nav, false, true);
	CheckStr("menu layout", text, "\yShop\R\d1/2^n^n\wBalance: 150^n\r1. \wVIP\R\y[150 ₽]^n\r2. \wSkins\R\d»^n\d3. Knife^n^n\d8. Back^n\r9. \wNext^n\r0. \wExit^n");
	FluteMenuText(text, charsmax(text), "Shop", "", "", labels, sides, offs, 3, nav, false, true, "Sold out");
	Check(contain(text, "\yShop^n\dSold out^n^n\r1. ") == 0, "menu reasons line under the title");

	new note[64];
	FluteAddUnique(note, charsmax(note), "Нужен VIP", " | ");
	FluteAddUnique(note, charsmax(note), "", " | ");
	FluteAddUnique(note, charsmax(note), "Нужен", " | ");
	FluteAddUnique(note, charsmax(note), "Нужен VIP", " | ");
	FluteAddUnique(note, charsmax(note), "Мало денег", " | ");
	CheckStr("menu reasons: each once", note, "Нужен VIP | Нужен | Мало денег");
	CheckNum("menu keys: enabled rows, next, exit", keys, MENU_KEY_1 | MENU_KEY_2 | MENU_KEY_9 | MENU_KEY_0);

	new long[7][129], wide[7][32], info[512];
	for (new i = 0; i < 7; i++)
	{
		copy(long[i], charsmax(long[]), "Очень длинное название товара 123");
		copy(wide[i], charsmax(wide[]), "\R\y[1500 ₽]");
	}
	for (new i = 0; i < 4; i++)
	{
		add(info, charsmax(info), "\wСтрока описания магазина, ровно сорок^n");
	}
	new bool:none[7];
	FluteMenuText(text, charsmax(text), "Магазин привилегий", "\R\d1/3", info, long, wide, none, 7, nav, true, true);
	Check(strlen(text) <= FLUTE_MENU_BYTES, "menu fits the client buffer");
	Check(contain(text, "\r7. \w") != -1 && contain(text, "\r0. \wExit^n") != -1, "menu keeps every row and exit when cut");

	new title[] = "Очень длинный заголовок страницы", empty[7][1], navRu[3][32] = { "Назад", "Далее", "Выход" };
	new worstNote[FLUTE_MENU_NOTE_LEN * 2 + 1];
	for (new i = 0; i < 7; i++)
	{
		none[i] = true;
	}
	for (new i = 0; i < FLUTE_MENU_NOTE_LEN; i++)
	{
		add(worstNote, charsmax(worstNote), "Ж");
	}
	FluteMenuText(text, charsmax(text), title, "\R\d9/9", info, long, empty, none, 7, navRu, true, true, worstNote);
	Check(strlen(text) <= FLUTE_MENU_BYTES, "worst-case menu fits the client buffer");
	Check(contain(text, "\d7. ") != -1 && contain(text, "\r0. \wВыход^n") != -1, "worst-case menu keeps every row and exit");
}

TestStats()
{
	new counters[FluteStat_Count], words, text[512];
	FluteStatAdd(counters, FluteStat_Shots, 3);
	FluteStatAdd(counters, FluteStat_Shots, 38);
	FluteStatAdd(counters, FluteStat_Hits, 12);
	FluteStatAdd(counters, FluteStat_Damage, 356);
	FluteStatAdd(counters, FluteStat_BombsPlanted, 0);
	FluteStatAdd(counters, FluteStat_Suicides, -2);
	CheckNum("stats add up", counters[FluteStat_Shots], 41);

	new EzJSON:data = FluteStatsData(counters, words);
	ezjson_serial_to_string(data, text, charsmax(text));
	ezjson_free(data);
	CheckStr("stats: only the counters that moved", text, "{^"counters^":{^"shots^":41,^"hits^":12,^"damage^":356}}");
	CheckNum("stats: words", words, 3);
	data = FluteStatsData(counters, words);
	ezjson_free(data);
	CheckNum("stats: a take resets, nothing left to send", words, 0);

	counters[FluteStat_Damage] = FLUTE_STAT_MAX - 5;
	FluteStatAdd(counters, FluteStat_Damage, 10);
	CheckNum("stats: capped below a billion", counters[FluteStat_Damage], FLUTE_STAT_MAX);
	FluteStatAdd(counters, FluteStat_Damage, cellmax);
	CheckNum("stats: cap holds against overflow", counters[FluteStat_Damage], FLUTE_STAT_MAX);
	counters[FluteStat_Damage] = 0;

	new id[65], other[65];
	FluteStatsEventId("6553f1a0beef", 14, "STEAM_0:1:12345", id, charsmax(id));
	CheckStr("stats id", id, "s-6553f1a0beef-14-STEAM_0:1:12345");
	FluteStatsEventId("6553f1a0beef", 15, "STEAM_0:1:12345", other, charsmax(other));
	Check(!equal(id, other), "stats id: the next span of the same player differs", other, id);
	new authid[FLUTE_MAX_STEAM];
	for (new i = 0; i < charsmax(authid); i++)
	{
		authid[i] = 'A';
	}
	FluteStatsEventId("6553f1a0beef", 99999, authid, other, charsmax(other));
	Check(strlen(other) <= 64, "stats id: longest authid still within the site's 64", other, "");

	FluteStatAdd(counters, FluteStat_BombsPlanted, 1);
	FluteStatAdd(counters, FluteStat_Teamkills, 1);
	new EzJSON:event = FluteEventJson("player.stats", id, 1790000000, "steam", "STEAM_0:1:12345", "Player",
		FluteStatsData(counters, words));
	ezjson_serial_to_string(event, text, charsmax(text));
	ezjson_free(event);
	CheckStr("player.stats event", text, "{^"type^":^"player.stats^",^"id^":^"s-6553f1a0beef-14-STEAM_0:1:12345^",^"at^":1790000000,^"identity^":{^"type^":^"steam^",^"value^":^"STEAM_0:1:12345^"},^"name^":^"Player^",^"data^":{^"counters^":{^"bombs_planted^":1,^"teamkills^":1}}}");

	event = FluteEventJson("player.death", "6553f1a0beef-7", 1790000000, "steam", "STEAM_0:1:12345", "Victim",
		FluteDeathData("ak47", true, "Killer", "steam", "STEAM_0:0:777", true));
	ezjson_serial_to_string(event, text, charsmax(text));
	ezjson_free(event);
	CheckStr("player.death with first_blood", text, "{^"type^":^"player.death^",^"id^":^"6553f1a0beef-7^",^"at^":1790000000,^"identity^":{^"type^":^"steam^",^"value^":^"STEAM_0:1:12345^"},^"name^":^"Victim^",^"data^":{^"weapon^":^"ak47^",^"headshot^":true,^"attacker_name^":^"Killer^",^"attacker^":{^"type^":^"steam^",^"value^":^"STEAM_0:0:777^"},^"tags^":[^"first_blood^"]}}");

	data = FluteDeathData("world", false, "", "", "", false);
	ezjson_serial_to_string(data, text, charsmax(text));
	ezjson_free(data);
	CheckStr("player.death without a killer: no tags, no attacker", text, "{^"weapon^":^"world^",^"headshot^":false}");
}

TestMatch()
{
	new text[512], iso[24];
	FluteFormatIso8601(1790000000, iso, charsmax(iso));
	CheckStr("iso-8601 UTC", iso, "2026-09-21T14:13:20Z");
	FluteFormatIso8601(951782400, iso, charsmax(iso));
	CheckStr("iso-8601 leap day", iso, "2000-02-29T00:00:00Z");
	CheckNum("iso-8601 round trip", FluteParseIso8601(iso), 951782400);

	CheckNum("round: before the first round start", FluteMatchRound(0, 0, false), 0);
	CheckNum("round: first round", FluteMatchRound(0, 0, true), 1);
	CheckNum("round: after a CT win, as the demo numbers it", FluteMatchRound(0, 1, false), 1);
	CheckNum("round: the next one", FluteMatchRound(0, 1, true), 2);
	CheckNum("round: after mp_restartgame", FluteMatchRound(0, 0, true), 1);

	new EzJSON:match = FluteMatchData("c1f0c1f0c1f0c1f0", "de_dust2", 1790000000, 14, 5, 8);
	ezjson_serial_to_string(match, text, charsmax(text));
	ezjson_free(match);
	CheckStr("sync match block", text, "{^"id^":^"c1f0c1f0c1f0c1f0^",^"map^":^"de_dust2^",^"started_at^":^"2026-09-21T14:13:20Z^",^"round^":14,^"teams^":[{^"key^":^"ct^",^"name^":^"Counter-Terrorists^",^"score^":8},{^"key^":^"t^",^"name^":^"Terrorists^",^"score^":5}]}");
	match = FluteMatchData("c1f0c1f0c1f0c1f0", "de_dust2", 1790000000, 0, 0, 0);
	Check(!ezjson_object_has_value(match, "round"), "sync match: no round before the first one");
	ezjson_free(match);
}

TestReport()
{
	static at[FLUTE_REPORT_LOG], by[FLUTE_REPORT_LOG][FLUTE_REPORT_KEY], on[FLUTE_REPORT_LOG][FLUTE_REPORT_KEY];
	new next, bool:same, t0 = 1790000000;
	CheckNum("report: first one allowed", FluteReportWait(at, by, on, FLUTE_REPORT_LOG, "neo", "smith", t0, 300, 3, 600, same), 0);
	FluteReportRecord(at, by, on, FLUTE_REPORT_LOG, next, "neo", "smith", t0);
	CheckNum("report: same target within 5 min waits", FluteReportWait(at, by, on, FLUTE_REPORT_LOG, "neo", "smith", t0 + 299, 300, 3, 600, same), 1);
	Check(same, "report: the same-target limit answered");
	CheckNum("report: another target allowed", FluteReportWait(at, by, on, FLUTE_REPORT_LOG, "neo", "a", t0 + 299, 300, 3, 600, same), 0);
	FluteReportRecord(at, by, on, FLUTE_REPORT_LOG, next, "neo", "a", t0 + 299);
	FluteReportRecord(at, by, on, FLUTE_REPORT_LOG, next, "neo", "b", t0 + 299);
	CheckNum("report: the fourth in 10 min waits for the first to leave", FluteReportWait(at, by, on, FLUTE_REPORT_LOG, "neo", "c", t0 + 299, 300, 3, 600, same), 301);
	Check(!same, "report: the window limit answered");
	CheckNum("report: no target = window only", FluteReportWait(at, by, on, FLUTE_REPORT_LOG, "neo", "", t0 + 299, 300, 3, 600, same), 301);
	CheckNum("report: limits are per reporter", FluteReportWait(at, by, on, FLUTE_REPORT_LOG, "smith", "c", t0 + 299, 300, 3, 600, same), 0);
	CheckNum("report: the first left the window", FluteReportWait(at, by, on, FLUTE_REPORT_LOG, "neo", "smith", t0 + 600, 300, 3, 600, same), 0);

	static chatAt[FLUTE_CHAT_LINES], chatText[FLUTE_CHAT_LINES][FLUTE_CHAT_TEXT], bool:chatTeam[FLUTE_CHAT_LINES];
	new count, head, line[32], text[1024];
	for (new i = 1; i <= 12; i++)
	{
		formatex(line, charsmax(line), "line %d", i);
		FluteChatPush(chatAt, chatText, chatTeam, count, head, t0 + i, line, i == 12);
	}
	new EzJSON:chat = FluteRecentChatJson(chatAt, chatText, chatTeam, count, head, t0 + 12, FLUTE_CHAT_SECONDS);
	CheckNum("chat ring keeps the last 10", ezjson_array_get_count(chat), 10);
	new EzJSON:first = ezjson_array_get_value(chat, 0);
	ezjson_object_get_string(first, "text", text, charsmax(text));
	ezjson_free(first);
	CheckStr("chat ring: oldest first", text, "line 3");
	ezjson_free(chat);
	chat = FluteRecentChatJson(chatAt, chatText, chatTeam, count, head, t0 + 11 + FLUTE_CHAT_SECONDS, FLUTE_CHAT_SECONDS);
	ezjson_serial_to_string(chat, text, charsmax(text));
	ezjson_free(chat);
	CheckStr("chat ring: older than 5 min dropped", text, "[{^"at^":^"2026-09-21T14:13:32Z^",^"text^":^"line 12^",^"team^":true}]");

	static long[300];
	for (new i = 0; i + 1 < charsmax(long); i += 2)
	{
		long[i] = 0xD0;
		long[i + 1] = 0x96;
	}
	FluteChatPush(chatAt, chatText, chatTeam, count, head, t0, long, false);
	new last = (head + FLUTE_CHAT_LINES - 1) % FLUTE_CHAT_LINES;
	Check(strlen(chatText[last]) == FLUTE_CHAT_TEXT - 2, "chat ring: a long Cyrillic line is cut on a character boundary");

	count = 0;
	head = 0;
	FluteChatPush(chatAt, chatText, chatTeam, count, head, t0, "ez", false);
	chat = FluteRecentChatJson(chatAt, chatText, chatTeam, count, head, t0, FLUTE_CHAT_SECONDS);
	new EzJSON:data = FluteReportData("steam_offline", "VALVE_0:1:777", "Suspect", "cheat", "de_dust2", "c1f0c1f0c1f0c1f0", 14, 21, 4, chat);
	new EzJSON:event = FluteEventJson("chat.report", "6553f1a0beef-9", t0, "steam", "STEAM_0:1:12345", "Reporter", data);
	ezjson_serial_to_string(event, text, charsmax(text));
	ezjson_free(event);
	CheckStr("chat.report event", text, "{^"type^":^"chat.report^",^"id^":^"6553f1a0beef-9^",^"at^":1790000000,^"identity^":{^"type^":^"steam^",^"value^":^"STEAM_0:1:12345^"},^"name^":^"Reporter^",^"data^":{^"target^":{^"type^":^"steam_offline^",^"value^":^"VALVE_0:1:777^"},^"target_name^":^"Suspect^",^"reason^":^"cheat^",^"map^":^"de_dust2^",^"match_id^":^"c1f0c1f0c1f0c1f0^",^"round^":14,^"target_stats^":{^"kills^":21,^"deaths^":4},^"recent_chat^":[{^"at^":^"2026-09-21T14:13:20Z^",^"text^":^"ez^",^"team^":false}]}}");

	chat = ezjson_init_array();
	data = FluteReportData("steam", "STEAM_0:0:1", "X", "", "", "", 0, 0, 0, chat);
	Check(!ezjson_object_has_value(data, "match_id") && !ezjson_object_has_value(data, "round") && !ezjson_object_has_value(data, "tick"),
		"chat.report without a match: no match_id, round or tick");
	ezjson_free(data);
}
