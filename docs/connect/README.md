# FluteCS16Connect

[Русская версия](README.ru.md)

AMX Mod X plugin for Counter-Strike 1.6 that connects a game server to a Flute CMS site through GameLink
(GameLink protocol v1). The server calls the site over HTTPS; no ports need to be opened.

Features:

- sync with the site (`POST /api/v1/link/sync`): online state, map, players (SteamID, ping, frags, groups),
  command delivery and acknowledgements, game events;
- site commands: console (`raw`) and actions: kick, chat and HUD messages, gag/mute, ban/unban, groups (AMXX
  flags or your VIP/admin plugin), currency (via a command template), admin reload;
- delivery guarantees: re-deliveries never run twice (24 h), `delay`, `expires_at`, commands for offline players
  run when they join;
- in game: `/link CODE` (account linking), `/login` (one-time sign-in link), `/balance`, `/menu` (`/flute`) and
  `/settings` open the site menu (shop, profile, settings); all also with `!`;
- site roles → AMXX flags (`flute_groups.ini`);
- local chat/voice block engine (gag/mute, `/gag`, `/mute`, `/sorry`, `amx_gagmenu`, personal mute,
  `sv_alltalk` 0..5 routing, `+teamvoice`, voice spam guard), natives/forwards for other plugins;
- player stats: shots, hits, damage, bombs, hostages, teamkills and suicides as `player.stats`, first blood as a
  tag of `player.death`;
- player reports: `/report` (also `!report`, `flute_report` in the console) sends `chat.report` to the site with the
  match, round, score and the reported player's last chat lines;
- the current match (id, map, round, team scores) in every sync, and a `flute_get_match_id` native for other plugins;
- sanctions from the server: a gag/mute an admin issued or lifted in game, and Fresh Bans / Lite Bans bans, are
  reported to the site;
- the token never goes on the wire: requests carry its key id and an HMAC-SHA256 signature, answers are verified.

## Requirements

