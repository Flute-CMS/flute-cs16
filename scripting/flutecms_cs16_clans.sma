#include <amxmodx>
#include <amxmisc>
#include <cstrike>
#include <fun>
#include <hamsandwich>
#include <easy_http>
#include <json>

#define FLUTE_CLANS_PLUGIN_NAME		"FluteCMS CS16 Clans"
#define FLUTE_CLANS_VERSION		"0.1.0"
#define FLUTE_CLANS_AUTHOR		"Flute CMS"

#define FLUTE_CLANS_MAX_PLAYERS		32
#define FLUTE_CLANS_MAX_URL		384
#define FLUTE_CLANS_MAX_TOKEN		192
#define FLUTE_CLANS_MAX_JSON		8192
#define FLUTE_CLANS_MAX_TAG		24
#define FLUTE_CLANS_MAX_NAME		64
#define FLUTE_CLANS_MAX_ROLE		24
#define FLUTE_CLANS_MAX_MESSAGE		160
#define FLUTE_CLANS_TASK_FLUSH		912001

enum FluteClanPermission
{
	FluteClanPerm_None = 0,
	FluteClanPerm_Invite = 1,
	FluteClanPerm_Accept = 2,
	FluteClanPerm_Kick = 4,
	FluteClanPerm_Role = 8,
	FluteClanPerm_Leader = 16
};

enum FluteClanCvar
{
	CVAR_API_BASE,
	CVAR_SERVER_TOKEN,
	CVAR_SERVER_ID,
	CVAR_HTTP_TIMEOUT,
	CVAR_CONNECT_TIMEOUT,
	CVAR_PLAYER_CACHE,
	CVAR_ACTIVITY_FLUSH,
	CVAR_MIN_DAMAGE_FLUSH,
	CVAR_TOP_LIMIT,
	CVAR_CHAT_ENABLED,
	CVAR_TAG_IN_CHAT,
	CVAR_TAG_TOGGLE_ENABLED,
	CVAR_CREATE_ENABLED,
	CVAR_CREATE_COOLDOWN,
	CVAR_CREATE_TTL_DAYS,
	CVAR_CREATE_MIN_LEN,
	CVAR_CREATE_MAX_LEN,
	CVAR_SHOP_ENABLED,
	CVAR_MAX_HEALTH,
	CVAR_MAX_ARMOR,
	CVAR_MAX_DAMAGE_BONUS,
	CVAR_MAX_SPEED_BONUS,
	CVAR_MIN_GRAVITY_PERCENT,
	CVAR_CREDITS_KILL,
	CVAR_CREDITS_DEATH,
	CVAR_PREFIX,
	CVAR_DEBUG,
	CVAR_COUNT
};

new g_cvar[FluteClanCvar];
new bool:g_ready;
new g_serverId;
new g_forwardLoaded;
new g_forwardLeft;

new g_userId[FLUTE_CLANS_MAX_PLAYERS + 1];
new g_clanId[FLUTE_CLANS_MAX_PLAYERS + 1];
new g_clanName[FLUTE_CLANS_MAX_PLAYERS + 1][FLUTE_CLANS_MAX_NAME];
new g_clanTag[FLUTE_CLANS_MAX_PLAYERS + 1][FLUTE_CLANS_MAX_TAG];
new g_clanRole[FLUTE_CLANS_MAX_PLAYERS + 1][FLUTE_CLANS_MAX_ROLE];
new g_clanPerms[FLUTE_CLANS_MAX_PLAYERS + 1];
new g_loadedAt[FLUTE_CLANS_MAX_PLAYERS + 1];
new bool:g_tagActive[FLUTE_CLANS_MAX_PLAYERS + 1];
new g_healthBonus[FLUTE_CLANS_MAX_PLAYERS + 1];
new g_armorBonus[FLUTE_CLANS_MAX_PLAYERS + 1];
new g_damageBonus[FLUTE_CLANS_MAX_PLAYERS + 1];
new g_speedBonus[FLUTE_CLANS_MAX_PLAYERS + 1];
new g_gravityPercent[FLUTE_CLANS_MAX_PLAYERS + 1];
new bool:g_silentSteps[FLUTE_CLANS_MAX_PLAYERS + 1];
new g_treasury[FLUTE_CLANS_MAX_PLAYERS + 1];
new g_clanCredits[FLUTE_CLANS_MAX_PLAYERS + 1];
new g_lastCreateAttempt[FLUTE_CLANS_MAX_PLAYERS + 1];

new g_damageBuffer[FLUTE_CLANS_MAX_PLAYERS + 1];
new g_killBuffer[FLUTE_CLANS_MAX_PLAYERS + 1];
new g_deathBuffer[FLUTE_CLANS_MAX_PLAYERS + 1];
new g_creditBuffer[FLUTE_CLANS_MAX_PLAYERS + 1];

public plugin_init()
{
	register_plugin(FLUTE_CLANS_PLUGIN_NAME, FLUTE_CLANS_VERSION, FLUTE_CLANS_AUTHOR);
	register_dictionary("flutecms_cs16_clans.txt");
	FluteClansRegisterCvars();

	g_forwardLoaded = CreateMultiForward("OnFluteClanLoaded", ET_IGNORE, FP_CELL, FP_CELL, FP_STRING, FP_STRING, FP_STRING, FP_CELL);
	g_forwardLeft = CreateMultiForward("OnFluteClanLeft", ET_IGNORE, FP_CELL);

	register_clcmd("say", "FluteClansOnSay");
	register_clcmd("say_team", "FluteClansOnSay");
	register_concmd("flute_clans_reload", "CmdClansReload", ADMIN_RCON);

	register_event("CurWeapon", "FluteClansOnCurWeapon", "be", "1=1");
	register_event("DeathMsg", "FluteClansOnDeathMsg", "a");
	RegisterHam(Ham_TakeDamage, "player", "FluteClansOnTakeDamagePre", 0);
	RegisterHam(Ham_TakeDamage, "player", "FluteClansOnTakeDamagePost", 1);
	RegisterHam(Ham_Spawn, "player", "FluteClansOnPlayerSpawn", 1);

	set_task(1.0, "FluteClansBoot");
}

public plugin_natives()
{
	register_library("flutecms_cs16_clans");
	register_native("flute_clans_ready", "NativeReady");
	register_native("flute_clans_get_player_clan_id", "NativeGetClanId");
	register_native("flute_clans_get_player_clan_name", "NativeGetClanName");
	register_native("flute_clans_get_player_clan_tag", "NativeGetClanTag");
	register_native("flute_clans_get_player_role", "NativeGetRole");
	register_native("flute_clans_has_permission", "NativeHasPermission");
	register_native("flute_clans_is_tag_active", "NativeIsTagActive");
	register_native("flute_clans_get_player_credits", "NativeGetCredits");
	register_native("flute_clans_get_treasury", "NativeGetTreasury");
	register_native("flute_clans_get_health_bonus", "NativeGetHealthBonus");
	register_native("flute_clans_get_armor_bonus", "NativeGetArmorBonus");
	register_native("flute_clans_get_damage_bonus", "NativeGetDamageBonus");
	register_native("flute_clans_get_speed_bonus", "NativeGetSpeedBonus");
	register_native("flute_clans_get_gravity_percent", "NativeGetGravityPercent");
	register_native("flute_clans_has_silent_steps", "NativeHasSilentSteps");
	register_native("flute_clans_reload_player", "NativeReloadPlayer");
}

public plugin_end()
{
	if (g_forwardLoaded)
	{
		DestroyForward(g_forwardLoaded);
	}
	if (g_forwardLeft)
	{
		DestroyForward(g_forwardLeft);
	}
}

public client_putinserver(id)
{
	if (is_user_bot(id) || is_user_hltv(id))
	{
		return;
	}

	FluteClansClearPlayer(id);
	if (g_ready)
	{
		set_task(2.0, "FluteClansLoadPlayer", id);
	}
}

public client_disconnected(id)
{
	FluteClansFlushPlayerActivity(id);
	FluteClansClearPlayer(id);
}

public FluteClansBoot()
{
	if (!FluteClansConfigReady())
	{
		return;
	}

	FluteClansResolveServer();
	new Float:flush = get_pcvar_float(g_cvar[CVAR_ACTIVITY_FLUSH]);
	if (flush < 10.0)
	{
		flush = 10.0;
	}
	set_task(flush, "FluteClansFlushActivity", FLUTE_CLANS_TASK_FLUSH, _, _, "b");
}

