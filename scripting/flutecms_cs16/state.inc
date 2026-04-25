#if defined _flute_state_included
	#endinput
#endif
#define _flute_state_included

new g_cvar[FluteCvar];

new bool:g_ready;
new bool:g_requestInFlight;
new g_serverId;
new g_lastFailureTime;
new g_forwardReady;
new g_forwardAccessLoaded;
new g_forwardBlockAction;
new g_forwardCommsChanged;

new g_joinedAt[FLUTE_MAX_PLAYERS + 1];
new g_fluteUserId[FLUTE_MAX_PLAYERS + 1];
new g_adminLevel[FLUTE_MAX_PLAYERS + 1];
new g_accessLoadedAt[FLUTE_MAX_PLAYERS + 1];
new g_accessFlags[FLUTE_MAX_PLAYERS + 1][FLUTE_MAX_FLAGS];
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

new g_personalMuteType[FLUTE_MAX_PLAYERS + 1][FLUTE_MAX_PLAYERS + 1];
new bool:g_teamVoice[FLUTE_MAX_PLAYERS + 1];
new g_deadAt[FLUTE_MAX_PLAYERS + 1];
new Float:g_voiceWindowStarted[FLUTE_MAX_PLAYERS + 1];
new g_voiceStartCount[FLUTE_MAX_PLAYERS + 1];
new g_sorryNextAt[FLUTE_MAX_PLAYERS + 1];
