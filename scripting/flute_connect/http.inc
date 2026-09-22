#if defined _flute_http_included
	#endinput
#endif
#define _flute_http_included

// Transport (PROTOCOL §1): <flute_url>/api/v1/link/..., Bearer token, {data, meta, errors} envelope,
// optional HMAC signature. Bodies are built as EzJSON and sent with ezhttp_option_set_body_from_json;
// the signature hashes ezjson_serial_to_string() of the same handle — the same serializer call, so
// the hashed bytes are exactly the bytes sent. JSON responses are parsed by easy_http itself
// (ezhttp_parse_json_response): no AMXX string-length limits on either side.

// Millisecond clock: AMXX has none, so the timestamp is get_systime() seconds followed by a per-process
// counter (000..999) that restarts every new second. Strictly increasing within the process; at most
// 999 signed requests per second before it borrows from the next second (still inside the ±60 s skew).
new g_tsSec;
new g_tsMs;

stock FluteNextTimestamp(output[], maxlen)
{
	new now = get_systime();
	if (now > g_tsSec)
	{
		g_tsSec = now;
		g_tsMs = 0;
	}
	else if (++g_tsMs > 999)
	{
		g_tsSec++;
		g_tsMs = 0;
	}
	formatex(output, maxlen, "%d%03d", g_tsSec, g_tsMs);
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
	new scheme = contain(base, "://");
	if (scheme <= 0 || !(equali(base, "http://", 7) || equali(base, "https://", 8)))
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
stock bool:FluteApiRequest(const method[], const route[], const callback[], EzJSON:body, const userData[], userDataLen)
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

	new url[FLUTE_MAX_URL + 256], auth[FLUTE_MAX_TOKEN + 16], agent[64];
	formatex(url, charsmax(url), "%s%s%s", base, FLUTE_API_PREFIX, route);
	formatex(auth, charsmax(auth), "Bearer %s", token);
	formatex(agent, charsmax(agent), "FluteCS16Connect/%s", FLUTE_PLUGIN_VERSION);

	new EzHttpOptions:options = ezhttp_create_options();
	ezhttp_option_set_header(options, "Authorization", auth);
	ezhttp_option_set_header(options, "Accept", "application/json");
	ezhttp_option_set_user_agent(options, agent);
	ezhttp_option_set_timeout(options, get_pcvar_num(g_cvar[CVAR_HTTP_TIMEOUT]));
	ezhttp_option_set_connect_timeout(options, get_pcvar_num(g_cvar[CVAR_CONNECT_TIMEOUT]));
	ezhttp_option_set_user_data(options, userData, userDataLen);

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

	if (get_pcvar_num(g_cvar[CVAR_SIGN]) > 0)
	{
		new ts[24], key[65], bodyHash[65], signature[65], header[80];
		static message[512];
		FluteNextTimestamp(ts, charsmax(ts));
		Sha256HexString(token, key);
		Sha256HexString(serialized, bodyHash);
		formatex(message, charsmax(message), "%s^n%s^n%s%s%s^n%s", ts, method, basePath, FLUTE_API_PREFIX, route, bodyHash);
		HmacSha256HexString(key, message, signature);
		formatex(header, charsmax(header), "sha256=%s", signature);
		ezhttp_option_set_header(options, "X-Flute-Timestamp", ts);
		ezhttp_option_set_header(options, "X-Flute-Signature", header);
	}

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

// Reads a finished request. Returns the HTTP status (0 = network error). root/data must be freed by the
// caller (FluteFreeResponse) — data first, root last. errorCode = errors[0].code, "network",
// "bad_response" or "" on success.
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

// Identity object {"type":"steam","value":"STEAM_0:Y:Z"}.
stock EzJSON:FluteIdentityJson(const steam2[])
{
	new EzJSON:identity = ezjson_init_object();
	ezjson_object_set_string(identity, "type", "steam");
	ezjson_object_set_string(identity, "value", steam2);
	return identity;
}

stock FluteSetIdentity(EzJSON:object, const key[], const steam2[])
{
	new EzJSON:identity = FluteIdentityJson(steam2);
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