stock FluteClansRegisterCvars()
{
	g_cvar[CVAR_API_BASE] = create_cvar("flute_clans_api_base", "", FCVAR_PROTECTED);
	g_cvar[CVAR_SERVER_TOKEN] = create_cvar("flute_clans_server_token", "", FCVAR_PROTECTED);
	g_cvar[CVAR_SERVER_ID] = create_cvar("flute_clans_server_id", "0", FCVAR_PROTECTED);
	g_cvar[CVAR_HTTP_TIMEOUT] = create_cvar("flute_clans_http_timeout_ms", "8000");
	g_cvar[CVAR_CONNECT_TIMEOUT] = create_cvar("flute_clans_connect_timeout_ms", "3000");
	g_cvar[CVAR_PLAYER_CACHE] = create_cvar("flute_clans_player_cache_seconds", "300");
	g_cvar[CVAR_ACTIVITY_FLUSH] = create_cvar("flute_clans_activity_flush_seconds", "20.0");
	g_cvar[CVAR_MIN_DAMAGE_FLUSH] = create_cvar("flute_clans_min_damage_flush", "1");
	g_cvar[CVAR_TOP_LIMIT] = create_cvar("flute_clans_top_limit", "10");
	g_cvar[CVAR_CHAT_ENABLED] = create_cvar("flute_clans_chat_enabled", "1");
	g_cvar[CVAR_TAG_IN_CHAT] = create_cvar("flute_clans_tag_in_chat", "1");
	g_cvar[CVAR_TAG_TOGGLE_ENABLED] = create_cvar("flute_clans_tag_toggle_enabled", "1");
	g_cvar[CVAR_CREATE_ENABLED] = create_cvar("flute_clans_create_enabled", "1");
	g_cvar[CVAR_CREATE_COOLDOWN] = create_cvar("flute_clans_create_cooldown_seconds", "86400");
	g_cvar[CVAR_CREATE_TTL_DAYS] = create_cvar("flute_clans_create_ttl_days", "30");
	g_cvar[CVAR_CREATE_MIN_LEN] = create_cvar("flute_clans_create_min_length", "3");
	g_cvar[CVAR_CREATE_MAX_LEN] = create_cvar("flute_clans_create_max_length", "24");
	g_cvar[CVAR_SHOP_ENABLED] = create_cvar("flute_clans_shop_enabled", "1");
	g_cvar[CVAR_MAX_HEALTH] = create_cvar("flute_clans_max_health", "150");
	g_cvar[CVAR_MAX_ARMOR] = create_cvar("flute_clans_max_armor", "150");
	g_cvar[CVAR_MAX_DAMAGE_BONUS] = create_cvar("flute_clans_max_damage_bonus_percent", "25");
	g_cvar[CVAR_MAX_SPEED_BONUS] = create_cvar("flute_clans_max_speed_bonus_percent", "20");
	g_cvar[CVAR_MIN_GRAVITY_PERCENT] = create_cvar("flute_clans_min_gravity_percent", "70");
	g_cvar[CVAR_CREDITS_KILL] = create_cvar("flute_clans_credits_per_kill", "1");
	g_cvar[CVAR_CREDITS_DEATH] = create_cvar("flute_clans_credits_per_death", "-1");
	g_cvar[CVAR_PREFIX] = create_cvar("flute_clans_prefix", "[Clans]");
	g_cvar[CVAR_DEBUG] = create_cvar("flute_clans_debug", "0");

	AutoExecConfig(true, "flutecms_cs16_clans", "FluteCMS");
}

stock bool:FluteClansConfigReady()
{
	new base[FLUTE_CLANS_MAX_URL], token[FLUTE_CLANS_MAX_TOKEN];
	FluteClansGetApiBase(base, charsmax(base));
	FluteClansGetServerToken(token, charsmax(token));

	if (!base[0] || equali(base, "https://your-site.example/api/cs16"))
	{
		FluteClansLog("flute_clans_api_base is not configured");
		return false;
	}

	if (!token[0] || equali(token, "change-me"))
	{
		FluteClansLog("flute_clans_server_token is not configured");
		return false;
	}

	return true;
}

stock FluteClansGetApiBase(output[], maxlen)
{
	get_pcvar_string(g_cvar[CVAR_API_BASE], output, maxlen);
	trim(output);
	if ((!output[0] || equali(output, "https://your-site.example/api/cs16")) && cvar_exists("flute_api_base"))
	{
		get_cvar_string("flute_api_base", output, maxlen);
		trim(output);
	}
}

stock FluteClansGetServerToken(output[], maxlen)
{
	get_pcvar_string(g_cvar[CVAR_SERVER_TOKEN], output, maxlen);
	trim(output);
	if ((!output[0] || equali(output, "change-me")) && cvar_exists("flute_server_token"))
	{
		get_cvar_string("flute_server_token", output, maxlen);
		trim(output);
	}
}

stock FluteClansResolveServer()
{
	g_serverId = get_pcvar_num(g_cvar[CVAR_SERVER_ID]);
	if (g_serverId > 0)
	{
		g_ready = true;
		FluteClansLoadOnlinePlayers();
		return;
	}

	FluteClansApiRequest("GET", "/server", "FluteClansOnServerResolved");
}

public FluteClansOnServerResolved(EzHttpRequest:request_id)
{
	if (!FluteClansHttpOk(request_id, "server resolve"))
	{
		return PLUGIN_HANDLED;
	}

	new body[512];
	ezhttp_get_data(request_id, body, charsmax(body));
	new JSON:root = json_parse(body);
	if (root == Invalid_JSON)
	{
		FluteClansLog("server response contains invalid JSON");
		return PLUGIN_HANDLED;
	}

	g_serverId = json_object_get_number(root, "id");
	json_free(root);
	if (g_serverId <= 0)
	{
		FluteClansLog("server response does not contain id");
		return PLUGIN_HANDLED;
	}

	g_ready = true;
	FluteClansLog("connected to Flute CMS clans with server id %d", g_serverId);
	FluteClansLoadOnlinePlayers();
	return PLUGIN_HANDLED;
}

stock FluteClansLoadOnlinePlayers()
{
	new players[32], count;
	get_players(players, count, "ch");
	for (new i = 0; i < count; i++)
	{
		FluteClansLoadPlayer(players[i]);
	}
}

public FluteClansLoadPlayer(id)
{
	if (!FluteClansValidClient(id) || !g_ready)
	{
		return;
	}

	new now = get_systime();
	if (g_loadedAt[id] > 0 && now - g_loadedAt[id] < get_pcvar_num(g_cvar[CVAR_PLAYER_CACHE]))
	{
		return;
	}

	new name[32], authid[35], ip[64], qName[96], qAuth[96], qIp[96], endpoint[512], data[8];
	get_user_name(id, name, charsmax(name));
	FluteClansGetAuthId(id, authid, charsmax(authid));
	get_user_ip(id, ip, charsmax(ip), 1);
	FluteClansUrlEncode(name, qName, charsmax(qName));
	FluteClansUrlEncode(authid, qAuth, charsmax(qAuth));
	FluteClansUrlEncode(ip, qIp, charsmax(qIp));
	num_to_str(id, data, charsmax(data));

	formatex(endpoint, charsmax(endpoint), "/clans/player?server_id=%d&steamid=%s&ip=%s&name=%s", g_serverId, qAuth, qIp, qName);
	FluteClansApiRequest("GET", endpoint, "FluteClansOnPlayerLoaded", "", data);
}

public FluteClansOnPlayerLoaded(EzHttpRequest:request_id)
{
	new data[8];
	ezhttp_get_user_data(request_id, data);
	new id = str_to_num(data);
	if (!FluteClansValidClient(id))
	{
		return PLUGIN_HANDLED;
	}

	if (!FluteClansHttpOk(request_id, "player clan"))
	{
		return PLUGIN_HANDLED;
	}

	new body[FLUTE_CLANS_MAX_JSON], authid[35];
	ezhttp_get_data(request_id, body, charsmax(body));
	new JSON:root = json_parse(body);
	if (root == Invalid_JSON)
	{
		FluteClansLog("player clan response contains invalid JSON");
		return PLUGIN_HANDLED;
	}

	json_object_get_string(root, "steamid", authid, charsmax(authid));
	if (authid[0] && !FluteClansPlayerAuthEquals(id, authid))
	{
		json_free(root);
		return PLUGIN_HANDLED;
	}

	FluteClansClearClanState(id);
	g_userId[id] = json_object_get_number(root, "user_id");
	g_loadedAt[id] = get_systime();

	new JSON:clan = json_object_get_value(root, "clan");
	if (clan != Invalid_JSON)
	{
		g_clanId[id] = json_object_get_number(clan, "id");
		json_object_get_string(clan, "name", g_clanName[id], charsmax(g_clanName[]));
		json_object_get_string(clan, "tag", g_clanTag[id], charsmax(g_clanTag[]));
		json_object_get_string(clan, "role", g_clanRole[id], charsmax(g_clanRole[]));
		g_clanPerms[id] = FluteClansReadPermissions(clan);
		g_tagActive[id] = bool:json_object_get_bool(clan, "tag_enabled");
		g_healthBonus[id] = json_object_get_number(clan, "health_bonus");
		g_armorBonus[id] = json_object_get_number(clan, "armor_bonus");
		g_damageBonus[id] = json_object_get_number(clan, "damage_bonus_percent");
		g_speedBonus[id] = json_object_get_number(clan, "speed_bonus_percent");
		g_gravityPercent[id] = json_object_get_number(clan, "gravity_percent");
		g_silentSteps[id] = bool:json_object_get_bool(clan, "silent_steps");
		g_treasury[id] = json_object_get_number(clan, "treasury");
		g_clanCredits[id] = json_object_get_number(clan, "credits");
		json_free(clan);
	}

	new ret;
	if (g_clanId[id] > 0)
	{
		ExecuteForward(g_forwardLoaded, ret, id, g_clanId[id], g_clanName[id], g_clanTag[id], g_clanRole[id], g_clanPerms[id]);
	}
	else
	{
		ExecuteForward(g_forwardLeft, ret, id);
	}

	json_free(root);
	return PLUGIN_HANDLED;
}

