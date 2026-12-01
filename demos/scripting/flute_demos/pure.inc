#if defined _flute_demos_pure_included
	#endinput
#endif
#define _flute_demos_pure_included

// Pure helpers: string/number logic only (plus formatex/strlen/copy), exercised by
// scripting/tests/flute_cs16_demos_selftest.sma. Constants and rules mirror the CS2 plugin
// (Flute-CMS/cs2-demos, demos.cpp) and FluteSourceDemos (scripting/demos/pure.sp).

#define DEMOS_CHUNK_SIZE 2097152     // 2 MiB, backends write chunk n at offset n * 2 MiB
#define DEMOS_MAX_RETRIES 5
#define DEMOS_RETRY_PARK_SEC 120
#define DEMOS_QUEUE_WARN 5
#define DEMOS_QUEUE_HARD_CAP 64

enum
{
	STAGE_INIT = 0,
	STAGE_CHUNK,
	STAGE_COMPLETE,
	STAGE_DONE
};

stock const DEMOS_BACKOFF[DEMOS_MAX_RETRIES] = { 2, 5, 15, 30, 60 };
stock const DEMOS_STAGE_NAMES[][] = { "init", "chunk", "complete", "done" };

// A transient failure of the current step; returns the delay before it runs again. After DEMOS_MAX_RETRIES
// the job parks for DEMOS_RETRY_PARK_SEC and the counter resets; a parked complete restarts from init/chunk 0.
stock DemosOnTransientFailure(&stage, &chunk, &retries)
{
	if (retries >= DEMOS_MAX_RETRIES)
	{
		retries = 0;
		if (stage == STAGE_COMPLETE)
		{
			stage = STAGE_INIT;
			chunk = 0;
		}
		return DEMOS_RETRY_PARK_SEC;
	}
	return DEMOS_BACKOFF[retries++];
}

// status 0 = no HTTP response (connect error, timeout): transient, as the upload protocol describes (flute-cs2 docs/demos/reference.md).
// Path plus ?query as on the request line, which the signature covers. site: "http(s)://host[:port][/path]".
stock DemosRequestTarget(const site[], const query[], output[], maxlen)
{
	new scheme = contain(site, "://");
	new slash = scheme < 0 ? -1 : contain(site[scheme + 3], "/");
	if (slash < 0)
	{
		formatex(output, maxlen, "/%s", query);
		return;
	}
	formatex(output, maxlen, "%s%s", site[scheme + 3 + slash], query);
}

stock bool:DemosIsTransientStatus(status)
{
	return status <= 0 || status >= 500;
}

stock bool:DemosIsSuccessStatus(status)
{
	return status >= 200 && status < 300;
}

stock DemosChunkCount(totalSize)
{
	return totalSize <= 0 ? 0 : (totalSize - 1) / DEMOS_CHUNK_SIZE + 1;
}

stock DemosChunkLength(totalSize, index)
{
	new left = totalSize - index * DEMOS_CHUNK_SIZE;
	if (left <= 0)
	{
		return 0;
	}
	return left < DEMOS_CHUNK_SIZE ? left : DEMOS_CHUNK_SIZE;
}

// demo_uuid = unix_time * 1e6 + counter, as decimal text (does not fit a cell).
stock DemosFormatUuid(unixTime, counter, output[], maxlen)
{
	formatex(output, maxlen, "%d%06d", unixTime, counter % 1000000);
}

// "<digits><ext>" -> uuid.
stock bool:DemosParseUuidFile(const name[], const ext[], uuid[], maxlen)
{
	new len = strlen(name), extLen = strlen(ext);
	new digits = len - extLen;
	if (digits < 1 || digits > maxlen || !equal(name[digits], ext))
	{
		return false;
	}
	for (new i = 0; i < digits; i++)
	{
		if (name[i] < '0' || name[i] > '9')
		{
			return false;
		}
		uuid[i] = name[i];
	}
	uuid[digits] = 0;
	return true;
}

