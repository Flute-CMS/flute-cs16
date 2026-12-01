#if defined _flute_account_included
	#endinput
#endif
#define _flute_account_included

// In-game account commands (PROTOCOL §7): /link CODE, /login, /balance.

// Common guard for player commands: configured, Steam client, not spamming.
stock bool:FlutePlayerCanCall(id)
{
	if (!FluteConfigured())
	{
		FluteChat(id, "%L", id, "FLUTE_NOT_CONFIGURED");
		return false;
	}
	if (!g_steam[id][0])
	{
		FluteChat(id, "%L", id, "FLUTE_NON_STEAM");
		return false;
	}
	new now = get_systime();
	if (g_nextApiCall[id] > now)
	{
		FluteChat(id, "%L", id, "FLUTE_COOLDOWN");
		return false;
	}
	g_nextApiCall[id] = now + 2;
	return true;
}

stock FluteUserData(ud[FLUTE_UD_SIZE], kind, index)
{
	ud[0] = kind;
	ud[1] = index;
	ud[2] = get_user_userid(index);
	ud[3] = 0;
}

// Returns false when the callback's player is gone or was replaced by someone else in the slot.
stock bool:FluteUserDataPlayer(EzHttpRequest:request, ud[FLUTE_UD_SIZE])
{
	ezhttp_get_user_data(request, ud);
	return FluteIsValidClient(ud[1]) && get_user_userid(ud[1]) == ud[2];
}

stock FluteCmdLink(id, const code[])
{
	if (!code[0])
	{
		FluteChat(id, "%L", id, "FLUTE_LINK_USAGE");
		return;
	}
	if (!FlutePlayerCanCall(id))
	{
		return;
	}

	new name[64], clean[16];
	get_user_name(id, name, charsmax(name));
	// Codes are 8 alphanumerics; drop anything else so a typo cannot inject into the body.
	for (new i = 0, j = 0; code[i] && j < charsmax(clean); i++)
	{
		if (isalnum(code[i]))
		{
			clean[j++] = code[i];
			clean[j] = 0;
		}
	}

	new EzJSON:body = ezjson_init_object();
	FluteSetIdentity(body, "identity", g_idType[id], g_steam[id]);
	FluteSetString(body, "name", name);
	ezjson_object_set_string(body, "code", clean);
	new ud[FLUTE_UD_SIZE];
	FluteUserData(ud, FluteReq_Link, id);
	FluteApiRequest("POST", "/accounts/link", "FluteOnLink", body, ud, sizeof(ud));
	ezjson_free(body);
}

public FluteOnLink(EzHttpRequest:request)
{
	new ud[FLUTE_UD_SIZE], error[64], EzJSON:root, EzJSON:data;
	new bool:alive = FluteUserDataPlayer(request, ud);
	FluteReadResponse(request, root, data, error, charsmax(error));
	new id = ud[1];
	if (alive)
	{
		if (!error[0])
		{
			// Claimed is not linked: the account owner still has to confirm it on the site.
			if (ezjson_object_get_bool(data, "linked") && !ezjson_object_get_bool(data, "pending"))
			{
				new siteName[64];
				ezjson_object_get_string(data, "name", siteName, charsmax(siteName));
				FluteChat(id, "%L", id, "FLUTE_LINK_OK", siteName);
				FluteRequestAccess(id, true);
			}
			else
			{
				new message[192], clean[176];
				ezjson_object_get_string(data, "message", message, charsmax(message));
				FluteCleanText(message, clean, charsmax(clean));
				if (clean[0])
				{
					FluteChat(id, "%s", clean);
				}
				else
				{
					FluteChat(id, "%L", id, "FLUTE_LINK_PENDING");
				}
			}
		}
		else if (equal(error, "link_code_invalid"))
		{
			FluteChat(id, "%L", id, "FLUTE_LINK_INVALID");
		}
		else if (equal(error, "already_linked"))
		{
			FluteChat(id, "%L", id, "FLUTE_ALREADY_LINKED");
		}
		else
		{
			FluteChatApiError(id, error);
		}
	}
	FluteFreeResponse(root, data);
}

stock FluteCmdLogin(id)
{
	if (!FlutePlayerCanCall(id))
	{
		return;
	}
	new EzJSON:body = ezjson_init_object();
	FluteSetIdentity(body, "identity", g_idType[id], g_steam[id]);
	new ud[FLUTE_UD_SIZE];
	FluteUserData(ud, FluteReq_Login, id);
	FluteApiRequest("POST", "/accounts/login-url", "FluteOnLoginUrl", body, ud, sizeof(ud));
	ezjson_free(body);
}

public FluteOnLoginUrl(EzHttpRequest:request)
{
	new ud[FLUTE_UD_SIZE], error[64], EzJSON:root, EzJSON:data;
	new bool:alive = FluteUserDataPlayer(request, ud);
	FluteReadResponse(request, root, data, error, charsmax(error));
	new id = ud[1];
	if (alive)
	{
		if (!error[0])
		{
			new url[512];
			ezjson_object_get_string(data, "url", url, charsmax(url));
			FluteChat(id, "%L", id, "FLUTE_LOGIN_HINT");
			FluteShowUrl(id, url);
		}
		else if (equal(error, "not_linked"))
		{
			FluteChat(id, "%L", id, "FLUTE_NOT_LINKED");
		}
		else
		{
			FluteChatApiError(id, error);
		}
	}
	FluteFreeResponse(root, data);
}

// Chat links are not clickable in CS 1.6: print to chat and console so it can be copied.
stock FluteShowUrl(id, const url[])
{
	if (!url[0])
	{
		return;
	}
	FluteChat(id, "%s", url);
	FluteChat(id, "%L", id, "FLUTE_URL_HINT");
	client_print(id, print_console, "[Flute] %s", url);
}

stock FluteCmdBalance(id)
{
	if (!FlutePlayerCanCall(id))
	{
		return;
	}
	FluteRequestPlayerCard(id, FluteReq_Balance);
}

// Called from FluteOnPlayerCard for FluteReq_Balance.
stock FluteShowBalance(id, EzJSON:data, const error[])
{
	if (error[0])
	{
		FluteChatApiError(id, error);
		return;
	}
	if (!ezjson_object_get_bool(data, "linked"))
	{
		FluteChat(id, "%L", id, "FLUTE_NOT_LINKED");
		return;
	}
	new currency[16], amount[32];
	ezjson_object_get_string(data, "currency", currency, charsmax(currency));
	formatex(amount, charsmax(amount), "%.2f", ezjson_object_get_real(data, "balance"));
	FluteChat(id, "%L", id, "FLUTE_BALANCE", amount, currency);
	// The card is fresh anyway: refresh roles too.
	FluteApplyPlayerCard(id, data);
}

stock FluteChatApiError(id, const error[])
{
	if (equal(error, "too_many_requests"))
	{
		FluteChat(id, "%L", id, "FLUTE_COOLDOWN");
	}
	else if (equal(error, "network") || equal(error, "unsigned_answer") || equal(error, "server_error") || equal(error, "http_", 5))
	{
		FluteChat(id, "%L", id, "FLUTE_SITE_UNREACHABLE");
	}
	else
	{
		FluteChat(id, "%L (%s)", id, "FLUTE_REQUEST_FAILED", error);
	}
}
