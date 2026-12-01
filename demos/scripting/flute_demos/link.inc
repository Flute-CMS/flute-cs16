#if defined _flute_demos_link_included
	#endinput
#endif
#define _flute_demos_link_included

// The demo routes sit behind the same guard as GameLink: the token never leaves the server. Every request
// carries the key id, a timestamp, a fresh nonce and a signature over the exact body bytes; every answer is
// {"signed", "signature"} and is trusted only once the signature checks out.

#define ANSWER_MAX 4096

new g_Key[65];		// K = sha256(token), the signing key
new g_KeyId[33];
new g_Nonce[33];	// of the request in flight; uploads run one at a time

stock LinkInit(const token[])
{
	Sha256HexString(token, g_Key);
	FluteKeyId(token, g_KeyId);
}

// bodyPath holds exactly the bytes the request sends; hash_file keeps a 2 MiB chunk off the Pawn SHA-256.
stock LinkSign(EzHttpOptions:options, const query[], const bodyPath[])
{
	new bodyHash[65], ts[24], target[640], signature[65], header[80];
	hash_file(bodyPath, Hash_Sha256, bodyHash, charsmax(bodyHash));
	FluteNextTimestamp(ts, charsmax(ts));
	formatex(g_Nonce, charsmax(g_Nonce), "%08x%08x%08x%08x", random_num(0, cellmax), random_num(0, cellmax), random_num(0, cellmax), get_systime());
	DemosRequestTarget(g_Site, query, target, charsmax(target));
	FluteRequestSignature(g_Key, ts, "POST", target, bodyHash, g_Nonce, signature);
	formatex(header, charsmax(header), "sha256=%s", signature);
	ezhttp_option_set_header(options, "X-Flute-Key", g_KeyId);
	ezhttp_option_set_header(options, "X-Flute-Timestamp", ts);
	ezhttp_option_set_header(options, "X-Flute-Nonce", g_Nonce);
	ezhttp_option_set_header(options, "X-Flute-Signature", header);
}

new g_Signed[ANSWER_MAX];	// inner body of the last answer LinkAnswerValid saw

stock bool:LinkAnswerValid(EzJSON:outer, const key[], const nonce[], status)
{
	static signed[ANSWER_MAX];
	new given[80], want[72];
	if (outer == EzInvalid_JSON || !ezjson_is_object(outer))
	{
		return false;
	}
	ezjson_object_get_string(outer, "signed", signed, charsmax(signed));
	ezjson_object_get_string(outer, "signature", given, charsmax(given));
	if (!signed[0] || !given[0])
	{
		return false;
	}
	FluteAnswerSignature(key, nonce, status, signed, want);
	copy(g_Signed, charsmax(g_Signed), signed);
	return FluteSameString(given, want);
}

// HTTP status of a finished request, 0 when the answer is not provably the site's (handled like a network
// failure). A plain 401 stays 401: that is how the site answers a key it does not know.
stock LinkVerifiedStatus(EzHttpRequest:request)
{
	if (ezhttp_get_error_code(request) != EZH_OK)
	{
		return 0;
	}
	new status = ezhttp_get_http_code(request);
	new EzJSON:outer = ezhttp_parse_json_response(request);
	new bool:valid = LinkAnswerValid(outer, g_Key, g_Nonce, status);
	if (outer != EzInvalid_JSON)
	{
		ezjson_free(outer);
	}
	if (valid)
	{
		return LinkInnerStatus(status);
	}
	if (status == 401)
	{
		log_amx("[Demos] the site does not know demos_token (unauthorized): use this server's GameLink token");
		return 401;
	}
	log_amx("[Demos] answer not signed by the site (http=%d) — something sits between it and this server; retrying", status);
	return 0;
}

// The signed body: {"ok":true} on success, an error envelope otherwise. A 2xx without ok is not a success.
stock LinkInnerStatus(status)
{
	new EzJSON:inner = ezjson_parse(g_Signed);
	new bool:ok = inner != EzInvalid_JSON && ezjson_is_object(inner) && ezjson_object_has_value(inner, "ok") && ezjson_object_get_bool(inner, "ok");
	if (inner != EzInvalid_JSON)
	{
		ezjson_free(inner);
	}
	if (DemosIsSuccessStatus(status) && !ok)
	{
		log_amx("[Demos] the site answered %d without ok; retrying", status);
		return 0;
	}
	if (!DemosIsSuccessStatus(status))
	{
		log_amx("[Demos] the site refused the upload step (http=%d): %.200s", status, g_Signed);
	}
	return status;
}
