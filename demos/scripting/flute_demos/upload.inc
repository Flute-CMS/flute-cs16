#if defined _flute_demos_upload_included
	#endinput
#endif
#define _flute_demos_upload_included

// Upload pipeline — one job at a time: init -> chunk[0..N-1] -> complete (flute-cs2 docs/demos/reference.md, "Upload protocol"), over
// easy_http (libcurl), signed as in link.inc. init/complete are application/x-www-form-urlencoded, built here and streamed with
// ezhttp_option_append_body_binary (the form-field natives stop at AMXX's 16 KiB string buffer); a chunk is a
// raw application/octet-stream body read from the .dem in 16 KiB blocks.
//
// A map change unloads the plugin and cancels the request in flight; the next map's scan resumes the job from
// init (the upload protocol in flute-cs2 docs/demos/reference.md allows a restart; the backend's init is idempotent).

#define TASK_RETRY 9300
#define HTTP_CONNECT_TIMEOUT_MS 30000
#define HTTP_TIMEOUT_MS 120000
#define READ_BLOCK 16384
#define JSON_HEAD 65536

new Array:g_Queue;           // uuids; the front one is the running job
new bool:g_Running;
new g_Stage;
new g_Chunk;
new g_Retries;
new bool:g_Waiting;
new g_Total;
new g_Bytes;
new g_LastChunkLen;
new g_JobStarted;
new g_Serial;                // bumps on every job start/finish; stale callbacks and timers are ignored
new g_Src;
new g_Block[READ_BLOCK];
new g_Encoded[READ_BLOCK * 3];
new g_JsonHead[JSON_HEAD];

UploadInit()
{
	g_Queue = ArrayCreate(24);
}

// ---------------------------------------------------------------------------------------------------------
// Settle: HLTV closes the demo a moment after stoprecording. Queueing earlier would pin total_size to a stale
// value; poll until the size stops changing (cs2-demos).
// ---------------------------------------------------------------------------------------------------------

UploadWhenClosed(const uuid[])
{
	new data[27];
	data[0] = -1;                                  // last size
	data[1] = 0;                                   // stable samples
	data[2] = get_systime() + SETTLE_TIMEOUT_SEC;  // deadline
	copy(data[3], 23, uuid);
	set_task(0.25, "TaskSettle", TASK_SETTLE, data, sizeof(data));
}

public TaskSettle(data[])
{
	new dem[160];
	DemoPath(data[3], ".dem", dem, charsmax(dem));
	new size = file_size(dem);
	data[1] = (size > 0 && size == data[0]) ? data[1] + 1 : 0;
	data[0] = size;
	new bool:timedOut = get_systime() >= data[2];
	if (data[1] < 3 && !timedOut)
	{
		set_task(0.25, "TaskSettle", TASK_SETTLE, data, 27);
		return;
	}
	if (size <= 0)
	{
		log_amx("[Demos] demo file missing or empty after stop: %s", dem);
		return;
	}
	if (timedOut)
	{
		log_amx("[Demos] demo still growing after %ds — uploading %d bytes as-is", SETTLE_TIMEOUT_SEC, size);
	}
	UploadEnqueue(data[3]);
}

// ---------------------------------------------------------------------------------------------------------
// Queue
// ---------------------------------------------------------------------------------------------------------

UploadEnqueue(const uuid[])
{
	if (ArrayFindString(g_Queue, uuid) != -1)
	{
		return;
	}
	new size = ArraySize(g_Queue);
	if (size >= DEMOS_QUEUE_HARD_CAP)
	{
		log_amx("[Demos] upload queue at hard cap (%d) — job uuid=%s queued anyway, demos dir may bloat", DEMOS_QUEUE_HARD_CAP, uuid);
	}
	else if (size >= DEMOS_QUEUE_WARN)
	{
		log_amx("[Demos] upload backlog: %d jobs queued", size + 1);
	}
	ArrayPushString(g_Queue, uuid);
	Pump();
}

Pump()
{
	if (g_Running || ArraySize(g_Queue) == 0)
	{
		return;
	}
	g_Running = true;
	g_JobStarted = get_systime();
	JobStart();
}

JobUuid(uuid[], maxlen)
{
	ArrayGetString(g_Queue, 0, uuid, maxlen);
}

