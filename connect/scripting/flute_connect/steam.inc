#if defined _flute_steam_included
	#endinput
#endif
#define _flute_steam_included

// Steam identities. CS 1.6 reports STEAM_0:Y:Z; the site sends SteamID64 (it normalises every form),
// and 64-bit numbers do not fit a Pawn cell, so conversions work on decimal strings.
// Under ReUnion / dproto non-Steam clients get STEAM_ or VALVE_ ids too, and anyone can claim those: they go to
// the site as "steam_offline" (the authid as is), never as "steam". LAN, PENDING, HLTV and bots are never reported.

stock const FLUTE_STEAM64_BASE[] = "76561197960265728";
stock const FLUTE_ID_STEAM[] = "steam";
stock const FLUTE_ID_OFFLINE[] = "steam_offline";

// ReUnion client_auth_type (reapi_reunion.inc); FLUTE_AUTH_UNKNOWN when there is no ReUnion to ask.
#define FLUTE_AUTH_UNKNOWN	-1
#define FLUTE_AUTH_STEAM	2
#define FLUTE_AUTH_HLTV		6

// The base build has no ReAPI headers and must load without ReAPI: natives.inc filters these two.
#if !defined _reapi_included
native bool:has_reunion();
#endif
#if !defined _reapi_reunion_included
native REU_GetAuthtype(const index);
#endif

stock bool:FluteHasReunion()
{
	return LibraryExists("reapi", LibType_Library) && has_reunion();
}

// Identity of a connected player; false when there is none to report.
stock bool:FluteIdentityOf(index, type[], typeLen, output[], maxlen)
{
	type[0] = 0;
	output[0] = 0;
	if (!FluteIsValidClient(index))
	{
		return false;
	}
	new raw[64];
	get_user_authid(index, raw, charsmax(raw));
	new bool:reunion = FluteHasReunion();
	new authtype = FLUTE_AUTH_UNKNOWN;
	if (reunion)
	{
		authtype = _:REU_GetAuthtype(index);
	}
	return FluteClassifyId(raw, authtype, reunion, get_pcvar_num(g_cvar[CVAR_TRUST_STEAM_IDS]) > 0, type, typeLen, output, maxlen);
}

// trust (flute_trust_steam_ids) only matters without ReUnion.
stock bool:FluteClassifyId(const authid[], authtype, bool:reunion, bool:trust, type[], typeLen, value[], valueLen)
{
	type[0] = 0;
	value[0] = 0;
	if (reunion && authtype == FLUTE_AUTH_HLTV)
	{
		return false;
	}
	if (reunion ? authtype == FLUTE_AUTH_STEAM : trust)
	{
		if (!equali(authid, "STEAM_", 6) || !FluteNormalizeSteam(authid, value, valueLen))
		{
			value[0] = 0;
			return false;
		}
		copy(type, typeLen, FLUTE_ID_STEAM);
		return true;
	}
	if (!FluteNormalizeOfflineId(authid, value, valueLen))
	{
		return false;
	}
	copy(type, typeLen, FLUTE_ID_OFFLINE);
	return true;
}

// STEAM_<0-5>:<0|1>:<digits> or VALVE_..., kept verbatim but uppercased.
stock bool:FluteNormalizeOfflineId(const input[], output[], maxlen)
{
	new value[64];
	copy(value, charsmax(value), input);
	trim(value);
	output[0] = 0;
	if (!equali(value, "STEAM_", 6) && !equali(value, "VALVE_", 6))
	{
		return false;
	}
	if (value[6] < '0' || value[6] > '5' || value[7] != ':' || (value[8] != '0' && value[8] != '1') || value[9] != ':'
		|| !FluteIsDecimal(value[10], 10))
	{
		return false;
	}
	copy(output, maxlen, value);
	strtoupper(output);
	return true;
}

