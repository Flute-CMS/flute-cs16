#if defined _flute_state_included
	#endinput
#endif
#define _flute_state_included

// Everything that must survive a map change, plugin reload or crash lives in one JSON file
// (addons/amxmodx/data/flute_connect_state.json):
//   done     {"<command id>": finished_at}      ids executed in the last 24 h (PROTOCOL §4.1 dedupe)
//   pending  [{"cmd": {...}, "due": ts}]         received commands waiting for their `delay`
//   acks     [{"id","claim_token","status",...}] acks not yet delivered to the site
//   deferred [{"steam","cmd","until"}]           local copies of commands for offline players
//   comms    {"STEAM_0:Y:Z": {...}}              local gags/mutes (applied on join)
//   grants   [{"steam","group","until"}]         native group grants (flags re-applied on join)
// ponytail: whole-file rewrite (coalesced to once per frame) — fine for thousands of entries.

#define FLUTE_MAX_ACKS		1000
#define FLUTE_MAX_DONE		5000
#define FLUTE_MAX_PENDING	300
#define FLUTE_MAX_DEFERRED	500

new EzJSON:g_state = EzInvalid_JSON;
new EzJSON:g_stDone = EzInvalid_JSON;
new EzJSON:g_stPending = EzInvalid_JSON;
new EzJSON:g_stAcks = EzInvalid_JSON;
new EzJSON:g_stDeferred = EzInvalid_JSON;
new EzJSON:g_stComms = EzInvalid_JSON;
new EzJSON:g_stGrants = EzInvalid_JSON;
new g_statePath[128];

stock FluteStateLoad()
{
	new dataDir[96];
	get_datadir(dataDir, charsmax(dataDir));
	formatex(g_statePath, charsmax(g_statePath), "%s/flute_connect_state.json", dataDir);

	if (file_exists(g_statePath))
	{
		g_state = ezjson_parse(g_statePath, true);
		if (g_state == EzInvalid_JSON || !ezjson_is_object(g_state))
		{
			// A corrupt file must not stop the plugin; keep it aside for a human.
			new aside[140];
			formatex(aside, charsmax(aside), "%s.corrupt", g_statePath);
			rename_file(g_statePath, aside, 1);
			FluteLog("state file was unreadable, moved to %s", aside);
			if (g_state != EzInvalid_JSON)
			{
				ezjson_free(g_state);
			}
			g_state = EzInvalid_JSON;
		}
	}
	if (g_state == EzInvalid_JSON)
	{
		g_state = ezjson_init_object();
	}

	g_stDone = FluteStateChild("done", false);
	g_stPending = FluteStateChild("pending", true);
	g_stAcks = FluteStateChild("acks", true);
	g_stDeferred = FluteStateChild("deferred", true);
	g_stComms = FluteStateChild("comms", false);
	g_stGrants = FluteStateChild("grants", true);
}

stock EzJSON:FluteStateChild(const key[], bool:array)
{
	new EzJSON:child = ezjson_object_get_value(g_state, key);
	if (child != EzInvalid_JSON && (array ? ezjson_is_array(child) : ezjson_is_object(child)))
	{
		return child;
	}
	if (child != EzInvalid_JSON)
	{
		ezjson_free(child);
	}
	new EzJSON:fresh = array ? ezjson_init_array() : ezjson_init_object();
	ezjson_object_set_value(g_state, key, fresh);
	ezjson_free(fresh);
	return ezjson_object_get_value(g_state, key);
}

stock FluteStateDirty()
{
	if (!task_exists(FLUTE_TASK_SAVE))
	{
		set_task(0.1, "FluteStateFlush", FLUTE_TASK_SAVE);
	}
}

public FluteStateFlush()
{
	if (g_state == EzInvalid_JSON)
	{
		return;
	}
	new tmp[140];
	formatex(tmp, charsmax(tmp), "%s.tmp", g_statePath);
	if (!ezjson_serial_to_file(g_state, tmp))
	{
		FluteLog("could not write %s", tmp);
		return;
	}
	if (!rename_file(tmp, g_statePath, 1))
	{
		// Windows: rename does not overwrite.
		delete_file(g_statePath);
		rename_file(tmp, g_statePath, 1);
	}
}

