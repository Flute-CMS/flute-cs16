// FluteCS16Demos self-test: the pure helpers the recorder and uploader depend on (chunk math, retry schedule,
// JSON escaping incl. UTF-8, form encoding, recovery file rules, SteamID64, HLTV rcon packets).
// Install next to the plugin, run `demos_selftest` in the server console (it also runs once on load).
// Prints PASS/FAIL per check and "ALL PASSED" / "N FAILED".
// When addons/amxmodx/data/demos_selftest_hltv.txt holds "<ip:port> <adminpassword>" it also drives a real
// HLTV proxy over rcon (stoprecording / record / stoprecording / wrong password).

#include <amxmodx>
#include <amxmisc>
#include <sockets>
#include <easy_http>

#define DEMOS_SELFTEST
new g_Site[8];
#include "sha256.inc"
#include "../flute_demos/pure.inc"
#include "../flute_demos/hltv.inc"
#include "../flute_demos/link.inc"

new g_pass;
new g_fail;

public plugin_init()
{
	register_plugin("FluteCS16Demos selftest", "1.0.0", "FlamesONE");
	register_srvcmd("demos_selftest", "CmdSelftest");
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
		server_print("[demos_selftest] PASS %s", name);
	}
	else
	{
		g_fail++;
		server_print("[demos_selftest] FAIL %s: got '%s' want '%s'", name, got, want);
	}
}

CheckStr(const name[], const got[], const want[])
{
	Check(bool:equal(got, want), name, got, want);
}

CheckInt(const name[], got, want)
{
	new g[16], w[16];
	num_to_str(got, g, charsmax(g));
	num_to_str(want, w, charsmax(w));
	Check(got == want, name, g, w);
}

RunAll()
{
	g_pass = 0;
	g_fail = 0;
	TestChunks();
	TestRetrySchedule();
	TestJson();
	TestUrlEncode();
	TestRecovery();
	TestSteam();
	TestRcon();
	TestLink();
	TestLiveHltv();
	if (g_fail == 0)
	{
		server_print("[demos_selftest] ALL PASSED (%d checks)", g_pass);
	}
	else
	{
		server_print("[demos_selftest] %d FAILED, %d passed", g_fail, g_pass);
	}
}

TestChunks()
{
	CheckInt("chunks 0 bytes", DemosChunkCount(0), 0);
	CheckInt("chunks 1 byte", DemosChunkCount(1), 1);
	CheckInt("chunks exactly 2 MiB", DemosChunkCount(DEMOS_CHUNK_SIZE), 1);
	CheckInt("chunks 2 MiB + 1", DemosChunkCount(DEMOS_CHUNK_SIZE + 1), 2);
	CheckInt("chunks 80 MiB", DemosChunkCount(80 * 1024 * 1024), 40);
	CheckInt("chunk len first", DemosChunkLength(DEMOS_CHUNK_SIZE + 10, 0), DEMOS_CHUNK_SIZE);
	CheckInt("chunk len tail", DemosChunkLength(DEMOS_CHUNK_SIZE + 10, 1), 10);
	CheckInt("chunk len past end", DemosChunkLength(DEMOS_CHUNK_SIZE + 10, 2), 0);
}

TestRetrySchedule()
{
	new stage = STAGE_CHUNK, chunk = 7, retries = 0;
	new const want[] = { 2, 5, 15, 30, 60, 120, 2, 5 };
	for (new i = 0; i < sizeof(want); i++)
	{
		CheckInt("backoff step", DemosOnTransientFailure(stage, chunk, retries), want[i]);
	}
	CheckInt("chunk stage keeps its chunk after park", chunk, 7);
	CheckInt("chunk stage stays chunk", stage, STAGE_CHUNK);

	stage = STAGE_COMPLETE;
	chunk = 40;
	retries = 0;
	for (new i = 0; i < DEMOS_MAX_RETRIES; i++)
	{
		DemosOnTransientFailure(stage, chunk, retries);
	}
	CheckInt("complete park delay", DemosOnTransientFailure(stage, chunk, retries), DEMOS_RETRY_PARK_SEC);
	CheckInt("parked complete restarts from init", stage, STAGE_INIT);
	CheckInt("parked complete resets chunk", chunk, 0);

	Check(DemosIsTransientStatus(0), "transient network");
	Check(DemosIsTransientStatus(503), "transient 503");
	Check(!DemosIsTransientStatus(401), "terminal 401");
	Check(DemosIsSuccessStatus(204), "success 204");
	Check(!DemosIsSuccessStatus(301), "not success 301");
}