stock FluteClansReadPermissions(JSON:clan)
{
	new perms;
	new role[FLUTE_CLANS_MAX_ROLE];
	json_object_get_string(clan, "role", role, charsmax(role));
	if (equali(role, "leader"))
	{
		perms |= _:FluteClanPerm_Leader | _:FluteClanPerm_Invite | _:FluteClanPerm_Accept | _:FluteClanPerm_Kick | _:FluteClanPerm_Role;
	}
	else if (equali(role, "deputy"))
	{
		perms |= _:FluteClanPerm_Invite | _:FluteClanPerm_Accept | _:FluteClanPerm_Kick | _:FluteClanPerm_Role;
	}
	else if (equali(role, "elder"))
	{
		perms |= _:FluteClanPerm_Invite | _:FluteClanPerm_Accept;
	}

	new JSON:array = json_object_get_value(clan, "permissions");
	if (array != Invalid_JSON && json_is_array(array))
	{
		new count = json_array_get_count(array);
		for (new i = 0; i < count; i++)
		{
			new permission[24];
			json_array_get_string(array, i, permission, charsmax(permission));
			perms |= FluteClansPermissionFromString(permission);
		}
	}
	if (array != Invalid_JSON)
	{
		json_free(array);
	}

	return perms;
}

stock FluteClansPermissionFromString(const permission[])
{
	if (equali(permission, "invite")) return _:FluteClanPerm_Invite;
	if (equali(permission, "accept")) return _:FluteClanPerm_Accept;
	if (equali(permission, "kick")) return _:FluteClanPerm_Kick;
	if (equali(permission, "role")) return _:FluteClanPerm_Role;
	if (equali(permission, "leader")) return _:FluteClanPerm_Leader;
	return 0;
}

public FluteClansOnSay(id)
{
	if (!FluteClansValidClient(id))
	{
		return PLUGIN_CONTINUE;
	}

	new text[192];
	read_args(text, charsmax(text));
	remove_quotes(text);
	trim(text);
	if (!text[0])
	{
		return PLUGIN_CONTINUE;
	}

	if (equali(text, "/clan"))
	{
		ShowClanMenu(id);
		return PLUGIN_HANDLED;
	}
	if (equali(text, "/clans") || equali(text, "/ctop"))
	{
		ShowClanTopMenu(id);
		return PLUGIN_HANDLED;
	}
	if (containi(text, "/ctop ") == 0)
	{
		FluteClansRequestTop(id, text[6]);
		return PLUGIN_HANDLED;
	}
	if (equali(text, "/clanmembers"))
	{
		FluteClansRequestMembers(id);
		return PLUGIN_HANDLED;
	}
	if (equali(text, "/clanshop"))
	{
		ShowClanShopMenu(id);
		return PLUGIN_HANDLED;
	}
	if (equali(text, "/ctag"))
	{
		FluteClansToggleTag(id);
		return PLUGIN_HANDLED;
	}
	if (equali(text, "/clanrefresh"))
	{
		g_loadedAt[id] = 0;
		FluteClansLoadPlayer(id);
		FluteClansChat(id, "%L", id, "FLUTE_CLANS_RELOADED");
		return PLUGIN_HANDLED;
	}
	if (equali(text, "/clanleave"))
	{
		FluteClansLeave(id);
		return PLUGIN_HANDLED;
	}

	if (containi(text, "/c ") == 0)
	{
		FluteClansSendClanChat(id, text[3]);
		return PLUGIN_HANDLED;
	}
	if (containi(text, "/cclan ") == 0)
	{
		FluteClansCreate(id, text[7]);
		return PLUGIN_HANDLED;
	}
	if (containi(text, "/clanbuy ") == 0)
	{
		FluteClansBuyUpgrade(id, text[9]);
		return PLUGIN_HANDLED;
	}
	if (containi(text, "/clandonate ") == 0)
	{
		FluteClansTreasuryAction(id, "/clans/treasury/deposit", text[12], "deposit");
		return PLUGIN_HANDLED;
	}
	if (containi(text, "/clanwithdraw ") == 0)
	{
		FluteClansTreasuryAction(id, "/clans/treasury/withdraw", text[14], "withdraw");
		return PLUGIN_HANDLED;
	}
	if (containi(text, "/clanset ") == 0)
	{
		FluteClansSetField(id, text[9]);
		return PLUGIN_HANDLED;
	}
	if (containi(text, "/clantransfer ") == 0)
	{
		FluteClansTransferCredits(id, text[14]);
		return PLUGIN_HANDLED;
	}
	if (containi(text, "/claninvite ") == 0)
	{
		FluteClansInvite(id, text[12]);
		return PLUGIN_HANDLED;
	}
	if (containi(text, "/clanjoin ") == 0)
	{
		FluteClansJoinRequest(id, text[10]);
		return PLUGIN_HANDLED;
	}
	if (containi(text, "/clankick ") == 0)
	{
		FluteClansKick(id, text[10]);
		return PLUGIN_HANDLED;
	}
	if (containi(text, "/clanaccept ") == 0)
	{
		FluteClansModerateApplication(id, text[12], true);
		return PLUGIN_HANDLED;
	}
	if (containi(text, "/clanreject ") == 0)
	{
		FluteClansModerateApplication(id, text[12], false);
		return PLUGIN_HANDLED;
	}
	if (containi(text, "/clanrole ") == 0)
	{
		FluteClansChangeRole(id, text[10]);
		return PLUGIN_HANDLED;
	}

	return PLUGIN_CONTINUE;
}

stock ShowClanMenu(id)
{
	new title[96];
	if (g_clanId[id] > 0)
	{
		formatex(title, charsmax(title), "Clan: [%s] %s", g_clanTag[id], g_clanName[id]);
	}
	else
	{
		copy(title, charsmax(title), "Clans");
	}

	new menu = menu_create(title, "HandleClanMenu");
	menu_additem(menu, "Top clans", "top");
	menu_additem(menu, "My clan members", "members");
	menu_additem(menu, "Clan shop", "shop");
	menu_additem(menu, g_tagActive[id] ? "Disable clan tag" : "Enable clan tag", "tag");
	menu_additem(menu, "Clan settings", "settings");
	menu_additem(menu, "Clan treasury", "treasury");
	menu_additem(menu, "Refresh profile", "refresh");
	menu_additem(menu, "Leave clan", "leave");
	menu_display(id, menu);
}

public HandleClanMenu(id, menu, item)
{
	if (item == MENU_EXIT)
	{
		menu_destroy(menu);
		return PLUGIN_HANDLED;
	}

	new info[16], name[32], access, callback;
	menu_item_getinfo(menu, item, access, info, charsmax(info), name, charsmax(name), callback);
	menu_destroy(menu);

	if (equal(info, "top"))
	{
		ShowClanTopMenu(id);
	}
	else if (equal(info, "members"))
	{
		FluteClansRequestMembers(id);
	}
	else if (equal(info, "shop"))
	{
		ShowClanShopMenu(id);
	}
	else if (equal(info, "tag"))
	{
		FluteClansToggleTag(id);
	}
	else if (equal(info, "settings"))
	{
		ShowClanSettingsMenu(id);
	}
	else if (equal(info, "treasury"))
	{
		ShowClanTreasuryMenu(id);
	}
	else if (equal(info, "refresh"))
	{
		g_loadedAt[id] = 0;
		FluteClansLoadPlayer(id);
		FluteClansChat(id, "%L", id, "FLUTE_CLANS_RELOADED");
	}
	else if (equal(info, "leave"))
	{
		FluteClansLeave(id);
	}

	return PLUGIN_HANDLED;
}

stock ShowClanTopMenu(id)
{
	new menu = menu_create("Top clans", "HandleClanTopMenu");
	menu_additem(menu, "By credits", "credits");
	menu_additem(menu, "By kills", "kills");
	menu_additem(menu, "By deaths", "deaths");
	menu_additem(menu, "By KDR", "kdr");
	menu_display(id, menu);
}

public HandleClanTopMenu(id, menu, item)
{
	if (item == MENU_EXIT)
	{
		menu_destroy(menu);
		return PLUGIN_HANDLED;
	}

	new metric[16], name[32], access, callback;
	menu_item_getinfo(menu, item, access, metric, charsmax(metric), name, charsmax(name), callback);
	menu_destroy(menu);
	FluteClansRequestTop(id, metric);
	return PLUGIN_HANDLED;
}

