#if defined _flute_actions_included
	#endinput
#endif
#define _flute_actions_included

// Action vocabulary (PROTOCOL §5) mapped onto this plugin: the local comms engine, AMXX flags,
// and configurable console-command templates for ban/VIP/admin/economy plugins.

stock FluteArgString(EzJSON:args, const key[], output[], maxlen)
{
	output[0] = 0;
	if (args == EzInvalid_JSON || !ezjson_is_object(args))
	{
		return;
	}
	new EzJSON:value = ezjson_object_get_value(args, key);
	if (value == EzInvalid_JSON)
	{
		return;
	}
	switch (ezjson_get_type(value))
	{
		case EzJSONString: ezjson_get_string(value, output, maxlen);
		case EzJSONNumber:
		{
			new Float:number = ezjson_get_real(value);
			if (number == float(floatround(number)))
			{
				formatex(output, maxlen, "%d", floatround(number));
			}
			else
			{
				formatex(output, maxlen, "%.2f", number);
			}
		}
	}
	ezjson_free(value);
}

stock FluteArgInt(EzJSON:args, const key[], fallback = 0)
{
	new text[32];
	FluteArgString(args, key, text, charsmax(text));
	return text[0] ? str_to_num(text) : fallback;
}

stock bool:FluteTemplateSet(FluteCvar:key)
{
	new value[8];
	get_pcvar_string(g_cvar[key], value, charsmax(value));
	trim(value);
	return value[0] != 0;
}

// Runs a configured command template; false when the template is empty.
stock bool:FluteRunTemplate(FluteCvar:key, index = 0, const steam2[] = "", const name[] = "", const reason[] = "",
	seconds = 0, const group[] = "", const amount[] = "", const currency[] = "", const admin[] = "", const ref[] = "")
{
	new template[256], command[512];
	FluteGetStringCvar(key, template, charsmax(template));
	if (!template[0])
	{
		return false;
	}
	FluteRenderTemplate(template, command, charsmax(command), index, steam2, name, reason, seconds, group, amount, currency, admin, ref);
	FluteDebug("template: %s", command);
	server_cmd("%s", command);
	return true;
}

// platform.capabilities.actions — only what this server can really do.
stock EzJSON:FluteCapabilityActions()
{
	new EzJSON:list = ezjson_init_array();
	if (get_pcvar_num(g_cvar[CVAR_ALLOW_RAW]) > 0)
	{
		ezjson_array_append_string(list, "raw");
	}
	static const always[][] =
	{
		"player.kick", "message.player", "message.broadcast", "message.title", "notify.player",
		"group.add", "group.remove", "admin.reload", "menu.refresh"
	};
	for (new i = 0; i < sizeof(always); i++)
	{
		ezjson_array_append_string(list, always[i]);
	}
	if (get_pcvar_num(g_cvar[CVAR_COMMS_ENABLED]) > 0)
	{
		ezjson_array_append_string(list, "comms.gag");
		ezjson_array_append_string(list, "comms.mute");
		ezjson_array_append_string(list, "comms.unblock");
	}
	if (FluteTemplateSet(CVAR_BAN_CMD) || FluteTemplateSet(CVAR_BAN_OFFLINE_CMD))
	{
		ezjson_array_append_string(list, "ban.apply");
	}
	if (FluteTemplateSet(CVAR_UNBAN_CMD))
	{
		ezjson_array_append_string(list, "ban.lift");
	}
	if (FluteTemplateSet(CVAR_ECONOMY_DEPOSIT_CMD))
	{
		ezjson_array_append_string(list, "economy.deposit");
	}
	if (FluteTemplateSet(CVAR_ECONOMY_WITHDRAW_CMD))
	{
		ezjson_array_append_string(list, "economy.withdraw");
	}
	if (FluteTemplateSet(CVAR_VIP_RELOAD_CMD))
	{
		ezjson_array_append_string(list, "vip.reload");
	}
	return list;
}

