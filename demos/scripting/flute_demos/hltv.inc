#if defined _flute_demos_hltv_included
	#endinput
#endif
#define _flute_demos_hltv_included

// HLTV proxy remote console: "challenge rcon" -> "challenge rcon <n>", then "rcon <n> "<adminpassword>" <cmd>"
// (verified against Valve HLTV 3378; ReHLDS HLTV Proxy::ProcessConnectionlessMessage is the same). The proxy
// answers with the command's console output, or nothing when the command printed nothing.
//
// ponytail: synchronous on purpose (socket_is_readable blocks) — HLTV normally runs on the same host and
// answers in well under a millisecond; a dead proxy costs at most 2 x 250 ms per call, a few calls per map.

#define HLTV_TIMEOUT_US 250000

stock bool:HltvRcon(const address[], const password[], const command[], response[], maxlen)
{
	response[0] = 0;
	new host[64], port = 27020;
	if (!password[0])
	{
		log_amx("[Demos] demos_hltv_password is empty — set it to the HLTV adminpassword");
		return false;
	}
	new colon = contain(address, ":");
	if (colon > 0)
	{
		port = str_to_num(address[colon + 1]);
		copy(host, colon, address);
	}
	else
	{
		copy(host, charsmax(host), address);
	}

	new error;
	new sock = socket_open(host, port, SOCKET_UDP, error);
	if (sock <= 0)
	{
		log_amx("[Demos] HLTV rcon: cannot open UDP socket to %s (error %d)", address, error);
		return false;
	}

	new packet[512], reply[512], challenge[16], len, got;
	len = DemosOobPacket("challenge rcon^n", packet, charsmax(packet));
	socket_send2(sock, packet, len);
	if (!socket_is_readable(sock, HLTV_TIMEOUT_US))
	{
		socket_close(sock);
		log_amx("[Demos] HLTV at %s does not answer (is it running, is the port right?)", address);
		return false;
	}
	got = socket_recv(sock, reply, charsmax(reply));
	if (!DemosParseRconChallenge(reply, got, challenge, charsmax(challenge)))
	{
		socket_close(sock);
		log_amx("[Demos] HLTV at %s sent an unexpected challenge reply", address);
		return false;
	}

	new text[384];
	formatex(text, charsmax(text), "rcon %s ^"%s^" %s", challenge, password, command);
	len = DemosOobPacket(text, packet, charsmax(packet));
	socket_send2(sock, packet, len);
	if (socket_is_readable(sock, HLTV_TIMEOUT_US))
	{
		got = socket_recv(sock, reply, charsmax(reply));
		// "\xFF\xFF\xFF\xFFl" + one uninitialised byte + output: HLTV's ExecuteRcon redirects into outputbuf + 1
		// and sends outputbuf from 0. When that stray byte happens to be 0 the reply is empty — callers
		// must not read an empty reply as failure on its own.
		new pos = 0;
		for (new i = 6; i < got && reply[i] != 0 && pos < maxlen; i++)
		{
			response[pos++] = reply[i];
		}
		response[pos] = 0;
	}
	socket_close(sock);
	return true;
}

#if !defined DEMOS_SELFTEST
// HltvRcon with the demos_hltv_address / demos_hltv_password cvars.
stock bool:HltvCommandReply(const command[], response[], maxlen)
{
	new address[64], password[64];
	get_pcvar_string(g_cvHltvAddress, address, charsmax(address));
	get_pcvar_string(g_cvHltvPassword, password, charsmax(password));
	return HltvRcon(address, password, command, response, maxlen);
}

stock bool:HltvCommand(const command[])
{
	new response[256];
	return HltvCommandReply(command, response, charsmax(response));
}

stock HltvFindClient()
{
	new players[32], count;
	get_players(players, count);
	for (new i = 0; i < count; i++)
	{
		if (is_user_hltv(players[i]))
		{
			return players[i];
		}
	}
	return 0;
}
#endif