stock FluteClansRequestTop(id, const metric[] = "credits")
{
	if (!FluteClansEnsureReady(id))
	{
		return;
	}

	new endpoint[192], data[8], qMetric[32], cleanMetric[16];
	copy(cleanMetric, charsmax(cleanMetric), metric);
	trim(cleanMetric);
	if (!FluteClansMetricAllowed(cleanMetric))
	{
		copy(cleanMetric, charsmax(cleanMetric), "credits");
	}
	FluteClansUrlEncode(cleanMetric, qMetric, charsmax(qMetric));
	num_to_str(id, data, charsmax(data));
	formatex(endpoint, charsmax(endpoint), "/clans/top?server_id=%d&limit=%d&metric=%s", g_serverId, get_pcvar_num(g_cvar[CVAR_TOP_LIMIT]), qMetric);
	FluteClansApiRequest("GET", endpoint, "FluteClansOnTop", "", data);
}

stock bool:FluteClansMetricAllowed(const metric[])
{
	return bool:(equali(metric, "credits") || equali(metric, "kills") || equali(metric, "deaths") || equali(metric, "kdr"));
}

public FluteClansOnTop(EzHttpRequest:request_id)
{
	new data[8];
	ezhttp_get_user_data(request_id, data);
	new requester = str_to_num(data);
	if (!FluteClansValidClient(requester) || !FluteClansHttpOk(request_id, "clan top"))
	{
		return PLUGIN_HANDLED;
	}

	new body[FLUTE_CLANS_MAX_JSON];
	ezhttp_get_data(request_id, body, charsmax(body));
	new JSON:root = json_parse(body);
	if (root == Invalid_JSON)
	{
		return PLUGIN_HANDLED;
	}

	new JSON:array = json_object_get_value(root, "data");
	if (array == Invalid_JSON || !json_is_array(array))
	{
		json_free(root);
		return PLUGIN_HANDLED;
	}

	new menu = menu_create("Top clans", "HandleReadOnlyMenu");
	new count = json_array_get_count(array);
	for (new i = 0; i < count; i++)
	{
		new JSON:item = json_array_get_value(array, i);
		if (item == Invalid_JSON)
		{
			continue;
		}

		new name[FLUTE_CLANS_MAX_NAME], tag[FLUTE_CLANS_MAX_TAG], line[128];
		json_object_get_string(item, "name", name, charsmax(name));
		json_object_get_string(item, "tag", tag, charsmax(tag));
		formatex(line, charsmax(line), "#%d [%s] %s - rating %d, members %d",
			json_object_get_number(item, "rank"), tag, name, json_object_get_number(item, "rating"), json_object_get_number(item, "members")
		);
		menu_additem(menu, line, "");
		json_free(item);
	}
	json_free(array);
	json_free(root);
	menu_display(requester, menu);
	return PLUGIN_HANDLED;
}

stock FluteClansRequestMembers(id)
{
	if (!FluteClansEnsureReady(id) || !FluteClansEnsureClan(id))
	{
		return;
	}

	new endpoint[128], data[8];
	num_to_str(id, data, charsmax(data));
	formatex(endpoint, charsmax(endpoint), "/clans/%d/members?server_id=%d", g_clanId[id], g_serverId);
	FluteClansApiRequest("GET", endpoint, "FluteClansOnMembers", "", data);
}

public FluteClansOnMembers(EzHttpRequest:request_id)
{
	new data[8];
	ezhttp_get_user_data(request_id, data);
	new requester = str_to_num(data);
	if (!FluteClansValidClient(requester) || !FluteClansHttpOk(request_id, "clan members"))
	{
		return PLUGIN_HANDLED;
	}

	new body[FLUTE_CLANS_MAX_JSON];
	ezhttp_get_data(request_id, body, charsmax(body));
	new JSON:root = json_parse(body);
	if (root == Invalid_JSON)
	{
		return PLUGIN_HANDLED;
	}

	new JSON:array = json_object_get_value(root, "data");
	if (array == Invalid_JSON || !json_is_array(array))
	{
		json_free(root);
		return PLUGIN_HANDLED;
	}

	new menu = menu_create("Clan members", "HandleReadOnlyMenu");
	new count = json_array_get_count(array);
	for (new i = 0; i < count; i++)
	{
		new JSON:item = json_array_get_value(array, i);
		if (item == Invalid_JSON)
		{
			continue;
		}

		new name[32], role[FLUTE_CLANS_MAX_ROLE], line[128];
		json_object_get_string(item, "name", name, charsmax(name));
		json_object_get_string(item, "role", role, charsmax(role));
		formatex(line, charsmax(line), "%s - %s, damage %d", name, role, json_object_get_number(item, "damage"));
		menu_additem(menu, line, "");
		json_free(item);
	}
	json_free(array);
	json_free(root);
	menu_display(requester, menu);
	return PLUGIN_HANDLED;
}

public HandleReadOnlyMenu(id, menu, item)
{
	menu_destroy(menu);
	return PLUGIN_HANDLED;
}

stock ShowClanSettingsMenu(id)
{
	if (!FluteClansEnsureReady(id) || !FluteClansEnsureClan(id))
	{
		return;
	}

	new menu = menu_create("Clan settings", "HandleReadOnlyMenu");
	menu_additem(menu, "/clanset name <value>", "");
	menu_additem(menu, "/clanset tag <value>", "");
	menu_additem(menu, "/clanset description <value>", "");
	menu_additem(menu, "/clanset status <open|closed|invite>", "");
	menu_additem(menu, "/clantransfer <clan> <amount>", "");
	menu_display(id, menu);
}

stock ShowClanTreasuryMenu(id)
{
	if (!FluteClansEnsureReady(id) || !FluteClansEnsureClan(id))
	{
		return;
	}

	new title[96];
	formatex(title, charsmax(title), "Clan treasury - %d", g_treasury[id]);
	new menu = menu_create(title, "HandleReadOnlyMenu");
	menu_additem(menu, "/clandonate <amount>", "");
	menu_additem(menu, "/clanwithdraw <amount>", "");
	menu_additem(menu, "/clantransfer <clan> <amount>", "");
	menu_display(id, menu);
}

stock ShowClanShopMenu(id)
{
	if (!FluteClansEnsureReady(id) || !FluteClansEnsureClan(id))
	{
		return;
	}
	if (get_pcvar_num(g_cvar[CVAR_SHOP_ENABLED]) <= 0)
	{
		FluteClansChat(id, "%L", id, "FLUTE_CLANS_SHOP_DISABLED");
		return;
	}

	new title[96];
	formatex(title, charsmax(title), "Clan shop - credits %d", g_clanCredits[id]);
	new menu = menu_create(title, "HandleClanShopMenu");
	menu_additem(menu, "Health bonus", "health");
	menu_additem(menu, "Armor bonus", "armor");
	menu_additem(menu, "Damage bonus", "damage");
	menu_additem(menu, "Speed bonus", "speed");
	menu_additem(menu, "Gravity bonus", "gravity");
	menu_additem(menu, "Silent steps", "silent");
	menu_display(id, menu);
}

public HandleClanShopMenu(id, menu, item)
{
	if (item == MENU_EXIT)
	{
		menu_destroy(menu);
		return PLUGIN_HANDLED;
	}

	new upgrade[16], name[32], access, callback;
	menu_item_getinfo(menu, item, access, upgrade, charsmax(upgrade), name, charsmax(name), callback);
	menu_destroy(menu);
	FluteClansBuyUpgrade(id, upgrade);
	return PLUGIN_HANDLED;
}

stock FluteClansCreate(id, const rawName[])
{
	if (!FluteClansEnsureReady(id))
	{
		return;
	}
	if (get_pcvar_num(g_cvar[CVAR_CREATE_ENABLED]) <= 0)
	{
		FluteClansChat(id, "%L", id, "FLUTE_CLANS_CREATE_DISABLED");
		return;
	}
	if (g_clanId[id] > 0)
	{
		FluteClansChat(id, "%L", id, "FLUTE_CLANS_ALREADY_IN_CLAN");
		return;
	}

	new now = get_systime();
	new cooldown = get_pcvar_num(g_cvar[CVAR_CREATE_COOLDOWN]);
	if (cooldown > 0 && g_lastCreateAttempt[id] > now)
	{
		FluteClansChat(id, "%L", id, "FLUTE_CLANS_CREATE_COOLDOWN", g_lastCreateAttempt[id] - now);
		return;
	}

	new clanName[FLUTE_CLANS_MAX_NAME];
	copy(clanName, charsmax(clanName), rawName);
	trim(clanName);

	new len = strlen(clanName);
	if (len < get_pcvar_num(g_cvar[CVAR_CREATE_MIN_LEN]) || len > get_pcvar_num(g_cvar[CVAR_CREATE_MAX_LEN]))
	{
		FluteClansChat(id, "%L", id, "FLUTE_CLANS_CREATE_LENGTH");
		return;
	}

	new authid[35], playerName[32], eClan[96], eName[64], body[640];
	FluteClansGetAuthId(id, authid, charsmax(authid));
	get_user_name(id, playerName, charsmax(playerName));
	FluteClansEscapeJson(clanName, eClan, charsmax(eClan));
	FluteClansEscapeJson(playerName, eName, charsmax(eName));
	formatex(body, charsmax(body), "{^"server_id^":%d,^"steamid^":^"%s^",^"name^":^"%s^",^"clan_name^":^"%s^",^"ttl_days^":%d}", g_serverId, authid, eName, eClan, get_pcvar_num(g_cvar[CVAR_CREATE_TTL_DAYS]));
	FluteClansApiRequest("POST", "/clans/create", "FluteClansOnGenericPost", body);
	g_lastCreateAttempt[id] = now + cooldown;
	FluteClansChat(id, "%L", id, "FLUTE_CLANS_CREATE_SENT");
}

