# FluteCS16Connect

[Русский](README.md)

AMX Mod X plugin for Counter-Strike 1.6 that connects a game server to a Flute CMS site through **Flute Link**
(Game Link protocol v1). The server calls the site over HTTPS; no ports need to be opened.

Features:

- sync with the site (`POST /api/v1/link/sync`): online state, map, players (SteamID, ping, frags, groups),
  command delivery and acknowledgements, game events;
- site commands: console (`raw`) and actions — kick, chat and HUD messages, gag/mute, ban/unban, groups (AMXX
  flags or your VIP/admin plugin), currency (via a command template), admin reload;
- delivery guarantees: re-deliveries never run twice (24 h), `delay`, `expires_at`, commands for offline players
  run when they join;
- in game: `/link CODE` (account linking), `/login` (one-time sign-in link), `/balance`, `/menu` (`/flute`) and
  `/settings` — the site menu (shop, profile, settings); all also with `!`;
- site roles → AMXX flags (`flute_groups.ini`);
- local chat/voice block engine (gag/mute, `/gag`, `/mute`, `/sorry`, `amx_gagmenu`, personal mute,
  `sv_alltalk` 0..5 routing, `+teamvoice`, voice spam guard), natives/forwards for other plugins;
- optional request signing (HMAC-SHA256).

Protocol: `app/Core/Api/GameLink/PROTOCOL.md` in the Flute CMS repository.

## Requirements

