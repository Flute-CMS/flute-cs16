#if defined _flute_constants_included
	#endinput
#endif
#define _flute_constants_included

#define FLUTE_PLUGIN_NAME		"FluteCS16Connect"
#define FLUTE_PLUGIN_VERSION	"1.0.0"
#define FLUTE_PLUGIN_AUTHOR		"Flute CMS"

#define FLUTE_API_PREFIX		"/api/v1/link"

#define FLUTE_MAX_PLAYERS		32
#define FLUTE_MAX_URL			384
#define FLUTE_MAX_TOKEN			128
#define FLUTE_MAX_BODY			49152
#define FLUTE_MAX_RESPONSE		65536
#define FLUTE_MAX_REASON		96
#define FLUTE_MAX_SERVICES		256
#define FLUTE_MAX_FLAGS			32
#define FLUTE_MAX_STEAM			40
#define FLUTE_MAX_GROUPS		64

#define FLUTE_MENU_TITLE_LEN	32	// characters; reported as max_title_len
#define FLUTE_MENU_WRAP			40	// characters per wrapped info line
#define FLUTE_UD_SIZE			4

#define FLUTE_TASK_SYNC			911001
#define FLUTE_TASK_EXPIRE		911002
#define FLUTE_TASK_SAVE			911003
#define FLUTE_TASK_DUE			911004
#define FLUTE_TASK_FLAGS_ALL	911005
#define FLUTE_TASK_LOAD			911100	// + player index
#define FLUTE_TASK_FLAGS		911200	// + player index

#define FLUTE_DEFAULT_REASON	"No reason"

#define FLUTE_DEDUPE_SECONDS	86400
#define FLUTE_DEFER_RETRY	60	// retry_in of a deferral the site cannot foresee (no require_online)

enum
{
	FluteBlock_None = 0,
	FluteBlock_Chat = 1,
	FluteBlock_Voice = 2,
	FluteBlock_Both = 3
};

enum
{
	FluteBlockAction_Removed = 0,
	FluteBlockAction_Created = 1,
	FluteBlockAction_Expired = 2,
	FluteBlockAction_Updated = 3
};

enum
{
	FluteResult_Error = 0,
	FluteResult_Ok = 1,
	FluteResult_NotReady = -1,
	FluteResult_InvalidPlayer = -2,
	FluteResult_Disabled = -3,
	FluteResult_NoAccess = -4,
	FluteResult_NotBlocked = -5
};

// Kinds of API requests; travel as user data so a callback knows who asked.
enum
{
	FluteReq_Sync = 1,
	FluteReq_Ack,
	FluteReq_Events,
	FluteReq_Player,
	FluteReq_Balance,
	FluteReq_Link,
	FluteReq_Login,
	FluteReq_Menu,
	FluteReq_MenuAction
};

// Command outcome (commands.inc / actions.inc).
enum
{
	FluteOut_Done = 0,
	FluteOut_Failed,
	FluteOut_Offline
};

enum FluteCvar
{
	CVAR_URL,
	CVAR_TOKEN,
	CVAR_SIGN,
	CVAR_SYNC_MIN,
	CVAR_SYNC_MAX,
	CVAR_HTTP_TIMEOUT,
	CVAR_CONNECT_TIMEOUT,
	CVAR_ALLOW_RAW,
	CVAR_BLACKLIST,
	CVAR_EVENTS,
	CVAR_ACCESS_ENABLED,
	CVAR_ACCESS_CACHE,
	CVAR_DEFAULT_ADMIN_LEVEL,
	CVAR_BAN_CMD,
	CVAR_BAN_OFFLINE_CMD,
	CVAR_UNBAN_CMD,
	CVAR_VIP_ADD_CMD,
	CVAR_VIP_REMOVE_CMD,
	CVAR_ADMIN_ADD_CMD,
	CVAR_ADMIN_REMOVE_CMD,
	CVAR_ECONOMY_DEPOSIT_CMD,
	CVAR_ECONOMY_WITHDRAW_CMD,
	CVAR_ADMIN_RELOAD_CMD,
	CVAR_VIP_RELOAD_CMD,
	CVAR_COMMS_ENABLED,
	CVAR_GAG_TIMES,
	CVAR_GAG_REASONS,
	CVAR_GAG_IMMUNITY,
	CVAR_GAG_HIGH_ACCESS,
	CVAR_GAG_ACCESS,
	CVAR_GAG_LEVEL_ONLY,
	CVAR_TEAMVOICE_ENABLED,
	CVAR_INFO_GRACE_SECONDS,
	CVAR_CHAT_INTERCEPT,
	CVAR_VOICE_ENABLED,
	CVAR_VOICE_SPAM_WINDOW,
	CVAR_VOICE_SPAM_MAX_STARTS,
	CVAR_VOICE_SPAM_BLOCK_SECONDS,
	CVAR_SORRY_COOLDOWN,
	CVAR_PREFIX,
	CVAR_DEBUG,
	CVAR_LEGACY_API_BASE,
	CVAR_LEGACY_TOKEN,
	CVAR_COUNT
};
