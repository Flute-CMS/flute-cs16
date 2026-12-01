#if defined _flute_players_included
	#endinput
#endif
#define _flute_players_included

// flute_players: the players array exactly as the next sync would send it.
public CmdPlayers(id, level, cid)
{
	if (!cmd_access(id, level, cid, 1))
	{
		return PLUGIN_HANDLED;
	}

	static text[8192];
	new EzJSON:players = FluteBuildPlayers();
	ezjson_serial_to_string(players, text, charsmax(text), true);
	ezjson_free(players);
	console_print(id, "%s", text);
	return PLUGIN_HANDLED;
}

public CmdKick(id, level, cid)
{
	if (!cmd_access(id, level, cid, 2))
	{
		return PLUGIN_HANDLED;
	}

	new targetArg[64], reason[128];
	read_argv(1, targetArg, charsmax(targetArg));
	FluteReadRestArgs(2, reason, charsmax(reason));

	new target = FluteFindPlayer(targetArg);
	if (!target)
	{
		console_print(id, "error: player not found");
		return PLUGIN_HANDLED;
	}

	if (get_user_flags(target) & ADMIN_IMMUNITY)
	{
		console_print(id, "error: player has immunity");
		return PLUGIN_HANDLED;
	}

	if (!reason[0])
	{
		copy(reason, charsmax(reason), "Kicked");
	}

	new safeReason[128];
	FluteEscapeServerArg(reason, safeReason, charsmax(safeReason));
	server_cmd("kick #%d ^"%s^"", get_user_userid(target), safeReason);
	console_print(id, "success: kicked");
	return PLUGIN_HANDLED;
}
