#if defined _flute_chat_included
	#endinput
#endif
#define _flute_chat_included

public FluteOnSay(id)
{
	if (!FluteIsValidClient(id))
	{
		return PLUGIN_CONTINUE;
	}

	new text[192];
	read_args(text, charsmax(text));
	remove_quotes(text);

	if (!text[0])
	{
		return PLUGIN_HANDLED;
	}

	if (FluteHandleChatCommand(id, text))
	{
		return PLUGIN_HANDLED;
	}

	if (equali(text, "/gag"))
	{
		ShowGagMenu(id);
		return PLUGIN_HANDLED;
	}

	if (equali(text, "/mute"))
	{
		ShowPersonalMuteMenu(id);
		return PLUGIN_HANDLED;
	}

	if (equali(text, "/sorry"))
	{
		HandleSorry(id);
		return PLUGIN_HANDLED;
	}

	if (FluteIsBlocked(id, FluteBlock_Chat))
	{
		FluteChat(id, "%L", id, "FLUTE_BLOCKED_CHAT", g_blockReason[id]);
		return PLUGIN_HANDLED;
	}

	FluteReportRemember(id, text, false);
	if (get_pcvar_num(g_cvar[CVAR_CHAT_INTERCEPT]) <= 0)
	{
		return PLUGIN_CONTINUE;
	}

	return FluteRelayChat(id, text, false);
}

public FluteOnSayTeam(id)
{
	if (!FluteIsValidClient(id))
	{
		return PLUGIN_CONTINUE;
	}

	new text[192];
	read_args(text, charsmax(text));
	remove_quotes(text);

	if (!text[0])
	{
		return PLUGIN_HANDLED;
	}

	if (FluteIsBlocked(id, FluteBlock_Chat))
	{
		FluteChat(id, "%L", id, "FLUTE_BLOCKED_CHAT", g_blockReason[id]);
		return PLUGIN_HANDLED;
	}

	FluteReportRemember(id, text, true);
	if (get_pcvar_num(g_cvar[CVAR_CHAT_INTERCEPT]) <= 0)
	{
		return PLUGIN_CONTINUE;
	}

	return FluteRelayChat(id, text, true);
}

// /link CODE, /login, /balance, /menu, /flute, /settings, /report [name] — with "/" or "!".
stock bool:FluteHandleChatCommand(id, const text[])
{
	if (text[0] != '/' && text[0] != '!')
	{
		return false;
	}

	new command[16], arg[32];
	parse(text[1], command, charsmax(command), arg, charsmax(arg));

	if (equali(command, "link"))
	{
		FluteCmdLink(id, arg);
	}
	else if (equali(command, "login"))
	{
		FluteCmdLogin(id);
	}
	else if (equali(command, "balance"))
	{
		FluteCmdBalance(id);
	}
	else if (g_menuEnabled && (equali(command, "menu") || equali(command, "flute")))
	{
		FluteCmdMenu(id, "");
	}
	else if (g_menuEnabled && equali(command, "settings"))
	{
		FluteCmdMenu(id, "core.settings");
	}
	else if (FluteIsReportCommand(command))
	{
		new search[32];
		copy(search, charsmax(search), text[1 + strlen(command)]);
		trim(search);
		remove_quotes(search);
		FluteCmdReport(id, search);
	}
	else
	{
		return false;
	}
	return true;
}

stock FluteRelayChat(sender, const text[], bool:teamOnly)
{
	new name[32], message[224];
	get_user_name(sender, name, charsmax(name));

	if (teamOnly)
	{
		formatex(message, charsmax(message), "^1(TEAM) ^3%s^1 :  %s", name, text);
	}
	else
	{
		formatex(message, charsmax(message), "^3%s^1 :  %s", name, text);
	}

	for (new i = 1; i <= FLUTE_MAX_PLAYERS; i++)
	{
		if (!FluteCanReceiveComms(i, sender, FluteBlock_Chat, teamOnly))
		{
			continue;
		}

		client_print_color(i, sender, message);
	}

	return PLUGIN_HANDLED;
}

stock HandleSorry(id)
{
	if (!FluteIsBlocked(id, FluteBlock_Both))
	{
		return;
	}

	new now = get_systime();
	if (g_sorryNextAt[id] > now)
	{
		FluteChat(id, "%L", id, "FLUTE_SORRY_WAIT", g_sorryNextAt[id] - now);
		return;
	}

	new name[32];
	get_user_name(id, name, charsmax(name));

	for (new admin = 1; admin <= FLUTE_MAX_PLAYERS; admin++)
	{
		if (FluteIsValidClient(admin) && is_user_admin(admin))
		{
			FluteChat(admin, "%L", admin, "FLUTE_SORRY_ADMIN", name);
		}
	}

	g_sorryNextAt[id] = now + get_pcvar_num(g_cvar[CVAR_SORRY_COOLDOWN]);
	FluteChat(id, "%L", id, "FLUTE_SORRY_SENT");
}