// Returns FluteOut_*; reason is set for failures.
// steam: the id for command templates; idKey: FluteIdentityKey, for the plugin's own state.
stock FluteRunAction(const action[], EzJSON:args, const steam[], const idKey[], const playerName[], index, reason[], maxlen)
{
	new name[64];
	if (index)
	{
		get_user_name(index, name, charsmax(name));
	}
	else
	{
		copy(name, charsmax(name), playerName);
	}

	if (equal(action, "player.kick"))
	{
		if (!steam[0]) return FluteFail(reason, maxlen, "invalid_args");
		if (!index) return FluteOut_Offline;
		new text[128], safe[128];
		FluteArgString(args, "reason", text, charsmax(text));
		FluteEscapeServerArg(text[0] ? text : "Kicked", safe, charsmax(safe));
		server_cmd("kick #%d ^"%s^"", get_user_userid(index), safe);
		return FluteOut_Done;
	}

	if (equal(action, "message.player") || equal(action, "message.broadcast"))
	{
		new text[192], clean[176];
		FluteArgString(args, "text", text, charsmax(text));
		if (!text[0]) return FluteFail(reason, maxlen, "invalid_args");
		FluteCleanText(text, clean, charsmax(clean));
		if (equal(action, "message.broadcast"))
		{
			FluteChat(0, "%s", clean);
			return FluteOut_Done;
		}
		if (!steam[0]) return FluteFail(reason, maxlen, "invalid_args");
		if (!index) return FluteOut_Offline;
		FluteChat(index, "%s", clean);
		return FluteOut_Done;
	}

	if (equal(action, "message.title") || equal(action, "notify.player"))
	{
		new bool:notify = bool:equal(action, "notify.player");
		new title[128], text[128];
		FluteArgString(args, "title", title, charsmax(title));
		FluteArgString(args, notify ? "text" : "subtitle", text, charsmax(text));
		if (!title[0] && !text[0]) return FluteFail(reason, maxlen, "invalid_args");
		if ((notify || steam[0]) && !index)
		{
			return steam[0] ? FluteOut_Offline : FluteFail(reason, maxlen, "invalid_args");
		}
		new stay = clamp(FluteArgInt(args, "stay", 5), 1, 30);
		new fadeIn = clamp(FluteArgInt(args, "fade_in", 0), 0, 5);
		new fadeOut = clamp(FluteArgInt(args, "fade_out", 1), 0, 5);
		FluteShowTitle(index, title, text, stay, fadeIn, fadeOut);
		if (notify)
		{
			new line[256];
			formatex(line, charsmax(line), title[0] ? "%s: %s" : "%s%s", title, text);
			new clean[176];
			FluteCleanText(line, clean, charsmax(clean));
			FluteChat(index, "%s", clean);
		}
		return FluteOut_Done;
	}

	// The site moderator's name and the site's handle of the sanction; a site may send neither.
	new by[65], ref[FLUTE_MAX_REF];
	FluteArgString(args, "admin", by, charsmax(by));
	FluteArgString(args, "ref", ref, charsmax(ref));

	if (equal(action, "comms.gag") || equal(action, "comms.mute") || equal(action, "comms.unblock"))
	{
		if (get_pcvar_num(g_cvar[CVAR_COMMS_ENABLED]) <= 0) return FluteFail(reason, maxlen, "unsupported_action");
		if (!steam[0]) return FluteFail(reason, maxlen, "invalid_args");

		if (equal(action, "comms.unblock"))
		{
			new typeText[16];
			FluteArgString(args, "type", typeText, charsmax(typeText));
			new type = FluteBlock_Both;
			if (equal(typeText, "gag")) type = FluteBlock_Chat;
			else if (equal(typeText, "mute")) type = FluteBlock_Voice;
			else if (typeText[0] && !equal(typeText, "all")) return FluteFail(reason, maxlen, "invalid_args");
			FluteCommsUnblockSteam(idKey, index, type, ref);
			return FluteOut_Done;
		}

		new text[FLUTE_MAX_REASON];
		FluteArgString(args, "reason", text, charsmax(text));
		new seconds = max(0, FluteArgInt(args, "duration", 0));
		new type = equal(action, "comms.gag") ? FluteBlock_Chat : FluteBlock_Voice;
		FluteCommsBlockSteam(idKey, index, type, seconds, text[0] ? text : FLUTE_DEFAULT_REASON, by[0] ? by : "Flute", ref);
		return FluteOut_Done;
	}

	if (equal(action, "ban.apply"))
	{
		if (!steam[0]) return FluteFail(reason, maxlen, "invalid_args");
		new text[FLUTE_MAX_REASON];
		FluteArgString(args, "reason", text, charsmax(text));
		new seconds = max(0, FluteArgInt(args, "duration", 0));
		if (index && FluteRunTemplate(CVAR_BAN_CMD, index, steam, name, text, seconds, "", "", "", by, ref))
		{
			FluteEchoExpect(idKey, "ban", false, ref);
			return FluteOut_Done;
		}
		if (FluteRunTemplate(CVAR_BAN_OFFLINE_CMD, index, steam, name, text, seconds, "", "", "", by, ref))
		{
			FluteEchoExpect(idKey, "ban", false, ref);
			if (index)
			{
				server_cmd("kick #%d ^"Banned^"", get_user_userid(index));
			}
			return FluteOut_Done;
		}
		return FluteFail(reason, maxlen, "unsupported_action");
	}

	if (equal(action, "ban.lift"))
	{
		if (!steam[0]) return FluteFail(reason, maxlen, "invalid_args");
		return FluteRunTemplate(CVAR_UNBAN_CMD, index, steam, name, "", 0, "", "", "", by, ref) ? FluteOut_Done : FluteFail(reason, maxlen, "unsupported_action");
	}

	if (equal(action, "group.add") || equal(action, "group.remove"))
	{
		return FluteRunGroupAction(bool:equal(action, "group.add"), args, steam, idKey, name, index, reason, maxlen);
	}

	if (equal(action, "economy.deposit") || equal(action, "economy.withdraw"))
	{
		if (!steam[0]) return FluteFail(reason, maxlen, "invalid_args");
		new amount[32], currency[32];
		FluteArgString(args, "amount", amount, charsmax(amount));
		FluteArgString(args, "currency", currency, charsmax(currency));
		if (!amount[0] || str_to_float(amount) <= 0.0) return FluteFail(reason, maxlen, "invalid_args");
		new FluteCvar:key = equal(action, "economy.deposit") ? CVAR_ECONOMY_DEPOSIT_CMD : CVAR_ECONOMY_WITHDRAW_CMD;
		if (!FluteTemplateSet(key)) return FluteFail(reason, maxlen, "unsupported_action");
		// Templates with {userid} only make sense for an online player.
		new template[256];
		FluteGetStringCvar(key, template, charsmax(template));
		if (!index && contain(template, "{userid}") != -1) return FluteOut_Offline;
		FluteRunTemplate(key, index, steam, name, "", 0, "", amount, currency);
		return FluteOut_Done;
	}

	if (equal(action, "admin.reload"))
	{
		FluteRunTemplate(CVAR_ADMIN_RELOAD_CMD);
		// amx_reloadadmins resets every player's flags: put ours back afterwards.
		remove_task(FLUTE_TASK_FLAGS_ALL);
		set_task(1.0, "FluteReapplyAllFlags", FLUTE_TASK_FLAGS_ALL);
		return FluteOut_Done;
	}

	if (equal(action, "vip.reload"))
	{
		return FluteRunTemplate(CVAR_VIP_RELOAD_CMD) ? FluteOut_Done : FluteFail(reason, maxlen, "unsupported_action");
	}

	if (equal(action, "menu.refresh"))
	{
		if (index)
		{
			FluteMenuForget(index);
		}
		else if (!steam[0])
		{
			for (new id = 1; id <= FLUTE_MAX_PLAYERS; id++)
			{
				FluteMenuForget(id);
			}
		}
		return FluteOut_Done;
	}

	return FluteFail(reason, maxlen, "unsupported_action");
}

