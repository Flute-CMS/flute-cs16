#if defined _flute_menu_included
	#endinput
#endif
#define _flute_menu_included

public CmdGagMenu(id, level, cid)
{
	if (!cmd_access(id, level, cid, 1))
	{
		return PLUGIN_HANDLED;
	}

	ShowGagMenu(id);
	return PLUGIN_HANDLED;
}

stock ShowGagMenu(id)
{
	if (!FluteUserHasCvarFlags(id, CVAR_GAG_ACCESS) && !FluteUserHasCvarFlags(id, CVAR_GAG_HIGH_ACCESS))
	{
		FluteChat(id, "%L", id, "FLUTE_NO_ACCESS");
		return;
	}

	new menu = menu_create("Flute Gag Manager", "HandleGagMenu");
	new players[32], count, name[32], info[8];
	get_players(players, count, "ch");

	for (new i = 0; i < count; i++)
	{
		num_to_str(players[i], info, charsmax(info));
		get_user_name(players[i], name, charsmax(name));
		menu_additem(menu, name, info);
	}

	menu_display(id, menu);
}

public HandleGagMenu(id, menu, item)
{
	if (item == MENU_EXIT)
	{
		menu_destroy(menu);
		return PLUGIN_HANDLED;
	}

	new info[8], name[32], access, callback;
	menu_item_getinfo(menu, item, access, info, charsmax(info), name, charsmax(name), callback);
	menu_destroy(menu);

	new target = str_to_num(info);
	if (!FluteIsValidClient(target))
	{
		FluteChat(id, "%L", id, "FLUTE_PLAYER_NOT_FOUND");
		return PLUGIN_HANDLED;
	}

	ShowGagActionMenu(id, target);
	return PLUGIN_HANDLED;
}

stock ShowGagActionMenu(id, target)
{
	new title[64], name[32];
	get_user_name(target, name, charsmax(name));
	formatex(title, charsmax(title), "Manage %s", name);
	new menu = menu_create(title, "HandleGagActionMenu");

	if (g_blockType[target])
	{
		FluteAddGagMenuItem(menu, "View block", target, "view", "");
		FluteAddGagMenuItem(menu, "Remove block", target, "remove", "");
		FluteAddGagMenuItem(menu, "Set type: chat", target, "type", "1");
		FluteAddGagMenuItem(menu, "Set type: voice", target, "type", "2");
		FluteAddGagMenuItem(menu, "Set type: chat+voice", target, "type", "3");

		new times[192], token[32], itemText[64];
		FluteGetStringCvar(CVAR_GAG_TIMES, times, charsmax(times));
		for (new i = 0; FluteGetCsvToken(times, i, token, charsmax(token)); i++)
		{
			formatex(itemText, charsmax(itemText), "Set time: %s", token);
			FluteAddGagMenuItem(menu, itemText, target, "time", token);
		}

		new reasons[256], reason[FLUTE_MAX_REASON];
		FluteGetStringCvar(CVAR_GAG_REASONS, reasons, charsmax(reasons));
		for (new i = 0; FluteGetCsvToken(reasons, i, reason, charsmax(reason)); i++)
		{
			formatex(itemText, charsmax(itemText), "Set reason: %s", reason);
			FluteAddGagMenuItem(menu, itemText, target, "reason", reason);
		}
	}
	else
	{
		new times[192], token[32], itemText[64];
		FluteGetStringCvar(CVAR_GAG_TIMES, times, charsmax(times));
		for (new i = 0; FluteGetCsvToken(times, i, token, charsmax(token)); i++)
		{
			formatex(itemText, charsmax(itemText), "Gag %s (chat+voice)", token);
			FluteAddGagMenuItem(menu, itemText, target, "create", token);
		}
	}

	menu_display(id, menu);
}

stock FluteAddGagMenuItem(menu, const text[], target, const action[], const value[])
{
	new info[96];
	formatex(info, charsmax(info), "%d|%s|%s", target, action, value);
	menu_additem(menu, text, info);
}

stock bool:FluteParseGagMenuInfo(const info[], &target, action[], actionLen, value[], valueLen)
{
	new targetText[8], pos, part;
	targetText[0] = 0;
	action[0] = 0;
	value[0] = 0;

	for (new i = 0; info[i]; i++)
	{
		if (info[i] == '|' && part < 2)
		{
			part++;
			pos = 0;
			continue;
		}

		if (part == 0 && pos < charsmax(targetText))
		{
			targetText[pos++] = info[i];
			targetText[pos] = 0;
		}
		else if (part == 1 && pos < actionLen)
		{
			action[pos++] = info[i];
			action[pos] = 0;
		}
		else if (part == 2 && pos < valueLen)
		{
			value[pos++] = info[i];
			value[pos] = 0;
		}
	}

	target = str_to_num(targetText);
	return bool:(target > 0 && action[0] != 0);
}