// Canonical value for a typed id. An empty type is an id another plugin handed over without saying what it is:
// it is classified as if ReUnion could not tell, so it never passes for Steam where non-Steam clients can join.
stock bool:FluteResolveIdentity(const type[], const raw[], outType[], typeLen, value[], valueLen)
{
	outType[0] = 0;
	value[0] = 0;
	if (!type[0])
	{
		return FluteClassifyId(raw, FLUTE_AUTH_UNKNOWN, FluteHasReunion(), get_pcvar_num(g_cvar[CVAR_TRUST_STEAM_IDS]) > 0,
			outType, typeLen, value, valueLen);
	}
	new bool:ok;
	if (equal(type, FLUTE_ID_STEAM))
	{
		ok = FluteNormalizeSteam(raw, value, valueLen);
	}
	else if (equal(type, FLUTE_ID_OFFLINE))
	{
		ok = FluteNormalizeOfflineId(raw, value, valueLen);
	}
	if (ok)
	{
		copy(outType, typeLen, type);
	}
	return ok;
}

// Key of local state (grants, comms, echoes): the bare id for Steam, so state written before steam_offline still
// matches, and a prefixed one otherwise, so a non-Steam client never inherits what a Steam account was given.
stock FluteIdentityKey(const type[], const value[], output[], maxlen)
{
	if (value[0] && equal(type, FLUTE_ID_OFFLINE))
	{
		formatex(output, maxlen, "%s:%s", type, value);
	}
	else
	{
		copy(output, maxlen, value);
	}
}

stock FlutePlayerKey(index, output[], maxlen)
{
	FluteIdentityKey(g_idType[index], g_steam[index], output, maxlen);
}

// Accepts STEAM_X:Y:Z (any universe), SteamID64, [U:1:N], U:1:N, optionally prefixed "steam:".
// Writes "STEAM_0:Y:Z". Returns false for anything else (VALVE_*, LAN, PENDING, names...).
stock bool:FluteNormalizeSteam(const input[], output[], maxlen)
{
	new value[64];
	copy(value, charsmax(value), input);
	trim(value);
	if (equali(value, "steam:", 6))
	{
		copy(value, charsmax(value), value[6]);
	}
	output[0] = 0;

	if (equali(value, "STEAM_", 6))
	{
		// STEAM_X:Y:Z
		if (value[6] < '0' || value[6] > '5' || value[7] != ':' || (value[8] != '0' && value[8] != '1') || value[9] != ':')
		{
			return false;
		}
		if (!FluteIsDecimal(value[10], 10) || str_to_num(value[10]) <= 0)
		{
			return false;
		}
		formatex(output, maxlen, "STEAM_0:%c:%d", value[8], str_to_num(value[10]));
		return true;
	}

	new start = 0;
	if (value[0] == '[')
	{
		start = 1;
		new len = strlen(value);
		if (len < 2 || value[len - 1] != ']')
		{
			return false;
		}
		value[len - 1] = 0;
	}
	if (equali(value[start], "U:1:", 4))
	{
		return FluteAccountToSteam2(value[start + 4], output, maxlen);
	}

	// SteamID64: 17 digits, accountId = value - base.
	if (strlen(value) == 17 && FluteIsDecimal(value, 17) && strcmp(value, FLUTE_STEAM64_BASE) > 0)
	{
		new account[24];
		FluteDecSub(value, FLUTE_STEAM64_BASE, account, charsmax(account));
		return FluteAccountToSteam2(account, output, maxlen);
	}

	return false;
}

// Decimal account id (may exceed 2^31) -> STEAM_0:(n & 1):(n / 2).
stock bool:FluteAccountToSteam2(const account[], output[], maxlen)
{
	if (!FluteIsDecimal(account, 10))
	{
		return false;
	}
	new half[16], rem;
	FluteDecHalf(account, half, charsmax(half), rem);
	new z = str_to_num(half);
	if (z <= 0 && rem == 0)
	{
		return false;
	}
	formatex(output, maxlen, "STEAM_0:%d:%d", rem, z);
	return true;
}