stock FluteFail(reason[], maxlen, const code[])
{
	copy(reason, maxlen, code);
	return FluteOut_Failed;
}

// HUD title for one player (index > 0) or everyone (0). DHUD survives other plugins' HUD channels.
stock FluteShowTitle(index, const title[], const subtitle[], stay, fadeIn, fadeOut)
{
	new line[256], clean[256];
	formatex(line, charsmax(line), subtitle[0] ? "%s^n%s" : "%s%s", title, subtitle);
	// Keep the line break between title and subtitle, clean the rest.
	for (new i = 0; line[i]; i++)
	{
		clean[i] = (line[i] >= 0 && line[i] < 0x20 && line[i] != '^n') ? ' ' : line[i];
		clean[i + 1] = 0;
	}
	set_dhudmessage(255, 255, 255, -1.0, 0.25, 0, 0.0, float(stay), float(fadeIn), float(fadeOut));
	show_dhudmessage(index, "%s", clean);
}

stock FluteRunGroupAction(bool:add, EzJSON:args, const steam[], const idKey[], const name[], index, reason[], maxlen)
{
	new group[64];
	FluteArgString(args, "group", group, charsmax(group));
	if (!steam[0] || !group[0]) return FluteFail(reason, maxlen, "invalid_args");

	new expiresText[40], seconds, until;
	FluteArgString(args, "expires_at", expiresText, charsmax(expiresText));
	if (expiresText[0])
	{
		until = FluteParseIso8601(expiresText);
		if (until <= 0) return FluteFail(reason, maxlen, "invalid_args");
		seconds = until == cellmax ? 0 : max(1, until - get_systime());
	}

	// "vip:gold" -> VIP plugin template, "admin:moder" -> admin plugin template, else native AMXX flags.
	new FluteCvar:key = CVAR_COUNT;
	if (equali(group, "vip:", 4))
	{
		key = add ? CVAR_VIP_ADD_CMD : CVAR_VIP_REMOVE_CMD;
		copy(group, charsmax(group), group[4]);
	}
	else if (equali(group, "admin:", 6))
	{
		key = add ? CVAR_ADMIN_ADD_CMD : CVAR_ADMIN_REMOVE_CMD;
		copy(group, charsmax(group), group[6]);
	}

	new names[256];
	FluteGetStringCvar(CVAR_GROUP_FORBIDDEN_NAMES, names, charsmax(names));
	if (add && FluteGrantForbidden(group, key == CVAR_COUNT ? FluteGroupFlags(group) : 0, FluteForbiddenFlags(), names))
	{
		FluteLog("group.add refused: '%s' is privileged (flute_group_forbidden_flags / flute_group_forbidden_names)", group);
		return FluteFail(reason, maxlen, "invalid_args");
	}

	if (key != CVAR_COUNT)
	{
		if (!group[0]) return FluteFail(reason, maxlen, "invalid_args");
		return FluteRunTemplate(key, index, steam, name, "", seconds, group) ? FluteOut_Done : FluteFail(reason, maxlen, "unsupported_action");
	}

	if (FluteGroupFlags(group) < 0)
	{
		FluteLog("group.%s: '%s' is not in flute_groups.ini", add ? "add" : "remove", group);
		return FluteFail(reason, maxlen, "invalid_args");
	}
	if (add)
	{
		FluteGrantAdd(idKey, group, until == cellmax ? 0 : until);
	}
	else
	{
		FluteGrantRemove(idKey, group);
	}
	if (index)
	{
		FluteReapplyFlags(index);
	}
	return FluteOut_Done;
}
