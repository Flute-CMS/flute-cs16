#if defined _flute_access_included
	#endinput
#endif
#define _flute_access_included

// Access model: site roles (GET /link/players/steam:...) and native group grants (group.add) are both
// mapped to AMXX flags through configs/plugins/FluteConnect/flute_groups.ini. Only flags this plugin added
// are ever removed, so users.ini admins keep theirs.

stock FluteLoadGroups()
{
	g_groupCount = 0;
	new path[160];
	get_configsdir(path, charsmax(path));
	format(path, charsmax(path), "%s/plugins/FluteConnect/flute_groups.ini", path);

	new file = fopen(path, "rt");
	if (!file)
	{
		FluteDebug("%s not found: no group -> flags mapping", path);
		return;
	}

	new line[160], name[32], flags[FLUTE_MAX_FLAGS];
	while (!feof(file) && g_groupCount < FLUTE_MAX_GROUPS)
	{
		fgets(file, line, charsmax(line));
		trim(line);
		if (!line[0] || line[0] == ';' || (line[0] == '/' && line[1] == '/'))
		{
			continue;
		}
		if (parse(line, name, charsmax(name), flags, charsmax(flags)) < 2 || !name[0])
		{
			continue;
		}
		copy(g_groupName[g_groupCount], charsmax(g_groupName[]), name);
		g_groupFlags[g_groupCount] = read_flags(flags);
		g_groupCount++;
	}
	fclose(file);
	FluteDebug("loaded %d group mappings", g_groupCount);
}

// Flag bits for a group name (case-insensitive), -1 when unmapped.
stock FluteGroupFlags(const group[])
{
	for (new i = 0; i < g_groupCount; i++)
	{
		if (equali(g_groupName[i], group))
		{
			return g_groupFlags[i];
		}
	}
	return -1;
}

// --- native grants (state.inc "grants") ---

stock FluteGrantAdd(const steam[], const group[], until)
{
	FluteGrantRemove(steam, group);
	new EzJSON:item = ezjson_init_object();
	ezjson_object_set_string(item, "steam", steam);
	ezjson_object_set_string(item, "group", group);
	ezjson_object_set_number(item, "until", until);
	ezjson_array_append_value(g_stGrants, item);
	ezjson_free(item);
	FluteStateDirty();
}

stock FluteGrantRemove(const steam[], const group[])
{
	new s[FLUTE_MAX_STEAM], g[64];
	for (new i = ezjson_array_get_count(g_stGrants) - 1; i >= 0; i--)
	{
		new EzJSON:item = ezjson_array_get_value(g_stGrants, i);
		ezjson_object_get_string(item, "steam", s, charsmax(s));
		ezjson_object_get_string(item, "group", g, charsmax(g));
		ezjson_free(item);
		if (equal(s, steam) && equali(g, group))
		{
			ezjson_array_remove(g_stGrants, i);
			FluteStateDirty();
		}
	}
}

stock FluteGrantsPrune()
{
	new now = get_systime();
	for (new i = ezjson_array_get_count(g_stGrants) - 1; i >= 0; i--)
	{
		new EzJSON:item = ezjson_array_get_value(g_stGrants, i);
		new until = ezjson_object_get_number(item, "until");
		ezjson_free(item);
		if (until > 0 && until <= now)
		{
			ezjson_array_remove(g_stGrants, i);
			FluteStateDirty();
		}
	}
}

stock FluteGrantFlags(const steam[])
{
	new bits, now = get_systime(), s[FLUTE_MAX_STEAM], g[64];
	if (!steam[0])
	{
		return 0;
	}
	for (new i = 0, n = ezjson_array_get_count(g_stGrants); i < n; i++)
	{
		new EzJSON:item = ezjson_array_get_value(g_stGrants, i);
		ezjson_object_get_string(item, "steam", s, charsmax(s));
		ezjson_object_get_string(item, "group", g, charsmax(g));
		new until = ezjson_object_get_number(item, "until");
		ezjson_free(item);
		if (equal(s, steam) && (until <= 0 || until > now))
		{
			new flags = FluteGroupFlags(g);
			if (flags > 0)
			{
				bits |= flags;
			}
		}
	}
	return bits;
}

// Recomputes wanted flags (site roles + grants) and applies the difference.
stock FluteReapplyFlags(index)
{
	if (!FluteIsValidClient(index))
	{
		return;
	}
	new key[FLUTE_MAX_STEAM];
	FlutePlayerKey(index, key, charsmax(key));
	// Site roles map through the same file: a privileged flag only comes from users.ini unless the owner allows it.
	new want = (g_roleFlags[index] | FluteGrantFlags(key)) & ~FluteForbiddenFlags();
	new have = get_user_flags(index);
	new add = want & ~have;
	new drop = g_addedFlags[index] & ~want;
	if (drop)
	{
		remove_user_flags(index, drop);
	}
	if (add)
	{
		set_user_flags(index, add);
	}
	g_addedFlags[index] = (g_addedFlags[index] | add) & want;
	get_flags(want, g_accessFlags[index], charsmax(g_accessFlags[]));
}

public FluteReapplyFlagsTask(taskId)
{
	new index = taskId - FLUTE_TASK_FLAGS;
	// admin.sma wiped every flag (name change / amx_reloadadmins); start tracking from scratch.
	g_addedFlags[index] = 0;
	FluteReapplyFlags(index);
}

public FluteReapplyAllFlags()
{
	for (new id = 1; id <= FLUTE_MAX_PLAYERS; id++)
	{
		if (FluteIsValidClient(id))
		{
			g_addedFlags[id] = 0;
			FluteReapplyFlags(id);
		}
	}
}

