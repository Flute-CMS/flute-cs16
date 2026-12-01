#if defined _flute_sanctions_included
	#endinput
#endif
#define _flute_sanctions_included

// Bans and chat / voice blocks issued or lifted on the server, reported to the site as ban.issued / ban.lifted /
// comms.issued / comms.lifted (flute_events does not filter them). Sources: this plugin's own comms engine and
// the ban systems that announce a ban with a forward — Fresh Bans and Lite Bans (signatures checked against their
// includes, October 2026). A typed command is not a source: it proves neither the right to ban nor that the ban
// happened. amx_ban / amx_addban / amx_unban of AMXX itself, Advanced Bans and AMXBans announce nothing, and no
// ban system announces an unban.

#define FLUTE_ECHO_SECONDS	30

// Set around changes nobody decided: a block that ran out, the voice-spam guard.
new bool:g_commsQuiet;

stock FluteEchoKey(const steam[], const kind[], bool:lifted, key[], maxlen)
{
	formatex(key, maxlen, "%s|%s|%d", steam, kind, lifted);
}

// A site action ran: the engine or the ban system is about to report it back as its own event.
// steam is the identity key (FluteIdentityKey).
stock FluteEchoExpect(const steam[], const kind[], bool:lifted, const ref[])
{
	new key[64], value[96];
	FluteEchoKey(steam, kind, lifted, key, charsmax(key));
	formatex(value, charsmax(value), "%d %s", get_systime() + FLUTE_ECHO_SECONDS, ref);
	TrieSetString(g_echo, key, value);
}

stock FluteEchoExpectComms(const steam[], type, bool:lifted, const ref[])
{
	if (type & FluteBlock_Chat)
	{
		FluteEchoExpect(steam, "gag", lifted, ref);
	}
	if (type & FluteBlock_Voice)
	{
		FluteEchoExpect(steam, "mute", lifted, ref);
	}
}

// The block was not applied after all: nothing will come back.
stock FluteEchoForget(const steam[], type)
{
	new key[64];
	FluteEchoKey(steam, (type & FluteBlock_Chat) ? "gag" : "mute", false, key, charsmax(key));
	TrieDeleteKey(g_echo, key);
}

// true = this event answers a site action; ref is that action's ref ("" when it had none).
stock bool:FluteEchoTake(const steam[], const kind[], bool:lifted, ref[], maxlen)
{
	new key[64], value[96];
	FluteEchoKey(steam, kind, lifted, key, charsmax(key));
	ref[0] = 0;
	if (!TrieGetString(g_echo, key, value, charsmax(value)))
	{
		return false;
	}
	TrieDeleteKey(g_echo, key);
	if (str_to_num(value) < get_systime())
	{
		return false;
	}
	copy(ref, maxlen, value[contain(value, " ") + 1]);
	return true;
}

// An untyped id from another plugin that answers a site action takes the type the site used for it.
stock bool:FluteEchoTypeOf(const raw[], const kind[], bool:lifted, type[], typeLen)
{
	new value[FLUTE_MAX_STEAM], idKey[FLUTE_MAX_STEAM], key[64];
	if (FluteNormalizeSteam(raw, value, charsmax(value)))
	{
		FluteEchoKey(value, kind, lifted, key, charsmax(key));
		if (TrieKeyExists(g_echo, key))
		{
			copy(type, typeLen, FLUTE_ID_STEAM);
			return true;
		}
	}
	if (FluteNormalizeOfflineId(raw, value, charsmax(value)))
	{
		FluteIdentityKey(FLUTE_ID_OFFLINE, value, idKey, charsmax(idKey));
		FluteEchoKey(idKey, kind, lifted, key, charsmax(key));
		if (TrieKeyExists(g_echo, key))
		{
			copy(type, typeLen, FLUTE_ID_OFFLINE);
			return true;
		}
	}
	return false;
}

