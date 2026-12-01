#if defined _flute_menu_text_included
	#endinput
#endif
#define _flute_menu_text_included

#define FLUTE_MENU_NOTE_LEN	40		// characters of the reasons line under the title
#define FLUTE_MENU_NOTE_SEP	" | "

// Lays out a numbered menu: \y title (counter on the right), a grey note line under it (why rows are locked), white
// info lines, options "\r1. \wLabel" or grey "\d1. Label" with their right side, then 8 back, 9 next, 0 exit, grey
// when unavailable. Labels shrink (then info lines drop from the end) until the text fits the client's menu buffer.
// Returns the key mask.
stock FluteMenuText(text[], maxlen, const title[], const counter[], const info[], const labels[][], const sides[][],
	const bool:offs[], count, const nav[][], bool:canBack, bool:canNext, const note[] = "")
{
	new lines[512], label[FLUTE_MENU_TITLE_LEN * 4 + 1], keys, len, limit = FLUTE_MENU_TITLE_LEN;
	copy(lines, charsmax(lines), info);
	for (;;)
	{
		keys = MENU_KEY_0;
		len = note[0]
			? formatex(text, maxlen, "\y%s%s^n\d%s^n^n%s", title, counter, note, lines)
			: formatex(text, maxlen, "\y%s%s^n^n%s", title, counter, lines);
		for (new i = 0; i < count; i++)
		{
			copy(label, charsmax(label), labels[i]);
			FluteTruncate(label, limit);
			if (offs[i])
			{
				len += formatex(text[len], maxlen - len, "\d%d. %s%s^n", i + 1, label, sides[i]);
			}
			else
			{
				keys |= 1 << i;
				len += formatex(text[len], maxlen - len, "\r%d. \w%s%s^n", i + 1, label, sides[i]);
			}
		}
		len += formatex(text[len], maxlen - len, "^n");
		len += FluteMenuNavLine(text[len], maxlen - len, 8, nav[0], canBack);
		len += FluteMenuNavLine(text[len], maxlen - len, 9, nav[1], canNext);
		len += FluteMenuNavLine(text[len], maxlen - len, 0, nav[2], true);
		if (len <= FLUTE_MENU_BYTES)
		{
			break;
		}
		if (limit > 8)
		{
			limit -= 4;
			continue;
		}
		new last = strlen(lines) - 2;
		if (last < 0)
		{
			FluteUtf8Cut(text, FLUTE_MENU_BYTES);
			break;
		}
		while (last >= 0 && lines[last] != '^n')
		{
			last--;
		}
		lines[last + 1] = 0;
	}
	if (canBack)
	{
		keys |= MENU_KEY_8;
	}
	if (canNext)
	{
		keys |= MENU_KEY_9;
	}
	return keys;
}

stock FluteMenuNavLine(text[], maxlen, key, const label[], bool:available)
{
	return available
		? formatex(text, maxlen, "\r%d. \w%s^n", key, label)
		: formatex(text, maxlen, "\d%d. %s^n", key, label);
}

// Appends item to a sep-separated list unless the list already holds it.
stock FluteAddUnique(list[], maxlen, const item[], const sep[])
{
	if (!item[0])
	{
		return;
	}
	new len = strlen(list), sepLen = strlen(sep), itemLen = strlen(item), pos;
	while (pos < len)
	{
		new end = contain(list[pos], sep);
		end = end < 0 ? len : pos + end;
		if (end - pos == itemLen && equal(list[pos], item, itemLen))
		{
			return;
		}
		pos = end + sepLen;
	}
	if (len)
	{
		add(list, maxlen, sep);
	}
	add(list, maxlen, item);
}