stock FluteClansToggleTag(id)
{
	if (!FluteClansEnsureReady(id) || !FluteClansEnsureClan(id))
	{
		return;
	}
	if (get_pcvar_num(g_cvar[CVAR_TAG_TOGGLE_ENABLED]) <= 0)
	{
		FluteClansChat(id, "%L", id, "FLUTE_CLANS_TAG_DISABLED");
		return;
	}

	g_tagActive[id] = !g_tagActive[id];

	new authid[35], body[256];
	FluteClansGetAuthId(id, authid, charsmax(authid));
	formatex(body, charsmax(body), "{^"server_id^":%d,^"clan_id^":%d,^"steamid^":^"%s^",^"enabled^":%s}", g_serverId, g_clanId[id], authid, g_tagActive[id] ? "true" : "false");
	FluteClansApiRequest("POST", "/clans/tag", "FluteClansOnGenericPost", body);
	FluteClansChat(id, "%L", id, g_tagActive[id] ? "FLUTE_CLANS_TAG_ENABLED" : "FLUTE_CLANS_TAG_DISABLED_BY_PLAYER");
}

stock FluteClansBuyUpgrade(id, const rawUpgrade[])
{
	if (!FluteClansEnsureReady(id) || !FluteClansEnsureClan(id))
	{
		return;
	}
	if (get_pcvar_num(g_cvar[CVAR_SHOP_ENABLED]) <= 0)
	{
		FluteClansChat(id, "%L", id, "FLUTE_CLANS_SHOP_DISABLED");
		return;
	}

	new upgrade[24];
	copy(upgrade, charsmax(upgrade), rawUpgrade);
	trim(upgrade);
	if (!FluteClansUpgradeAllowed(upgrade))
	{
		FluteClansChat(id, "%L", id, "FLUTE_CLANS_USAGE_BUY");
		return;
	}

	new authid[35], eUpgrade[48], body[384];
	FluteClansGetAuthId(id, authid, charsmax(authid));
	FluteClansEscapeJson(upgrade, eUpgrade, charsmax(eUpgrade));
	formatex(body, charsmax(body), "{^"server_id^":%d,^"clan_id^":%d,^"steamid^":^"%s^",^"upgrade^":^"%s^"}", g_serverId, g_clanId[id], authid, eUpgrade);
	FluteClansApiRequest("POST", "/clans/shop/purchase", "FluteClansOnGenericPost", body);
	FluteClansChat(id, "%L", id, "FLUTE_CLANS_BUY_SENT");
}

stock bool:FluteClansUpgradeAllowed(const upgrade[])
{
	return bool:(equali(upgrade, "health") || equali(upgrade, "armor") || equali(upgrade, "damage") || equali(upgrade, "speed") || equali(upgrade, "gravity") || equali(upgrade, "silent"));
}

stock FluteClansTreasuryAction(id, const endpoint[], const rawAmount[], const action[])
{
	if (!FluteClansEnsureReady(id) || !FluteClansEnsureClan(id))
	{
		return;
	}

	new amountText[24];
	copy(amountText, charsmax(amountText), rawAmount);
	trim(amountText);
	new amount = str_to_num(amountText);
	if (amount <= 0)
	{
		FluteClansChat(id, "%L", id, "FLUTE_CLANS_USAGE_TREASURY");
		return;
	}
	if (equali(action, "withdraw") && !(g_clanPerms[id] & _:FluteClanPerm_Leader))
	{
		FluteClansChat(id, "%L", id, "FLUTE_CLANS_NO_ACCESS");
		return;
	}

	new authid[35], eAction[32], body[384];
	FluteClansGetAuthId(id, authid, charsmax(authid));
	FluteClansEscapeJson(action, eAction, charsmax(eAction));
	formatex(body, charsmax(body), "{^"server_id^":%d,^"clan_id^":%d,^"steamid^":^"%s^",^"amount^":%d,^"action^":^"%s^"}", g_serverId, g_clanId[id], authid, amount, eAction);
	FluteClansApiRequest("POST", endpoint, "FluteClansOnGenericPost", body);
	FluteClansChat(id, "%L", id, equali(action, "withdraw") ? "FLUTE_CLANS_WITHDRAW_SENT" : "FLUTE_CLANS_DONATE_SENT");
}

stock FluteClansSetField(id, const rawInput[])
{
	if (!FluteClansEnsureReady(id) || !FluteClansEnsureClan(id))
	{
		return;
	}
	if (!(g_clanPerms[id] & _:FluteClanPerm_Leader))
	{
		FluteClansChat(id, "%L", id, "FLUTE_CLANS_NO_ACCESS");
		return;
	}

	new field[24], value[128];
	argbreak(rawInput, field, charsmax(field), value, charsmax(value));
	trim(field);
	trim(value);
	if (!field[0] || !value[0] || !FluteClansFieldAllowed(field))
	{
		FluteClansChat(id, "%L", id, "FLUTE_CLANS_USAGE_SET");
		return;
	}

	new authid[35], eField[48], eValue[192], body[512];
	FluteClansGetAuthId(id, authid, charsmax(authid));
	FluteClansEscapeJson(field, eField, charsmax(eField));
	FluteClansEscapeJson(value, eValue, charsmax(eValue));
	formatex(body, charsmax(body), "{^"server_id^":%d,^"clan_id^":%d,^"steamid^":^"%s^",^"field^":^"%s^",^"value^":^"%s^"}", g_serverId, g_clanId[id], authid, eField, eValue);
	FluteClansApiRequest("POST", "/clans/settings", "FluteClansOnGenericPost", body);
	FluteClansChat(id, "%L", id, "FLUTE_CLANS_SET_SENT");
}

stock bool:FluteClansFieldAllowed(const field[])
{
	return bool:(equali(field, "name") || equali(field, "tag") || equali(field, "description") || equali(field, "status"));
}

stock FluteClansTransferCredits(id, const rawInput[])
{
	if (!FluteClansEnsureReady(id) || !FluteClansEnsureClan(id))
	{
		return;
	}
	if (!(g_clanPerms[id] & _:FluteClanPerm_Leader))
	{
		FluteClansChat(id, "%L", id, "FLUTE_CLANS_NO_ACCESS");
		return;
	}

	new targetClan[64], amountText[24];
	argbreak(rawInput, targetClan, charsmax(targetClan), amountText, charsmax(amountText));
	trim(targetClan);
	trim(amountText);
	new amount = str_to_num(amountText);
	if (!targetClan[0] || amount <= 0)
	{
		FluteClansChat(id, "%L", id, "FLUTE_CLANS_USAGE_TRANSFER");
		return;
	}

	new authid[35], eTarget[96], body[512];
	FluteClansGetAuthId(id, authid, charsmax(authid));
	FluteClansEscapeJson(targetClan, eTarget, charsmax(eTarget));
	formatex(body, charsmax(body), "{^"server_id^":%d,^"from_clan_id^":%d,^"steamid^":^"%s^",^"target_clan^":^"%s^",^"amount^":%d}", g_serverId, g_clanId[id], authid, eTarget, amount);
	FluteClansApiRequest("POST", "/clans/credits/transfer", "FluteClansOnGenericPost", body);
	FluteClansChat(id, "%L", id, "FLUTE_CLANS_TRANSFER_SENT");
}

stock FluteClansSendClanChat(id, const message[])
{
	if (!FluteClansEnsureReady(id) || !FluteClansEnsureClan(id))
	{
		return;
	}

	if (get_pcvar_num(g_cvar[CVAR_CHAT_ENABLED]) <= 0)
	{
		return;
	}

	new text[FLUTE_CLANS_MAX_MESSAGE];
	copy(text, charsmax(text), message);
	trim(text);
	if (!text[0])
	{
		return;
	}

	new name[32], formatted[224];
	get_user_name(id, name, charsmax(name));
	if (get_pcvar_num(g_cvar[CVAR_TAG_IN_CHAT]) > 0 && g_tagActive[id])
	{
		formatex(formatted, charsmax(formatted), "^1[^4%s^1] ^3%s^1: %s", g_clanTag[id], name, text);
	}
	else
	{
		formatex(formatted, charsmax(formatted), "^1[^4Clan^1] ^3%s^1: %s", name, text);
	}

	for (new player = 1; player <= FLUTE_CLANS_MAX_PLAYERS; player++)
	{
		if (FluteClansValidClient(player) && g_clanId[player] == g_clanId[id])
		{
			client_print_color(player, id, formatted);
		}
	}

	new eText[256], eName[64], body[512], authid[35];
	FluteClansEscapeJson(text, eText, charsmax(eText));
	FluteClansEscapeJson(name, eName, charsmax(eName));
	FluteClansGetAuthId(id, authid, charsmax(authid));
	formatex(body, charsmax(body), "{^"server_id^":%d,^"clan_id^":%d,^"steamid^":^"%s^",^"name^":^"%s^",^"message^":^"%s^"}", g_serverId, g_clanId[id], authid, eName, eText);
	FluteClansApiRequest("POST", "/clans/chat", "FluteClansOnGenericPost", body);
}

