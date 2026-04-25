#if defined _flutecms_cs16_clans_included
	#endinput
#endif
#define _flutecms_cs16_clans_included

enum FluteClanPermission
{
	FluteClanPerm_None = 0,
	FluteClanPerm_Invite = 1,
	FluteClanPerm_Accept = 2,
	FluteClanPerm_Kick = 4,
	FluteClanPerm_Role = 8,
	FluteClanPerm_Leader = 16
};

native bool:flute_clans_ready();
native flute_clans_get_player_clan_id(index);
native bool:flute_clans_get_player_clan_name(index, buffer[], maxlen);
native bool:flute_clans_get_player_clan_tag(index, buffer[], maxlen);
native bool:flute_clans_get_player_role(index, buffer[], maxlen);
native bool:flute_clans_has_permission(index, FluteClanPermission:permission);
native bool:flute_clans_is_tag_active(index);
native flute_clans_get_player_credits(index);
native flute_clans_get_treasury(index);
native flute_clans_get_health_bonus(index);
native flute_clans_get_armor_bonus(index);
native flute_clans_get_damage_bonus(index);
native flute_clans_get_speed_bonus(index);
native flute_clans_get_gravity_percent(index);
native bool:flute_clans_has_silent_steps(index);
native bool:flute_clans_reload_player(index);

forward OnFluteClanLoaded(index, clan_id, const clan_name[], const clan_tag[], const role[], permissions);
forward OnFluteClanLeft(index);