// Groups reported in sync: every mapped group whose flags the player fully has.
stock FluteAppendPlayerGroups(index, EzJSON:list)
{
	new flags = get_user_flags(index);
	for (new i = 0; i < g_groupCount; i++)
	{
		if (g_groupFlags[i] && (flags & g_groupFlags[i]) == g_groupFlags[i])
		{
			ezjson_array_append_string(list, g_groupName[i]);
		}
	}
}

// What group.add grants natively, as a player's list reports it: a group without flags never shows on a player.
// vip:/admin: groups belong to other plugins and no list can name them, so with either template set there is no
// whole list to send (EzInvalid_JSON).
stock EzJSON:FluteServerGroups()
{
	new command[8];
	FluteGetStringCvar(CVAR_VIP_ADD_CMD, command, charsmax(command));
	if (command[0])
	{
		return EzInvalid_JSON;
	}
	FluteGetStringCvar(CVAR_ADMIN_ADD_CMD, command, charsmax(command));
	if (command[0])
	{
		return EzInvalid_JSON;
	}

	new EzJSON:list = ezjson_init_array();
	new names[256];
	FluteGetStringCvar(CVAR_GROUP_FORBIDDEN_NAMES, names, charsmax(names));
	new forbidden = FluteForbiddenFlags();
	for (new i = 0; i < g_groupCount; i++)
	{
		if (g_groupFlags[i] && !FluteGrantForbidden(g_groupName[i], g_groupFlags[i], forbidden, names))
		{
			ezjson_array_append_string(list, g_groupName[i]);
		}
	}
	return list;
}

// --- player card ---

stock FluteRequestAccess(index, bool:force = false)
{
	if (!FluteIsValidClient(index) || !g_steam[index][0] || get_pcvar_num(g_cvar[CVAR_ACCESS_ENABLED]) <= 0)
	{
		return;
	}
	if (!force && g_accessLoadedAt[index] > 0 && get_systime() - g_accessLoadedAt[index] < get_pcvar_num(g_cvar[CVAR_ACCESS_CACHE]))
	{
		return;
	}
	FluteRequestPlayerCard(index, FluteReq_Player);
}

stock FluteRequestPlayerCard(index, kind)
{
	new route[160], identity[96];
	FluteIdentityQuery(g_idType[index], g_steam[index], identity, charsmax(identity));
	formatex(route, charsmax(route), "/players/%s", identity);
	new ud[FLUTE_UD_SIZE];
	ud[0] = kind;
	ud[1] = index;
	ud[2] = get_user_userid(index);
	FluteApiRequest("GET", route, "FluteOnPlayerCard", EzInvalid_JSON, ud, sizeof(ud));
}

public FluteOnPlayerCard(EzHttpRequest:request)
{
	new ud[FLUTE_UD_SIZE], error[64], EzJSON:root, EzJSON:data;
	ezhttp_get_user_data(request, ud);
	new index = ud[1];
	FluteReadResponse(request, root, data, error, charsmax(error));
	if (!FluteIsValidClient(index) || get_user_userid(index) != ud[2])
	{
		FluteFreeResponse(root, data);
		return;
	}

	if (ud[0] == FluteReq_Balance)
	{
		FluteShowBalance(index, data, error);
		FluteFreeResponse(root, data);
		return;
	}

	if (error[0] || !ezjson_is_object(data))
	{
		FluteDebug("player card for %s failed: %s", g_steam[index], error);
		FluteFreeResponse(root, data);
		return;
	}

	FluteApplyPlayerCard(index, data);
	FluteFreeResponse(root, data);
}

stock FluteApplyPlayerCard(index, EzJSON:card)
{
	g_accessLoadedAt[index] = get_systime();
	g_fluteUserId[index] = ezjson_object_get_bool(card, "linked") ? ezjson_object_get_number(card, "user_id") : 0;
	g_roleFlags[index] = 0;
	g_services[index][0] = 0;
	g_adminLevel[index] = get_pcvar_num(g_cvar[CVAR_DEFAULT_ADMIN_LEVEL]);

	new EzJSON:roles = ezjson_object_get_value(card, "roles");
	if (ezjson_is_array(roles))
	{
		new services[FLUTE_MAX_SERVICES], role[48];
		for (new i = 0, n = ezjson_array_get_count(roles); i < n; i++)
		{
			new EzJSON:item = ezjson_array_get_value(roles, i);
			ezjson_object_get_string(item, "name", role, charsmax(role));
			new priority = ezjson_object_get_number(item, "priority");
			ezjson_free(item);
			if (!role[0])
			{
				continue;
			}
			new flags = FluteGroupFlags(role);
			if (flags > 0)
			{
				g_roleFlags[index] |= flags;
			}
			if (priority > g_adminLevel[index])
			{
				g_adminLevel[index] = priority;
			}
			format(services, charsmax(services), "%s%s%s", services, services[0] ? "," : "", role);
		}
		if (services[0])
		{
			formatex(g_services[index], charsmax(g_services[]), ",%s,", services);
		}
	}
	if (roles != EzInvalid_JSON)
	{
		ezjson_free(roles);
	}

	FluteReapplyFlags(index);

	new ret;
	ExecuteForward(g_forwardAccessLoaded, ret, index, g_fluteUserId[index], g_adminLevel[index], g_accessFlags[index], g_services[index]);
}

public CmdSyncAccess(id, level, cid)
{
	if (!cmd_access(id, level, cid, 1))
	{
		return PLUGIN_HANDLED;
	}

	for (new player = 1; player <= FLUTE_MAX_PLAYERS; player++)
	{
		FluteRequestAccess(player, true);
	}
	console_print(id, "[FluteConnect] access refresh requested.");
	return PLUGIN_HANDLED;
}
