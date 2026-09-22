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

new g_pass;
new g_fail;

// Plugin globals the helpers under test do not touch.
#pragma unused g_bootTime, g_events, g_eventsFlushCount, g_eventsFlushInFlight, g_failures, g_forwardAccessLoaded
#pragma unused g_forwardBlockAction, g_forwardCommsChanged, g_forwardReady, g_groupCount, g_groupFlags, g_groupName
#pragma unused g_lastError, g_lastSyncAt, g_menuConfirmValue, g_menuPage, g_menuPendingOpen, g_menuRoot, g_menuVersion
#pragma unused g_nextSyncAt, g_ready, g_serverId, g_syncInFlight, g_menuEnabled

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
	// PROTOCOL §1.2 vector (pinned by the site's LinkSignatureTest).
	new key[65], body[65], sig[65], message[256];
	Sha256HexString("flute_srv_000000000000000000000000000000000000000000000000", key);
	CheckStr("signature K", key, "cbe3cc46f0b79ea16de4264ea3ab137794211a5c110fe019f61da62e1bc91e6c");
	Sha256HexString("{}", body);
	formatex(message, charsmax(message), "%s^n%s^n%s^n%s", "1790000000000", "POST", "/api/v1/link/sync", body);
	HmacSha256HexString(key, message, sig);
	CheckStr("signature", sig, "51b684174529a76735186c9f2ce1f21dd5975cd2223f64b89a1ad903155611eb");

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
	FluteIdentityQuery("STEAM_0:1:123", q, charsmax(q));
	CheckStr("identity url-encoded", q, "steam%3ASTEAM_0%3A1%3A123");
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

	new out[256];
	FluteRenderTemplate("amx_addban '{steam2}' {minutes} '{reason}'", out, charsmax(out), 0, "STEAM_0:1:2", "", "bad^"; quit", 90);
	CheckStr("template quotes + sanitize + minutes round up", out, "amx_addban ^"STEAM_0:1:2^" 2 ^"bad quit^"");
}