JobFinish(bool:ok)
{
	new uuid[24], dem[160];
	g_Serial++;
	if (g_Src)
	{
		fclose(g_Src);
		g_Src = 0;
	}
	if (ArraySize(g_Queue) > 0)
	{
		JobUuid(uuid, charsmax(uuid));
		if (ok)
		{
			DemoPath(uuid, ".dem", dem, charsmax(dem));
			delete_file(dem); // the .json stays as the historical record
			log_amx("[Demos] upload OK uuid=%s bytes=%d in %ds (chunks=%d)", uuid, g_Bytes, get_systime() - g_JobStarted, g_Chunk);
		}
		ArrayDeleteItem(g_Queue, 0);
	}
	g_Running = false;
	g_Stage = STAGE_INIT;
	g_Chunk = 0;
	g_Retries = 0;
	g_Waiting = false;
	g_Bytes = 0;
	g_Total = 0;
	Pump();
}

// Terminal: the job leaves the queue, the .dem stays on disk for the next scan (next map).
JobFail(const why[])
{
	new uuid[24];
	if (ArraySize(g_Queue) > 0)
	{
		JobUuid(uuid, charsmax(uuid));
	}
	log_amx("[Demos] upload aborted (%s) uuid=%s after %d retries", why, uuid, g_Retries);
	JobFinish(false);
}

JobStart()
{
	new uuid[24], dem[160];
	g_Serial++;
	JobUuid(uuid, charsmax(uuid));
	DemoPath(uuid, ".dem", dem, charsmax(dem));
	g_Total = file_size(dem);
	if (g_Total <= 0)
	{
		JobFail("demo file empty");
		return;
	}
	g_Src = fopen(dem, "rb");
	if (!g_Src)
	{
		JobFail("open demo file");
		return;
	}
	g_Stage = STAGE_INIT;
	g_Retries = 0;
	g_Chunk = 0;
	g_Bytes = 0;
	JobRunStep();
}

JobRunStep()
{
	g_Waiting = false;
	switch (g_Stage)
	{
		case STAGE_INIT: StepInit();
		case STAGE_CHUNK: StepChunk();
		case STAGE_COMPLETE: StepComplete();
	}
}

EzHttpOptions:NewOptions(const contentType[])
{
	new EzHttpOptions:options = ezhttp_create_options();
	new agent[48], serial[1];
	formatex(agent, charsmax(agent), "%s/%s", DEMOS_PLUGIN, DEMOS_VERSION);
	serial[0] = g_Serial;
	ezhttp_option_set_user_agent(options, agent);
	ezhttp_option_set_header(options, "Content-Type", contentType);
	ezhttp_option_set_timeout(options, HTTP_TIMEOUT_MS);
	ezhttp_option_set_connect_timeout(options, HTTP_CONNECT_TIMEOUT_MS);
	ezhttp_option_set_user_data(options, serial, 1);
	return options;
}

// The body goes to easy_http and, byte for byte, to <uuid>.body, which the signature hashes.
BodyOpen(path[], maxlen)
{
	new uuid[24];
	JobUuid(uuid, charsmax(uuid));
	DemoPath(uuid, ".body", path, maxlen);
	return fopen(path, "wb");
}

Send(const query[], EzHttpOptions:options, const bodyPath[])
{
	new url[640];
	formatex(url, charsmax(url), "%s%s", g_Site, query);
	LinkSign(options, query, bodyPath);
	delete_file(bodyPath);
	ezhttp_post(url, "OnHttpDone", options);
}

StepInit()
{
	new uuid[24], path[160], head[96];
	JobUuid(uuid, charsmax(uuid));
	DemoPath(uuid, ".json", path, charsmax(path));
	new json = fopen(path, "rb");
	if (!json)
	{
		JobFail("metadata missing");
		return;
	}
	new bodyPath[160];
	new out = BodyOpen(bodyPath, charsmax(bodyPath));
	if (!out)
	{
		fclose(json);
		JobFail("cannot write the request body file");
		return;
	}
	new EzHttpOptions:options = NewOptions("application/x-www-form-urlencoded");
	formatex(head, charsmax(head), "upload_id=%s&total_size=%d&json_data=", uuid, g_Total);
	ezhttp_option_set_body(options, head);
	fputs(out, head);
	new n, len;
	while ((n = fread_blocks(json, g_Block, READ_BLOCK, BLOCK_CHAR)) > 0)
	{
		len = DemosUrlEncodeBytes(g_Block, n, g_Encoded, sizeof(g_Encoded));
		ezhttp_option_append_body_binary(options, g_Encoded, len);
		fwrite_blocks(out, g_Encoded, len, BLOCK_CHAR);
	}
	fclose(json);
	fclose(out);
	Send("?action=init", options, bodyPath);
}