stock FluteStateClose()
{
	if (task_exists(FLUTE_TASK_SAVE))
	{
		remove_task(FLUTE_TASK_SAVE);
		FluteStateFlush();
	}
	if (g_state == EzInvalid_JSON)
	{
		return;
	}
	ezjson_free(g_stDone);
	ezjson_free(g_stPending);
	ezjson_free(g_stAcks);
	ezjson_free(g_stDeferred);
	ezjson_free(g_stComms);
	ezjson_free(g_stGrants);
	ezjson_free(g_state);
}

// --- done ids ---

stock bool:FluteStateIsDone(id)
{
	new key[16];
	num_to_str(id, key, charsmax(key));
	return ezjson_object_has_value(g_stDone, key);
}

stock FluteStateMarkDone(id)
{
	new key[16];
	num_to_str(id, key, charsmax(key));
	ezjson_object_set_number(g_stDone, key, get_systime());
	if (ezjson_object_get_count(g_stDone) > FLUTE_MAX_DONE)
	{
		FluteStatePruneDone(true);
	}
	FluteStateDirty();
}

// Drops ids older than 24 h, then the oldest entries above the cap (insertion order is kept).
stock FluteStatePruneDone(bool:force = false)
{
	new now = get_systime(), key[16], bool:changed;
	for (new i = ezjson_object_get_count(g_stDone) - 1; i >= 0; i--)
	{
		new EzJSON:value = ezjson_object_get_value_at(g_stDone, i);
		new at = ezjson_get_number(value);
		ezjson_free(value);
		if (now - at > FLUTE_DEDUPE_SECONDS)
		{
			ezjson_object_get_name(g_stDone, i, key, charsmax(key));
			ezjson_object_remove(g_stDone, key);
			changed = true;
		}
	}
	while (force && ezjson_object_get_count(g_stDone) > FLUTE_MAX_DONE)
	{
		ezjson_object_get_name(g_stDone, 0, key, charsmax(key));
		ezjson_object_remove(g_stDone, key);
		changed = true;
	}
	if (changed)
	{
		FluteStateDirty();
	}
}

// --- acks ---

stock FluteStateAddAck(id, const claim[], const status[], const reason[] = "", retryIn = 0)
{
	new EzJSON:ack = ezjson_init_object();
	ezjson_object_set_number(ack, "id", id);
	ezjson_object_set_string(ack, "claim_token", claim);
	ezjson_object_set_string(ack, "status", status);
	if (reason[0])
	{
		ezjson_object_set_string(ack, "reason", reason);
	}
	if (retryIn > 0)
	{
		ezjson_object_set_number(ack, "retry_in", retryIn);
	}
	ezjson_array_append_value(g_stAcks, ack);
	ezjson_free(ack);

	while (ezjson_array_get_count(g_stAcks) > FLUTE_MAX_ACKS)
	{
		ezjson_array_remove(g_stAcks, 0);
	}
	FluteStateDirty();
}

// Copies the first `max` acks into a new array (caller frees). Returns how many.
stock EzJSON:FluteStateTakeAcks(max, &count)
{
	new EzJSON:out = ezjson_init_array();
	count = min(max, ezjson_array_get_count(g_stAcks));
	for (new i = 0; i < count; i++)
	{
		new EzJSON:ack = ezjson_array_get_value(g_stAcks, i);
		ezjson_array_append_value(out, ack);
		ezjson_free(ack);
	}
	return out;
}

stock FluteStateDropFirst(EzJSON:array, count)
{
	for (new i = 0; i < count && ezjson_array_get_count(array) > 0; i++)
	{
		ezjson_array_remove(array, 0);
	}
	FluteStateDirty();
}

// --- helpers for [{..., key: value}] arrays ---

stock FluteArrayFindNumber(EzJSON:array, const path[], value)
{
	for (new i = 0, n = ezjson_array_get_count(array); i < n; i++)
	{
		new EzJSON:item = ezjson_array_get_value(array, i);
		new found = ezjson_object_get_number(item, path, true);
		ezjson_free(item);
		if (found == value)
		{
			return i;
		}
	}
	return -1;
}
