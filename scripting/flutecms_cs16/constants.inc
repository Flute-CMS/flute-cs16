#if defined _flute_constants_included
	#endinput
#endif
#define _flute_constants_included

#define FLUTE_PLUGIN_NAME		"FluteCMS CS16 Bridge"
#define FLUTE_PLUGIN_VERSION	"0.1.1"
#define FLUTE_PLUGIN_AUTHOR		"Flute CMS"

#define FLUTE_MAX_PLAYERS		32
#define FLUTE_MAX_URL			384
#define FLUTE_MAX_TOKEN			192
#define FLUTE_MAX_JSON			8192
#define FLUTE_MAX_REASON		96
#define FLUTE_MAX_SERVICES		256
#define FLUTE_MAX_FLAGS			32

#define FLUTE_TASK_POLL			911001
#define FLUTE_TASK_EXPIRE		911002

#define FLUTE_DEFAULT_REASON	"No reason"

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

enum FluteCvar
{
	CVAR_API_BASE,
	CVAR_SERVER_TOKEN,
	CVAR_SERVER_ID,
	CVAR_POLL_INTERVAL,
	CVAR_HTTP_TIMEOUT,
	CVAR_CONNECT_TIMEOUT,
	CVAR_FAIL_BACKOFF,
	CVAR_QUEUE_ENABLED,
	CVAR_QUEUE_ALLOW_RAW,
	CVAR_QUEUE_ALLOW_PREFIXES,
	CVAR_ACCESS_ENABLED,
	CVAR_ACCESS_CACHE,
	CVAR_DEFAULT_ADMIN_LEVEL,
	CVAR_DELETE_EXPIRED_ACCESS,
	CVAR_COMMS_ENABLED,
	CVAR_COMMS_PERSIST_MIN,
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
	CVAR_COUNT
};
