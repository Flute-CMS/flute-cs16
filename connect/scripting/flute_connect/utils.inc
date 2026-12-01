#if defined _flute_utils_included
	#endinput
#endif
#define _flute_utils_included

stock FluteGetStringCvar(FluteCvar:key, buffer[], maxlen)
{
	get_pcvar_string(g_cvar[key], buffer, maxlen);
	trim(buffer);
}

stock bool:FluteDebugEnabled()
{
	return get_pcvar_num(g_cvar[CVAR_DEBUG]) > 0;
}

stock FluteLog(const message[], any:...)
{
	new output[256];
	vformat(output, charsmax(output), message, 2);
	log_amx("[FluteConnect] %s", output);
}

stock FluteDebug(const message[], any:...)
{
	if (!FluteDebugEnabled())
	{
		return;
	}

	new output[256];
	vformat(output, charsmax(output), message, 2);
	log_amx("[FluteConnect:debug] %s", output);
}

// Chat line with the configured prefix. index 0 = everyone. The formatted text is passed as an argument,
// never as a format string, so '%' coming from the site cannot break it.
stock FluteChat(index, const message[], any:...)
{
	new prefix[32], output[192], body[176];
	FluteGetStringCvar(CVAR_PREFIX, prefix, charsmax(prefix));
	vformat(body, charsmax(body), message, 3);
	formatex(output, charsmax(output), "^4%s ^1%s", prefix, body);
	client_print_color(index, print_team_default, "%s", output);
}

// Chat text coming from the site: drop control characters (colour codes included), keep UTF-8.
stock FluteCleanText(const input[], output[], maxlen)
{
	new pos;
	for (new i = 0; input[i] != 0 && pos < maxlen; i++)
	{
		new c = input[i];
		if (c >= 0 && c < 0x20)
		{
			c = ' ';
		}
		output[pos++] = c;
	}
	output[pos] = 0;
	FluteUtf8Cut(output, pos);
}

// Cuts a UTF-8 string so it does not end in the middle of a multi-byte character.
stock FluteUtf8Cut(text[], len)
{
	new end = len;
	if (end <= 0)
	{
		text[0] = 0;
		return 0;
	}
	// Walk back to the lead byte of the last character; drop it if the character is incomplete.
	new i = end - 1;
	while (i > 0 && (text[i] & 0xC0) == 0x80)
	{
		i--;
	}
	new lead = text[i] & 0xFF;
	new need = 1;
	if (lead >= 0xF0) need = 4;
	else if (lead >= 0xE0) need = 3;
	else if (lead >= 0xC0) need = 2;
	if (end - i < need)
	{
		end = i;
	}
	text[end] = 0;
	return end;
}

// Byte offset just past the first maxChars UTF-8 characters of text.
stock FluteUtf8Offset(const text[], maxChars)
{
	new pos, chars;
	while (text[pos] != 0)
	{
		if ((text[pos] & 0xC0) != 0x80)
		{
			if (chars == maxChars)
			{
				break;
			}
			chars++;
		}
		pos++;
	}
	return pos;
}

// Truncates to maxChars characters (UTF-8 aware: Cyrillic is 2 bytes per character).
stock FluteTruncate(text[], maxChars)
{
	text[FluteUtf8Offset(text, maxChars)] = 0;
}

stock FluteEscapeJson(const input[], output[], maxlen)
{
	static const hex[] = "0123456789abcdef";
	new pos;
	for (new i = 0; input[i] != 0; i++)
	{
		new c = input[i];
		if (c == '"' || c == 92)
		{
			if (pos + 2 > maxlen) break;
			output[pos++] = 92;
			output[pos++] = c;
		}
		else if (c >= 0 && c < 0x20)
		{
			if (pos + 6 > maxlen) break;
			output[pos++] = 92;
			output[pos++] = 'u';
			output[pos++] = '0';
			output[pos++] = '0';
			output[pos++] = hex[(c >> 4) & 0x0F];
			output[pos++] = hex[c & 0x0F];
		}
		else
		{
			if (pos + 1 > maxlen) break;
			output[pos++] = c;
		}
	}
	output[pos] = 0;
	FluteUtf8Cut(output, pos);
}