- AMX Mod X 1.9 or 1.10.
- [AmxxEasyHttp](https://github.com/Next21Team/AmxxEasyHttp) module (`easy_http`) 1.4.0+ for HTTP and JSON.
- Stock `engine`, `fakemeta`, `cstrike` modules; `hamsandwich` (stock, optional) for shots, hits and damage.
- Voice backend: enable **one** binary:
  - `flute_cs16_connect.amxx`: plain engine;
  - `flute_cs16_connect_revoice.amxx`: ReHLDS + ReAPI + Revoice (`reapi_vtc`);
  - `flute_cs16_connect_vtc.amxx`: VoiceTranscoder (VTC_Api).
- Non-Steam clients (ReUnion / dproto) are reported as unverified `steam_offline`, see "Non-Steam players".
  `STEAM_ID_LAN`, `STEAM_ID_PENDING`, HLTV and bots are never reported.

## Installation

1. Copy `addons/` from the release archive to the server:

   ```text
   addons/amxmodx/plugins/flute_cs16_connect.amxx            (or _revoice / _vtc)
   addons/amxmodx/configs/plugins/FluteConnect/flute_connect.cfg
   addons/amxmodx/configs/plugins/FluteConnect/flute_groups.ini
   addons/amxmodx/data/lang/flute_cs16_connect.txt
   addons/amxmodx/scripting/include/flutecms_cs16_*.inc      (for plugin developers)
   ```

2. Add one line to `addons/amxmodx/configs/plugins.ini`: `flute_cs16_connect.amxx` (or the `_revoice` / `_vtc`
   build). `easy_http` must be enabled in `modules.ini`.
3. On the site: Admin → Servers → server → **GameLink** → copy the token (`flute_srv_…`).
4. In the server console:

   ```text
   flute_setup https://your-site.com flute_srv_your_token
   ```

   It sets `flute_url`/`flute_token`, rewrites `flute_connect.cfg` and syncs right away. Check with `flute_status`.

GameLink setup on the server page in the Flute admin (Servers → server → Plugins):

![GameLink setup in the Flute admin](../images/connect-en.webp)

Players link their game account in their profile: Settings → Linked accounts → Get code.

![Linking a game account in the profile](../images/profile-link-en.gif)

## Configuration (`configs/plugins/FluteConnect/flute_connect.cfg`)

| cvar | default | meaning |
|---|---|---|
| `flute_url` | `""` | site root, e.g. `https://example.com` (no `/api`); a sub-directory is fine |
| `flute_token` | `""` | server token `flute_srv_…`; keep it secret, never logged |
| `flute_allow_http` | `0` | `1` = allow an `http://` `flute_url` (only for a site on this machine) |
| `flute_sync_min` / `flute_sync_max` | `3` / `120` | clamp for the site's `next_sync` and for the error back-off, seconds |
| `flute_http_timeout_ms` / `flute_connect_timeout_ms` | `8000` / `3000` | HTTP timeouts |
| `flute_allow_raw` | `0` | run console commands from the site |
| `flute_command_blacklist` | `sv_password,quit,exit,restart,_restart,killserver,writeid,writeip,writecfg,log,logaddress,sv_upload` (`changelevel` allowed) | forbidden prefixes of the first word (comma-separated, case-insensitive, a quoted word too) on top of the built-in list: `rcon*` (incl. `rcon_password`), `exec*`, `alias`, `bind`, `sv_cheats`, `meta`, `amxx`, `amx_rcon`, `amx_cvar`, `amx_cfg`, `amx_exec*`, `amx_pause*`, `localinfo`, `motd*`, `servercfgfile`, `lservercfgfile`, `mapchangecfgfile`, `flute_*`; `;`, line breaks, control and non-ASCII characters are always refused |
| `flute_events` | `player.join,player.quit,player.death,round.end,map.start` | events sent to the site |
| `flute_access_enabled` | `1` | load site roles on join and grant flags from `flute_groups.ini` |
| `flute_group_forbidden_flags` | `lh` | AMXX flags the site never grants, neither by `group.add` nor by roles (`l` = rcon, `h` = `amx_cfg`); `group.add` with such a group is `failed invalid_args` with a log line; empty = allow. Flags from `users.ini` are untouched |
| `flute_group_forbidden_names` | `root,rcon,owner,superadmin` | group names (also after `vip:` / `admin:`) `group.add` refuses; empty = allow |
| `flute_access_cache_seconds` | `300` | how long a player's roles are cached |
| `flute_default_admin_level` | `0` | admin level of blocks issued by the site/console |
| `flute_ban_cmd` | `amx_ban #{userid} {minutes} '{reason}'` | `ban.apply` for an online player |
| `flute_ban_offline_cmd` | `amx_addban '{steam2}' {minutes} '{reason}'` | `ban.apply` for an offline player |
| `flute_unban_cmd` | `amx_unban '{steam2}'` | `ban.lift` |
| `flute_group_vip_add_cmd` / `_remove_cmd` | `""` | `group.add/remove` for `vip:<name>` groups (your VIP plugin) |
| `flute_group_admin_add_cmd` / `_remove_cmd` | `""` | same for `admin:<name>` |
| `flute_economy_deposit_cmd` / `flute_economy_withdraw_cmd` | `""` | `economy.*` (your shop); empty = not offered to the site |
| `flute_admin_reload_cmd` | `amx_reloadadmins` | `admin.reload` |
| `flute_vip_reload_cmd` | `""` | `vip.reload`; empty = not supported |
| `flute_comms_enabled` | `1` | gag/mute engine (and `comms.*` actions) |
| `flute_gag_times`, `flute_gag_reasons` | | `/gag` menu entries (`i` minutes, `h`, `d`, `w`, `m` = 30 days) |
| `flute_gag_access` / `flute_gag_high_access` / `flute_gag_immunity_flags` | `d` / `l` / `a` | flags: may gag, senior admin, immunity |
| `flute_gag_manage_own_level_only` | `1` | a block by a higher-level admin cannot be lifted |
| `flute_chat_intercept` | `1` | the plugin relays chat itself (needed for personal mute and alltalk routing) |
| `flute_voice_enabled`, `flute_teamvoice_enabled` | `1` | voice control and `+teamvoice` |
| `flute_dead_info_grace_seconds` | `5` | seconds a player still counts as alive for routing after death |
| `flute_voice_spam_window` / `_max_starts` / `_block_seconds` | `8.0` / `8` / `300` | voice spam guard |
| `flute_sorry_cooldown` | `60` | delay between `/sorry` requests |
| `flute_prefix` | `[Flute]` | chat prefix |
| `flute_debug` | `0` | verbose log (the token is never logged) |
| `flute_stats` | `1` | send `player.stats` (see "Player stats") |
| `flute_report_command` | `report` | the chat report command: `!report`, `/report`; empty = off (console `flute_report` too) |
| `flute_report_reasons` | `cheat,aim,abuse,grief,other` | reason codes the site receives (see "Player reports") |
| `flute_report_same_target_seconds` | `300` | one report about the same player per this many seconds |
| `flute_report_max` / `flute_report_window_seconds` | `3` / `600` | at most this many reports from one player per this many seconds |
| `flute_trust_steam_ids` | `1` | without ReUnion only: `1` = every `STEAM_` id is a real Steam account, `0` = the server admits non-Steam clients and every id goes out as `steam_offline` |

Offline players: a command whose player is away is acked `deferred` and **not** kept locally; the site stays the
source of truth. A join triggers a sync ~1 s later and the site re-delivers `require_online` commands (their
deferral carries no `retry_in`; other player-bound deferrals send `retry_in: 60`), so a command cancelled or expired
on the site meanwhile never runs.

Command templates cut a `{reason}` to 128 characters and `{name}` / `{admin}` to 64, without quotes, `;`, `\`,
braces, line breaks and other control characters.

Command templates: a single quote `'` becomes `"` when the command runs (HL config files cannot hold a nested
`"`). Placeholders: `{userid}`, `{steam2}` (`STEAM_0:Y:Z`), `{name}`, `{reason}`, `{seconds}`, `{minutes}`
(rounded up, `0` = permanent), `{group}`, `{amount}`, `{currency}`; ban and unban templates also get `{admin}` (the
site moderator's name, `Flute` when the site sends none) and `{ref}` (the site's handle of the sanction, may be
empty). Values are stripped of `" ' ; \`. The built-in templates do not use `{admin}`: `amx_ban`, `amx_addban` and
`amx_unban` (AMXX, Lite Bans) take no admin name, so a ban from the site is booked on the console; add `{admin}`
yourself if your ban system can take it. A built-in gag/mute from the site is booked on the site moderator.
AMXBans 6 / FreshBans ("time, player" order): `flute_ban_cmd "amx_ban {minutes} #{userid} '{reason}'"`; their
offline-ban and unban syntax varies by version, so check your build.

`flute_groups.ini` maps a site role / group name to AMXX flags:

```ini
"VIP"    "t"
"Admin"  "bcdefijmnopqrsu"
```

Used for player roles on join and for `group.add` / `group.remove` without a prefix. Only flags added by this plugin
are ever removed, so `users.ini` admins keep theirs. Timed grants are stored locally and re-applied on every join;
flags come back automatically after `amx_reloadadmins` and name changes.

## Non-Steam players

Under ReUnion and dproto, non-Steam clients also get ids like `STEAM_0:1:123` or `VALVE_0:1:123`, and such an id
can be spoofed. So the plugin reports type `steam` only for players Steam authenticated, and everyone else as
`steam_offline` with the authid as is (uppercased).

- ReUnion present (ReAPI loaded, `has_reunion()`): the plugin asks ReUnion for the auth type. Steam gives
  `steam`, any emulator with a valid id gives `steam_offline`, HLTV is not reported. `flute_trust_steam_ids` is
  ignored. ReAPI is not required: without it the plugin loads as usual.
- No ReUnion: `flute_trust_steam_ids` decides. With `1` (default, pure Steam server) nothing changes: `STEAM_`
  is `steam`, `VALVE_` is not reported. If the server admits non-Steam clients through something the plugin cannot
  query (old dproto), set `0`: every valid id then goes out as `steam_offline`.
- The site accepts them only when the server's auth mode is `mixed` (or `offline`); in `online` (Steam only) mode
  the site drops them.
- A non-Steam id depends on the server's ReUnion settings (id scheme, salt), so one person may have different ids on
  different servers.
- They link an account only with `/link CODE`. They cannot log in to the site from the game (`/login`) or spend
  balance; the site refuses that itself.
- Flag grants, gag/mute records and expected sanction echoes are kept apart for `steam` and `steam_offline`: a
  non-Steam client with the same id never picks up what a Steam account was given. Command templates (ban, VIP,
  admin, economy) still work on the authid, since the third-party plugin cannot tell the types apart; `{steam2}` is
  a non-Steam player's id as is.
- A Fresh Bans ban of a player who is not on the server, unless it answers a site command, is classified like the
  no-ReUnion case: with ReUnion or `flute_trust_steam_ids 0` the id goes out as `steam_offline`.
- The type is set on join: a new `flute_trust_steam_ids` value applies to players who join afterwards.

The player check for this server is set in the same place, under "For power users":

![Player check settings](../images/auth-en.webp)

## Commands

| command | who | purpose |
|---|---|---|
| `flute_setup <url> <token>` | server console / RCON only (never in game, not even for admins) | connect the server |
| `flute_status` | console / RCON | connection, last error, queues |
| `flute_sync` | console / RCON | sync now |
| `flute_sync_access` | console / RCON | reload roles of online players |
| `flute_players` | console / RCON | the player list exactly as sent to the site |
| `flute_kick`, `flute_gag`/`amx_gag`, `flute_ungag`/`amx_ungag`, `amx_mute`, `amx_unmute`, `amx_gagmenu` | admin | moderation |
| `/link CODE`, `/login`, `/balance`, `/menu`, `/flute`, `/settings` (also with `!`) | player | account and site menu |
| `/gag`, `/mute`, `/sorry` | player / admin | blocks and personal mute |
| `/report [name]`, `!report`, `flute_report [name]` in the console | player | report a player (chat name: `flute_report_command`) |

Chat links are not clickable in CS 1.6: `/login` and menu links are also printed to the player's console (`~`).

`/link CODE` takes two steps: the command only claims the code, the account owner confirms it on the site. Until
then the player sees the site's message, not "linked"; the result arrives in chat as a separate message.

## Integrations

- Ban systems, VIP, shops: through the command templates above; an empty template means the action is not
  reported to the site.
- Other plugins: `flutecms_cs16_bridge.inc` (natives/forwards) and `flutecms_cs16_compat.inc`; the
  `flutecms_cs16_bridge` library is still registered. See [API for other plugins](#api-for-other-plugins)
  and [Chat and voice routing](#chat-and-voice-routing).
- Current match id: `native flute_get_match_id(output[], len)` writes the id and returns `1`, or `0` when there
  is no match yet. To keep your plugin working without FluteCS16Connect, make the native optional:

  ```pawn
  #include <flutecms_cs16_bridge>

  public plugin_natives() { set_native_filter("FluteNatives"); }
  // Without FluteCS16Connect (or with an older version) the native returns 0 instead of failing.
  public FluteNatives(const name[], index, trap) { return equal(name, "flute_get_match_id") ? PLUGIN_HANDLED : PLUGIN_CONTINUE; }

  new match[17];
  if (flute_get_match_id(match, charsmax(match))) { /* … */ }
  ```

## Chat and voice routing

The plugin has one routing layer for text chat, voice, personal mute, and `+teamvoice`.

### Block types

```pawn
FluteBlock_Chat  = 1
FluteBlock_Voice = 2
FluteBlock_Both  = 3
```

Personal mute uses the same values. `/mute` lets a player choose whether to mute another player in chat, voice, or both.

### sv_alltalk

`sv_alltalk` remains the main server setting for alive/dead/team visibility. Values `0..5` are supported. The plugin applies the same decision to intercepted text chat and voice routing.

Use `flute_dead_info_grace_seconds` to allow a recently killed player to pass short information before the plugin treats them as dead for routing.

### Team voice

Players can bind:

```text
bind KEY +teamvoice
```

While the key is held, alive enemy players cannot hear the speaker. Normal global voice block, personal mute, and `sv_alltalk` checks still apply.

### Third-party plugins

Custom chat and voice plugins should use the public receiver/sender check instead of duplicating the rules:

```pawn
if (!flute_can_receive_comms(receiver, sender, FluteBlock_Chat, teamOnly)) {
    return;
}
```

For quick adapters:

```pawn
if (!cs16link_can_receive_chat(receiver, sender, teamOnly)) {
    return;
}
```

## API for other plugins

This plugin can be the single source of gags and mutes for custom chats, vote gag, admin menus, voice helpers, statistics and old local gag/mute solutions.

FluteCS16Connect keeps the API of the former FluteCMS CS16 Bridge unchanged: the same natives, forwards, include files
and the `flutecms_cs16_bridge` library name (`flute_cs16_connect` is registered as well). What changed in meaning:

- blocks are stored locally (`addons/amxmodx/data/flute_connect_state.json`, by SteamID), not in the site API;
  `block_id` / `flute_get_user_block_id()` is now always `0`;
- `flute_is_ready()` / `OnFluteReady(server_id)` mean the first successful sync with GameLink (`POST /link/sync`);
  the block engine works without it, `FluteResult_NotReady` is no longer returned;
- `OnFluteAccessLoaded`: `user_id` is the id of the linked site account (0 if not linked), `admin_level` is the highest
  `priority` of the player's roles, `flags` are the resulting Flute flags (roles plus granted groups, see `flute_groups.ini`),
  `services` are role names as `,VIP,Admin,`; `flute_user_has_service(id, "VIP")` checks a role;
- `flute_reload_user(id)` re-reads the local block, the flags and the player card from the site.

### Main include

```pawn
#include <flutecms_cs16_bridge>
```

#### Checks

```pawn
flute_is_ready()
flute_can_send_chat(id)
flute_can_use_voice(id)
flute_can_receive_comms(receiver, sender, FluteBlock_Chat, false)
flute_is_chat_blocked(id)
flute_is_voice_blocked(id)
flute_is_user_blocked(id, FluteBlock_Both)
```

Example for a custom chat plugin:

```pawn
public my_chat_handler(id)
{
    if (!flute_can_send_chat(id)) {
        return PLUGIN_HANDLED;
    }

    return PLUGIN_CONTINUE;
}
```

#### Block information

```pawn
flute_get_user_block_id(id)
flute_get_user_block_type(id)
flute_get_user_block_expire(id)
flute_get_user_block_length(id)
flute_get_user_block_reason(id, reason, charsmax(reason))
flute_get_user_block_admin(id, admin, charsmax(admin))
```

#### Managing blocks

```pawn
flute_block_user(target, admin, 600, FluteBlock_Both, "Spam")
flute_unblock_user(target, admin)
flute_reload_user(target)
```

`length_seconds = 0` means permanent. With `persist = true` the block is saved to the local file and survives a reconnect and a map change.

New integrations should use the extended natives: they return the reason for a refusal instead of a plain `true/false`.

```pawn
new FluteResult:result = flute_block_user_ex(target, admin, 600, FluteBlock_Both, "Spam", true);