public HandleGagActionMenu(id, menu, item)
{
	if (item == MENU_EXIT)
	{
		menu_destroy(menu);
		return PLUGIN_HANDLED;
	}

	new info[96], name[64], access, callback;
	menu_item_getinfo(menu, item, access, info, charsmax(info), name, charsmax(name), callback);
	menu_destroy(menu);

	new target, action[16], value[FLUTE_MAX_REASON];
	if (!FluteParseGagMenuInfo(info, target, action, charsmax(action), value, charsmax(value)))
	{
		return PLUGIN_HANDLED;
	}

	if (!FluteIsValidClient(target))
	{
		FluteChat(id, "%L", id, "FLUTE_PLAYER_NOT_FOUND");
		return PLUGIN_HANDLED;
	}

	if (g_blockType[target])
	{
		if (equal(action, "view"))
		{
			FluteChat(id, "%L", id, "FLUTE_BLOCK_INFO", g_blockType[target], g_blockExpired[target], g_blockReason[target], g_blockAdminNick[target]);
		}
		else if (equal(action, "remove"))
		{
			FluteRemoveBlock(target, id, true);
		}
		else if (equal(action, "type"))
		{
			FluteUpdateBlock(target, id, g_blockLength[target], str_to_num(value), g_blockReason[target], true);
		}
		else if (equal(action, "time"))
		{
			FluteUpdateBlock(target, id, FluteParseDurationToken(value), g_blockType[target], g_blockReason[target], true);
		}
		else if (equal(action, "reason"))
		{
			FluteUpdateBlock(target, id, g_blockLength[target], g_blockType[target], value, true);
		}
		return PLUGIN_HANDLED;
	}

	if (equal(action, "create"))
	{
		new reason[FLUTE_MAX_REASON];
		FluteGetDefaultReason(reason, charsmax(reason));
		FluteApplyBlock(target, id, FluteParseDurationToken(value), FluteBlock_Both, reason, true);
	}

	return PLUGIN_HANDLED;
}

stock ShowPersonalMuteMenu(id)
{
	new menu = menu_create("Personal mute", "HandlePersonalMuteMenu");
	new players[32], count, name[48], rawName[32], info[8];
	get_players(players, count, "ch");

	for (new i = 0; i < count; i++)
	{
		if (players[i] == id)
		{
			continue;
		}

		num_to_str(players[i], info, charsmax(info));
		get_user_name(players[i], rawName, charsmax(rawName));
		formatex(name, charsmax(name), "%s%s", g_personalMuteType[id][players[i]] ? "[muted] " : "", rawName);
		menu_additem(menu, name, info);
	}

	menu_display(id, menu);
}

public HandlePersonalMuteMenu(id, menu, item)
{
	if (item == MENU_EXIT)
	{
		menu_destroy(menu);
		return PLUGIN_HANDLED;
	}

	new info[8], name[32], access, callback;
	menu_item_getinfo(menu, item, access, info, charsmax(info), name, charsmax(name), callback);
	menu_destroy(menu);

	new target = str_to_num(info);
	if (!FluteIsValidClient(target))
	{
		FluteChat(id, "%L", id, "FLUTE_PLAYER_NOT_FOUND");
		return PLUGIN_HANDLED;
	}

	ShowPersonalMuteActionMenu(id, target);
	return PLUGIN_HANDLED;
}

stock ShowPersonalMuteActionMenu(id, target)
{
	new targetName[32];
	get_user_name(target, targetName, charsmax(targetName));
	new title[64], info[16];
	formatex(title, charsmax(title), "Mute %s", targetName);
	new menu = menu_create(title, "HandlePersonalMuteActionMenu");

	formatex(info, charsmax(info), "%d|1", target);
	menu_additem(menu, "Mute chat", info);
	formatex(info, charsmax(info), "%d|2", target);
	menu_additem(menu, "Mute voice", info);
	formatex(info, charsmax(info), "%d|3", target);
	menu_additem(menu, "Mute chat+voice", info);
	formatex(info, charsmax(info), "%d|0", target);
	menu_additem(menu, "Unmute", info);
	menu_display(id, menu);
}

public HandlePersonalMuteActionMenu(id, menu, item)
{
	if (item == MENU_EXIT)
	{
		menu_destroy(menu);
		return PLUGIN_HANDLED;
	}

	new info[16], name[32], access, callback;
	menu_item_getinfo(menu, item, access, info, charsmax(info), name, charsmax(name), callback);
	menu_destroy(menu);

	new targetText[8], typeText[4], split = contain(info, "|");
	if (split <= 0)
	{
		return PLUGIN_HANDLED;
	}

	copyc(targetText, charsmax(targetText), info, '|');
	copy(typeText, charsmax(typeText), info[split + 1]);

	new target = str_to_num(targetText);
	if (!FluteIsValidClient(target))
	{
		FluteChat(id, "%L", id, "FLUTE_PLAYER_NOT_FOUND");
		return PLUGIN_HANDLED;
	}

	new type = str_to_num(typeText);
	g_personalMuteType[id][target] = type;

	new targetName[32];
	get_user_name(target, targetName, charsmax(targetName));
	FluteChat(id, "%L", id, type ? "FLUTE_PERSONAL_MUTED" : "FLUTE_PERSONAL_UNMUTED", targetName);
	return PLUGIN_HANDLED;
}