stock FluteClansInvite(id, const targetText[])
{
	if (!FluteClansEnsureReady(id) || !FluteClansEnsureClan(id))
	{
		return;
	}
	if (!(g_clanPerms[id] & _:FluteClanPerm_Invite))
	{
		FluteClansChat(id, "%L", id, "FLUTE_CLANS_NO_ACCESS");
		return;
	}

	new query[64];
	copy(query, charsmax(query), targetText);
	trim(query);
	if (!query[0])
	{
		FluteClansChat(id, "%L", id, "FLUTE_CLANS_USAGE_INVITE");
		return;
	}

	new target = FluteClansFindPlayer(query);
	if (!target)
	{
		FluteClansChat(id, "%L", id, "FLUTE_CLANS_PLAYER_NOT_FOUND");
		return;
	}

	new body[512], inviter[35], targetAuth[35], targetName[32], eName[64];
	FluteClansGetAuthId(id, inviter, charsmax(inviter));
	FluteClansGetAuthId(target, targetAuth, charsmax(targetAuth));
	get_user_name(target, targetName, charsmax(targetName));
	FluteClansEscapeJson(targetName, eName, charsmax(eName));
	formatex(body, charsmax(body), "{^"server_id^":%d,^"clan_id^":%d,^"inviter_steamid^":^"%s^",^"target_steamid^":^"%s^",^"target_name^":^"%s^"}", g_serverId, g_clanId[id], inviter, targetAuth, eName);
	FluteClansApiRequest("POST", "/clans/invites", "FluteClansOnGenericPost", body);
	FluteClansChat(id, "%L", id, "FLUTE_CLANS_INVITE_SENT", targetName);
}

stock FluteClansJoinRequest(id, const clanText[])
{
	if (!FluteClansEnsureReady(id))
	{
		return;
	}

	new clan[64];
	copy(clan, charsmax(clan), clanText);
	trim(clan);
	if (!clan[0])
	{
		FluteClansChat(id, "%L", id, "FLUTE_CLANS_USAGE_JOIN");
		return;
	}

	new authid[35], name[32], eName[64], eClan[96], body[512];
	FluteClansGetAuthId(id, authid, charsmax(authid));
	get_user_name(id, name, charsmax(name));
	FluteClansEscapeJson(name, eName, charsmax(eName));
	FluteClansEscapeJson(clan, eClan, charsmax(eClan));
	formatex(body, charsmax(body), "{^"server_id^":%d,^"steamid^":^"%s^",^"name^":^"%s^",^"clan^":^"%s^"}", g_serverId, authid, eName, eClan);
	FluteClansApiRequest("POST", "/clans/requests", "FluteClansOnGenericPost", body);
	FluteClansChat(id, "%L", id, "FLUTE_CLANS_REQUEST_SENT");
}

stock FluteClansKick(id, const targetText[])
{
	FluteClansMemberAction(id, targetText, "/clans/members/kick", FluteClanPerm_Kick, "FLUTE_CLANS_USAGE_KICK", "FLUTE_CLANS_KICK_SENT", "");
}

stock FluteClansModerateApplication(id, const targetText[], bool:accept)
{
	FluteClansMemberAction(id, targetText, accept ? "/clans/requests/accept" : "/clans/requests/reject", FluteClanPerm_Accept, accept ? "FLUTE_CLANS_USAGE_ACCEPT" : "FLUTE_CLANS_USAGE_REJECT", accept ? "FLUTE_CLANS_ACCEPT_SENT" : "FLUTE_CLANS_REJECT_SENT", "");
}

stock FluteClansChangeRole(id, const input[])
{
	if (!FluteClansEnsureReady(id) || !FluteClansEnsureClan(id))
	{
		return;
	}
	if (!(g_clanPerms[id] & _:FluteClanPerm_Role))
	{
		FluteClansChat(id, "%L", id, "FLUTE_CLANS_NO_ACCESS");
		return;
	}

	new targetArg[64], role[FLUTE_CLANS_MAX_ROLE];
	argbreak(input, targetArg, charsmax(targetArg), role, charsmax(role));
	trim(targetArg);
	trim(role);
	if (!targetArg[0] || !role[0])
	{
		FluteClansChat(id, "%L", id, "FLUTE_CLANS_USAGE_ROLE");
		return;
	}

	FluteClansMemberAction(id, targetArg, "/clans/members/role", FluteClanPerm_Role, "FLUTE_CLANS_USAGE_ROLE", "FLUTE_CLANS_ROLE_SENT", role);
}

stock FluteClansMemberAction(id, const targetText[], const endpoint[], FluteClanPermission:permission, const usageKey[], const sentKey[], const role[])
{
	if (!FluteClansEnsureReady(id) || !FluteClansEnsureClan(id))
	{
		return;
	}
	if (!(g_clanPerms[id] & _:permission))
	{
		FluteClansChat(id, "%L", id, "FLUTE_CLANS_NO_ACCESS");
		return;
	}

	new query[64];
	copy(query, charsmax(query), targetText);
	trim(query);
	if (!query[0])
	{
		FluteClansChat(id, "%L", id, usageKey);
		return;
	}

	new target = FluteClansFindPlayer(query);
	if (!target)
	{
		FluteClansChat(id, "%L", id, "FLUTE_CLANS_PLAYER_NOT_FOUND");
		return;
	}

	new adminAuth[35], targetAuth[35], targetName[32], eName[64], eRole[48], body[640];
	FluteClansGetAuthId(id, adminAuth, charsmax(adminAuth));
	FluteClansGetAuthId(target, targetAuth, charsmax(targetAuth));
	get_user_name(target, targetName, charsmax(targetName));
	FluteClansEscapeJson(targetName, eName, charsmax(eName));
	FluteClansEscapeJson(role, eRole, charsmax(eRole));
	formatex(body, charsmax(body), "{^"server_id^":%d,^"clan_id^":%d,^"admin_steamid^":^"%s^",^"target_steamid^":^"%s^",^"target_name^":^"%s^",^"role^":^"%s^"}", g_serverId, g_clanId[id], adminAuth, targetAuth, eName, eRole);
	FluteClansApiRequest("POST", endpoint, "FluteClansOnGenericPost", body);
	FluteClansChat(id, "%L", id, sentKey, targetName);
}

stock FluteClansLeave(id)
{
	if (!FluteClansEnsureReady(id) || !FluteClansEnsureClan(id))
	{
		return;
	}

	new authid[35], body[256];
	FluteClansGetAuthId(id, authid, charsmax(authid));
	formatex(body, charsmax(body), "{^"server_id^":%d,^"clan_id^":%d,^"steamid^":^"%s^"}", g_serverId, g_clanId[id], authid);
	FluteClansApiRequest("POST", "/clans/leave", "FluteClansOnGenericPost", body);
	FluteClansClearClanState(id);
	FluteClansChat(id, "%L", id, "FLUTE_CLANS_LEAVE_SENT");
}

public FluteClansOnGenericPost(EzHttpRequest:request_id)
{
	FluteClansHttpOk(request_id, "clan action");
	return PLUGIN_HANDLED;
}

public FluteClansOnDeathMsg()
{
	new killer = read_data(1);
	new victim = read_data(2);
	if (FluteClansValidClient(killer) && killer != victim)
	{
		g_killBuffer[killer]++;
		g_creditBuffer[killer] += get_pcvar_num(g_cvar[CVAR_CREDITS_KILL]);
	}
	if (victim >= 1 && victim <= FLUTE_CLANS_MAX_PLAYERS)
	{
		g_deathBuffer[victim]++;
		g_creditBuffer[victim] += get_pcvar_num(g_cvar[CVAR_CREDITS_DEATH]);
	}
}

public FluteClansOnTakeDamagePre(victim, inflictor, attacker, Float:damage, damagebits)
{
	if (!FluteClansValidClient(attacker) || !FluteClansValidClient(victim) || attacker == victim || damage <= 0.0 || g_clanId[attacker] <= 0)
	{
		return HAM_IGNORED;
	}

	new bonus = min(g_damageBonus[attacker], get_pcvar_num(g_cvar[CVAR_MAX_DAMAGE_BONUS]));
	if (bonus <= 0)
	{
		return HAM_IGNORED;
	}

	SetHamParamFloat(4, damage + (damage * float(bonus) / 100.0));
	return HAM_HANDLED;
}