// "STEAM_0:Y:Z" -> SteamID64 decimal string (for display / placeholders).
stock bool:FluteSteam2To64(const steam2[], output[], maxlen)
{
	new norm[FLUTE_MAX_STEAM];
	if (!FluteNormalizeSteam(steam2, norm, charsmax(norm)) || !equali(norm, "STEAM_", 6))
	{
		return false;
	}
	// account = Z * 2 + Y, done in decimal.
	new twice[24], account[24];
	FluteDecAdd(norm[10], norm[10], twice, charsmax(twice));
	new y[2];
	y[0] = norm[8];
	FluteDecAdd(twice, y, account, charsmax(account));
	FluteDecAdd(account, FLUTE_STEAM64_BASE, output, maxlen);
	return true;
}

stock FluteFindBySteam(const steam2[])
{
	if (!steam2[0])
	{
		return 0;
	}
	for (new id = 1; id <= FLUTE_MAX_PLAYERS; id++)
	{
		if (g_steam[id][0] && equali(g_steam[id], steam2) && FluteIsValidClient(id))
		{
			return id;
		}
	}
	return 0;
}

// key from FluteIdentityKey: a steam id never matches a steam_offline player, nor the other way round.
stock FluteFindByKey(const key[])
{
	if (!key[0])
	{
		return 0;
	}
	new own[FLUTE_MAX_STEAM];
	for (new id = 1; id <= FLUTE_MAX_PLAYERS; id++)
	{
		FlutePlayerKey(id, own, charsmax(own));
		if (own[0] && equali(own, key) && FluteIsValidClient(id))
		{
			return id;
		}
	}
	return 0;
}

// "steam:STEAM_0:1:2" / "steam_offline:VALVE_0:1:2" url-encoded, for paths and query strings.
stock FluteIdentityQuery(const type[], const value[], output[], maxlen)
{
	new compact[64];
	formatex(compact, charsmax(compact), "%s:%s", type, value);
	FluteUrlEncode(compact, output, maxlen);
}

stock bool:FluteIsDecimal(const text[], maxDigits)
{
	new len = strlen(text);
	if (len <= 0 || len > maxDigits)
	{
		return false;
	}
	for (new i = 0; i < len; i++)
	{
		if (text[i] < '0' || text[i] > '9')
		{
			return false;
		}
	}
	return true;
}

// a - b for non-negative decimal strings with a >= b.
stock FluteDecSub(const a[], const b[], output[], maxlen)
{
	new la = strlen(a), lb = strlen(b), borrow, digits[32], n;
	for (new i = 0; i < la && n < sizeof(digits); i++)
	{
		new da = a[la - 1 - i] - '0' - borrow;
		new db = i < lb ? b[lb - 1 - i] - '0' : 0;
		borrow = 0;
		if (da < db)
		{
			da += 10;
			borrow = 1;
		}
		digits[n++] = da - db;
	}
	FluteDecWrite(digits, n, output, maxlen);
}

stock FluteDecAdd(const a[], const b[], output[], maxlen)
{
	new la = strlen(a), lb = strlen(b), carry, digits[32], n;
	new longest = la > lb ? la : lb;
	for (new i = 0; i < longest && n < sizeof(digits) - 1; i++)
	{
		new sum = carry + (i < la ? a[la - 1 - i] - '0' : 0) + (i < lb ? b[lb - 1 - i] - '0' : 0);
		digits[n++] = sum % 10;
		carry = sum / 10;
	}
	if (carry)
	{
		digits[n++] = carry;
	}
	FluteDecWrite(digits, n, output, maxlen);
}

stock FluteDecHalf(const a[], output[], maxlen, &rem)
{
	new pos, started;
	rem = 0;
	for (new i = 0; a[i] && pos < maxlen; i++)
	{
		new cur = rem * 10 + (a[i] - '0');
		new q = cur / 2;
		rem = cur % 2;
		if (q || started)
		{
			output[pos++] = '0' + q;
			started = 1;
		}
	}
	if (!pos)
	{
		output[pos++] = '0';
	}
	output[pos] = 0;
}

// digits[] little-endian -> string without leading zeros.
stock FluteDecWrite(const digits[], n, output[], maxlen)
{
	while (n > 1 && digits[n - 1] == 0)
	{
		n--;
	}
	new pos;
	for (new i = n - 1; i >= 0 && pos < maxlen; i--)
	{
		output[pos++] = '0' + digits[i];
	}
	output[pos] = 0;
}
