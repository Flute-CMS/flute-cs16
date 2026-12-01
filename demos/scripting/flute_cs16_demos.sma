// FluteCS16Demos — HLTV demo recorder + chunked HTTP uploader for Counter-Strike 1.6 / AMX Mod X 1.9+.
// Port of Flute-CMS/cs2-demos: same upload steps (init/chunk/complete) and metadata schema; requests are signed
// with the server's GameLink token, which never leaves the server (link.inc).
//
// GoldSrc has no server-side demo recorder, so the recording is made by an HLTV proxy connected to this
// server. The plugin drives that HLTV over its rcon (record / stoprecording), collects the metadata itself
// and uploads the .dem HLTV wrote — HLTV must write into a directory this server can read (same host, same
// game folder or a shared/symlinked directory). See README.

#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <sockets>
#include <easy_http>

#pragma dynamic 131072

native flute_get_match_id(output[], len); // flute_cs16_connect; optional, see NativeFilter

#define DEMOS_PLUGIN "FluteCS16Demos"
#define DEMOS_VERSION "1.0.0"
#define DEMOS_AUTHOR "FlamesONE"

new g_cvSite, g_cvToken, g_cvAllowHttp, g_cvDir, g_cvHltvAddress, g_cvHltvPassword, g_cvVoice, g_cvPrivacy;
new g_Site[512], g_Token[256], g_Dir[128], g_ModDir[32];

#include "sha256.inc"
#include "flute_demos/pure.inc"
#include "flute_demos/link.inc"
#include "flute_demos/hltv.inc"
#include "flute_demos/meta.inc"
#include "flute_demos/upload.inc"

public plugin_init()
{
	register_plugin(DEMOS_PLUGIN, DEMOS_VERSION, DEMOS_AUTHOR);

	g_cvSite = create_cvar("demos_site", "", FCVAR_PROTECTED, "Upload endpoint URL, https://<site>/api/v1/demos/upload. Empty = keep demos locally");
	g_cvToken = create_cvar("demos_token", "", FCVAR_PROTECTED, "This server's GameLink token flute_srv_...; never sent, every request is signed with it");
	g_cvAllowHttp = create_cvar("demos_allow_http", "0", _, "1 = allow an http:// demos_site (only for a site on this machine)", true, 0.0, true, 1.0);
	g_cvDir = create_cvar("demos_dir", "addons/amxmodx/data/demos", _, "Demo folder, relative to cstrike/. HLTV records into the same path, so HLTV must share this folder");
	g_cvHltvAddress = create_cvar("demos_hltv_address", "127.0.0.1:27020", _, "HLTV proxy rcon address ip:port");
	g_cvHltvPassword = create_cvar("demos_hltv_password", "", FCVAR_PROTECTED, "HLTV adminpassword (rcon password of the proxy)");
	g_cvVoice = create_cvar("demos_voice_capture", "1", _, "HLTV hears every player (blockvoice 0 + listening override), voice lands in the .dem", true, 0.0, true, 1.0);
	g_cvPrivacy = create_cvar("demos_voice_privacy_notice", "1", _, "Metadata flag: dashboards should tell players voice is recorded", true, 0.0, true, 1.0);
	AutoExecConfig(true, "flute_demos", "FluteDemos");

	get_modname(g_ModDir, charsmax(g_ModDir));
	MetaInit();
	UploadInit();

	register_srvcmd("demos_status", "CmdStatus", _, "- print the demo upload queue state");
	register_srvcmd("demos_record", "CmdRecord", _, "- start a managed recording now (like tv_record on CS2)");
	register_srvcmd("demos_stoprecord", "CmdStopRecord", _, "- stop the managed recording (like tv_stoprecord on CS2)");
}

public plugin_natives()
{
	set_native_filter("NativeFilter");
}

// Lets the plugin load without flute_cs16_connect (or with a build that lacks the native); a call to the unbound
// native then does not error (CaptureMatchId ignores its result unless it is 1).
public NativeFilter(const name[], index, trap)
{
	return equal(name, "flute_get_match_id") ? PLUGIN_HANDLED : PLUGIN_CONTINUE;
}

// Not plugin_cfg: AutoExecConfig values are applied only by now.
public OnConfigsExecuted()
{
	LoadConfig();
	// A recording the previous map could not stop (server crash, lost packet) must not keep running.
	HltvCommand("stoprecording");
	// Every map start re-scans the demo folder: uploads interrupted by the map change or a crash resume here.
	UploadScanPending();
}

public plugin_end()
{
	if (g_Recording)
	{
		RecorderStop();
	}
}

LoadConfig()
{
	get_pcvar_string(g_cvSite, g_Site, charsmax(g_Site));
	get_pcvar_string(g_cvToken, g_Token, charsmax(g_Token));
	get_pcvar_string(g_cvDir, g_Dir, charsmax(g_Dir));
	trim(g_Site);
	trim(g_Token);
	trim(g_Dir);
	new len = strlen(g_Dir);
	while (len > 0 && g_Dir[len - 1] == '/')
	{
		g_Dir[--len] = 0;
	}
	// HLTV refuses absolute paths, "..", ":" and "\" in a record name (DemoFile::StartRecording).
	if (!g_Dir[0] || g_Dir[0] == '/' || contain(g_Dir, "..") != -1 || contain(g_Dir, ":") != -1 || contain(g_Dir, "\") != -1)
	{
		log_amx("[Demos] config: demos_dir must be a relative path inside cstrike/ — using addons/amxmodx/data/demos");
		copy(g_Dir, charsmax(g_Dir), "addons/amxmodx/data/demos");
	}

	if (!g_Site[0])
	{
		log_amx("[Demos] config: demos_site empty — uploads disabled, demos will be kept locally");
	}
	else if (equali(g_Site, "http://", 7) && !get_pcvar_num(g_cvAllowHttp))
	{
		log_amx("[Demos] config: http:// demos_site refused — use https://, or demos_allow_http 1 if the site runs on this machine");
		g_Site[0] = 0;
	}
	else if (!equali(g_Site, "http://", 7) && !equali(g_Site, "https://", 8))
	{
		log_amx("[Demos] config: demos_site must start with https:// (got %s)", g_Site);
		g_Site[0] = 0;
	}
	else if (!equal(g_Token, "flute_srv_", 10))
	{
		log_amx("[Demos] config: demos_token must be this server's GameLink token (flute_srv_...) — uploads will be refused");
	}
	LinkInit(g_Token);
}

bool:EnsureDemoDir()
{
	if (dir_exists(g_Dir))
	{
		return true;
	}
	// mkdir is not recursive: create every level.
	new path[128];
	for (new i = 0; g_Dir[i]; i++)
	{
		if (g_Dir[i] == '/')
		{
			copy(path, i, g_Dir);
			if (!dir_exists(path))
			{
				mkdir(path);
			}
		}
	}
	mkdir(g_Dir);
	if (dir_exists(g_Dir))
	{
		return true;
	}
	log_amx("[Demos] cannot create demo dir %s", g_Dir);
	return false;
}

public CmdStatus()
{
	UploadPrintStatus();
	return PLUGIN_HANDLED;
}

public CmdRecord()
{
	RecorderStart();
	return PLUGIN_HANDLED;
}

public CmdStopRecord()
{
	if (g_Recording)
	{
		server_print("[Demos] Stopping demo recording...");
		RecorderStop();
	}
	return PLUGIN_HANDLED;
}