// HLTV names a recording "<base>-<date>-<map>.dem": "<digits>-....dem" -> uuid.
stock bool:DemosParseHltvFile(const name[], uuid[], maxlen)
{
	new len = strlen(name);
	if (len < 6 || !equali(name[len - 4], ".dem"))
	{
		return false;
	}
	new i = 0;
	while (name[i] >= '0' && name[i] <= '9' && i < maxlen)
	{
		uuid[i] = name[i];
		i++;
	}
	uuid[i] = 0;
	return i > 0 && name[i] == '-';
}

stock DemosUtf8Length(c)
{
	if (c < 0x80) return 1;
	if (c >= 0xC2 && c <= 0xDF) return 2;
	if (c >= 0xE0 && c <= 0xEF) return 3;
	if (c >= 0xF0 && c <= 0xF4) return 4;
	return 0;
}

// Valid UTF-8 sequence of `need` bytes at input[i]? Rejects overlongs, surrogates and > U+10FFFF.
stock bool:DemosUtf8Valid(const input[], i, need)
{
	new c0 = input[i] & 0xFF;
	for (new k = 1; k < need; k++)
	{
		if ((input[i + k] & 0xC0) != 0x80)
		{
			return false;
		}
	}
	new c1 = input[i + 1] & 0xFF;
	if (need == 3 && ((c0 == 0xE0 && c1 < 0xA0) || (c0 == 0xED && c1 >= 0xA0)))
	{
		return false;
	}
	if (need == 4 && ((c0 == 0xF0 && c1 < 0x90) || (c0 == 0xF4 && c1 >= 0x90)))
	{
		return false;
	}
	return true;
}

// JSON string body (no quotes). Invalid UTF-8 bytes are dropped (cs2-demos SanitizeUtf8; old CS 1.6 clients
// send cp1251), control characters become \u00XX, the output never ends inside a multi-byte character.
stock DemosJsonEscape(const input[], output[], maxlen)
{
	static const hex[] = "0123456789abcdef";
	new pos = 0, i = 0;
	while (input[i] != 0)
	{
		new c = input[i] & 0xFF;
		new need = DemosUtf8Length(c);
		if (need == 0 || (need > 1 && !DemosUtf8Valid(input, i, need)))
		{
			i++;
			continue;
		}
		if (need > 1)
		{
			if (pos + need > maxlen)
			{
				break;
			}
			for (new k = 0; k < need; k++)
			{
				output[pos++] = input[i + k] & 0xFF;
			}
			i += need;
			continue;
		}
		if (c == '^"' || c == 92)
		{
			if (pos + 2 > maxlen) break;
			output[pos++] = 92;
			output[pos++] = c;
		}
		else if (c < 0x20)
		{
			if (pos + 6 > maxlen) break;
			output[pos++] = 92;
			output[pos++] = 'u';
			output[pos++] = '0';
			output[pos++] = '0';
			output[pos++] = hex[c >> 4];
			output[pos++] = hex[c & 0x0F];
		}
		else
		{
			if (pos + 1 > maxlen) break;
			output[pos++] = c;
		}
		i++;
	}
	output[pos] = 0;
	return pos;
}

// "\"escaped\"" into output.
stock DemosJsonQuote(const input[], output[], maxlen)
{
	output[0] = '^"';
	new len = 1 + DemosJsonEscape(input, output[1], maxlen - 2);
	output[len] = '^"';
	output[len + 1] = 0;
	return len + 1;
}

// application/x-www-form-urlencoded value bytes (RFC 3986 unreserved kept). `len` input bytes, one per cell.
// Returns the output length; stops early rather than overflow (output needs up to 3 * len cells).
stock DemosUrlEncodeBytes(const input[], len, output[], maxlen)
{
	static const hex[] = "0123456789ABCDEF";
	new pos = 0;
	for (new i = 0; i < len; i++)
	{
		new c = input[i] & 0xFF;
		if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '~')
		{
			if (pos + 1 > maxlen) break;
			output[pos++] = c;
			continue;
		}
		if (pos + 3 > maxlen) break;
		output[pos++] = '%';
		output[pos++] = hex[c >> 4];
		output[pos++] = hex[c & 0x0F];
	}
	return pos;
}

stock bool:DemosIsSpace(c)
{
	return c == ' ' || c == '^t' || c == '^n' || c == '^r';
}