if (result != FluteResult_Ok) {
    // InvalidPlayer, Disabled, NoAccess, NotBlocked, Error
}
```

To change a block that is already active, use the exact-update native. It sets the given type as the final one instead of merging types:

```pawn
flute_update_user_block_ex(target, admin, 900, FluteBlock_Chat, "Edited", true)
```

To lift only one channel, use the partial-unblock native. This way `FluteBlock_Voice` does not lift a chat gag:

```pawn
flute_unblock_user_type(target, admin, FluteBlock_Voice, true)
```

The full state of a block comes from one call:

```pawn
new blockId, created, expired, length, adminId, adminLevel;
new FluteBlockType:type;
new adminName[32], reason[96];

if (flute_get_user_block_info(id, blockId, type, created, expired, length, adminId, adminLevel, adminName, charsmax(adminName), reason, charsmax(reason))) {
    // type, expired, length, adminName, reason are ready for a menu or HUD.
}
```

### Compatibility include

For quick adaptations, include the wrapper:

```pawn
#include <flutecms_cs16_compat>
```

It gives short stock functions:

```pawn
cs16link_ready()
cs16link_can_chat(id)
cs16link_can_voice(id)
cs16link_can_receive_chat(receiver, sender, false)
cs16link_can_receive_voice(receiver, sender)
cs16link_is_blocked(id, FLUTE_COMM_BOTH)
cs16link_block(id, admin, 600, FLUTE_COMM_BOTH, "Spam")
cs16link_block_ex(id, admin, 600, FLUTE_COMM_BOTH, "Spam", true)
cs16link_update_block(id, admin, 900, FLUTE_COMM_CHAT, "Edited", true)
cs16link_unblock(id, admin)
cs16link_unblock_ex(id, admin, true)
cs16link_unblock_type(id, admin, FLUTE_COMM_VOICE, true)
cs16link_block_id(id)
cs16link_block_type(id)
cs16link_block_length(id)
cs16link_block_expire(id)
cs16link_block_reason(id, reason, charsmax(reason))
cs16link_block_admin(id, admin, charsmax(admin))
cs16link_block_info(id, blockId, type, created, expired, length, admin, charsmax(admin), reason, charsmax(reason))
cs16link_get_personal_mute(receiver, sender)
cs16link_set_personal_mute(receiver, sender, FLUTE_COMM_VOICE)
```

### Forwards

```pawn
forward OnFluteReady(server_id);
forward OnFluteAccessLoaded(index, user_id, admin_level, const flags[], const services[]);
forward OnFluteUserBlockAction(index, admin, FluteBlockType:type, bool:created);
forward OnFluteCommsChanged(index, admin, FluteBlockAction:action, FluteBlockType:type, block_id, expired, const reason[]);
```

Example:

```pawn
public OnFluteUserBlockAction(index, admin, FluteBlockType:type, bool:created)
{
    // Refresh your chat/voice plugin cache.
}
```

`OnFluteCommsChanged` suits new plugins better: it tells creation, lifting and expiry apart.

```pawn
public OnFluteCommsChanged(index, admin, FluteBlockAction:action, FluteBlockType:type, block_id, expired, const reason[])
{
    if (action == FluteBlockAction_Expired) {
        // The local cache can be cleared without another request.
    }
}
```

### Command aliases

For compatibility with local gag/mute menus these commands exist:

```text
flute_gag <target> <minutes> <chat|voice|both> <reason>
flute_ungag <target>
amx_gag <target> <minutes> <chat|voice|both> <reason>
amx_ungag <target>
amx_mute <target> <minutes> <reason>
amx_unmute <target>
```

### Recommendations

- A custom chat should call `flute_can_send_chat(id)` before sending a message.
- Voice and helper plugins should check `flute_can_use_voice(id)`.
- Vote gag plugins should call `flute_block_user(...)` instead of keeping a separate block database.
- Admin menus can show the status with `flute_get_user_block_reason` and `flute_get_user_block_expire`.

## Sanctions issued on the server

A chat/voice block or a ban an admin issued or lifted on the server is sent to the site as `ban.issued`,
`comms.issued`, `comms.lifted`: the player, reason, length in seconds, admin, `source`. These are always sent;
`flute_events` does not filter them. Only real events are a source; typed commands are not intercepted.

| Source | What the plugin sees | `source` |
|---|---|---|
| the built-in gag/mute engine (`amx_gag`, `amx_mute`, `amx_gagmenu`, `/gag`, natives for other plugins) | a chat or voice block issued, changed or lifted | `flutecs16` |
| Fresh Bans (`fbans_player_banned_pre_f`) | online and offline bans | `freshbans` |
| Lite Bans (`user_banned_pre`) | a ban of an online player | `litebans` |

What the plugin cannot see: `amx_ban` / `amx_addban` / `amx_unban` of AMX Mod X itself, Advanced Bans and AMXBans
announce nothing to other plugins; **no ban system announces an unban**, so a CS 1.6 server never sends
`ban.lifted`. Blocks that ran out and the automatic voice-spam guard are not sent.

A sanction the server applied on a site action comes back as the same event. The plugin remembers such an action
for 30 seconds: the event goes to the site with the action's `ref` (the site takes it as a confirmation), and is
not sent at all when the action had no `ref`. The `ref` is also kept with the built-in block in the state file.

## Player stats

Besides deaths the plugin sends what a death does not say, as `player.stats`:

| word | what is counted | source |
|---|---|---|
| `shots` | gun shots (a burst counts every bullet, a shotgun one per shot; knife and grenades are not shots) | gun fire event (`fakemeta`) |
| `hits` | bullets that took health from an enemy (one per victim per shot) | `Ham_TakeDamage` |
| `damage` | health taken from enemies by any weapon (armour and overkill not counted) | `Ham_TakeDamage` |
| `bombs_planted`, `bombs_defused` | the bomb planted / defused | log lines `Planted_The_Bomb`, `Defused_The_Bomb` |
| `bombs_exploded` | the explosion that won the round, credited to the planter | log line `Target_Bombed` |
| `hostages` | hostages rescued | log line `Rescued_A_Hostage` |
| `teamkills`, `suicides` | killing a teammate (bots too) / yourself (`kill`, your own grenade; a fall is not counted) | `DeathMsg` |

```json
{"type":"player.stats","id":"s-6553f1a0beef-14-STEAM_0:1:12345","at":1790000000,"identity":{"type":"steam","value":"STEAM_0:1:12345"},"name":"Player","data":{"counters":{"shots":41,"hits":12,"damage":356}}}
```

- Counters are deltas since the player's previous `player.stats`; only those that moved are sent, and only for
  players with something new. They are cut at the end of every round, when the player leaves and on a map change
  (every player leaves then), and go out through the same event queue. While the site is unreachable the round cut
  waits and the numbers keep adding up in memory.
- `id` = `s-<run>-<span>-<authid>`: the run changes with every map, the span grows by one per cut, so a batch sent
  again is dropped by the site and two cuts never share an id.
- A map change unloads the plugin: the remaining events go out in one last request that easy_http completes after
  the plugin is gone (no answer is read). If it fails, those events are lost, as before.
- Bots get nothing. CS 1.6 has no warmup, so every round counts (deaths count the same way).
- `player.death` of the first kill of an enemy in a round carries `"tags": ["first_blood"]`. CS 1.6 does not tell
  a plugin about no-scope, through-smoke, wallbang or a flashed attacker, and has no MVP, dominations or revenges:
  those words are not sent. Kills, headshots and weapons stay in `player.death` only.
- `flute_stats 0` stops `player.stats`; the `first_blood` tag is part of `player.death` and follows `flute_events`. Shots, hits and damage need the `hamsandwich` module (part of AMX Mod X):
  without it the plugin still loads and sends the other words. `csx` is not used: it would become a required
  module, and its round totals would have to be split by hand into deltas.

## Player reports

`/report` (or `!report`, `flute_report` in the console; a bare `report` in the console is the game's radio command and is left alone) lists the players online except the player, bots and anyone
without an id (LAN). Non-Steam players (`steam_offline`) are listed and can report too. `/report part_of_name`
narrows the list and goes straight to the reasons when one player matches. Once a reason is picked, the plugin sends
`chat.report` through the shared event queue with its own `id`; `flute_events` does not filter it.

```json
{"type":"chat.report","id":"6553f1a0beef-9","at":1790000000,"identity":{"type":"steam","value":"STEAM_0:1:12345"},"name":"Reporter","data":{"target":{"type":"steam_offline","value":"VALVE_0:1:777"},"target_name":"Suspect","reason":"cheat","map":"de_dust2","match_id":"c1f0c1f0c1f0c1f0","round":14,"target_stats":{"kills":21,"deaths":4},"recent_chat":[{"at":"2026-09-21T14:13:20Z","text":"ez","team":false}]}}
```

- `reason` is a code from `flute_report_reasons`. The menu label comes from the lang file
  (`FLUTE_REPORT_REASON_<CODE>`, en/ru/uk); a code of your own without a translation is shown as is. `cheat`,
  `abuse`, `grief` and `other` are the site's categories, any other code is filed under "other".
- `target_stats` holds the scoreboard frags and deaths. `recent_chat` holds up to the reported player's last 10 chat
  lines from the last 5 minutes, oldest first; they live in memory only and are dropped when the player leaves.
  `tick` is not sent: CS 1.6 has none.
- Limits: one report about the same player per 5 minutes and at most three per 10 minutes from one player. They are
  keyed by id, so reconnecting does not reset them; a map change does. The player is told how many seconds to wait,
  and when the report was sent. While the server is not connected to a site, reports are refused.

## Current match

Every map starts a new match: a 16-hex-character id, the map and the start time. Every sync carries the `match` block:
`id`, `map`, `started_at`, `round` and the `ct`/`t` teams with their scores. Rounds are counted
like FluteCS16Demos counts `round_num`: rounds won by either team so far, plus the current one while it is being
played. `mp_restartgame` resets the score and the number. Before the map's first round start `round` is left out.
One case differs: a round that ends in a draw is written by the demo with the previous round's number, while a report
filed during it gets the next number.

## Signed requests and answers

The token never goes on the wire. Every request carries `X-Flute-Key` (the first 32 hex of the sha256 of the
signing key; neither the token nor the key can be read from it), `X-Flute-Timestamp`, a fresh `X-Flute-Nonce` and
`X-Flute-Signature`: HMAC-SHA256 with K = sha256(token) over timestamp, method, path with query, body hash and nonce.
There is no `Authorization` header and nothing to switch off.

Every answer must carry the site's valid signature over the nonce, the status and the body (constant-time
comparison, the body is parsed after the check). An answer without a valid signature is a network failure: nothing
in it is run, queued acks and events are kept, the retry backs off. A plain `401` is how the site answers an
unknown key; the log says `unauthorized`. A signed error (`401`, `429`) only leads to a retry with back-off:
neither the queue nor the configuration is dropped because of it.

easy_http checks the site's TLS certificate (libcurl; on Linux against its own CA bundle
`amxx_easy_http_cacert.pem`), but `http://` or a proxy you do not trust would show a token to whoever sits on the
way; with only a key id and signatures on the wire there is nothing to forge answers with. `http://` is refused by
default (`flute_allow_http 1` only for a site on this machine). A signed answer is read into a 64 KB buffer; a
larger one is refused (with a log line); a body over 16 KB is parsed through the temporary file
`data/flute_connect_answer.json`, because AMXX does not pass longer strings to a module.

