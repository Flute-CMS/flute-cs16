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
	new title[64], name[32], info[16];
	get_user_name(target, name, charsmax(name));
	formatex(title, charsmax(title), "Manage %s", name);
	new menu = menu_create(title, "HandleGagActionMenu");
	num_to_str(target, info, charsmax(info));

	if (g_blockType[target])
	{
		menu_additem(menu, "View block", info);
		menu_additem(menu, "Remove block", info);
	}
	else
	{
		new times[192], token[32], itemText[64];
		FluteGetStringCvar(CVAR_GAG_TIMES, times, charsmax(times));
		for (new i = 0; FluteGetCsvToken(times, i, token, charsmax(token)); i++)
		{
			formatex(itemText, charsmax(itemText), "Gag %s (chat+voice)", token);
			menu_additem(menu, itemText, info);
		}
	}

	menu_display(id, menu);
}

public HandleGagActionMenu(id, menu, item)
{
	if (item == MENU_EXIT)
	{
		menu_destroy(menu);
		return PLUGIN_HANDLED;
	}

	new info[16], name[32], access, callback;
	menu_item_getinfo(menu, item, access, info, charsmax(info), name, charsmax(name), callback);
	menu_destroy(menu);

	new target = str_to_num(info);
	if (!FluteIsValidClient(target))
	{
		FluteChat(id, "%L", id, "FLUTE_PLAYER_NOT_FOUND");
		return PLUGIN_HANDLED;
	}

	if (g_blockType[target])
	{
		if (item == 0)
		{
			FluteChat(id, "%L", id, "FLUTE_BLOCK_INFO", g_blockType[target], g_blockExpired[target], g_blockReason[target], g_blockAdminNick[target]);
		}
		else
		{
			FluteRemoveBlock(target, id, true);
		}
		return PLUGIN_HANDLED;
	}

	new times[192], token[32], reason[FLUTE_MAX_REASON];
	FluteGetStringCvar(CVAR_GAG_TIMES, times, charsmax(times));
	if (FluteGetCsvToken(times, item, token, charsmax(token)))
	{
		FluteGetDefaultReason(reason, charsmax(reason));
		FluteApplyBlock(target, id, FluteParseDurationToken(token), FluteBlock_Both, reason, true);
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
		formatex(name, charsmax(name), "%s%s", g_personalMute[id][players[i]] ? "[muted] " : "", rawName);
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

	g_personalMute[id][target] = !g_personalMute[id][target];
	new targetName[32];
	get_user_name(target, targetName, charsmax(targetName));
	FluteChat(id, "%L", id, g_personalMute[id][target] ? "FLUTE_PERSONAL_MUTED" : "FLUTE_PERSONAL_UNMUTED", targetName);
	return PLUGIN_HANDLED;
}
