#if defined _flute_server_included
	#endinput
#endif
#define _flute_server_included

stock FluteResolveServer()
{
	g_serverId = get_pcvar_num(g_cvar[CVAR_SERVER_ID]);
	if (g_serverId > 0)
	{
		FluteMarkReady();
		return;
	}

	FluteApiRequest("GET", "/server", "FluteOnServerResolve");
}

public FluteOnServerResolve(EzHttpRequest:request_id)
{
	if (!FluteHttpOk(request_id, "server resolve"))
	{
		return PLUGIN_HANDLED;
	}

	new body[1024];
	ezhttp_get_data(request_id, body, charsmax(body));

	new JSON:root = json_parse(body);
	if (root == Invalid_JSON)
	{
		FluteLog("server resolve response contains invalid JSON");
		return PLUGIN_HANDLED;
	}

	g_serverId = json_object_get_number(root, "id");
	json_free(root);

	if (g_serverId <= 0)
	{
		FluteLog("server resolve returned invalid id");
		return PLUGIN_HANDLED;
	}

	set_pcvar_num(g_cvar[CVAR_SERVER_ID], g_serverId);
	FluteMarkReady();
	return PLUGIN_HANDLED;
}

stock FluteMarkReady()
{
	g_ready = true;
	FluteLog("connected to Flute CMS with server id %d", g_serverId);

	new ret;
	ExecuteForward(g_forwardReady, ret, g_serverId);

	for (new id = 1; id <= FLUTE_MAX_PLAYERS; id++)
	{
		if (FluteIsValidClient(id))
		{
			FluteRequestAccess(id);
			FluteRequestActiveBlock(id);
		}
	}
}

