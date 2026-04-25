#if defined _flute_players_included
	#endinput
#endif
#define _flute_players_included

stock FluteBuildPlayerJson(index, buffer[], maxlen)
{
	new name[32], authid[35], ip[64], eName[96], ping, loss;
	get_user_name(index, name, charsmax(name));
	FluteGetAuthId(index, authid, charsmax(authid));
	get_user_ip(index, ip, charsmax(ip), 1);
	get_user_ping(index, ping, loss);
	FluteEscapeJson(name, eName, charsmax(eName));

	formatex(buffer, maxlen,
		"{^"slot^":%d,^"userid^":%d,^"name^":^"%s^",^"steamid^":^"%s^",^"ip^":^"%s^",^"frags^":%d,^"deaths^":%d,^"score^":%d,^"ping^":%d,^"team^":%d,^"joined_at^":%d}",
		index,
		get_user_userid(index),
		eName,
		authid,
		ip,
		get_user_frags(index),
		get_user_deaths(index),
		get_user_frags(index) - get_user_deaths(index),
		ping,
		get_user_team(index),
		g_joinedAt[index]
	);
}

stock FluteBuildPlayersArray(buffer[], maxlen)
{
	new players[32], count, item[512];
	get_players(players, count, "ch");
	copy(buffer, maxlen, "[");

	for (new i = 0; i < count; i++)
	{
		FluteBuildPlayerJson(players[i], item, charsmax(item));
		format(buffer, maxlen, "%s%s%s", buffer, i > 0 ? "," : "", item);
	}

	format(buffer, maxlen, "%s]", buffer);
}

public CmdPlayers(id, level, cid)
{
	if (!cmd_access(id, level, cid, 1))
	{
		return PLUGIN_HANDLED;
	}

	new arg[64];
	read_argv(1, arg, charsmax(arg));

	if (arg[0])
	{
		new target = FluteFindPlayer(arg);
		if (!target)
		{
			console_print(id, "{^"status^":^"error^",^"message^":^"player_not_found^"}");
			return PLUGIN_HANDLED;
		}

		new item[512];
		FluteBuildPlayerJson(target, item, charsmax(item));
		console_print(id, item);
		return PLUGIN_HANDLED;
	}

	static players[FLUTE_MAX_JSON];
	FluteBuildPlayersArray(players, charsmax(players));
	console_print(id, players);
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