StepChunk()
{
	// Chunk count comes from total_size announced in init, so complete's total_chunks always matches it.
	if (g_Chunk >= DemosChunkCount(g_Total))
	{
		g_Stage = STAGE_COMPLETE;
		g_Retries = 0;
		StepComplete();
		return;
	}
	// Seek to the chunk we owe: a retry re-reads the same bytes.
	fseek(g_Src, g_Chunk * DEMOS_CHUNK_SIZE, SEEK_SET);
	new bodyPath[160];
	new out = BodyOpen(bodyPath, charsmax(bodyPath));
	if (!out)
	{
		JobFail("cannot write the request body file");
		return;
	}
	new want = DemosChunkLength(g_Total, g_Chunk), got = 0, n;
	new EzHttpOptions:options = NewOptions("application/octet-stream");
	while (got < want)
	{
		n = fread_blocks(g_Src, g_Block, min(READ_BLOCK, want - got), BLOCK_CHAR);
		if (n <= 0)
		{
			break;
		}
		ezhttp_option_append_body_binary(options, g_Block, n);
		fwrite_blocks(out, g_Block, n, BLOCK_CHAR);
		got += n;
	}
	fclose(out);
	if (got != want)
	{
		delete_file(bodyPath);
		ezhttp_destroy_options(options);
		JobFail("short read on demo file");
		return;
	}
	g_LastChunkLen = got;
	new uuid[24], query[96];
	JobUuid(uuid, charsmax(uuid));
	formatex(query, charsmax(query), "?action=chunk&upload_id=%s&chunk=%d", uuid, g_Chunk);
	Send(query, options, bodyPath);
}

StepComplete()
{
	new uuid[24], body[96], bodyPath[160];
	JobUuid(uuid, charsmax(uuid));
	new out = BodyOpen(bodyPath, charsmax(bodyPath));
	if (!out)
	{
		JobFail("cannot write the request body file");
		return;
	}
	new EzHttpOptions:options = NewOptions("application/x-www-form-urlencoded");
	formatex(body, charsmax(body), "upload_id=%s&total_chunks=%d", uuid, g_Chunk);
	ezhttp_option_set_body(options, body);
	fputs(out, body);
	fclose(out);
	Send("?action=complete", options, bodyPath);
}

public OnHttpDone(EzHttpRequest:request)
{
	new serial[1];
	ezhttp_get_user_data(request, serial);
	if (serial[0] != g_Serial || !g_Running)
	{
		return; // a finished/restarted job's late answer
	}
	new status = LinkVerifiedStatus(request);
	if (!DemosIsSuccessStatus(status))
	{
		// 4xx is terminal (auth/protocol error), network errors and 5xx retry with backoff.
		if (DemosIsTransientStatus(status))
		{
			ScheduleRetry(DEMOS_STAGE_NAMES[g_Stage], status);
		}
		else
		{
			new why[64];
			formatex(why, charsmax(why), "%s http=%d (terminal)", DEMOS_STAGE_NAMES[g_Stage], status);
			JobFail(why);
		}
		return;
	}

	switch (g_Stage)
	{
		case STAGE_INIT:
		{
			g_Stage = STAGE_CHUNK;
			g_Retries = 0;
			StepChunk();
		}
		case STAGE_CHUNK:
		{
			g_Bytes += g_LastChunkLen;
			g_Chunk++;
			g_Retries = 0;
			StepChunk();
		}
		case STAGE_COMPLETE:
		{
			g_Stage = STAGE_DONE;
			JobFinish(true);
		}
	}
}

ScheduleRetry(const why[], status)
{
	new uuid[24];
	JobUuid(uuid, charsmax(uuid));
	new delay = DemosOnTransientFailure(g_Stage, g_Chunk, g_Retries);
	if (g_Stage == STAGE_INIT)
	{
		g_Bytes = 0;
	}
	if (delay == DEMOS_RETRY_PARK_SEC)
	{
		log_amx("[Demos] upload still failing; parking for %ds (%s, http=%d) uuid=%s stage=%s", delay, why, status, uuid, DEMOS_STAGE_NAMES[g_Stage]);
	}
	else
	{
		log_amx("[Demos] upload retry %d/%d in %ds (%s, http=%d) uuid=%s stage=%s", g_Retries, DEMOS_MAX_RETRIES, delay, why, status, uuid, DEMOS_STAGE_NAMES[g_Stage]);
	}
	g_Waiting = true;
	new data[1];
	data[0] = g_Serial;
	set_task(float(delay), "TaskRetry", TASK_RETRY, data, 1);
}

public TaskRetry(data[])
{
	if (data[0] == g_Serial && g_Running && g_Waiting)
	{
		JobRunStep();
	}
}

// ---------------------------------------------------------------------------------------------------------
// Crash recovery
// ---------------------------------------------------------------------------------------------------------