public FluteClansOnTakeDamagePost(victim, inflictor, attacker, Float:damage, damagebits)
{
	if (FluteClansValidClient(attacker) && FluteClansValidClient(victim) && attacker != victim && damage > 0.0)
	{
		g_damageBuffer[attacker] += floatround(damage);
	}
}

public FluteClansOnPlayerSpawn(id)
{
	if (!FluteClansValidClient(id) || !is_user_alive(id) || g_clanId[id] <= 0 || get_pcvar_num(g_cvar[CVAR_SHOP_ENABLED]) <= 0)
	{
		return HAM_IGNORED;
	}

	new healthBonus = g_healthBonus[id] > 0 ? g_healthBonus[id] : 0;
	new armorBonus = g_armorBonus[id] > 0 ? g_armorBonus[id] : 0;

	if (g_healthBonus[id] > 0 && healthBonus > 0)
	{
		set_user_health(id, min(get_user_health(id) + healthBonus, get_pcvar_num(g_cvar[CVAR_MAX_HEALTH])));
	}
	if (g_armorBonus[id] > 0 && armorBonus > 0)
	{
		cs_set_user_armor(id, min(get_user_armor(id) + armorBonus, get_pcvar_num(g_cvar[CVAR_MAX_ARMOR])), CS_ARMOR_VESTHELM);
	}
	FluteClansApplyMovementBonuses(id);
	return HAM_IGNORED;
}

public FluteClansOnCurWeapon(id)
{
	FluteClansApplyMovementBonuses(id, read_data(2));
}

stock FluteClansApplyMovementBonuses(id, weapon = 0)
{
	if (!FluteClansValidClient(id) || !is_user_alive(id) || g_clanId[id] <= 0 || get_pcvar_num(g_cvar[CVAR_SHOP_ENABLED]) <= 0)
	{
		return;
	}

	if (g_speedBonus[id] > 0)
	{
		new bonus = min(g_speedBonus[id], get_pcvar_num(g_cvar[CVAR_MAX_SPEED_BONUS]));
		new Float:baseSpeed = FluteClansWeaponBaseSpeed(weapon > 0 ? weapon : get_user_weapon(id));
		if (baseSpeed > 1.0)
		{
			set_user_maxspeed(id, baseSpeed + (baseSpeed * float(bonus) / 100.0));
		}
	}

	if (g_gravityPercent[id] > 0)
	{
		new gravity = max(g_gravityPercent[id], get_pcvar_num(g_cvar[CVAR_MIN_GRAVITY_PERCENT]));
		set_user_gravity(id, float(gravity) / 100.0);
	}
	else
	{
		set_user_gravity(id, 1.0);
	}

	set_user_footsteps(id, g_silentSteps[id] ? 1 : 0);
}

stock Float:FluteClansWeaponBaseSpeed(weapon)
{
	switch (weapon)
	{
		case CSW_SG550, CSW_AWP, CSW_G3SG1:
		{
			return 210.0;
		}
		case CSW_M249:
		{
			return 220.0;
		}
		case CSW_AK47:
		{
			return 221.0;
		}
		case CSW_M3, CSW_M4A1:
		{
			return 230.0;
		}
		case CSW_SG552:
		{
			return 235.0;
		}
		case CSW_XM1014, CSW_AUG, CSW_GALIL, CSW_FAMAS:
		{
			return 240.0;
		}
		case CSW_P90:
		{
			return 245.0;
		}
		default:
		{
			return 250.0;
		}
	}
	return 250.0;
}

public FluteClansFlushActivity()
{
	if (!g_ready)
	{
		return;
	}

	new body[FLUTE_CLANS_MAX_JSON], item[512], count;
	formatex(body, charsmax(body), "{^"server_id^":%d,^"players^":[", g_serverId);

	for (new id = 1; id <= FLUTE_CLANS_MAX_PLAYERS; id++)
	{
		if (!FluteClansValidClient(id) || !FluteClansHasActivity(id))
		{
			continue;
		}

		FluteClansBuildActivityItem(id, item, charsmax(item));
		format(body, charsmax(body), "%s%s%s", body, count ? "," : "", item);
		FluteClansClearActivity(id);
		count++;
	}

	format(body, charsmax(body), "%s]}", body);
	if (count > 0)
	{
		FluteClansApiRequest("POST", "/clans/activity", "FluteClansOnGenericPost", body);
	}
}

stock FluteClansFlushPlayerActivity(id)
{
	if (!g_ready || !FluteClansHasActivity(id))
	{
		return;
	}

	new body[1024], item[512];
	FluteClansBuildActivityItem(id, item, charsmax(item));
	formatex(body, charsmax(body), "{^"server_id^":%d,^"players^":[%s]}", g_serverId, item);
	FluteClansClearActivity(id);
	FluteClansApiRequest("POST", "/clans/activity", "FluteClansOnGenericPost", body);
}

stock bool:FluteClansHasActivity(id)
{
	return bool:(g_damageBuffer[id] >= get_pcvar_num(g_cvar[CVAR_MIN_DAMAGE_FLUSH]) || g_killBuffer[id] > 0 || g_deathBuffer[id] > 0 || g_creditBuffer[id] != 0);
}

stock FluteClansBuildActivityItem(id, item[], maxlen)
{
	new name[32], authid[35], ip[64], eName[64];
	get_user_name(id, name, charsmax(name));
	FluteClansGetAuthId(id, authid, charsmax(authid));
	get_user_ip(id, ip, charsmax(ip), 1);
	FluteClansEscapeJson(name, eName, charsmax(eName));
	formatex(item, maxlen, "{^"steamid^":^"%s^",^"ip^":^"%s^",^"name^":^"%s^",^"clan_id^":%d,^"damage^":%d,^"kills^":%d,^"deaths^":%d,^"credits_delta^":%d}", authid, ip, eName, g_clanId[id], g_damageBuffer[id], g_killBuffer[id], g_deathBuffer[id], g_creditBuffer[id]);
}

stock FluteClansClearActivity(id)
{
	g_damageBuffer[id] = 0;
	g_killBuffer[id] = 0;
	g_deathBuffer[id] = 0;
	g_creditBuffer[id] = 0;
}

public CmdClansReload(id, level, cid)
{
	if (!cmd_access(id, level, cid, 1))
	{
		return PLUGIN_HANDLED;
	}

	for (new player = 1; player <= FLUTE_CLANS_MAX_PLAYERS; player++)
	{
		if (FluteClansValidClient(player))
		{
			g_loadedAt[player] = 0;
			FluteClansLoadPlayer(player);
		}
	}
	console_print(id, "Flute clans reload requested.");
	return PLUGIN_HANDLED;
}

stock bool:FluteClansEnsureReady(id)
{
	if (!g_ready)
	{
		FluteClansChat(id, "%L", id, "FLUTE_CLANS_NOT_READY");
		return false;
	}
	return true;
}

stock bool:FluteClansEnsureClan(id)
{
	if (g_clanId[id] <= 0)
	{
		FluteClansChat(id, "%L", id, "FLUTE_CLANS_NO_CLAN");
		return false;
	}
	return true;
}

stock bool:FluteClansValidClient(index)
{
	return bool:(index >= 1 && index <= FLUTE_CLANS_MAX_PLAYERS && is_user_connected(index) && !is_user_bot(index) && !is_user_hltv(index));
}

stock FluteClansClearPlayer(index)
{
	g_userId[index] = 0;
	FluteClansClearClanState(index);
	g_loadedAt[index] = 0;
	FluteClansClearActivity(index);
}

stock FluteClansClearClanState(index)
{
	g_clanId[index] = 0;
	g_clanName[index][0] = 0;
	g_clanTag[index][0] = 0;
	g_clanRole[index][0] = 0;
	g_clanPerms[index] = 0;
	g_tagActive[index] = false;
	g_healthBonus[index] = 0;
	g_armorBonus[index] = 0;
	g_damageBonus[index] = 0;
	g_speedBonus[index] = 0;
	g_gravityPercent[index] = 0;
	g_silentSteps[index] = false;
	g_treasury[index] = 0;
	g_clanCredits[index] = 0;
}

