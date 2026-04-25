#include <amxmodx>
#include <amxmisc>
#include <cstrike>
#include <engine>
#include <fakemeta>
#include <easy_http>
#include <json>

#include "flutecms_cs16/constants.inc"
#include "flutecms_cs16/state.inc"
#include "flutecms_cs16/auth.inc"
#include "flutecms_cs16/utils.inc"
#include "flutecms_cs16/config.inc"
#include "flutecms_cs16/voice.inc"
#include "flutecms_cs16/natives.inc"
#include "flutecms_cs16/server.inc"
#include "flutecms_cs16/access.inc"
#include "flutecms_cs16/players.inc"
#include "flutecms_cs16/comms.inc"
#include "flutecms_cs16/routing.inc"
#include "flutecms_cs16/chat.inc"
#include "flutecms_cs16/menu.inc"
#include "flutecms_cs16/queue.inc"

public plugin_init()
{
	register_plugin(FLUTE_PLUGIN_NAME, FLUTE_PLUGIN_VERSION, FLUTE_PLUGIN_AUTHOR);
	register_dictionary("flutecms_cs16_bridge.txt");

	FluteRegisterCvars();

	g_forwardReady = CreateMultiForward("OnFluteReady", ET_IGNORE, FP_CELL);
	g_forwardAccessLoaded = CreateMultiForward("OnFluteAccessLoaded", ET_IGNORE, FP_CELL, FP_CELL, FP_CELL, FP_STRING, FP_STRING);
	g_forwardBlockAction = CreateMultiForward("OnFluteUserBlockAction", ET_IGNORE, FP_CELL, FP_CELL, FP_CELL, FP_CELL);
	g_forwardCommsChanged = CreateMultiForward("OnFluteCommsChanged", ET_IGNORE, FP_CELL, FP_CELL, FP_CELL, FP_CELL, FP_CELL, FP_CELL, FP_STRING);
	register_forward(FM_Voice_SetClientListening, "FluteOnVoiceSetClientListening");

	register_concmd("flute_status", "CmdStatus", ADMIN_RCON);
	register_concmd("flute_sync_access", "CmdSyncAccess", ADMIN_RCON);
	register_concmd("flute_players", "CmdPlayers", ADMIN_RCON);
	register_concmd("flute_kick", "CmdKick", ADMIN_KICK);
	register_concmd("flute_gag", "CmdGag", ADMIN_BAN);
	register_concmd("flute_ungag", "CmdUngag", ADMIN_BAN);
	register_concmd("amx_gag", "CmdGag", ADMIN_BAN);
	register_concmd("amx_ungag", "CmdUngag", ADMIN_BAN);
	register_concmd("amx_mute", "CmdMute", ADMIN_BAN);
	register_concmd("amx_unmute", "CmdUnmute", ADMIN_BAN);
	register_concmd("amx_gagmenu", "CmdGagMenu", ADMIN_BAN);

	register_clcmd("say", "FluteOnSay");
	register_clcmd("say_team", "FluteOnSayTeam");
	register_clcmd("+teamvoice", "CmdTeamVoiceOn");
	register_clcmd("-teamvoice", "CmdTeamVoiceOff");
	register_event("DeathMsg", "FluteOnDeathMsg", "a");

	set_task(1.0, "FluteBoot");
	set_task(10.0, "FluteCheckExpiredBlocks", FLUTE_TASK_EXPIRE, _, _, "b");
}

public plugin_end()
{
	if (g_forwardReady)
	{
		DestroyForward(g_forwardReady);
	}
	if (g_forwardAccessLoaded)
	{
		DestroyForward(g_forwardAccessLoaded);
	}
	if (g_forwardBlockAction)
	{
		DestroyForward(g_forwardBlockAction);
	}
	if (g_forwardCommsChanged)
	{
		DestroyForward(g_forwardCommsChanged);
	}
}

public FluteBoot()
{
	if (!FluteConfigLooksReady())
	{
		return;
	}

	FluteResolveServer();

	new Float:interval = get_pcvar_float(g_cvar[CVAR_POLL_INTERVAL]);
	if (interval < 10.0)
	{
		interval = 10.0;
	}
	set_task(interval, "FlutePoll", FLUTE_TASK_POLL, _, _, "b");
}

public client_putinserver(id)
{
	if (is_user_bot(id) || is_user_hltv(id))
	{
		return;
	}

	FluteClearPlayerState(id);
	g_joinedAt[id] = get_systime();

	if (g_ready)
	{
		set_task(2.0, "FluteLoadPlayer", id);
	}
}

public client_disconnected(id)
{
	FluteClearPlayerState(id);
}

public FluteLoadPlayer(id)
{
	if (!FluteIsValidClient(id))
	{
		return;
	}

	FluteRequestAccess(id);
	FluteRequestActiveBlock(id);
}

public CmdStatus(id, level, cid)
{
	if (!cmd_access(id, level, cid, 1))
	{
		return PLUGIN_HANDLED;
	}

	new backend[32];
	FluteVoiceBackendName(backend, charsmax(backend));
	console_print(id, "FluteCMS bridge: ready=%d server_id=%d version=%s voice=%s", g_ready, g_serverId, FLUTE_PLUGIN_VERSION, backend);
	return PLUGIN_HANDLED;
}

public CmdSyncAccess(id, level, cid)
{
	if (!cmd_access(id, level, cid, 1))
	{
		return PLUGIN_HANDLED;
	}

	for (new player = 1; player <= FLUTE_MAX_PLAYERS; player++)
	{
		if (FluteIsValidClient(player))
		{
			g_accessLoadedAt[player] = 0;
			FluteRequestAccess(player);
			FluteRequestActiveBlock(player);
		}
	}

	console_print(id, "FluteCMS access sync requested.");
	return PLUGIN_HANDLED;
}
