#if defined _flute_access_included
	#endinput
#endif
#define _flute_access_included

stock FluteRequestAccess(index)
{
	if (!FluteIsValidClient(index) || get_pcvar_num(g_cvar[CVAR_ACCESS_ENABLED]) <= 0)
	{
		return;
	}

	new now = get_systime();
	if (g_accessLoadedAt[index] > 0 && now - g_accessLoadedAt[index] < get_pcvar_num(g_cvar[CVAR_ACCESS_CACHE]))
	{
		return;
	}

	new name[32], authid[35], ip[64], endpoint[512], qName[96], qAuth[96], qIp[96];
	get_user_name(index, name, charsmax(name));
	FluteGetAuthId(index, authid, charsmax(authid));
	get_user_ip(index, ip, charsmax(ip), 1);
	FluteUrlEncode(name, qName, charsmax(qName));
	FluteUrlEncode(authid, qAuth, charsmax(qAuth));
	FluteUrlEncode(ip, qIp, charsmax(qIp));

	formatex(endpoint, charsmax(endpoint), "/players/access?server_id=%d&steamid=%s&ip=%s&name=%s", g_serverId, qAuth, qIp, qName);
	FluteApiRequest("GET", endpoint, "FluteOnAccessResponse");
}

public FluteOnAccessResponse(EzHttpRequest:request_id)
{
	if (!FluteHttpOk(request_id, "access"))
	{
		return PLUGIN_HANDLED;
	}

	static body[FLUTE_MAX_JSON];
	ezhttp_get_data(request_id, body, charsmax(body));

	new JSON:root = json_parse(body);
	if (root == Invalid_JSON)
	{
		FluteLog("access response contains invalid JSON");
		return PLUGIN_HANDLED;
	}

	new authid[35], flags[FLUTE_MAX_FLAGS], services[FLUTE_MAX_SERVICES];
	json_object_get_string(root, "steamid", authid, charsmax(authid));
	json_object_get_string(root, "flags", flags, charsmax(flags));
	json_object_get_string(root, "services_csv", services, charsmax(services));
	if (!services[0])
	{
		new JSON:servicesArray = json_object_get_value(root, "services");
		if (servicesArray != Invalid_JSON && json_is_array(servicesArray))
		{
			new serviceCount = json_array_get_count(servicesArray);
			for (new i = 0; i < serviceCount; i++)
			{
				new service[48];
				json_array_get_string(servicesArray, i, service, charsmax(service));
				if (service[0])
				{
					format(services, charsmax(services), "%s%s%s", services, services[0] ? "," : "", service);
				}
			}
		}

		if (servicesArray != Invalid_JSON)
		{
			json_free(servicesArray);
		}
	}

	new target = FluteFindPlayer(authid);
	if (!target)
	{
		json_free(root);
		return PLUGIN_HANDLED;
	}

	g_fluteUserId[target] = json_object_get_number(root, "user_id");
	g_adminLevel[target] = json_object_get_number(root, "admin_level");
	g_accessLoadedAt[target] = get_systime();

	if (g_accessFlags[target][0])
	{
		remove_user_flags(target, read_flags(g_accessFlags[target]));
	}

	copy(g_accessFlags[target], charsmax(g_accessFlags[]), flags);

	if (services[0])
	{
		formatex(g_services[target], charsmax(g_services[]), ",%s,", services);
	}
	else
	{
		g_services[target][0] = 0;
	}

	if (flags[0])
	{
		set_user_flags(target, read_flags(flags));
	}

	new ret;
	ExecuteForward(g_forwardAccessLoaded, ret, target, g_fluteUserId[target], g_adminLevel[target], flags, g_services[target]);
	json_free(root);
	return PLUGIN_HANDLED;
}
