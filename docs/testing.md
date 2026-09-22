# Testing FluteCS16Connect

## Automated

| check | command | covers |
|---|---|---|
| compile | `bash tools/build.sh` (CI) | every variant (engine, revoice, vtc), clans, selftest on AMXX 1.9; `AMXXPC_DIR=…` for 1.10 |
| selftest | `flute_cs16_selftest.amxx` on a server, runs on load and on `flute_selftest` | SHA-256 (vectors + cross-check with `hash_string` for lengths 0..130), HMAC-SHA256 (RFC 4231), the PROTOCOL §1.2 signature vector, ms timestamp, JSON round-trip through easy_http, UTF-8 sanitize/truncate, ISO-8601, durations, Steam id conversions (incl. account ids above 2^31), state file write/rename/read, raw-command guard, command templates |
| HLDS boot | `python3 tools/validate_cs16_server.py` | real HLDS + AMXX 1.9 in Docker loads both plugins, selftest must print `ALL PASSED` |
| end to end | `python3 tools/validate_integration.py` | HLDS against `tools/mock_flute_api.py` with **required signatures**: sync shape, capabilities, every scripted command's ack (dedupe, delay, expiry, offline deferral without a local copy, unknown action, raw guard, local gag, offline ban), console side effects, state file |

The Docker checks need an x86-64 Linux host. On Apple Silicon HLDS (32-bit) runs under qemu-i386 and segfaults in a
Steam thread right after the map loads — with or without these plugins — so only the selftest (which runs in
`plugin_cfg`, before the crash) is meaningful there.

## Manual plan (a real server and a Flute site)

Prepare: a Steam client, the site's admin, `flute_debug 1`, and `flute_status` open in the server console.

1. **Setup** — `flute_setup https://site flute_srv_…` → `flute_status` shows `connected: yes`, a server id, last sync a
   few seconds ago; the admin shows the server online with its map and the capability list.
2. **Players** — join; the site lists you with ping and frags; `flute_players` matches. A non-Steam client is not
   listed.
3. **Signature** — enable "Require signature" on the site: sync fails with `invalid_signature`; `flute_sign_requests 1`
   → sync recovers. Set the server clock 2 minutes off → `invalid_signature`; fix it.
4. **Link** — take a code on the site, `/link CODE` → "Account linked"; wrong code → "code is wrong"; `/balance`
   shows the balance; `/login` prints a URL to chat and console, it signs you in once.
5. **Roles** — give the linked account a role that is in `flute_groups.ini` → rejoin (or `flute_sync_access`) →
   `amx_who` shows the flags; change your name → flags stay; `amx_reloadadmins` → flags come back within a second.
6. **Commands** (queue from the site / a module):
   - `raw` `say hello` → runs once; `exec x` and `a; quit` → failed `invalid_args`;
   - re-deliver the same id (wait for the 10-minute claim timeout with the server stopped) → answered `done`,
     not run again;
   - `delay: 10` → runs after 10 s; `expires_at` in the past → failed `expired`;
   - a `require_online` `message.player` for an offline player → `deferred` without `retry_in`, nothing kept in
     the state file; join → a sync within ~1 s, the site re-delivers it, the message shows, acked `done`;
     cancel it on the site before joining → it never runs;
   - `comms.gag` 60 s online → chat blocked, `/sorry` works; reconnect → still blocked; after 60 s → free;
     `comms.mute` offline → on join voice is muted; `comms.unblock type=all` → both lifted;
   - `ban.apply` online (duration 60) → kicked and banned; offline → `amx_addban` entry; `ban.lift` → unbanned;
   - `group.add vip` with `expires_at` in 2 minutes → flags now and after rejoin, gone after expiry;
     `group.add vip:gold` without a template → failed `unsupported_action`;
   - unknown action `foo.bar` → failed `unsupported_action`.
7. **Menu** — `/menu` shows the site menu (7 per page, Next/Back), long info lines wrap, a disabled button is grey
   with its reason, a toggle shows `[ON]/[OFF]` and flips; a confirm button asks Yes/No and only "Yes" posts; a paid
   item charges once even on double click; `/settings` opens the settings page; turn the menu off on the site →
   `/menu` is ignored after the next sync.
8. **Events** — kill/die, finish a round, change map: the site receives `player.death`, `round.end`, `map.start`,
   `player.join/quit`; `flute_events ""` stops them.
9. **Outage** — stop the site: `flute_status` shows `network` and growing retry; run commands meanwhile (none
   arrive); start the site → sync recovers, acks queued during the outage are delivered.
10. **Map change / restart** — with a delayed command pending, change map → it survives
    (`flute_status` counts; `addons/amxmodx/data/flute_connect_state.json`).
11. **Voice builds** — repeat a gag/mute with `_revoice` (ReAPI) and `_vtc` (VoiceTranscoder) builds.
12. **Clans** — `flutecms_cs16_clans.amxx` still works with its own `flute_clans_api_base`/`flute_clans_server_token`.