// kind: "ban", "gag" or "mute". idType / adminType: FLUTE_ID_*, "" = unknown (FluteResolveIdentity); adminSteam ""
// (or not an id) = the console. seconds: 0 = permanent.
stock FluteSanctionEvent(const kind[], bool:lifted, const idType[], const steam[], const name[], const adminType[],
	const adminSteam[], const adminName[], seconds, const reason[], const source[])
{
	new player[FLUTE_MAX_STEAM], playerType[16], playerKey[FLUTE_MAX_STEAM], admin[FLUTE_MAX_STEAM], adminIdType[16];
	new ref[FLUTE_MAX_REF], type[16], useType[16];
	copy(useType, charsmax(useType), idType);
	if (!useType[0])
	{
		FluteEchoTypeOf(steam, kind, lifted, useType, charsmax(useType));
	}
	if (!FluteResolveIdentity(useType, steam, playerType, charsmax(playerType), player, charsmax(player)))
	{
		return;
	}
	FluteIdentityKey(playerType, player, playerKey, charsmax(playerKey));

	new EzJSON:data = ezjson_init_object();
	if (FluteEchoTake(playerKey, kind, lifted, ref, charsmax(ref)))
	{
		// The echo of a site action: with its ref it is a confirmation, without one the site cannot tell it
		// from a new sanction.
		if (!ref[0])
		{
			ezjson_free(data);
			return;
		}
		ezjson_object_set_string(data, "ref", ref);
	}
	new bool:ban = bool:equal(kind, "ban");
	if (!ban)
	{
		ezjson_object_set_string(data, "type", kind);
	}
	if (!lifted)
	{
		FluteSetString(data, "reason", reason);
		ezjson_object_set_number(data, "duration", max(0, seconds));
	}
	if (FluteResolveIdentity(adminType, adminSteam, adminIdType, charsmax(adminIdType), admin, charsmax(admin)))
	{
		FluteSetIdentity(data, "admin", adminIdType, admin);
	}
	if (adminName[0])
	{
		FluteSetString(data, "admin_name", adminName);
	}
	ezjson_object_set_string(data, "source", source);

	formatex(type, charsmax(type), "%s.%s", ban ? "ban" : "comms", lifted ? "lifted" : "issued");
	FluteEventPush(type, playerType, player, name, data);
	FluteRequestEarlySync();
}

// The plugin's own comms engine: one event per channel of `type` (FluteBlock_*). admin: a player index,
// anything else = the console.
stock FluteCommsEvent(index, admin, type, bool:lifted, seconds, const reason[])
{
	if (g_commsQuiet || !g_steam[index][0])
	{
		return;
	}
	new name[64], adminType[16], adminSteam[FLUTE_MAX_STEAM], adminName[64];
	get_user_name(index, name, charsmax(name));
	FluteAdminOf(admin, adminType, charsmax(adminType), adminSteam, charsmax(adminSteam), adminName, charsmax(adminName));
	if (type & FluteBlock_Chat)
	{
		FluteSanctionEvent("gag", lifted, g_idType[index], g_steam[index], name, adminType, adminSteam, adminName, seconds, reason, "flutecs16");
	}
	if (type & FluteBlock_Voice)
	{
		FluteSanctionEvent("mute", lifted, g_idType[index], g_steam[index], name, adminType, adminSteam, adminName, seconds, reason, "flutecs16");
	}
}

// Identity and name of an admin who is a player on the server; all stay "" for the console.
stock FluteAdminOf(admin, type[], typeLen, steam[], steamLen, name[], nameLen)
{
	type[0] = 0;
	steam[0] = 0;
	name[0] = 0;
	if (FluteIsValidClient(admin) && g_steam[admin][0])
	{
		copy(type, typeLen, g_idType[admin]);
		copy(steam, steamLen, g_steam[admin]);
		get_user_name(admin, name, nameLen);
	}
}

// Lite Bans: an online player is about to be banned.
public user_banned_pre(banned_id, admin_id, ban_minutes, const ban_reason[])
{
	if (!FluteIsValidClient(banned_id) || !g_steam[banned_id][0])
	{
		return;
	}
	new name[64], adminType[16], adminSteam[FLUTE_MAX_STEAM], adminName[64];
	get_user_name(banned_id, name, charsmax(name));
	FluteAdminOf(admin_id, adminType, charsmax(adminType), adminSteam, charsmax(adminSteam), adminName, charsmax(adminName));
	FluteSanctionEvent("ban", false, g_idType[banned_id], g_steam[banned_id], name, adminType, adminSteam, adminName, ban_minutes * 60, ban_reason, "litebans");
}

// Fresh Bans: a ban is about to be written, for an online or an offline player.
public fbans_player_banned_pre_f(const id, const uid, const player_steamid[], const player_ip[], const player_name[],
	const admin_ip[], const admin_steamid[], const admin_name[], const ban_type[], const ban_reason[], const bantime)
{
	#pragma unused uid, player_ip, admin_ip, ban_type
	// Ids of players on the server take their type from the player; others stay "" and are resolved conservatively.
	new playerType[16], adminType[16];
	if (FluteIsValidClient(id) && equali(g_steam[id], player_steamid))
	{
		copy(playerType, charsmax(playerType), g_idType[id]);
	}
	new admin = FluteFindBySteam(admin_steamid);
	if (admin)
	{
		copy(adminType, charsmax(adminType), g_idType[admin]);
	}
	FluteSanctionEvent("ban", false, playerType, player_steamid, player_name, adminType, admin_steamid, admin_name, bantime, ban_reason, "freshbans");
}