TestJson()
{
	new out[256];
	DemosJsonEscape("plain", out, charsmax(out));
	CheckStr("json plain", out, "plain");
	DemosJsonEscape("say ^"hi^" \ bye", out, charsmax(out));
	CheckStr("json quotes/backslash", out, "say \^"hi\^" \\ bye");
	DemosJsonEscape("a^nb^tc", out, charsmax(out));
	CheckStr("json control chars", out, "a\u000ab\u0009c");
	DemosJsonEscape("Привет 👾 ez", out, charsmax(out));
	CheckStr("json utf8 passthrough", out, "Привет 👾 ez");

	// lone continuation, cp1251 bytes, truncated 3-byte sequence, overlong '/', UTF-16 surrogate
	new bad[] = { 'a', 0x80, 'b', 0xCF, 0xF0, 'c', 0xE2, 0x82, 'd', 0xC0, 0xAF, 'e', 0xED, 0xA0, 0x80, 'f', 0 };
	DemosJsonEscape(bad, out, charsmax(out));
	CheckStr("json invalid utf8 stripped", out, "abcdef");

	new small[4];
	CheckInt("json cut len", DemosJsonEscape("яя", small, charsmax(small)), 2);
	CheckStr("json cut value", small, "я");
	new tiny[3];
	DemosJsonEscape("^"x", tiny, charsmax(tiny));
	CheckStr("json no half escape", tiny, "\^"");

	DemosJsonQuote("de_dust2", out, charsmax(out));
	CheckStr("json quote", out, "^"de_dust2^"");
}

TestUrlEncode()
{
	new input[] = "{^"map^":^"de_dust2^",^"n^":^"Привет & co^"}";
	new out[256];
	new len = DemosUrlEncodeBytes(input, strlen(input), out, charsmax(out));
	out[len] = 0;
	CheckStr("urlencode json", out, "%7B%22map%22%3A%22de_dust2%22%2C%22n%22%3A%22%D0%9F%D1%80%D0%B8%D0%B2%D0%B5%D1%82%20%26%20co%22%7D");
	new neg[3];
	neg[0] = -48; // sign-extended 0xD0 as fread_blocks may return it
	neg[1] = 'a';
	len = DemosUrlEncodeBytes(neg, 2, out, charsmax(out));
	out[len] = 0;
	CheckStr("urlencode signed byte", out, "%D0a");
}

TestRecovery()
{
	new uuid[24];
	Check(DemosParseUuidFile("1729012345000001.dem", ".dem", uuid, charsmax(uuid)), "parse dem");
	CheckStr("parse dem uuid", uuid, "1729012345000001");
	Check(!DemosParseUuidFile("1729012345000001.json.tmp", ".json", uuid, charsmax(uuid)), "reject tmp");
	Check(!DemosParseUuidFile("match.dem", ".dem", uuid, charsmax(uuid)), "reject name");
	Check(!DemosParseUuidFile("1729012345000001-2609231200-de_dust2.dem", ".dem", uuid, charsmax(uuid)), "canonical rejects hltv name");

	Check(DemosParseHltvFile("1729012345000001-2609231200-de_dust2.dem", uuid, charsmax(uuid)), "parse hltv name");
	CheckStr("parse hltv uuid", uuid, "1729012345000001");
	Check(!DemosParseHltvFile("1729012345000001.dem", uuid, charsmax(uuid)), "hltv rejects canonical");
	Check(!DemosParseHltvFile("hltv-2609231200-de_dust2.dem", uuid, charsmax(uuid)), "hltv rejects foreign");

	DemosFormatUuid(1729012345, 1, uuid, charsmax(uuid));
	CheckStr("uuid format", uuid, "1729012345000001");
	DemosFormatUuid(1729012345, 1234567, uuid, charsmax(uuid));
	CheckStr("uuid counter wraps", uuid, "1729012345234567");

	Check(DemosJsonHasParticipants("{^"voice^":{^"participants^":[{^"steamid64^":^"1^"}]}}"), "participants present");
	Check(!DemosJsonHasParticipants("{^"voice^":{^"participants^":[]},^"rounds^":[]}"), "participants empty");
	Check(!DemosJsonHasParticipants("{^n  ^"participants^" : [ ^n ]^n}"), "participants empty pretty");
	Check(DemosJsonHasParticipants("{^"rounds^":[]}"), "participants missing = keep");
	Check(DemosJsonFindKey("{^"demo_uuid^":1,^"end_time^":5}", "end_time") > 0, "end_time present");
	Check(DemosJsonFindKey("{^"demo_uuid^":1,^"start_time^":5}", "end_time") < 0, "end_time absent");
}

TestSteam()
{
	new out[24];
	Check(DemosSteam2To64("STEAM_0:1:1", out, charsmax(out)), "steam2 ok");
	CheckStr("steam 0:1:1", out, "76561197960265731");
	DemosSteam2To64("STEAM_1:0:167539828", out, charsmax(out));
	CheckStr("steam 1:0:167539828", out, "76561198295345384");
	DemosSteam2To64("STEAM_0:1:2147483647", out, charsmax(out)); // account id above 2^31
	CheckStr("steam large account", out, "76561202255233023");
	Check(!DemosSteam2To64("STEAM_ID_LAN", out, charsmax(out)), "lan rejected");
	Check(!DemosSteam2To64("VALVE_0:1:2", out, charsmax(out)), "valve rejected");
	Check(!DemosSteam2To64("BOT", out, charsmax(out)), "bot rejected");
}

TestRcon()
{
	new packet[64];
	new len = DemosOobPacket("challenge rcon^n", packet, charsmax(packet));
	CheckInt("oob length", len, 19);
	Check(packet[0] == 0xFF && packet[3] == 0xFF && packet[4] == 'c' && packet[18] == '^n', "oob bytes");

	// Real reply of Valve HLTV 3378: FF FF FF FF "challenge rcon 790114072\n" 00 (socket_recv may sign-extend FF).
	new reply[48], text[] = "challenge rcon 790114072^n", challenge[16];
	reply[0] = reply[1] = reply[2] = reply[3] = -1;
	for (new i = 0; text[i]; i++)
	{
		reply[4 + i] = text[i];
	}
	Check(DemosParseRconChallenge(reply, 4 + strlen(text) + 1, challenge, charsmax(challenge)), "challenge parsed");
	CheckStr("challenge number", challenge, "790114072");
	reply[4] = 'x';
	Check(!DemosParseRconChallenge(reply, 4 + strlen(text) + 1, challenge, charsmax(challenge)), "challenge garbage rejected");
}

TestLink()
{
	new target[128];
	DemosRequestTarget("https://site.example/api/v1/demos/upload", "?action=chunk&upload_id=1&chunk=0", target, charsmax(target));
	CheckStr("signed target: path + query", target, "/api/v1/demos/upload?action=chunk&upload_id=1&chunk=0");
	DemosRequestTarget("http://127.0.0.1:18090", "?action=init", target, charsmax(target));
	CheckStr("signed target: bare host", target, "/?action=init");

	// hash_file over raw bytes (NUL, CR, LF, high bytes) must equal the Pawn SHA-256 the signature is defined by.
	new path[160], bytes[300], ctx[SHA_CTX_SIZE], digest[32], pawnHex[65], fileHex[65];
	get_datadir(path, charsmax(path));
	add(path, charsmax(path), "/demos_selftest.body");
	for (new i = 0; i < sizeof(bytes); i++)
	{
		bytes[i] = (i * 37) & 0xFF;
	}
	new file = fopen(path, "wb");
	fwrite_blocks(file, bytes, sizeof(bytes), BLOCK_CHAR);
	fclose(file);
	hash_file(path, Hash_Sha256, fileHex, charsmax(fileHex));
	delete_file(path);
	ShaInit(ctx);
	ShaUpdate(ctx, bytes, sizeof(bytes));
	ShaFinal(ctx, digest);
	ShaHex(digest, pawnHex);
	CheckStr("hash_file == Pawn sha256 over binary bytes", fileHex, pawnHex);

	new key[65], sig[65];
	Sha256HexString("flute_srv_000000000000000000000000000000000000000000000000", key);
	Sha256HexString("{}", fileHex);
	FluteRequestSignature(key, "1790000000000", "POST", "/api/v1/link/sync", fileHex, "0123456789abcdef0123456789abcdef", sig);
	CheckStr("request signature vector", sig, "509dbb33cb45c3632c295cbc3d9aed2784d5184729aa4210a11be4aa8aa88a29");

	new const nonce[] = "0123456789abcdef0123456789abcdef";
	new EzJSON:answer = ezjson_init_object();
	ezjson_object_set_string(answer, "signed", "{^"ok^":true,^"data^":{}}");
	ezjson_object_set_string(answer, "signature", "sha256=62e84f9e7f19ab2ae80abdd78c0f2841f5f5571eedec5f5091028e4b16a20edd");
	Check(LinkAnswerValid(answer, key, nonce, 200), "signed answer accepted");
	CheckInt("inner ok:true is a success", LinkInnerStatus(200), 200);
	Check(!LinkAnswerValid(answer, key, nonce, 401), "signed answer: status is covered");
	Check(!LinkAnswerValid(answer, key, "0123456789abcdef0123456789abcdee", 200), "signed answer: nonce is covered");
	ezjson_object_set_string(answer, "signed", "{^"ok^":false,^"data^":{}}");
	Check(!LinkAnswerValid(answer, key, nonce, 200), "signed answer: body is covered");
	CheckInt("inner body without ok is not a success", LinkInnerStatus(200), 0);
	ezjson_free(answer);
	Check(!LinkAnswerValid(EzInvalid_JSON, key, nonce, 200), "unsigned answer refused");
}

TestLiveHltv()
{
	new line[128], address[64], password[64], response[256], len;
	if (!read_file("addons/amxmodx/data/demos_selftest_hltv.txt", 0, line, charsmax(line), len))
	{
		return;
	}
	parse(line, address, charsmax(address), password, charsmax(password));
	Check(HltvRcon(address, password, "stoprecording", response, charsmax(response)), "hltv rcon reachable");
	server_print("[demos_selftest] hltv stoprecording -> %s", response);
	HltvRcon(address, password, "record addons/amxmodx/data/demos/1729012345000001", response, charsmax(response));
	Check(contain(response, "Recording initialized") != -1, "hltv record accepted", response, "Recording initialized.");
	HltvRcon(address, password, "stoprecording", response, charsmax(response));
	HltvRcon(address, "wrong-password", "record addons/amxmodx/data/demos/1729012345000002", response, charsmax(response));
	Check(contain(response, "Recording initialized") == -1, "hltv wrong password refused", response, "");
}