## Migrating from FluteCMS CS16 Bridge

The old API (`/api/cs16`) and its token do not work with GameLink: you need a new `flute_srv_…` token.

1. Remove `flutecms_cs16_bridge*.amxx` from `plugins/` and `plugins.ini`, install `flute_cs16_connect*.amxx`.
2. Run `flute_setup <url> <token>`. The old `configs/plugins/FluteCMS/flutecms_cs16_bridge.cfg` can be deleted (while
   it exists and the new config is empty, the plugin logs a MIGRATION hint).
3. Carry over your values:

| old | new |
|---|---|
| `flute_api_base` (`https://site/api/cs16`) | `flute_url` (`https://site`) |
| `flute_server_token` | `flute_token` (new, `flute_srv_…`) |
| `flute_server_id` | not needed, the site sends it |
| `flute_poll_interval`, `flute_fail_backoff_seconds` | `flute_sync_min`, `flute_sync_max` (the site sets the interval) |
| `flute_queue_enabled` | none (commands always arrive) |
| `flute_queue_allow_raw` (was `0`) | `flute_allow_raw` (default `0`) |
| `flute_queue_allow_prefixes` (allow list) | `flute_command_blacklist` (deny list) |
| `flute_comms_persist_min_seconds`, `flute_delete_expired_access` | none (blocks are always stored locally) |
| other `flute_gag_*`, `flute_voice_*`, `flute_chat_intercept`, `flute_prefix`, `flute_debug`, `flute_access_*` | unchanged |
| `data/lang/flutecms_cs16_bridge.txt` | `data/lang/flute_cs16_connect.txt` |

