#if defined _flute_http_included
	#endinput
#endif
#define _flute_http_included

// Transport (PROTOCOL §1): <flute_url>/api/v1/link/..., {data, meta, errors} envelope. The token never leaves the
// server: every request names it by its key id, carries a fresh nonce and is signed, every answer must be signed.
// Bodies are built as EzJSON and sent with ezhttp_option_set_body_from_json;
// the signature hashes ezjson_serial_to_string() of the same handle — the same serializer call, so
// the hashed bytes are exactly the bytes sent. JSON responses are parsed by easy_http itself
// (ezhttp_parse_json_response): no AMXX string-length limits on either side. Signed answers are the exception:
// their inner body is hashed in Pawn and parsed here (FluteOpenSignedAnswer).

// Nonce of a request: three random cells drawn once per plugin load plus a counter, so it is never repeated.
// The counter travels in the request's user data (last cell) and the callback rebuilds the nonce from it.
new g_nonceSalt[3];
new g_nonceSeq;

stock FluteNonce(seq, output[], maxlen)
{
	formatex(output, maxlen, "%08x%08x%08x%08x", g_nonceSalt[0], g_nonceSalt[1], g_nonceSalt[2], seq);
}

// Plain http shows the whole exchange to anyone on the way, so it needs flute_allow_http.
stock bool:FluteUrlAllowed(const url[], bool:allowHttp, problem[], maxlen)
{
	problem[0] = 0;
	if (equali(url, "http://", 7))
	{
		if (!allowHttp)
		{
			copy(problem, maxlen, "http:// is refused: use https://, or set flute_allow_http 1 if the site runs on this machine");
		}
	}
	else if (!equali(url, "https://", 8))
	{
		copy(problem, maxlen, "the URL must start with https://");
	}
	if (!problem[0] && (contain(url, "^"") != -1 || contain(url, " ") != -1))
	{
		copy(problem, maxlen, "the URL must not contain quotes or spaces");
	}
	return problem[0] == 0;
}

// Site root without trailing slashes, and the path part of it ("" or "/sub") for the signature.
stock bool:FluteGetBase(base[], maxlen, path[], pathLen)
{
	FluteGetStringCvar(CVAR_URL, base, maxlen);
	new len = strlen(base);
	while (len > 0 && base[len - 1] == '/')
	{
		base[--len] = 0;
	}

	path[0] = 0;
	new problem[128];
	new scheme = contain(base, "://");
	if (scheme <= 0 || !FluteUrlAllowed(base, get_pcvar_num(g_cvar[CVAR_ALLOW_HTTP]) > 0, problem, charsmax(problem)))
	{
		return false;
	}
	new slash = contain(base[scheme + 3], "/");
	if (slash >= 0)
	{
		copy(path, pathLen, base[scheme + 3 + slash]);
	}
	return true;
}

stock bool:FluteConfigured()
{
	new base[FLUTE_MAX_URL], path[128], token[FLUTE_MAX_TOKEN];
	FluteGetStringCvar(CVAR_TOKEN, token, charsmax(token));
	return FluteGetBase(base, charsmax(base), path, charsmax(path)) && token[0] != 0;
}

// route: "/sync", "/menu?identity=...". body: EzInvalid_JSON for none (GET). The body handle is NOT freed.
// userData: small cell array handed back to the callback (kind, player index, userid...).
// forget: easy_http still completes the request after the plugin unloads (and never calls back).
stock bool:FluteApiRequest(const method[], const route[], const callback[], EzJSON:body, const userData[], userDataLen,
	bool:forget = false)
{
	new base[FLUTE_MAX_URL], basePath[128], token[FLUTE_MAX_TOKEN];
	if (!FluteGetBase(base, charsmax(base), basePath, charsmax(basePath)))
	{
		return false;
	}
	FluteGetStringCvar(CVAR_TOKEN, token, charsmax(token));
	if (!token[0])
	{
		return false;
	}

	new url[FLUTE_MAX_URL + 256], agent[64];
	formatex(url, charsmax(url), "%s%s%s", base, FLUTE_API_PREFIX, route);
	formatex(agent, charsmax(agent), "FluteCS16Connect/%s", FLUTE_PLUGIN_VERSION);

	new keyId[33];
	FluteKeyId(token, keyId);
	new EzHttpOptions:options = ezhttp_create_options();
	ezhttp_option_set_header(options, "X-Flute-Key", keyId);
	ezhttp_option_set_header(options, "Accept", "application/json");
	ezhttp_option_set_user_agent(options, agent);
	ezhttp_option_set_timeout(options, get_pcvar_num(g_cvar[CVAR_HTTP_TIMEOUT]));
	ezhttp_option_set_connect_timeout(options, get_pcvar_num(g_cvar[CVAR_CONNECT_TIMEOUT]));
	if (forget)
	{
		ezhttp_option_set_plugin_end_behaviour(options, EZH_FORGET_REQUEST);
	}

	new ud[FLUTE_UD_SIZE];
	for (new i = 0; i < userDataLen && i < FLUTE_UD_SIZE - 1; i++)
	{
		ud[i] = userData[i];
	}
	// Fresh per request: an answer recorded earlier cannot be replayed for this one.
	if (!g_nonceSeq)
	{
		g_nonceSalt[0] = random_num(0, cellmax);
		g_nonceSalt[1] = random_num(0, cellmax);
		g_nonceSalt[2] = get_systime();
	}
	new nonce[33];
	ud[FLUTE_UD_SIZE - 1] = ++g_nonceSeq;
	FluteNonce(g_nonceSeq, nonce, charsmax(nonce));
	ezhttp_option_set_header(options, "X-Flute-Nonce", nonce);
	ezhttp_option_set_user_data(options, ud, sizeof(ud));

	static serialized[FLUTE_MAX_BODY];
	serialized[0] = 0;
	if (body != EzInvalid_JSON)
	{
		if (ezjson_serial_size(body) >= charsmax(serialized))
		{
			FluteLog("request body for %s is too large, not sent", route);
			ezhttp_destroy_options(options);
			return false;
		}
		ezjson_serial_to_string(body, serialized, charsmax(serialized));
		ezhttp_option_set_header(options, "Content-Type", "application/json");
		ezhttp_option_set_body_from_json(options, body);
	}

	new ts[24], key[65], bodyHash[65], signature[65], header[80];
	static target[FLUTE_MAX_URL + 256];
	FluteNextTimestamp(ts, charsmax(ts));
	Sha256HexString(token, key);
	Sha256HexString(serialized, bodyHash);
	formatex(target, charsmax(target), "%s%s%s", basePath, FLUTE_API_PREFIX, route);
	FluteRequestSignature(key, ts, method, target, bodyHash, nonce, signature);
	formatex(header, charsmax(header), "sha256=%s", signature);
	ezhttp_option_set_header(options, "X-Flute-Timestamp", ts);
	ezhttp_option_set_header(options, "X-Flute-Signature", header);

	FluteDebug("%s %s%s", method, FLUTE_API_PREFIX, route);

	if (equal(method, "POST"))
	{
		ezhttp_post(url, callback, options);
	}
	else
	{
		ezhttp_get(url, callback, options);
	}
	return true;
}

// ezjson_parse reads its argument through AMXX's 16 KB string buffer; a longer body goes through a file.
stock EzJSON:FluteParseLong(const text[])
{
	new len = FluteLength(text);
	if (len < 16000)
	{
		return ezjson_parse(text);
	}
	new path[160];
	get_datadir(path, charsmax(path));
	add(path, charsmax(path), "/flute_connect_answer.json");
	new file = fopen(path, "wb");
	if (!file)
	{
		return EzInvalid_JSON;
	}
	fwrite_blocks(file, text, len, BLOCK_CHAR);
	fclose(file);
	new EzJSON:parsed = ezjson_parse(path, true);
	delete_file(path);
	return parsed;
}

// The usual body out of a signed answer once its signature checks out (caller frees), EzInvalid_JSON otherwise.
stock EzJSON:FluteOpenSignedAnswer(EzJSON:outer, status, seq)
{
	static body[FLUTE_MAX_RESPONSE];
	new given[80], want[72], nonce[33], token[FLUTE_MAX_TOKEN], key[65];
	if (outer == EzInvalid_JSON || !ezjson_is_object(outer))
	{
		return EzInvalid_JSON;
	}
	ezjson_object_get_string(outer, "signed", body, charsmax(body));
	ezjson_object_get_string(outer, "signature", given, charsmax(given));
	if (!body[0] || !given[0])
	{
		return EzInvalid_JSON;
	}

	FluteGetStringCvar(CVAR_TOKEN, token, charsmax(token));
	Sha256HexString(token, key);
	FluteNonce(seq, nonce, charsmax(nonce));
	FluteAnswerSignature(key, nonce, status, body, want);
	if (!FluteSameString(given, want))
	{
		if (FluteLength(body) >= charsmax(body))
		{
			FluteLog("signed answer over %d bytes, cannot verify it", charsmax(body));
		}
		return EzInvalid_JSON;
	}
	return FluteParseLong(body);
}

// Reads a finished request. Returns the HTTP status (0 = network error, or an answer that is not the site's).
// root/data must be freed by the caller (FluteFreeResponse) — data first, root last. errorCode = errors[0].code,
// "network", "unsigned_answer", "bad_response" or "" on success.
stock FluteReadResponse(EzHttpRequest:request, &EzJSON:root, &EzJSON:data, errorCode[], maxlen)
{
	root = EzInvalid_JSON;
	data = EzInvalid_JSON;
	errorCode[0] = 0;

	if (ezhttp_get_error_code(request) != EZH_OK)
	{
		new error[128];
		ezhttp_get_error_message(request, error, charsmax(error));
		FluteDebug("network error: %s", error);
		copy(errorCode, maxlen, "network");
		return 0;
	}

	new status = ezhttp_get_http_code(request);
	root = ezhttp_parse_json_response(request);

	new ud[FLUTE_UD_SIZE];
	ezhttp_get_user_data(request, ud);
	new EzJSON:inner = FluteOpenSignedAnswer(root, status, ud[FLUTE_UD_SIZE - 1]);
	if (root != EzInvalid_JSON)
	{
		ezjson_free(root);
	}
	root = inner;
	if (root == EzInvalid_JSON)
	{
		// Whoever wrote this could not prove they are the site: a network failure, nothing in it is read.
		// A bare 401 is how the site answers a key it does not know — it has no key to sign with.
		copy(errorCode, maxlen, status == 401 ? "unauthorized" : "unsigned_answer");
		return status == 401 ? 401 : 0;
	}
	if (root == EzInvalid_JSON || !ezjson_is_object(root))
	{
		if (root != EzInvalid_JSON)
		{
			ezjson_free(root);
		}
		if (status >= 200 && status < 300)
		{
			copy(errorCode, maxlen, "bad_response");
		}
		else
		{
			formatex(errorCode, maxlen, "http_%d", status);
		}
		return status;
	}

	new EzJSON:errors = ezjson_object_get_value(root, "errors");
	if (ezjson_is_array(errors) && ezjson_array_get_count(errors) > 0)
	{
		new EzJSON:first = ezjson_array_get_value(errors, 0);
		if (ezjson_is_object(first))
		{
			ezjson_object_get_string(first, "code", errorCode, maxlen);
		}
		if (first != EzInvalid_JSON)
		{
			ezjson_free(first);
		}
	}
	if (errors != EzInvalid_JSON)
	{
		ezjson_free(errors);
	}

	if (!errorCode[0] && (status < 200 || status >= 300))
	{
		formatex(errorCode, maxlen, "http_%d", status);
	}

	if (!errorCode[0])
	{
		data = ezjson_object_get_value(root, "data");
	}
	return status;
}

stock FluteFreeResponse(&EzJSON:root, &EzJSON:data)
{
	if (data != EzInvalid_JSON)
	{
		ezjson_free(data);
	}
	if (root != EzInvalid_JSON)
	{
		ezjson_free(root);
	}
}

stock FluteRetryAfter(EzHttpRequest:request)
{
	new value[32];
	if (ezhttp_get_headers(request, "Retry-After", value, charsmax(value)) && value[0])
	{
		return str_to_num(value);
	}
	return 0;
}

// Identity object {"type":"steam","value":"STEAM_0:Y:Z"} or {"type":"steam_offline","value":"<authid>"}.
stock EzJSON:FluteIdentityJson(const type[], const value[])
{
	new EzJSON:identity = ezjson_init_object();
	ezjson_object_set_string(identity, "type", type);
	ezjson_object_set_string(identity, "value", value);
	return identity;
}

stock FluteSetIdentity(EzJSON:object, const key[], const type[], const value[])
{
	new EzJSON:identity = FluteIdentityJson(type, value);
	ezjson_object_set_value(object, key, identity);
	ezjson_free(identity);
}

// parson refuses invalid UTF-8 (the value would silently disappear): old CS 1.6 clients send names in
// cp1251 etc. Invalid bytes become '?'.
stock FluteSanitizeUtf8(text[])
{
	for (new i = 0; text[i] != 0; )
	{
		new c = text[i] & 0xFF;
		new need = 0;
		if (c < 0x80) { i++; continue; }
		else if (c >= 0xC2 && c <= 0xDF) need = 1;
		else if (c >= 0xE0 && c <= 0xEF) need = 2;
		else if (c >= 0xF0 && c <= 0xF4) need = 3;
		else { text[i++] = '?'; continue; }

		new ok = 1;
		for (new k = 1; k <= need; k++)
		{
			if ((text[i + k] & 0xC0) != 0x80)
			{
				ok = 0;
				break;
			}
		}
		if (!ok)
		{
			text[i++] = '?';
			continue;
		}
		i += need + 1;
	}
}

stock FluteSetString(EzJSON:object, const key[], const value[])
{
	static clean[512];
	copy(clean, charsmax(clean), value);
	FluteSanitizeUtf8(clean);
	ezjson_object_set_string(object, key, clean);
}
