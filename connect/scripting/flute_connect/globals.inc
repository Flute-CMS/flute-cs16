#if defined _flute_globals_included
	#endinput
#endif
#define _flute_globals_included

new g_cvar[FluteCvar];

// Link state (sync.inc)
new bool:g_ready;
new bool:g_syncInFlight;
new g_serverId;
new g_lastSyncAt;
new g_nextSyncAt;
new g_failures;
new g_lastError[64];
new g_menuVersion[64];
new bool:g_menuEnabled = true;	// sync "menu_enabled" (absent on older sites = on)
new g_bootTime;

new g_forwardReady;
new g_forwardAccessLoaded;
new g_forwardBlockAction;
new g_forwardCommsChanged;

// Per player
new g_joinedAt[FLUTE_MAX_PLAYERS + 1];
new g_steam[FLUTE_MAX_PLAYERS + 1][FLUTE_MAX_STEAM];	// "STEAM_0:Y:Z" (steam), the authid as is (steam_offline) or ""
new g_idType[FLUTE_MAX_PLAYERS + 1][16];		// FLUTE_ID_STEAM, FLUTE_ID_OFFLINE or ""
new g_fluteUserId[FLUTE_MAX_PLAYERS + 1];
new g_adminLevel[FLUTE_MAX_PLAYERS + 1];
new g_accessLoadedAt[FLUTE_MAX_PLAYERS + 1];
new g_accessFlags[FLUTE_MAX_PLAYERS + 1][FLUTE_MAX_FLAGS];
new g_roleFlags[FLUTE_MAX_PLAYERS + 1];		// AMXX flag bits from site roles
new g_addedFlags[FLUTE_MAX_PLAYERS + 1];	// bits this plugin added (and may remove)
new g_services[FLUTE_MAX_PLAYERS + 1][FLUTE_MAX_SERVICES];

new g_blockId[FLUTE_MAX_PLAYERS + 1];
new g_blockType[FLUTE_MAX_PLAYERS + 1];
new g_blockChannelExpired[FLUTE_MAX_PLAYERS + 1][4];
new g_blockCreated[FLUTE_MAX_PLAYERS + 1];
new g_blockExpired[FLUTE_MAX_PLAYERS + 1];
new g_blockLength[FLUTE_MAX_PLAYERS + 1];
new g_blockAdminId[FLUTE_MAX_PLAYERS + 1];
new g_blockAdminLevel[FLUTE_MAX_PLAYERS + 1];
new g_blockAdminNick[FLUTE_MAX_PLAYERS + 1][32];
new g_blockReason[FLUTE_MAX_PLAYERS + 1][FLUTE_MAX_REASON];
new g_blockRef[FLUTE_MAX_PLAYERS + 1][FLUTE_MAX_REF];	// the site's handle of a block the site issued

new g_personalMuteType[FLUTE_MAX_PLAYERS + 1][FLUTE_MAX_PLAYERS + 1];
new bool:g_teamVoice[FLUTE_MAX_PLAYERS + 1];
new g_deadAt[FLUTE_MAX_PLAYERS + 1];
new Float:g_voiceWindowStarted[FLUTE_MAX_PLAYERS + 1];
new g_voiceStartCount[FLUTE_MAX_PLAYERS + 1];
new g_sorryNextAt[FLUTE_MAX_PLAYERS + 1];

// Menu cache (menu_link.inc)
new EzJSON:g_menuRoot[FLUTE_MAX_PLAYERS + 1] = { EzInvalid_JSON, ... };
new g_menuPage[FLUTE_MAX_PLAYERS + 1][64];
new g_menuConfirmValue[FLUTE_MAX_PLAYERS + 1];
new g_menuPendingOpen[FLUTE_MAX_PLAYERS + 1][64];
new g_nextApiCall[FLUTE_MAX_PLAYERS + 1];

// Group -> AMXX flags mapping (configs/plugins/FluteConnect/flute_groups.ini)
new g_groupName[FLUTE_MAX_GROUPS][32];
new g_groupFlags[FLUTE_MAX_GROUPS];
new g_groupCount;

// Event buffer (events.inc)
new EzJSON:g_events = EzInvalid_JSON;
new bool:g_eventsFlushInFlight;
new g_eventsFlushCount;
new g_runId[16];	// event ids are "<run>-<n>": unique on this server across map changes and restarts
new g_eventSeq;

// Sanction echoes (sanctions.inc)
new Trie:g_echo;
new g_scoreT;
new g_scoreCT;

// Current match (events.inc): a new one on every map start.
new g_matchId[17];
new g_matchStartedAt;
new bool:g_roundLive;	// between the Round_Start log line and the round-end radio line