Blocks stored through the old API (`/comms`) are not migrated automatically. New blocks live in
`addons/amxmodx/data/flute_connect_state.json`.

## Troubleshooting

- `sync refused: unauthorized`: wrong token, or it was reset in the admin (the old one dies at once): take the
  new one and run `flute_setup` again.
- `unsigned_answer`: the answer did not come from the site, or the site does not sign answers. Nothing in
  such an answer is run.
- `invalid_signature`: check the server clock (`date`): ±60 s is accepted; use NTP.
- `too_many_requests` (429): the plugin waits `Retry-After` by itself; if it keeps happening, do not set
  `flute_sync_max` very low and make sure two servers do not share one token.
- `network` / `http_5xx`: the site is down; the plugin retries with a growing pause up to `flute_sync_max`, and
  command acks are kept locally until they can be delivered.
- A player is missing on the site or `/link` complains about Steam ID: the client has no id (LAN, PENDING), or
  it is a non-Steam player and the server's auth mode on the site is `online` (see "Non-Steam players").
- Menu empty or "no menu": the menu is off on the site (Admin → Servers → in-game menu) or no sync has succeeded
  yet; check `flute_status`.
- Site commands do not run: check `flute_status` (error, queues); `flute_debug 1` logs every command; `raw` is off by
  default (`flute_allow_raw 1`) and refused by the built-in list, `flute_command_blacklist` and `;`.

## Build from source

From `connect/`:

```bash
bash tools/build.sh                       # AMXX 1.9: every variant + selftest into dist/
AMXXPC_DIR=/path/to/amxx-1.10/addons/amxmodx/scripting bash tools/build.sh   # 1.10 compiler
python3 tools/package_release.py          # dist/FluteCS16Connect.zip
```

The build also produces `flute_cs16_selftest.amxx`, which runs the plugin's self-checks on load and on `flute_selftest`.
