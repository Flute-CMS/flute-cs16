# Flute CMS CS 1.6 Bridge Integration

This document describes AMXX plugin installation, the Flute CMS API contract, and production validation.

## What The Plugin Does

- Synchronizes a Counter-Strike 1.6 server with Flute CMS over HTTP.
- Sends heartbeat, current map, hostname, and online players.
- Loads player access by `SteamID/IP/name`.
- Supports `STEAM_`, `VALVE_`, `LAN`, and `PENDING` auth ids.
- Creates, updates, and deletes chat/voice blocks.
- Blocks chat, voice, typed personal mute, and voice spam.
- Mirrors `sv_alltalk` 0..5 routing for chat and voice.
- Provides `/gag`, `amx_gagmenu`, `/mute`, `/sorry`.
- Processes the Flute CMS command queue.
- Sends audit events to `/events`.
- Exposes public natives for third-party AMXX plugins.

## Requirements

- AMX Mod X `1.8.3+`, recommended `1.9.0+`.
- AMXX modules: `json`, `easy_http`.
- Basic voice backend: AMXX `engine`.
- Revoice/ReAPI build: matching ReHLDS/ReGameDLL/ReAPI versions.
- VTC API build: VoiceTranscoder/VTC_Api and compilation with `FLUTE_USE_VTC_API=1`.

## Installation

1. Compile the required build. The simplest path is:

```bash
bash tools/build.sh
```

On Linux/WSL, the AMXX compiler needs a 32-bit runtime:

```bash
sudo dpkg --add-architecture i386
sudo apt-get update
sudo apt-get install -y libc6:i386 libstdc++6:i386 unzip
```

Compiled `.amxx` files will be written to `dist/`.

Manual Revoice/ReAPI build when using your own AMXX compiler:

```bash
amxxpc flutecms_cs16_bridge.sma FLUTE_USE_REAPI_VTC=1 -iinclude -i/path/to/reapi/include
```

2. Copy files to the game server:

```text
addons/amxmodx/plugins/flutecms_cs16_bridge.amxx
addons/amxmodx/plugins/flutecms_cs16_bridge_revoice.amxx
addons/amxmodx/plugins/flutecms_cs16_bridge_vtc.amxx
addons/amxmodx/configs/plugins/FluteCMS/flutecms_cs16_bridge.cfg
addons/amxmodx/data/lang/flutecms_cs16_bridge.txt
addons/amxmodx/scripting/include/flutecms_cs16_bridge.inc
addons/amxmodx/scripting/include/flutecms_cs16_compat.inc
```

Copy all plugin binaries or only the one you need, but enable exactly one variant in `plugins.ini`:

- `flutecms_cs16_bridge.amxx` - default engine voice.
- `flutecms_cs16_bridge_revoice.amxx` - Revoice/ReAPI.
- `flutecms_cs16_bridge_vtc.amxx` - VoiceTranscoder/VTC_Api.

3. Add the plugin to `addons/amxmodx/configs/plugins.ini`:

```text
flutecms_cs16_bridge.amxx
```

4. Configure the API:

```cfg
flute_api_base "https://site.example/api/cs16"
flute_server_token "long-random-server-token"
```

## Main CVARs

The main config is intentionally short. In most installs you only need the API URL, token, gag menu values, and chat/voice switches. Advanced settings are documented in [config-reference.md](config-reference.md).

## API Endpoints

The full contract is documented in [flute-api-contract.md](flute-api-contract.md).

The plugin uses:

- `GET /server`
- `POST /server/heartbeat`
- `GET /players/access`
- `GET /comms/active`
- `POST /comms`
- `PATCH /comms/{id}`
- `DELETE /comms/{id}`
- `GET /commands/queue`
- `POST /commands/{id}/complete`
- `POST /events`

Every request includes:

```http
Authorization: Bearer <flute_server_token>
X-Flute-Plugin: flutecms-cs16-bridge
Content-Type: application/json
```

## Security

- Use HTTPS between the game server and Flute CMS.
- Use a long random token bound to one game server.
- Do not log `flute_server_token`.
- Protect the API with rate limits and server IP allowlists where possible.
- Keep `flute_queue_allow_raw "0"` unless there is a strict need.
- If raw commands are enabled, keep `flute_queue_allow_prefixes` short; dangerous commands are also blocked in plugin code.
- Flute CMS must validate admin permissions before adding commands to the queue.
- Store an audit trail for comm create/update/delete and queue complete actions.

## Validation

Warning-free compile:

```bash
bash tools/build.sh
```

Full mock API + Docker CS 1.6 validation:

```bash
python3 tools/validate_integration.py
```

Revoice/ReAPI validation:

```bash
python3 tools/validate_cs16_server.py --revoice --wait-seconds 18
```

The current validation test starts a mock Flute API, exercises every HTTP endpoint directly, starts HLDS in Docker, validates AMXX/easy_http/plugin loading, checks for AMXX runtime errors, checks for crash/restart, and verifies real plugin requests to `/server`, `/server/heartbeat`, `/commands/queue`, `/commands/{id}/complete`, and `/events`.

The `timoxo/cs1.6:2.0.0823` Docker image does not include a connected live client or bot. Therefore `/players/access` and `/comms/active` are covered by the direct API contract test. For a full live-player test on a production-like server, add PodBot or a real client and verify player join, `/gag`, `/mute`, voice, and chat.

## Third-party plugin compatibility

Use `flutecms_cs16_bridge.inc` for new AMXX integrations. Use `flutecms_cs16_compat.inc` for quick adapters around existing chat, voice, menu, vote, or admin plugins.

Integration points:

- `flute_can_send_chat(id)` and `flute_can_use_voice(id)` for custom chat and voice helpers.
- `flute_can_receive_comms(receiver, sender, type, team_only)` for plugins that implement their own chat or voice routing.
- `flute_get_personal_mute(...)` and `flute_set_personal_mute(...)` for custom mute menus.
- `flute_block_user_ex(...)` and `flute_unblock_user_ex(...)` for vote gag/mute and admin menus; they return `FluteResult` instead of plain `true/false`.
- `flute_get_user_block_info(...)` for menus, HUD, and logs.
- `OnFluteCommsChanged(...)` for cache sync when a block is created, removed, or expired.
- `amx_gag`, `amx_ungag`, `amx_mute`, `amx_unmute` command aliases.

Detailed third-party plugin contract: [plugin-compatibility.md](plugin-compatibility.md).

## Revoice/ReAPI

The Revoice/ReAPI build is compiled separately. In production, ReHLDS, ReGameDLL, and ReAPI must match the expected API minor versions. If logs contain `ReHLDS API minor version mismatch` or `ReGameDLL API minor version mismatch`, update the server binaries. In the Docker validation these warnings come from the base image and do not indicate an AMXX plugin failure.

## Troubleshooting

- `flute_status` - bridge readiness, server id, and voice backend.
- `flute_players` - current player JSON snapshot.
- AMXX logs: `addons/amxmodx/logs/`.
- Enable `flute_debug "1"` only while diagnosing.
- If the API is unavailable, the plugin should not crash the server; it logs the error and enters backoff.
