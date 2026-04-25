#if defined _flute_auth_included
	#endinput
#endif
#define _flute_auth_included

stock FluteNormalizeAuthId(const input[], output[], maxlen)
{
	copy(output, maxlen, input);
	trim(output);
	strtoupper(output);

	if (!output[0])
	{
		return;
	}

	replace_string(output, maxlen, "STEAM_ID_PENDING", "PENDING");
	replace_string(output, maxlen, "STEAM_ID_LAN", "LAN");
	replace_string(output, maxlen, "VALVE_ID_LAN", "LAN");
}

stock FluteGetAuthId(index, output[], maxlen)
{
	new raw[MAX_AUTHID_LENGTH];
	get_user_authid(index, raw, charsmax(raw));
	FluteNormalizeAuthId(raw, output, maxlen);
}

stock bool:FluteAuthEquals(const left[], const right[])
{
	new a[MAX_AUTHID_LENGTH], b[MAX_AUTHID_LENGTH];
	FluteNormalizeAuthId(left, a, charsmax(a));
	FluteNormalizeAuthId(right, b, charsmax(b));
	return bool:equali(a, b);
}

stock bool:FluteIsSteamLikeId(const authid[])
{
	return bool:(containi(authid, "STEAM_") == 0 || containi(authid, "VALVE_") == 0);
}
