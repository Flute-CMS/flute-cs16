// FluteCS16Connect — Flute CMS "GameLink" (protocol v1) plugin for Counter-Strike 1.6 / AMX Mod X 1.9+.
// Protocol: Flute CMS app/Core/Api/GameLink/PROTOCOL.md.

#include <amxmodx>
#include <amxmisc>
#include <cstrike>
#include <engine>
#include <fakemeta>
#include <hamsandwich>
#include <easy_http>

#pragma dynamic 65536

#include "flute_connect/constants.inc"
#include "flute_connect/globals.inc"
#include "flute_connect/sha256.inc"
#include "flute_connect/utils.inc"
#include "flute_connect/steam.inc"
#include "flute_connect/state.inc"
#include "flute_connect/http.inc"
#include "flute_connect/config.inc"
#include "flute_connect/voice.inc"
#include "flute_connect/natives.inc"
#include "flute_connect/access.inc"
#include "flute_connect/players.inc"
#include "flute_connect/sanctions.inc"
#include "flute_connect/comms.inc"
#include "flute_connect/routing.inc"
#include "flute_connect/event_data.inc"
#include "flute_connect/report_data.inc"
#include "flute_connect/stats.inc"
#include "flute_connect/events.inc"
#include "flute_connect/actions.inc"
#include "flute_connect/commands.inc"
#include "flute_connect/account.inc"
#include "flute_connect/menu_text.inc"
#include "flute_connect/menu_link.inc"
#include "flute_connect/sync.inc"
#include "flute_connect/report.inc"
#include "flute_connect/chat.inc"
#include "flute_connect/menu.inc"

public plugin_init()
{
	register_plugin(FLUTE_PLUGIN_NAME, FLUTE_PLUGIN_VERSION, FLUTE_PLUGIN_AUTHOR);
	register_dictionary("flute_cs16_connect.txt");

	FluteRegisterCvars();
	FluteStateLoad();
	FluteEventsInit();
	FluteStatsInit();
	FluteLoadGroups();

	// Uptime survives map changes (plugin state does not): keep the boot time in localinfo.
	new boot[16];
	get_localinfo("flute_boot_time", boot, charsmax(boot));
	g_bootTime = str_to_num(boot);
	if (g_bootTime <= 0)
	{
		g_bootTime = get_systime();
		num_to_str(g_bootTime, boot, charsmax(boot));
		set_localinfo("flute_boot_time", boot);
	}

	g_forwardReady = CreateMultiForward("OnFluteReady", ET_IGNORE, FP_CELL);
	g_forwardAccessLoaded = CreateMultiForward("OnFluteAccessLoaded", ET_IGNORE, FP_CELL, FP_CELL, FP_CELL, FP_STRING, FP_STRING);
	g_forwardBlockAction = CreateMultiForward("OnFluteUserBlockAction", ET_IGNORE, FP_CELL, FP_CELL, FP_CELL, FP_CELL);
	g_forwardCommsChanged = CreateMultiForward("OnFluteCommsChanged", ET_IGNORE, FP_CELL, FP_CELL, FP_CELL, FP_CELL, FP_CELL, FP_CELL, FP_STRING);
	register_forward(FM_Voice_SetClientListening, "FluteOnVoiceSetClientListening");
	register_menucmd(register_menuid(FLUTE_MENU_ID), 1023, "FluteMenuKey");
	register_menucmd(register_menuid(FLUTE_CONFIRM_ID), 1023, "FluteConfirmKey");

	register_concmd("flute_setup", "CmdSetup", ADMIN_RCON, "<site url> <flute_srv_ token> - connect this server to Flute");
	register_concmd("flute_status", "CmdStatus", ADMIN_RCON, "- link status");
	register_concmd("flute_sync", "CmdSync", ADMIN_RCON, "- sync with the site now");
	register_concmd("flute_sync_access", "CmdSyncAccess", ADMIN_RCON, "- reload site roles of online players");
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
	register_clcmd("flute_report", "CmdReport", _, "[name] - report a player to the site");
	register_clcmd("+teamvoice", "CmdTeamVoiceOn");
	register_clcmd("-teamvoice", "CmdTeamVoiceOff");
	register_event("DeathMsg", "FluteOnDeathMsg", "a");
	register_event("SendAudio", "FluteOnRoundWinT", "a", "2&%!MRAD_terwin");
	register_event("SendAudio", "FluteOnRoundWinCT", "a", "2&%!MRAD_ctwin");
	register_event("SendAudio", "FluteOnRoundDraw", "a", "2&%!MRAD_rounddraw");
	register_event("TeamScore", "FluteOnTeamScore", "a");

	set_task(10.0, "FluteCheckExpiredBlocks", FLUTE_TASK_EXPIRE, _, _, "b");
	set_task(1.0, "FluteDueTick", FLUTE_TASK_DUE, _, _, "b");
}

public plugin_cfg()
{
	FluteMapStart();
	// Cvars may already be set (server.cfg / command line); FluteSyncNow re-checks every few seconds otherwise.
	FluteScheduleSync(1);
}

// AutoExecConfig files run after plugin_cfg; the cvars are final here.
public OnConfigsExecuted()
{
	FluteCheckConfig();
	FluteSyncNow();
}

public plugin_end()
{
	FluteFlushEventsOnUnload();
	FluteStateClose();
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

public client_authorized(id)
{
	// A Steam id may only arrive after putinserver (slow Steam auth).
	if (is_user_connected(id) && !g_steam[id][0])
	{
		FluteOnIdentified(id);
	}
}

public client_putinserver(id)
{
	if (is_user_bot(id) || is_user_hltv(id))
	{
		return;
	}

	FluteClearPlayerState(id);
	FluteStatsReset(id);
	g_joinedAt[id] = get_systime();
	FluteOnIdentified(id);
}

stock FluteOnIdentified(id)
{
	if (!FluteIdentityOf(id, g_idType[id], charsmax(g_idType[]), g_steam[id], charsmax(g_steam[])))
	{
		return;
	}
	FluteReapplyFlags(id);
	FluteCommsLoad(id);
	FluteEventPlayer(id, "player.join");
	FluteRequestEarlySync(); // the site sees the player and re-delivers their require_online commands
	remove_task(FLUTE_TASK_LOAD + id);
	set_task(2.0, "FluteLoadPlayer", FLUTE_TASK_LOAD + id);
}

public FluteLoadPlayer(taskId)
{
	new id = taskId - FLUTE_TASK_LOAD;
	if (!FluteIsValidClient(id))
	{
		return;
	}
	FluteRequestAccess(id);
}

public client_infochanged(id)
{
	// admin.sma re-evaluates access on a name change and wipes flags: put ours back afterwards.
	if (FluteIsValidClient(id) && (g_roleFlags[id] || g_addedFlags[id]))
	{
		remove_task(FLUTE_TASK_FLAGS + id);
		set_task(0.5, "FluteReapplyFlagsTask", FLUTE_TASK_FLAGS + id);
	}
}

public client_disconnected(id)
{
	remove_task(FLUTE_TASK_LOAD + id);
	remove_task(FLUTE_TASK_FLAGS + id);
	if (FluteIsValidClient(id) || g_steam[id][0])
	{
		FluteStatsCut(id);
		FluteEventPlayer(id, "player.quit");
	}
	FluteReportForget(id);
	FluteClearPlayerState(id);
}
