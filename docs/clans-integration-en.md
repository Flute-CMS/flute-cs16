# Flute CMS CS 1.6 Clans Integration

`flutecms_cs16_clans.amxx` is a separate CS 1.6 AMXX clan plugin. It does not store MySQL state on HLDS; it acts as a thin client for the Flute CMS API.

## Features

- Loads player clan profile on join.
- Clan tag, name, role, and permissions.
- In-game clan top by credits, kills, deaths, and KDR.
- Clan member list.
- Clan chat: `/c message`.
- Clan creation: `/cclan <name>`.
- Clan tag toggle: `/ctag`.
- Clan shop: `/clanshop`, `/clanbuy <health|armor|damage|speed|gravity|silent>`.
- Clan credits from kills and deaths.
- Clan treasury: `/clandonate <amount>`, `/clanwithdraw <amount>`.
- Credit transfer between clans: `/clantransfer <id or tag> <amount>`.
- Clan settings: `/clanset <name|tag|description|status> <value>`.
- Clan health/armor bonuses on player spawn.
- Invite player: `/claninvite <player>`.
- Join request: `/clanjoin <id or tag>`.
- Accept/reject join request: `/clanaccept <player>`, `/clanreject <player>`.
- Kick member: `/clankick <player>`.
- Change role: `/clanrole <player> <role>`.
- Leave clan: `/clanleave`.
- Aggregated damage/kills/deaths for clan rating.
- Public natives for third-party AMXX plugins.

## Install

Copy:

```text
addons/amxmodx/plugins/flutecms_cs16_clans.amxx
addons/amxmodx/configs/plugins/FluteCMS/flutecms_cs16_clans.cfg
addons/amxmodx/data/lang/flutecms_cs16_clans.txt
addons/amxmodx/scripting/include/flutecms_cs16_clans.inc
```

Add to `addons/amxmodx/configs/plugins.ini`:

```text
flutecms_cs16_clans.amxx
```

The clan plugin still uses the legacy clans API (`<site>/api/cs16/clans/...`), not Flute Link, so FluteCS16Connect does not configure it. Set its own values (empty ones fall back only to the deprecated `flute_api_base` / `flute_server_token` cvars, which FluteCS16Connect no longer sets):

```cfg
flute_clans_api_base "https://site.example/api/cs16"
flute_clans_server_token "long-random-token"
```

Common settings:

```cfg
flute_clans_create_enabled "1"
flute_clans_create_cooldown_seconds "86400"
flute_clans_create_ttl_days "30"
flute_clans_credits_per_kill "1"
flute_clans_credits_per_death "-1"
flute_clans_shop_enabled "1"
flute_clans_max_health "150"
flute_clans_max_armor "150"
flute_clans_max_damage_bonus_percent "25"
flute_clans_max_speed_bonus_percent "20"
flute_clans_min_gravity_percent "70"
```

## Permissions

The plugin understands these API permissions:

- `leader`
- `invite`
- `accept`
- `kick`
- `role`

Roles `leader`, `deputy`, and `elder` also grant sensible default permissions. The explicit `permissions` array can add more rights.

## Natives

```pawn
#include <flutecms_cs16_clans>

flute_clans_ready()
flute_clans_get_player_clan_id(id)
flute_clans_get_player_clan_name(id, buffer, charsmax(buffer))
flute_clans_get_player_clan_tag(id, buffer, charsmax(buffer))
flute_clans_get_player_role(id, buffer, charsmax(buffer))
flute_clans_has_permission(id, FluteClanPerm_Invite)
flute_clans_is_tag_active(id)
flute_clans_get_player_credits(id)
flute_clans_get_treasury(id)
flute_clans_get_health_bonus(id)
flute_clans_get_armor_bonus(id)
flute_clans_get_damage_bonus(id)
flute_clans_get_speed_bonus(id)
flute_clans_get_gravity_percent(id)
flute_clans_has_silent_steps(id)
flute_clans_reload_player(id)
```

## API

Full contract: [clans-api-contract.md](clans-api-contract.md).
