#if defined _flute_report_included
	#endinput
#endif
#define _flute_report_included

// !report: a player picks another player, then a reason, and the plugin sends chat.report (PROTOCOL §6.2). Chat
// lines are kept in memory per player and leave the server only with a report about that player. The limits are
// keyed by identity, so a reconnect does not reset them; a map change does (the plugin reloads).

new g_chatAt[FLUTE_MAX_PLAYERS + 1][FLUTE_CHAT_LINES];
new g_chatText[FLUTE_MAX_PLAYERS + 1][FLUTE_CHAT_LINES][FLUTE_CHAT_TEXT];
new bool:g_chatTeam[FLUTE_MAX_PLAYERS + 1][FLUTE_CHAT_LINES];
new g_chatCount[FLUTE_MAX_PLAYERS + 1];
new g_chatNext[FLUTE_MAX_PLAYERS + 1];

new g_reportAt[FLUTE_REPORT_LOG];
new g_reportBy[FLUTE_REPORT_LOG][FLUTE_REPORT_KEY];
new g_reportOn[FLUTE_REPORT_LOG][FLUTE_REPORT_KEY];
new g_reportNext;

stock bool:FluteIsReportCommand(const command[])
{
	new name[32];
	FluteGetStringCvar(CVAR_REPORT_COMMAND, name, charsmax(name));
	return name[0] && equali(command, name);
}

// Console form "flute_report [name]": a bare "report" is the game's own radio command.
public CmdReport(id)
{
	new name[2];
	FluteGetStringCvar(CVAR_REPORT_COMMAND, name, charsmax(name));
	if (!name[0] || !FluteIsValidClient(id))
	{
		return PLUGIN_HANDLED;
	}
	new search[32];
	read_args(search, charsmax(search));
	remove_quotes(search);
	trim(search);
	FluteCmdReport(id, search);
	return PLUGIN_HANDLED;
}

stock FluteReportRemember(id, const text[], bool:teamOnly)
{
	if (g_steam[id][0])
	{
		FluteChatPush(g_chatAt[id], g_chatText[id], g_chatTeam[id], g_chatCount[id], g_chatNext[id], get_systime(), text, teamOnly);
	}
}

stock FluteReportForget(id)
{
	g_chatCount[id] = 0;
	g_chatNext[id] = 0;
}

// search: part of a name; one match skips the player list.
stock FluteCmdReport(id, const search[])
{
	if (!g_steam[id][0])
	{
		FluteChat(id, "%L", id, "FLUTE_REPORT_NO_ID");
		return;
	}
	if (!FluteConfigured())
	{
		FluteChat(id, "%L", id, "FLUTE_NOT_CONFIGURED");
		return;
	}
	if (FluteReportLimited(id, ""))
	{
		return;
	}

	new title[64];
	formatex(title, charsmax(title), "%L", id, "FLUTE_REPORT_WHO");
	new menu = menu_create(title, "FluteReportTargetMenu");
	new players[32], count, name[32], info[12], added, only;
	get_players(players, count, "ch");
	for (new i = 0; i < count; i++)
	{
		new target = players[i];
		if (target == id || !g_steam[target][0])
		{
			continue;
		}
		get_user_name(target, name, charsmax(name));
		if (search[0] && containi(name, search) == -1)
		{
			continue;
		}
		num_to_str(get_user_userid(target), info, charsmax(info));
		menu_additem(menu, name, info);
		added++;
		only = target;
	}

	if (!added || (added == 1 && search[0]))
	{
		menu_destroy(menu);
		if (added)
		{
			FluteReportShowReasons(id, only);
		}
		else
		{
			FluteChat(id, "%L", id, search[0] ? "FLUTE_PLAYER_NOT_FOUND" : "FLUTE_REPORT_NOBODY");
		}
		return;
	}
	FluteReportDisplay(id, menu);
}

public FluteReportTargetMenu(id, menu, item)
{
	if (item < 0)
	{
		menu_destroy(menu);
		return PLUGIN_HANDLED;
	}
	new info[12], label[2], access, callback;
	menu_item_getinfo(menu, item, access, info, charsmax(info), label, charsmax(label), callback);
	menu_destroy(menu);

	new target = find_player("k", str_to_num(info));
	if (!target || !g_steam[target][0])
	{
		FluteChat(id, "%L", id, "FLUTE_REPORT_GONE");
		return PLUGIN_HANDLED;
	}
	FluteReportShowReasons(id, target);
	return PLUGIN_HANDLED;
}