// Offset just past `"key"` followed by optional spaces and ':' (-1 when absent).
stock DemosJsonFindKey(const json[], const key[])
{
	new quoted[64];
	formatex(quoted, charsmax(quoted), "^"%s^"", key);
	new at = contain(json, quoted);
	if (at < 0)
	{
		return -1;
	}
	new p = at + strlen(quoted);
	while (DemosIsSpace(json[p])) p++;
	return json[p] == ':' ? p + 1 : -1;
}

// At least one participant = a real player was on the server (the cs2-demos empty-recording rule).
// Missing key or garbage -> true: never throw a demo away on a guess.
stock bool:DemosJsonHasParticipants(const json[])
{
	new p = DemosJsonFindKey(json, "participants");
	if (p < 0)
	{
		return true;
	}
	while (DemosIsSpace(json[p])) p++;
	if (json[p] != '[')
	{
		return true;
	}
	p++;
	while (DemosIsSpace(json[p])) p++;
	return json[p] != ']' && json[p] != 0;
}

// "STEAM_X:Y:Z" -> SteamID64 decimal string; false for VALVE_*, STEAM_ID_LAN, BOT, HLTV, ...
stock bool:DemosSteam2To64(const authid[], output[], maxlen)
{
	if (!equali(authid, "STEAM_", 6) || authid[7] != ':' || (authid[8] != '0' && authid[8] != '1') || authid[9] != ':')
	{
		return false;
	}
	new len = strlen(authid);
	if (len < 11 || len > 20)
	{
		return false;
	}
	for (new i = 10; i < len; i++)
	{
		if (authid[i] < '0' || authid[i] > '9')
		{
			return false;
		}
	}
	// 76561197960265728 + Z * 2 + Y, in decimal digits (64-bit does not fit a cell).
	new base[] = "76561197960265728";
	new digits[24], n = 0, carry = authid[8] - '0';
	new zLen = len - 10;
	// Z * 2 first, least significant digit first.
	new twice[24], tn = 0, c2 = 0;
	for (new i = zLen - 1; i >= 0; i--)
	{
		new d = (authid[10 + i] - '0') * 2 + c2;
		twice[tn++] = d % 10;
		c2 = d / 10;
	}
	if (c2)
	{
		twice[tn++] = c2;
	}
	new bLen = strlen(base);
	for (new i = 0; i < bLen || i < tn || carry; i++)
	{
		new d = carry + (i < bLen ? base[bLen - 1 - i] - '0' : 0) + (i < tn ? twice[i] : 0);
		digits[n++] = d % 10;
		carry = d / 10;
	}
	new pos = 0;
	for (new i = n - 1; i >= 0 && pos < maxlen; i--)
	{
		output[pos++] = '0' + digits[i];
	}
	output[pos] = 0;
	return true;
}

// Connectionless packet "\xFF\xFF\xFF\xFF<text>" into out (one byte per cell). Returns its length.
stock DemosOobPacket(const text[], out[], maxlen)
{
	out[0] = out[1] = out[2] = out[3] = 0xFF;
	new len = strlen(text);
	if (len > maxlen - 4)
	{
		len = maxlen - 4;
	}
	for (new i = 0; i < len; i++)
	{
		out[4 + i] = text[i];
	}
	return 4 + len;
}

// Reply "\xFF\xFF\xFF\xFFchallenge rcon <n>\n" -> "<n>" (HLTV Proxy::ReplyServiceChallenge).
stock bool:DemosParseRconChallenge(const reply[], len, output[], maxlen)
{
	static const prefix[] = "challenge rcon ";
	new plen = sizeof(prefix) - 1;
	if (len < 4 + plen + 1)
	{
		return false;
	}
	for (new i = 0; i < 4; i++)
	{
		if ((reply[i] & 0xFF) != 0xFF)
		{
			return false;
		}
	}
	for (new i = 0; i < plen; i++)
	{
		if (reply[4 + i] != prefix[i])
		{
			return false;
		}
	}
	new pos = 0;
	for (new i = 4 + plen; i < len && reply[i] >= '0' && reply[i] <= '9' && pos < maxlen; i++)
	{
		output[pos++] = reply[i];
	}
	output[pos] = 0;
	return pos > 0;
}