- AMX Mod X **1.9** or **1.10**.
- [AmxxEasyHttp](https://github.com/Next21Team/AmxxEasyHttp) module (`easy_http`) 1.4.0+ — HTTP and JSON.
- Stock `engine`, `fakemeta`, `cstrike` modules.
- Voice backend — enable **one** binary:
  - `flute_cs16_connect.amxx` — plain engine;
  - `flute_cs16_connect_revoice.amxx` — ReHLDS + ReAPI + Revoice (`reapi_vtc`);
  - `flute_cs16_connect_vtc.amxx` — VoiceTranscoder (VTC_Api).
- Non-Steam clients (VALVE_*, STEAM_ID_LAN, PENDING) are not supported by the protocol: they play normally but are
  not reported to the site and cannot use `/link`, `/menu` etc.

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
3. On the site: Admin → Servers → server → **Flute Link** → copy the token (`flute_srv_…`).
4. In the server console:

   ```text
   flute_setup https://your-site.com flute_srv_your_token
   ```

   It sets `flute_url`/`flute_token`, rewrites `flute_connect.cfg` and syncs right away. Check with `flute_status`.

## Configuration (`configs/plugins/FluteConnect/flute_connect.cfg`)

| cvar | default | meaning |
|---|---|---|
| `flute_url` | `""` | site root, e.g. `https://example.com` (no `/api`); a sub-directory is fine |
| `flute_token` | `""` | server token `flute_srv_…`; keep it secret, never logged |
| `flute_sign_requests` | `0` | `1` = sign requests; required when the site has "Require signature" on |
| `flute_sync_min` / `flute_sync_max` | `3` / `120` | clamp for the site's `next_sync` and for the error back-off, seconds |
| `flute_http_timeout_ms` / `flute_connect_timeout_ms` | `8000` / `3000` | HTTP timeouts |
| `flute_allow_raw` | `1` | run console commands from the site |
| `flute_command_blacklist` | `rcon_password,rcon,sv_password,quit,exit,restart,_restart,killserver,exec,alias,sv_cheats,writeid,writeip,writecfg,meta,amxx,log,logaddress,sv_upload,flute_` (`changelevel` allowed) | forbidden prefixes of the command's first word (comma-separated); `;` and line breaks are always refused |
| `flute_events` | `player.join,player.quit,player.death,round.end,map.start` | events sent to the site |
| `flute_access_enabled` | `1` | load site roles on join and grant flags from `flute_groups.ini` |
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

Offline players: a command whose player is away is acked `deferred` and **not** kept locally — the site stays the
source of truth. A join triggers a sync ~1 s later and the site re-delivers `require_online` commands (their
deferral carries no `retry_in`; other player-bound deferrals send `retry_in: 60`), so a command cancelled or expired
on the site meanwhile never runs. Changed in this version: the `flute_offline_retry` cvar and the `deferred` list in
`flute_connect_state.json` (local copies, up to 7 days) are gone — remove `flute_offline_retry` from your
`flute_connect.cfg`; old copies are dropped on load. The default blacklist adds `rcon_password` and `sv_cheats`.

**Command templates.** A single quote `'` becomes `"` when the command runs (HL config files cannot hold a nested
`"`). Placeholders: `{userid}`, `{steam2}` (`STEAM_0:Y:Z`), `{name}`, `{reason}`, `{seconds}`, `{minutes}`
(rounded up, `0` = permanent), `{group}`, `{amount}`, `{currency}`. Values are stripped of `" ' ; \`.
AMXBans 6 / FreshBans ("time, player" order): `flute_ban_cmd "amx_ban {minutes} #{userid} '{reason}'"`; their
offline-ban and unban syntax varies by version — check your build.

**`flute_groups.ini`** maps a site role / group name to AMXX flags:

```ini
"VIP"    "t"
"Admin"  "bcdefijmnopqrsu"
```

Used for player roles on join and for `group.add` / `group.remove` without a prefix. Only flags added by this plugin
are ever removed, so `users.ini` admins keep theirs. Timed grants are stored locally and re-applied on every join;
flags come back automatically after `amx_reloadadmins` and name changes.

## Commands

| command | who | purpose |
|---|---|---|
| `flute_setup <url> <token>` | console / RCON | connect the server |
| `flute_status` | console / RCON | connection, last error, queues |
| `flute_sync` | console / RCON | sync now |
| `flute_sync_access` | console / RCON | reload roles of online players |
| `flute_players` | console / RCON | the player list exactly as sent to the site |
| `flute_kick`, `flute_gag`/`amx_gag`, `flute_ungag`/`amx_ungag`, `amx_mute`, `amx_unmute`, `amx_gagmenu` | admin | moderation |
| `/link CODE`, `/login`, `/balance`, `/menu`, `/flute`, `/settings` (also with `!`) | player | account and site menu |
| `/gag`, `/mute`, `/sorry` | player / admin | blocks and personal mute |

Chat links are not clickable in CS 1.6: `/login` and menu links are also printed to the player's console (`~`).

## Integrations

- **Ban systems, VIP, shops** — through the command templates above; an empty template means the action is not
  reported to the site.
- **Other plugins** — `flutecms_cs16_bridge.inc` (natives/forwards) and `flutecms_cs16_compat.inc`; the
  `flutecms_cs16_bridge` library is still registered. See [docs/plugin-compatibility.md](docs/plugin-compatibility.md)
  and [docs/communication-routing.md](docs/communication-routing.md).
- **Clans** (`flutecms_cs16_clans.amxx`) — a separate plugin on its own legacy clans API (`flute_clans_api_base` and
  `flute_clans_server_token` are required): [docs/clans-integration-en.md](docs/clans-integration-en.md).

## Migrating from FluteCMS CS16 Bridge

The old API (`/api/cs16`) and its token do not work with Flute Link — you need a new `flute_srv_…` token.

1. Remove `flutecms_cs16_bridge*.amxx` from `plugins/` and `plugins.ini`, install `flute_cs16_connect*.amxx`.
2. Run `flute_setup <url> <token>`. The old `configs/plugins/FluteCMS/flutecms_cs16_bridge.cfg` can be deleted (while
   it exists and the new config is empty, the plugin logs a MIGRATION hint).
3. Carry over your values:

| old | new |
|---|---|
| `flute_api_base` (`https://site/api/cs16`) | `flute_url` (`https://site`) |
| `flute_server_token` | `flute_token` (new, `flute_srv_…`) |
| `flute_server_id` | not needed — the site sends it |
| `flute_poll_interval`, `flute_fail_backoff_seconds` | `flute_sync_min`, `flute_sync_max` (the site sets the interval) |
| `flute_queue_enabled` | — (commands always arrive) |
| `flute_queue_allow_raw` (was `0`) | `flute_allow_raw` (default `1`) |
| `flute_queue_allow_prefixes` (allow list) | `flute_command_blacklist` (deny list) |
| `flute_comms_persist_min_seconds`, `flute_delete_expired_access` | — (blocks are always stored locally) |
| other `flute_gag_*`, `flute_voice_*`, `flute_chat_intercept`, `flute_prefix`, `flute_debug`, `flute_access_*` | unchanged |
| `data/lang/flutecms_cs16_bridge.txt` | `data/lang/flute_cs16_connect.txt` |

Blocks stored through the old API (`/comms`) are not migrated automatically. New blocks live in
`addons/amxmodx/data/flute_connect_state.json`.

## Troubleshooting

- **`sync refused: unauthorized`** — wrong token, or it was reset in the admin (the old one dies at once). Take the
  new one and run `flute_setup` again.
- **`invalid_signature`** — the site requires signatures: `flute_sign_requests 1`. If it is already on, check the
  server clock (`date`): ±60 s is accepted; use NTP.
- **`too_many_requests` (429)** — the plugin waits `Retry-After` by itself; if it keeps happening, do not set
  `flute_sync_max` very low and make sure two servers do not share one token.
- **`network` / `http_5xx`** — the site is down; the plugin retries with a growing pause up to `flute_sync_max`, and
  command acks are kept locally until they can be delivered.
- **A player is missing on the site / `/link` complains about Steam ID** — non-Steam client (cracked, LAN): not
  supported by the protocol.
- **Menu empty / "no menu"** — the menu is off on the site (Admin → Servers → in-game menu) or no sync has succeeded
  yet; check `flute_status`.
- **Site commands do not run** — `flute_status` (error, queues); `flute_debug 1` logs every command; `raw` is refused
  by `flute_command_blacklist` and by `;`.

## Build and test

```bash
bash tools/build.sh                       # AMXX 1.9: every variant + clans + selftest into dist/
AMXXPC_DIR=/path/to/amxx-1.10/addons/amxmodx/scripting bash tools/build.sh   # 1.10 compiler
python3 tools/package_release.py          # dist/FluteCS16Connect.zip
```

Manual test plan and automated checks: [docs/testing.md](docs/testing.md).