stock FluteReportShowReasons(id, target)
{
	new reasons[256], code[48], label[64], info[64], name[32], title[96];
	FluteGetStringCvar(CVAR_REPORT_REASONS, reasons, charsmax(reasons));
	if (!FluteGetCsvToken(reasons, 0, code, charsmax(code)))
	{
		FluteReportSubmit(id, target, "");
		return;
	}

	get_user_name(target, name, charsmax(name));
	formatex(title, charsmax(title), "%L", id, "FLUTE_REPORT_WHY", name);
	new menu = menu_create(title, "FluteReportReasonMenu");
	new userid = get_user_userid(target);
	for (new i = 0; FluteGetCsvToken(reasons, i, code, charsmax(code)); i++)
	{
		FluteReportReasonLabel(id, code, label, charsmax(label));
		formatex(info, charsmax(info), "%d|%s", userid, code);
		menu_additem(menu, label, info);
	}
	FluteReportDisplay(id, menu);
}

// The lang file's FLUTE_REPORT_REASON_<CODE>, or the code itself for a reason the owner added.
stock FluteReportReasonLabel(id, const code[], label[], maxlen)
{
	new key[64];
	formatex(key, charsmax(key), "FLUTE_REPORT_REASON_%s", code);
	strtoupper(key);
	if (!LookupLangKey(label, maxlen, key, id))
	{
		copy(label, maxlen, code);
	}
}

public FluteReportReasonMenu(id, menu, item)
{
	if (item < 0)
	{
		menu_destroy(menu);
		return PLUGIN_HANDLED;
	}
	new info[64], label[2], access, callback;
	menu_item_getinfo(menu, item, access, info, charsmax(info), label, charsmax(label), callback);
	menu_destroy(menu);

	new userid[12], code[48];
	strtok(info, userid, charsmax(userid), code, charsmax(code), '|');
	new target = find_player("k", str_to_num(userid));
	if (!target || !g_steam[target][0])
	{
		FluteChat(id, "%L", id, "FLUTE_REPORT_GONE");
		return PLUGIN_HANDLED;
	}
	FluteReportSubmit(id, target, code);
	return PLUGIN_HANDLED;
}

stock FluteReportDisplay(id, menu)
{
	new text[32];
	formatex(text, charsmax(text), "%L", id, "FLUTE_MENU_BACK");
	menu_setprop(menu, MPROP_BACKNAME, text);
	formatex(text, charsmax(text), "%L", id, "FLUTE_MENU_NEXT");
	menu_setprop(menu, MPROP_NEXTNAME, text);
	formatex(text, charsmax(text), "%L", id, "FLUTE_MENU_EXIT");
	menu_setprop(menu, MPROP_EXITNAME, text);
	menu_display(id, menu);
}

stock bool:FluteReportLimited(id, const target[])
{
	new reporter[FLUTE_REPORT_KEY], bool:sameTarget;
	FlutePlayerKey(id, reporter, charsmax(reporter));
	new wait = FluteReportWait(g_reportAt, g_reportBy, g_reportOn, FLUTE_REPORT_LOG, reporter, target, get_systime(),
		get_pcvar_num(g_cvar[CVAR_REPORT_SAME_TARGET]), get_pcvar_num(g_cvar[CVAR_REPORT_MAX]),
		get_pcvar_num(g_cvar[CVAR_REPORT_WINDOW]), sameTarget);
	if (wait > 0)
	{
		FluteChat(id, "%L", id, sameTarget ? "FLUTE_REPORT_SAME" : "FLUTE_REPORT_MANY", wait);
	}
	return wait > 0;
}

stock FluteReportSubmit(id, target, const reason[])
{
	if (!FluteIsValidClient(id) || !g_steam[id][0])
	{
		return;
	}
	if (target == id || !FluteIsValidClient(target) || !g_steam[target][0])
	{
		FluteChat(id, "%L", id, "FLUTE_REPORT_GONE");
		return;
	}
	if (!FluteConfigured())
	{
		FluteChat(id, "%L", id, "FLUTE_NOT_CONFIGURED");
		return;
	}
	new reporter[FLUTE_REPORT_KEY], suspect[FLUTE_REPORT_KEY];
	FlutePlayerKey(id, reporter, charsmax(reporter));
	FlutePlayerKey(target, suspect, charsmax(suspect));
	if (FluteReportLimited(id, suspect))
	{
		return;
	}
	new now = get_systime();
	FluteReportRecord(g_reportAt, g_reportBy, g_reportOn, FLUTE_REPORT_LOG, g_reportNext, reporter, suspect, now);

	new name[64], targetName[64], map[64];
	get_user_name(id, name, charsmax(name));
	get_user_name(target, targetName, charsmax(targetName));
	get_mapname(map, charsmax(map));
	new EzJSON:chat = FluteRecentChatJson(g_chatAt[target], g_chatText[target], g_chatTeam[target], g_chatCount[target],
		g_chatNext[target], now, FLUTE_CHAT_SECONDS);
	new EzJSON:data = FluteReportData(g_idType[target], g_steam[target], targetName, reason, map, g_matchId,
		FluteCurrentRound(), max(get_user_frags(target), 0), get_user_deaths(target), chat);
	FluteEventPush("chat.report", g_idType[id], g_steam[id], name, data);
	FluteChat(id, "%L", id, "FLUTE_REPORT_SENT", targetName);
}