stock FluteClansFindPlayer(const search[])
{
	if (!search[0])
	{
		return 0;
	}
	if (search[0] == '#')
	{
		new byUserId = find_player("k", str_to_num(search[1]));
		if (FluteClansValidClient(byUserId))
		{
			return byUserId;
		}
	}

	new players[32], count, name[32], authid[35], ip[64];
	get_players(players, count, "ch");
	for (new i = 0; i < count; i++)
	{
		new id = players[i];
		get_user_name(id, name, charsmax(name));
		FluteClansGetAuthId(id, authid, charsmax(authid));
		get_user_ip(id, ip, charsmax(ip), 1);
		if (equali(name, search) || FluteClansAuthEquals(authid, search) || equali(ip, search))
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

stock bool:FluteClansPlayerAuthEquals(id, const authid[])
{
	new current[35];
	FluteClansGetAuthId(id, current, charsmax(current));
	return FluteClansAuthEquals(current, authid);
}

stock FluteClansNormalizeAuthId(const input[], output[], maxlen)
{
	copy(output, maxlen, input);
	trim(output);
	strtoupper(output);
	replace_string(output, maxlen, "STEAM_ID_PENDING", "PENDING");
	replace_string(output, maxlen, "STEAM_ID_LAN", "LAN");
	replace_string(output, maxlen, "VALVE_ID_LAN", "LAN");
}

stock FluteClansGetAuthId(index, output[], maxlen)
{
	new raw[MAX_AUTHID_LENGTH];
	get_user_authid(index, raw, charsmax(raw));
	FluteClansNormalizeAuthId(raw, output, maxlen);
}

stock bool:FluteClansAuthEquals(const left[], const right[])
{
	new a[35], b[35];
	FluteClansNormalizeAuthId(left, a, charsmax(a));
	FluteClansNormalizeAuthId(right, b, charsmax(b));
	return bool:equali(a, b);
}

stock FluteClansApiRequest(const method[], const endpoint[], const callback[], const body[] = "", const userData[] = "")
{
	new url[FLUTE_CLANS_MAX_URL], token[FLUTE_CLANS_MAX_TOKEN];
	FluteClansBuildEndpoint(endpoint, url, charsmax(url));
	FluteClansGetServerToken(token, charsmax(token));

	new EzHttpOptions:options = ezhttp_create_options();
	new authHeader[224], userAgent[64];
	formatex(authHeader, charsmax(authHeader), "Bearer %s", token);
	formatex(userAgent, charsmax(userAgent), "flutecms-cs16-clans/%s", FLUTE_CLANS_VERSION);
	ezhttp_option_set_header(options, "Authorization", authHeader);
	ezhttp_option_set_header(options, "Content-Type", "application/json");
	ezhttp_option_set_header(options, "X-Flute-Plugin", "flutecms-cs16-clans");
	ezhttp_option_set_user_agent(options, userAgent);
	ezhttp_option_set_timeout(options, get_pcvar_num(g_cvar[CVAR_HTTP_TIMEOUT]));
	ezhttp_option_set_connect_timeout(options, get_pcvar_num(g_cvar[CVAR_CONNECT_TIMEOUT]));
	if (userData[0])
	{
		ezhttp_option_set_user_data(options, userData, strlen(userData) + 1);
	}
	if (body[0])
	{
		ezhttp_option_set_body(options, body);
	}

	if (equal(method, "POST"))
	{
		ezhttp_post(url, callback, options);
	}
	else if (equal(method, "DELETE"))
	{
		ezhttp_delete(url, callback, options);
	}
	else
	{
		ezhttp_get(url, callback, options);
	}
}

stock FluteClansBuildEndpoint(const endpoint[], url[], maxlen)
{
	new base[FLUTE_CLANS_MAX_URL];
	FluteClansGetApiBase(base, charsmax(base));
	new len = strlen(base);
	if (len > 0 && base[len - 1] == '/')
	{
		base[len - 1] = 0;
	}
	formatex(url, maxlen, "%s%s", base, endpoint);
}

stock bool:FluteClansHttpOk(EzHttpRequest:request_id, const context[])
{
	if (ezhttp_get_error_code(request_id) != EZH_OK)
	{
		new error[128];
		ezhttp_get_error_message(request_id, error, charsmax(error));
		FluteClansLog("%s request failed: %s", context, error);
		return false;
	}

	new code = ezhttp_get_http_code(request_id);
	if (code < 200 || code >= 300)
	{
		FluteClansLog("%s request returned HTTP %d", context, code);
		return false;
	}

	return true;
}

stock FluteClansChat(id, const fmt[], any:...)
{
	new prefix[32], message[192];
	get_pcvar_string(g_cvar[CVAR_PREFIX], prefix, charsmax(prefix));
	vformat(message, charsmax(message), fmt, 3);
	client_print_color(id, print_team_default, "^1[^4%s^1] %s", prefix, message);
}

stock FluteClansLog(const fmt[], any:...)
{
	new message[256];
	vformat(message, charsmax(message), fmt, 2);
	log_amx("[FluteClans] %s", message);
	if (get_pcvar_num(g_cvar[CVAR_DEBUG]) > 0)
	{
		server_print("[FluteClans] %s", message);
	}
}

stock FluteClansUrlEncode(const input[], output[], maxlen)
{
	new pos;
	for (new i = 0; input[i] && pos < maxlen - 1; i++)
	{
		new c = input[i];
		if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '~')
		{
			output[pos++] = c;
		}
		else if (c == ' ')
		{
			output[pos++] = '+';
		}
		else if (pos < maxlen - 3)
		{
			static const hex[] = "0123456789ABCDEF";
			output[pos++] = '%';
			output[pos++] = hex[(c >> 4) & 0x0F];
			output[pos++] = hex[c & 0x0F];
		}
	}
	output[pos] = 0;
}

stock FluteClansEscapeJson(const input[], output[], maxlen)
{
	new pos;
	for (new i = 0; input[i] && pos < maxlen - 1; i++)
	{
		new c = input[i];
		if ((c == '"' || c == '\') && pos < maxlen - 2)
		{
			output[pos++] = '\';
			output[pos++] = c;
		}
		else if (c == '^n' || c == '^r')
		{
			output[pos++] = ' ';
		}
		else
		{
			output[pos++] = c;
		}
	}
	output[pos] = 0;
}

public NativeReady(plugin, params)
{
	return g_ready;
}

public NativeGetClanId(plugin, params)
{
	new id = get_param(1);
	return id >= 1 && id <= FLUTE_CLANS_MAX_PLAYERS ? g_clanId[id] : 0;
}

public NativeGetClanName(plugin, params)
{
	new id = get_param(1);
	if (id < 1 || id > FLUTE_CLANS_MAX_PLAYERS || !g_clanName[id][0])
	{
		set_string(2, "", get_param(3));
		return false;
	}
	set_string(2, g_clanName[id], get_param(3));
	return true;
}

public NativeGetClanTag(plugin, params)
{
	new id = get_param(1);
	if (id < 1 || id > FLUTE_CLANS_MAX_PLAYERS || !g_clanTag[id][0])
	{
		set_string(2, "", get_param(3));
		return false;
	}
	set_string(2, g_clanTag[id], get_param(3));
	return true;
}

public NativeGetRole(plugin, params)
{
	new id = get_param(1);
	if (id < 1 || id > FLUTE_CLANS_MAX_PLAYERS || !g_clanRole[id][0])
	{
		set_string(2, "", get_param(3));
		return false;
	}
	set_string(2, g_clanRole[id], get_param(3));
	return true;
}

public NativeHasPermission(plugin, params)
{
	new id = get_param(1);
	new permission = get_param(2);
	return id >= 1 && id <= FLUTE_CLANS_MAX_PLAYERS && (g_clanPerms[id] & permission) != 0;
}

public NativeIsTagActive(plugin, params)
{
	new id = get_param(1);
	return id >= 1 && id <= FLUTE_CLANS_MAX_PLAYERS && g_tagActive[id];
}

public NativeGetCredits(plugin, params)
{
	new id = get_param(1);
	return id >= 1 && id <= FLUTE_CLANS_MAX_PLAYERS ? g_clanCredits[id] : 0;
}

public NativeGetTreasury(plugin, params)
{
	new id = get_param(1);
	return id >= 1 && id <= FLUTE_CLANS_MAX_PLAYERS ? g_treasury[id] : 0;
}

public NativeGetHealthBonus(plugin, params)
{
	new id = get_param(1);
	return id >= 1 && id <= FLUTE_CLANS_MAX_PLAYERS ? g_healthBonus[id] : 0;
}

public NativeGetArmorBonus(plugin, params)
{
	new id = get_param(1);
	return id >= 1 && id <= FLUTE_CLANS_MAX_PLAYERS ? g_armorBonus[id] : 0;
}

public NativeGetDamageBonus(plugin, params)
{
	new id = get_param(1);
	return id >= 1 && id <= FLUTE_CLANS_MAX_PLAYERS ? g_damageBonus[id] : 0;
}

public NativeGetSpeedBonus(plugin, params)
{
	new id = get_param(1);
	return id >= 1 && id <= FLUTE_CLANS_MAX_PLAYERS ? g_speedBonus[id] : 0;
}

public NativeGetGravityPercent(plugin, params)
{
	new id = get_param(1);
	return id >= 1 && id <= FLUTE_CLANS_MAX_PLAYERS ? g_gravityPercent[id] : 0;
}

public NativeHasSilentSteps(plugin, params)
{
	new id = get_param(1);
	return id >= 1 && id <= FLUTE_CLANS_MAX_PLAYERS && g_silentSteps[id];
}

public NativeReloadPlayer(plugin, params)
{
	new id = get_param(1);
	if (!FluteClansValidClient(id) || !g_ready)
	{
		return false;
	}
	g_loadedAt[id] = 0;
	FluteClansLoadPlayer(id);
	return true;
}