// First JSON_HEAD bytes of <uuid>.json: the header (end_time) and the start of voice.participants come before
// the rounds, so that is enough for both checks. ponytail: head only; a JSON with a >64 KiB header is not ours.
bool:ReadJsonHead(const path[])
{
	g_JsonHead[0] = 0;
	new file = fopen(path, "rb");
	if (!file)
	{
		return false;
	}
	new n = fread_blocks(file, g_JsonHead, JSON_HEAD - 1, BLOCK_CHAR);
	fclose(file);
	g_JsonHead[n > 0 ? n : 0] = 0;
	return true;
}

// Pass 0: HLTV-named files "<uuid>-<date>-<map>.dem". A crash left one behind when the metadata has no
// end_time (the plugin never reached stop): give it the canonical name. Anything else is a stray (HLTV kept
// recording after a stop it never received) and is deleted.
// Pass 1: canonical "<uuid>.dem" + "<uuid>.json" pairs, the same rules as cs2-demos ScanPending.
UploadScanPending()
{
	new resumed = 0, dropped = 0;
	for (new pass = 0; pass < 2; pass++)
	{
		new name[128], uuid[24], dem[160], json[160], raw[160];
		new dir = open_dir(g_Dir, name, charsmax(name));
		if (!dir)
		{
			return;
		}
		do
		{
			if (pass == 0)
			{
				if (!DemosParseHltvFile(name, uuid, charsmax(uuid)) || (g_Recording && equal(uuid, g_Uuid)))
				{
					continue;
				}
				formatex(raw, charsmax(raw), "%s/%s", g_Dir, name);
				DemoPath(uuid, ".dem", dem, charsmax(dem));
				DemoPath(uuid, ".json", json, charsmax(json));
				if (!file_exists(dem) && ReadJsonHead(json) && DemosJsonFindKey(g_JsonHead, "end_time") < 0 && rename_file(raw, dem, 1))
				{
					continue;
				}
				delete_file(raw);
				dropped++;
				continue;
			}

			if (!DemosParseUuidFile(name, ".dem", uuid, charsmax(uuid)) || (g_Recording && equal(uuid, g_Uuid)) || ArrayFindString(g_Queue, uuid) != -1)
			{
				continue;
			}
			DemoPath(uuid, ".dem", dem, charsmax(dem));
			DemoPath(uuid, ".json", json, charsmax(json));
			DemoPath(uuid, ".rounds", raw, charsmax(raw));
			delete_file(raw); // crash leftover; the .json snapshot already holds the finished rounds

			// .dem without .json: dropped as empty, or cut before the first snapshot. Nothing to resume with.
			if (!ReadJsonHead(json))
			{
				delete_file(dem);
				dropped++;
				continue;
			}
			if (!DemosJsonHasParticipants(g_JsonHead))
			{
				delete_file(dem);
				delete_file(json);
				dropped++;
				continue;
			}
			if (g_Site[0])
			{
				UploadEnqueue(uuid);
				resumed++;
			}
		}
		while (next_file(dir, name, charsmax(name)));
		close_dir(dir);
	}
	if (resumed > 0)
	{
		log_amx("[Demos] resumed %d pending upload(s)", resumed);
	}
	if (dropped > 0)
	{
		log_amx("[Demos] removed %d orphaned demo file(s) with no metadata or no players", dropped);
	}
}

UploadPrintStatus()
{
	new uuid[24], address[64];
	get_pcvar_string(g_cvHltvAddress, address, charsmax(address));
	new size = ArraySize(g_Queue);
	server_print("[Demos] queue=%d running=%d hltv=%s hltv_connected=%d voice_capture=%d url=%s",
		size, g_Running, address, HltvFindClient() > 0, get_pcvar_num(g_cvVoice), g_Site[0] ? g_Site : "(disabled)");
	for (new i = 0; i < size; i++)
	{
		ArrayGetString(g_Queue, i, uuid, charsmax(uuid));
		if (i == 0 && g_Running)
		{
			server_print("  uuid=%s stage=%s chunk=%d retries=%d waiting=%d bytes=%d/%d",
				uuid, DEMOS_STAGE_NAMES[g_Stage], g_Chunk, g_Retries, g_Waiting, g_Bytes, g_Total);
		}
		else
		{
			server_print("  uuid=%s stage=init chunk=0 retries=0 waiting=0 bytes=0/0", uuid);
		}
	}
	if (g_Recording)
	{
		server_print("  recording uuid=%s map=%s rounds=%d participants=%d", g_Uuid, g_Map, g_RoundsWritten, ArraySize(g_Participants));
	}
}
