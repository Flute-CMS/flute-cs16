#if defined _flute_routing_included
	#endinput
#endif
#define _flute_routing_included

stock bool:FluteIsSpectator(index)
{
	new team = get_user_team(index);
	return bool:(team <= 0 || team == 3);
}

stock bool:FluteSameTeam(left, right)
{
	new leftTeam = get_user_team(left);
	new rightTeam = get_user_team(right);
	return bool:(leftTeam > 0 && leftTeam == rightTeam);
}

stock bool:FluteIsAliveForComms(index)
{
	if (is_user_alive(index))
	{
		return true;
	}

	new grace = get_pcvar_num(g_cvar[CVAR_INFO_GRACE_SECONDS]);
	if (grace <= 0 || g_deadAt[index] <= 0)
	{
		return false;
	}

	return bool:(get_systime() - g_deadAt[index] <= grace);
}

stock bool:FluteAlltalkAllows(receiver, sender)
{
	if (receiver == sender)
	{
		return true;
	}

	new mode = get_cvar_num("sv_alltalk");
	if (mode < 0)
	{
		mode = 0;
	}
	if (mode > 5)
	{
		mode = 5;
	}

	new bool:receiverSpec = FluteIsSpectator(receiver);
	new bool:senderSpec = FluteIsSpectator(sender);
	new bool:receiverAlive = FluteIsAliveForComms(receiver);
	new bool:senderAlive = FluteIsAliveForComms(sender);
	new bool:sameTeam = FluteSameTeam(receiver, sender);

	switch (mode)
	{
		case 1:
		{
			return true;
		}
		case 2:
		{
			return receiverSpec ? senderSpec : (!senderSpec && sameTeam);
		}
		case 3:
		{
			return receiverSpec ? true : (!senderSpec && sameTeam);
		}
		case 4:
		{
			return receiverAlive && !receiverSpec ? (senderAlive && !senderSpec) : true;
		}
		case 5:
		{
			return receiverAlive && !receiverSpec ? (senderAlive && !senderSpec && sameTeam) : true;
		}
	}

	if (receiverSpec)
	{
		return senderSpec;
	}
	if (receiverAlive)
	{
		return senderAlive && !senderSpec && sameTeam;
	}
	return !senderSpec && sameTeam;
}

stock bool:FluteCanReceiveComms(receiver, sender, type, bool:teamOnly)
{
	if (!FluteIsValidClient(receiver) || !FluteIsValidClient(sender))
	{
		return false;
	}

	if (g_personalMuteType[receiver][sender] & type)
	{
		return false;
	}

	if (type && FluteIsBlocked(sender, type))
	{
		return false;
	}

	if (teamOnly && !FluteSameTeam(receiver, sender))
	{
		return false;
	}

	return FluteAlltalkAllows(receiver, sender);
}

stock bool:FluteCanReceiveVoice(receiver, sender, bool:engineListen)
{
	if (!engineListen || !FluteCanReceiveComms(receiver, sender, FluteBlock_Voice, false))
	{
		return false;
	}

	if (FluteIsBlocked(sender, FluteBlock_Voice))
	{
		return false;
	}

	if (get_pcvar_num(g_cvar[CVAR_TEAMVOICE_ENABLED]) > 0 && g_teamVoice[sender])
	{
		if (is_user_alive(receiver) && !FluteSameTeam(receiver, sender))
		{
			return false;
		}
	}

	return true;
}

public FluteOnVoiceSetClientListening(receiver, sender, bool:listen)
{
	if (!FluteIsValidClient(receiver) || !FluteIsValidClient(sender))
	{
		return FMRES_IGNORED;
	}

	new bool:allowed = FluteCanReceiveVoice(receiver, sender, listen);
	engfunc(EngFunc_SetClientListening, receiver, sender, allowed);
	return FMRES_SUPERCEDE;
}

public FluteOnDeathMsg()
{
	new victim = read_data(2);
	if (victim >= 1 && victim <= FLUTE_MAX_PLAYERS)
	{
		g_deadAt[victim] = get_systime();
	}
}