// Value substituted into a console command: no quotes, separators, backslashes or control characters.
stock FluteEscapeServerArg(const input[], output[], maxlen)
{
	new pos;
	for (new i = 0; input[i] != 0 && pos < maxlen; i++)
	{
		new c = input[i];
		// Braces too: a name like {steamid} must not turn into a placeholder for the next replace_string pass.
		if (c == '"' || c == 39 || c == ';' || c == 92 || c == '{' || c == '}' || (c >= 0 && c < 0x20) || c == 0x7F)
		{
			continue;
		}
		output[pos++] = c;
	}
	output[pos] = 0;
	FluteUtf8Cut(output, pos);
	trim(output);
}

stock FluteUrlEncode(const input[], output[], maxlen)
{
	static const hex[] = "0123456789ABCDEF";
	new pos;
	for (new i = 0; input[i] != 0 && pos < maxlen; i++)
	{
		new c = input[i] & 0xFF;
		if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '~')
		{
			output[pos++] = c;
			continue;
		}

		if (pos + 3 > maxlen)
		{
			break;
		}

		output[pos++] = '%';
		output[pos++] = hex[(c >> 4) & 0x0F];
		output[pos++] = hex[c & 0x0F];
	}
	output[pos] = 0;
}

// Fills a command template from config. ' becomes " (HL config files cannot hold a double quote inside
// a cvar value), then {placeholders} are replaced with sanitized values.
stock FluteRenderTemplate(const template[], output[], maxlen, index = 0, const steam2[] = "", const name[] = "",
	const reason[] = "", seconds = 0, const group[] = "", const amount[] = "", const currency[] = "",
	const admin[] = "", const ref[] = "")
{
	copy(output, maxlen, template);
	replace_string(output, maxlen, "'", "^"");

	new value[400];
	num_to_str(index > 0 ? get_user_userid(index) : 0, value, charsmax(value));
	replace_string(output, maxlen, "{userid}", value);

	FluteEscapeServerArg(steam2, value, charsmax(value));
	replace_string(output, maxlen, "{steam2}", value);
	replace_string(output, maxlen, "{steamid}", value);

	FluteEscapeServerArg(name, value, charsmax(value));
	FluteTruncate(value, 64);
	replace_string(output, maxlen, "{name}", value);
	replace_string(output, maxlen, "{player}", value);

	FluteEscapeServerArg(reason[0] ? reason : "Flute", value, charsmax(value));
	FluteTruncate(value, 128);
	replace_string(output, maxlen, "{reason}", value);

	num_to_str(seconds, value, charsmax(value));
	replace_string(output, maxlen, "{seconds}", value);
	// Admin plugins count in minutes with 0 = permanent: round up so 30 s is not permanent.
	num_to_str(seconds > 0 ? (seconds + 59) / 60 : 0, value, charsmax(value));
	replace_string(output, maxlen, "{minutes}", value);

	FluteEscapeServerArg(group, value, charsmax(value));
	replace_string(output, maxlen, "{group}", value);
	FluteEscapeServerArg(amount, value, charsmax(value));
	replace_string(output, maxlen, "{amount}", value);
	FluteEscapeServerArg(currency, value, charsmax(value));
	replace_string(output, maxlen, "{currency}", value);
	FluteEscapeServerArg(admin[0] ? admin : "Flute", value, charsmax(value));
	FluteTruncate(value, 64);
	replace_string(output, maxlen, "{admin}", value);
	FluteEscapeServerArg(ref, value, charsmax(value));
	replace_string(output, maxlen, "{ref}", value);
}

stock FluteReadRestArgs(startArg, buffer[], maxlen)
{
	buffer[0] = 0;

	new argc = read_argc();
	new part[96];
	for (new i = startArg; i < argc; i++)
	{
		read_argv(i, part, charsmax(part));
		remove_quotes(part);
		if (!part[0])
		{
			continue;
		}

		format(buffer, maxlen, "%s%s%s", buffer, buffer[0] ? " " : "", part);
	}
}

stock bool:FluteIsValidClient(index)
{
	return index >= 1 && index <= FLUTE_MAX_PLAYERS && is_user_connected(index) && !is_user_bot(index) && !is_user_hltv(index);
}

stock FluteFindPlayer(const search[])
{
	if (!search[0])
	{
		return 0;
	}

	if (search[0] == '#')
	{
		new byUserId = find_player("k", str_to_num(search[1]));
		if (FluteIsValidClient(byUserId))
		{
			return byUserId;
		}
	}

	new steam[FLUTE_MAX_STEAM];
	// A non-Steam player's id is kept as the server reports it, e.g. VALVE_0:1:2.
	if (FluteNormalizeOfflineId(search, steam, charsmax(steam)) && FluteFindBySteam(steam))
	{
		return FluteFindBySteam(steam);
	}
	if (FluteNormalizeSteam(search, steam, charsmax(steam)))
	{
		return FluteFindBySteam(steam);
	}

	new players[32], count, name[32], ip[64];
	get_players(players, count, "ch");
	for (new i = 0; i < count; i++)
	{
		new id = players[i];
		get_user_name(id, name, charsmax(name));
		get_user_ip(id, ip, charsmax(ip), 1);
		if (equali(name, search) || equali(ip, search))
		{
			return id;
		}
	}

	for (new i = 0; i < count; i++)
	{
		get_user_name(players[i], name, charsmax(name));
		if (containi(name, search) != -1)
		{
			return players[i];
		}
	}

	return 0;
}

stock bool:FluteHasService(index, const service[])
{
	if (!FluteIsValidClient(index) || !service[0])
	{
		return false;
	}

	new needle[64];
	formatex(needle, charsmax(needle), ",%s,", service);
	return containi(g_services[index], needle) != -1;
}

stock bool:FluteUserHasCvarFlags(index, FluteCvar:key)
{
	if (!FluteIsValidClient(index))
	{
		return false;
	}

	new flags[32];
	FluteGetStringCvar(key, flags, charsmax(flags));
	return (get_user_flags(index) & read_flags(flags)) != 0;
}

stock FluteGetCsvToken(const source[], tokenIndex, output[], maxlen)
{
	new current, len;
	output[0] = 0;

	for (new i = 0; ; i++)
	{
		if (source[i] == ',' || source[i] == 0)
		{
			if (current == tokenIndex)
			{
				output[len] = 0;
				trim(output);
				return output[0] != 0;
			}

			current++;
			len = 0;
			if (source[i] == 0)
			{
				return 0;
			}
			continue;
		}

		if (current == tokenIndex && len < maxlen)
		{
			output[len++] = source[i];
		}
	}

	return 0;
}

// A grant the server owner has not opted into: a group named in forbiddenNames, or flags that hit forbiddenFlags.
stock bool:FluteGrantForbidden(const group[], flags, forbiddenFlags, const forbiddenNames[])
{
	return FluteCsvContains(forbiddenNames, group) || (flags > 0 && (flags & forbiddenFlags) != 0);
}

stock FluteForbiddenFlags()
{
	new text[FLUTE_MAX_FLAGS];
	FluteGetStringCvar(CVAR_GROUP_FORBIDDEN_FLAGS, text, charsmax(text));
	return text[0] ? read_flags(text) : 0;
}

stock bool:FluteCsvContains(const source[], const value[])
{
	new token[64];
	for (new i = 0; FluteGetCsvToken(source, i, token, charsmax(token)); i++)
	{
		if (equali(token, value))
		{
			return true;
		}
	}
	return false;
}

// "1i" minutes, "2h", "3d", "1w", "1m" (30 d), "1y"; plain number = seconds.
stock FluteParseDurationToken(const token[])
{
	new value = str_to_num(token);
	new len = strlen(token);
	if (value <= 0 || len <= 0)
	{
		return 0;
	}

	switch (token[len - 1])
	{
		case 'i', 'I': return value * 60;
		case 'h', 'H': return value * 3600;
		case 'd', 'D': return value * 86400;
		case 'w', 'W': return value * 604800;
		case 'm', 'M': return value * 2592000;
		case 'y', 'Y': return value * 31536000;
	}

	return value;
}

stock FluteGetDefaultReason(output[], maxlen)
{
	new reasons[256];
	FluteGetStringCvar(CVAR_GAG_REASONS, reasons, charsmax(reasons));
	if (!FluteGetCsvToken(reasons, 0, output, maxlen))
	{
		copy(output, maxlen, FLUTE_DEFAULT_REASON);
	}
}

// ISO-8601 ("2026-09-24T12:00:00+00:00", "...Z", fractional seconds, any offset) -> unix seconds.
// Returns 0 when unparsable; cellmax for dates past 2038 (32-bit cells).
stock FluteParseIso8601(const text[])
{
	if (strlen(text) < 19 || text[4] != '-' || text[7] != '-' || (text[10] != 'T' && text[10] != ' ') || text[13] != ':' || text[16] != ':')
	{
		return 0;
	}

	new y = FluteDigits(text, 0, 4), mo = FluteDigits(text, 5, 2), d = FluteDigits(text, 8, 2);
	new h = FluteDigits(text, 11, 2), mi = FluteDigits(text, 14, 2), s = FluteDigits(text, 17, 2);
	if (y < 1970 || mo < 1 || mo > 12 || d < 1 || d > 31 || h > 23 || mi > 59 || s > 60)
	{
		return 0;
	}
	if (y >= 2038)
	{
		return cellmax;
	}

	new pos = 19;
	if (text[pos] == '.')
	{
		pos++;
		while (text[pos] >= '0' && text[pos] <= '9')
		{
			pos++;
		}
	}

	new offset;
	if (text[pos] == '+' || text[pos] == '-')
	{
		offset = FluteDigits(text, pos + 1, 2) * 3600 + FluteDigits(text, pos + 4, 2) * 60;
		if (text[pos] == '-')
		{
			offset = -offset;
		}
	}

	// days_from_civil (Howard Hinnant)
	new yy = mo <= 2 ? y - 1 : y;
	new era = yy / 400;
	new yoe = yy - era * 400;
	new doy = (153 * (mo > 2 ? mo - 3 : mo + 9) + 2) / 5 + d - 1;
	new doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
	new days = era * 146097 + doe - 719468;
	return days * 86400 + h * 3600 + mi * 60 + s - offset;
}

// Unix seconds -> "2026-09-21T14:13:20Z" (UTC; format_time would give the server's local time).
stock FluteFormatIso8601(unix, output[], maxlen)
{
	new days = unix / 86400, secs = unix % 86400;
	// civil_from_days (Howard Hinnant)
	new z = days + 719468;
	new era = z / 146097;
	new doe = z - era * 146097;
	new yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
	new doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
	new mp = (5 * doy + 2) / 153;
	new d = doy - (153 * mp + 2) / 5 + 1;
	new m = mp < 10 ? mp + 3 : mp - 9;
	new y = yoe + era * 400 + (m <= 2 ? 1 : 0);
	formatex(output, maxlen, "%04d-%02d-%02dT%02d:%02d:%02dZ", y, m, d, secs / 3600, secs / 60 % 60, secs % 60);
}

stock FluteDigits(const text[], start, count)
{
	new value;
	for (new i = start; i < start + count; i++)
	{
		if (text[i] < '0' || text[i] > '9')
		{
			return 0;
		}
		value = value * 10 + (text[i] - '0');
	}
	return value;
}

stock FluteRandomHex(output[], len)
{
	static const hex[] = "0123456789abcdef";
	for (new i = 0; i < len; i++)
	{
		output[i] = hex[random_num(0, 15)];
	}
	output[len] = 0;
}

stock FluteClearPlayerState(index)
{
	g_joinedAt[index] = 0;
	g_steam[index][0] = 0;
	g_idType[index][0] = 0;
	g_fluteUserId[index] = 0;
	g_adminLevel[index] = 0;
	g_accessLoadedAt[index] = 0;
	g_accessFlags[index][0] = 0;
	g_roleFlags[index] = 0;
	g_addedFlags[index] = 0;
	g_services[index][0] = 0;
	g_nextApiCall[index] = 0;

	g_blockId[index] = 0;
	g_blockType[index] = 0;
	g_blockChannelExpired[index][FluteBlock_Chat] = 0;
	g_blockChannelExpired[index][FluteBlock_Voice] = 0;
	g_blockCreated[index] = 0;
	g_blockExpired[index] = 0;
	g_blockLength[index] = 0;
	g_blockAdminId[index] = 0;
	g_blockAdminLevel[index] = 0;
	g_blockAdminNick[index][0] = 0;
	g_blockReason[index][0] = 0;
	g_blockRef[index][0] = 0;
	g_teamVoice[index] = false;
	g_deadAt[index] = 0;
	g_voiceWindowStarted[index] = 0.0;
	g_voiceStartCount[index] = 0;
	g_sorryNextAt[index] = 0;

	FluteMenuForget(index);

	for (new i = 1; i <= FLUTE_MAX_PLAYERS; i++)
	{
		g_personalMuteType[index][i] = FluteBlock_None;
		g_personalMuteType[i][index] = FluteBlock_None;
	}
}

// One statement only (no ';' or line breaks), first word not starting with any prefix of the CSV list.
// list: comma-separated prefixes of the first word, case-insensitive. The engine splits statements on ';' and line
// breaks and reads a byte above 0x7E as whitespace (signed char), so those are refused outright instead of parsed.
stock bool:FluteCommandBlocked(const command[], const list[], rule[], maxlen)
{
	for (new i = 0; command[i]; i++)
	{
		if (command[i] < ' ' || command[i] > '~')
		{
			copy(rule, maxlen, "control or non-ASCII character");
			return true;
		}
	}
	if (contain(command, ";") != -1)
	{
		copy(rule, maxlen, "multiple statements");
		return true;
	}

	new first[64], start, len;
	while (command[start] == ' ')
	{
		start++;
	}
	// A quoted first word is the same command to the engine: "exec" x runs exec.
	if (command[start] == '"')
	{
		for (new i = start + 1; command[i] && command[i] != '"' && len < charsmax(first); i++)
		{
			first[len++] = command[i];
		}
	}
	else
	{
		for (new i = start; command[i] > ' ' && len < charsmax(first); i++)
		{
			first[len++] = command[i];
		}
	}
	first[len] = 0;
	trim(first);
	if (!first[0])
	{
		copy(rule, maxlen, "empty");
		return true;
	}

	// Walked by hand: an empty entry ("a,,b") must not end the list early.
	new prefix[64], plen;
	for (new i = 0; ; i++)
	{
		if (list[i] == ',' || !list[i])
		{
			prefix[plen] = 0;
			trim(prefix);
			if (prefix[0] && equali(first, prefix, strlen(prefix)))
			{
				copy(rule, maxlen, prefix);
				return true;
			}
			plen = 0;
			if (!list[i])
			{
				return false;
			}
			continue;
		}
		if (plen < charsmax(prefix))
		{
			prefix[plen++] = list[i];
		}
	}
	return false;
}
