# FluteCS16Demos

[Русская версия](README.ru.md)

AMX Mod X plugin for Counter-Strike 1.6 that records match demos through an HLTV proxy, captures per-round
metadata (kills, headshots, damage, chat, scores, players with SteamID64/authid) and uploads everything to an HTTP
endpoint. It is the GoldSrc port of the [CS2 demos plugin](https://github.com/Flute-CMS/flute-cs2/blob/main/docs/demos/README.md) and uses
the same upload steps and metadata schema, so one backend receives CS2, Source
([FluteSourceDemos](https://github.com/Flute-CMS/flute-source)) and CS 1.6 demos.

GoldSrc has no server-side demo recorder, so the demo is written by an HLTV proxy that this plugin controls over
HLTV's rcon. HLTV must run on the same machine and write into this server's `cstrike/` folder. Why and all
constraints: [How recording works](#how-recording-works) and [Limits](#limits).

## Features

- Records automatically from round start through HLTV (`record` / `stoprecording` over rcon) and stops at the map
  end (intermission, map change) or on `demos_stoprecord`.
- Per-round JSON metadata: kills (weapon, headshot), chat, per-player kills, deaths, damage and headshots, scores.
- Voice: HLTV is made to hear every player (`blockvoice 0` and a listening override), so voice goes into the `.dem`.
- Upload in steps: `init`, 2 MiB `chunk`s, `complete`, one request in flight, retries after 2/5/15/30/60 s, then
  120 s pauses; a 4xx answer is final.
- Crash recovery: the metadata snapshot is written every round, and leftovers are uploaded on the next map start.
- A recording that no real player joined is deleted instead of uploaded.
- Warns at more than 5 queued uploads and logs an error at 64.
- Invalid UTF-8 bytes (old clients send cp1251) are stripped from names and chat.
- `demos_status` prints the queue, HLTV and recording state in the console or over RCON.

## Requirements

| What | Version |
|---|---|
| HLDS or ReHLDS, Counter-Strike 1.6 | Linux |
| AMX Mod X | 1.9 or 1.10, modules `sockets`, `fakemeta` |
| [AmxxEasyHttp](https://github.com/Next21Team/AmxxEasyHttp/releases) | 1.5.0+ (binary request bodies) |
| HLTV proxy (`hltv`, ships with HLDS) | on the same host, connected to this server |

## Install

1. Install easy_http 1.5.0 (`addons/amxmodx/modules/easy_http_amxx_i386.so` + `data/amxx_easy_http_cacert.pem`),
   add `easy_http` to `modules.ini` if your AMXX does not autoload it; make sure `sockets` and `fakemeta` are on.
2. Download `flute-cs16-demos-amxx-<version>.zip` from [Releases](https://github.com/Flute-CMS/flute-cs16/releases), unpack it into `cstrike/` and add `flute_cs16_demos.amxx` to `configs/plugins.ini`
   (the selftest plugin is optional).
3. HLTV (`hltv.cfg` next to the `hltv` binary in the HLDS root):
   ```
   connect 127.0.0.1:27015
   adminpassword "hltv-secret"
   delay 0
   autoretry 1
   ```
   Start it: `./hltv` (it reads `hltv.cfg` itself; rcon port 27020 by default).
4. `addons/amxmodx/configs/plugins/FluteDemos/flute_demos.cfg`:
   ```
   demos_site  "https://your-site.example/api/v1/demos/upload"
   demos_token "flute_srv_..."
   demos_hltv_address  "127.0.0.1:27020"
   demos_hltv_password "hltv-secret"
   ```
5. Change map. `demos_status` → `hltv_connected=1`, `url=https://...`. The next round start begins a recording.

## Configuration

| Cvar | Default | Description |
|---|---|---|
| `demos_site` | `""` | Upload endpoint, `https://<site>/api/v1/demos/upload`; `?action=...` is appended. Empty = keep demos locally. |
| `demos_token` | `""` | This server's GameLink token (`flute_srv_…`). Never sent: see "Signed uploads". |
| `demos_allow_http` | `0` | `1` = allow an `http://` `demos_site` (only for a site on this machine). |
| `demos_dir` | `addons/amxmodx/data/demos` | Folder relative to `cstrike/`, used by both this plugin and HLTV (`record <dir>/<uuid>`). No `..`, `:`, `\` or leading `/` (HLTV refuses them). |
| `demos_hltv_address` | `127.0.0.1:27020` | HLTV rcon address. |
| `demos_hltv_password` | `""` | HLTV `adminpassword`. |
| `demos_voice_capture` | `1` | HLTV hears every player while recording. |
| `demos_voice_privacy_notice` | `1` | Metadata flag `voice.privacy_notice_required`. |

Read on every map start (`OnConfigsExecuted`). Chunk size, retries, timeouts and queue caps are the CS2 values
(`scripting/flute_demos/pure.inc`, `upload.inc`).

## Commands (server console / RCON)

| Command | What |
|---|---|
| `demos_status` | `[Demos] queue=N running=0/1 hltv=ip:port hltv_connected=0/1 voice_capture=0/1 url=...`, one line per job, plus the live recording |
| `demos_record` | start a managed recording now (CS2: `tv_record` without arguments) |
| `demos_stoprecord` | stop it, finalise metadata, queue the upload (CS2: `tv_stoprecord`) |
| `demos_selftest` | selftest plugin: rerun the checks |

## Files

`cstrike/<demos_dir>/`: `<uuid>-<date>-<map>.dem` (HLTV, while recording), `<uuid>.dem` (after stop; deleted after
a successful upload), `<uuid>.json` (kept as a record), `<uuid>.rounds` (live recording), `*.json.tmp` (transient).

## How recording works

GoldSrc has no server-side demo recorder: `record` is a client command, and neither HLDS, ReHLDS, ReGameDLL nor
ReAPI expose a demo writer. Plugins that make each player's client record leave the files on the players' PCs. The
only server-side source of a full match demo (every player, spectator view, voice) is the HLTV proxy shipped with
HLDS, so this plugin drives HLTV and uploads the file HLTV wrote.

1. Round start → the plugin checks an HLTV client is connected (`is_user_hltv`), then over rcon to
   `demos_hltv_address` with `demos_hltv_password` (the proxy's `adminpassword`): `blockvoice 0` (voice capture),
   `stoprecording`, `record <demos_dir>/<uuid>`. HLTV answers `Recording initialized.` and writes
   `<demos_dir>/<uuid>-<date>-<map>.dem` relative to its game folder.
2. The plugin writes `<uuid>.json` (snapshot every round) into the same `demos_dir`, relative to this server's
   `cstrike/`. Hence the requirement: both paths must be the same folder.
3. Map over (intermission / map end) or `demos_stoprecord` → rcon `stoprecording`, the HLTV file is renamed to
   `<uuid>.dem` (on Linux a rename is safe while HLTV still has the file open), final JSON written.
4. Upload as in CS2: `init` / 2 MiB `chunk`s / `complete` over easy_http. A map change unloads AMXX plugins and
   cancels the request in flight; the next map's scan resumes from `init`.

The HLTV rcon exchange (`challenge rcon` → `challenge rcon <n>` → `rcon <n> "<pw>" <cmd>`) is Valve HLTV 3378's,
also in ReHLDS's HLTV (`Proxy::ProcessConnectionlessMessage`). HLTV's reply carries one uninitialised byte before
the text (`ExecuteRcon` sends `outputbuf` from 0 but writes from 1); when it is 0 the reply is empty, so an empty
reply to `record` is double-checked with `status`.

## Limits

- HLTV on the same host, writing into this server's `cstrike/` folder: install `hltv` in the HLDS root (it
  ships with HLDS), or symlink/NFS-mount its folder so `cstrike/<demos_dir>` is the same directory. Linux only
  (the rename-while-open in step 3; the upload path itself is portable).
- One dedicated HLTV per game server, connected to it (`connect <ip:port>` in `hltv.cfg`, `autoretry 1`).
  The plugin sends `stoprecording` on every map start and before each recording, so do not record by hand on it.
- `delay 0` on that HLTV. HLTV records the delayed stream: with the default delay the last `delay` seconds of
  a match are missing when `stoprecording` arrives at the map end.
- `adminpassword` must be set on HLTV; it is the rcon password (`demos_hltv_password`).
- rcon is synchronous (≤ 250 ms per step when HLTV is down). After a failed start the plugin does not retry until
  the next map, so a dead proxy costs about a second per map.
- Uploads run while the map runs; a very large demo on a slow uplink that does not finish within one map
  restarts from `init` on the next map.
- Requires AMX Mod X 1.9/1.10 with `sockets` and `fakemeta` modules, and easy_http 1.5.0+
  (`ezhttp_option_append_body_binary`: AMXX strings stop at a 16 KiB native buffer and at NUL, so the form body
  and the binary chunks are streamed as bytes).

## Metadata differences from CS2

Everything not listed is identical to the [metadata schema](https://github.com/Flute-CMS/flute-cs2/blob/main/docs/demos/reference.md#metadata-schema) of the CS2 plugin.

| Field | CS2 | CS 1.6 |
|---|---|---|
| `platform` | absent | `"goldsrc"` (new, optional; absent = `"cs2"`) |
| `game` | absent | mod folder: `"cstrike"` (or `"czero"`) |
| `match_id` | — | optional; the `sync.match` id the Flute link plugin (`flute_cs16_connect`) held when the recording started (asked again at the first round start if it had none), up to 64 chars. Stored in the `<uuid>.json` snapshot, so an upload finished or recovered on a later map keeps it. Absent without the link plugin or without a match. |
| `map_source` | — | optional `{"fastdl":"<sv_downloadurl>","size":<bytes>,"crc32":"<8 hex>"}` when `sv_downloadurl` is an http(s) address: `size` and `crc32` (IEEE, `hash_file`) of `maps/<map>.bsp`, taken at record start. The site's platform fetches a custom map from there to draw its radar. |
| `end_time`, `ct_score`, `t_score` | only in the final JSON | same; scores come from the `TeamScore` message |
| player objects (event victim/attacker, chat, `players[]`, `participants[]`) | `name`, `steamid64` | plus `authid` (raw GoldSrc id: `STEAM_0:1:…`, `VALVE_…`, `STEAM_ID_LAN`). `steamid64` is `"0"` for non-Steam clients. |
| `participants` | Steam players only | every real player (not bots/HLTV), also non-Steam; otherwise a non-Steam server would drop every demo as empty. Present with voice off too. |
| `rounds[].round_num` | rounds played | CT wins + T wins so far (1.6 has no played-rounds counter) |
| `rounds[].warmup` | from game rules | always `false` (no warmup in 1.6) |
| `rounds[].winner` | `"CT"`/`"T"`/`""` | from the round-end radio (`%!MRAD_ctwin` / `terwin` / `rounddraw` → `""`) |
| `rounds[]` | appended when the round has kill events | appended when it has kill events or chat |
| `players[].team` | `"CT"`/`"T"` | team 2 → `"CT"`, team 1 → `"T"`; spectators are not listed |
| `players[].data` | 13 CS2 match stats | `kills`, `deaths`, `damage`, `headshot_kills`, counted by the plugin from `DeathMsg`/`Damage` since the recording started. No `assists` (GoldSrc has no assist event) and none of the CS2 economy stats. |
| `events[].data` | full CS2 set | `victim`, `attacker`, `assister` (always `null`), `weapon`, `headshot` |
| `voice.storage` / `capture_source` | `embedded_in_sourcetv_demo` / `SourceTV/GOTV` | `embedded_in_hltv_demo` / `HLTV` |
| `voice.server_auto_config` | 4 SourceTV cvars | `["blockvoice 0 (HLTV rcon)"]` |
| `voice.sourcetv_listen_all` | SourceTV forced to hear players | kept under the same key for compatibility; here HLTV is forced to hear players (`Voice_SetClientListening` override) |
| `voice.playback_console` | CS2 cvars | absent |
| `voice.participants[].slot` | player slot | client index − 1 |

## Backend

Upload protocol and metadata schema: the [Upload protocol](https://github.com/Flute-CMS/flute-cs2/blob/main/docs/demos/reference.md#upload-protocol) and
[Metadata schema](https://github.com/Flute-CMS/flute-cs2/blob/main/docs/demos/reference.md#metadata-schema) sections of the CS2 plugin's reference. This plugin adds
`platform: "goldsrc"`, `game: "cstrike"` and an `authid` on player objects, see
[Metadata differences from CS2](#metadata-differences-from-cs2). `demos/tools/mock_demos.py` in this repository is a
runnable reference receiver.

### Signed uploads

The upload routes sit behind the GameLink guard: no `X-API-KEY` or `Authorization`. Every
request carries `X-Flute-Key` (the first 32 hex of sha256(K), K = sha256(token)), `X-Flute-Timestamp`, a fresh
`X-Flute-Nonce` and `X-Flute-Signature`: HMAC-SHA256 with K over timestamp, `POST`, path with query, the sha256
of the exact body bytes and the nonce. Every answer is `{"signed", "signature"}` over the nonce, status and inner
body (`{"ok":true}` or an error envelope); an answer without a valid signature counts as a network failure and is
retried, a plain `401` means the site does not know the token. The body is mirrored to `<uuid>.body` while a
request is built so its hash comes from `hash_file`, and deleted before the request is sent.

With the Flute link plugin (`flute_cs16_connect`) on the server, each recording carries the current `match_id`, so
the site ties the demo to its match exactly. Without it the field is left out and everything else works as before.

## Troubleshooting

| Log line or symptom | Cause |
|---|---|
| `no HLTV connected` (once per map) | No HLTV client is connected to the server. Check `connect` and `autoretry 1` in `hltv.cfg`. |
| `HLTV did not start recording` (once per map) | Wrong `demos_hltv_password`, or HLTV is not reachable at `demos_hltv_address`. |
| `discarding <uuid> — no players connected` | Only bots played during the recording; such demos are deleted by design. |
| The last seconds of a match are missing | HLTV runs with a delay; set `delay 0` in `hltv.cfg`. |
| `<stage> http=401 (terminal)` | The site does not know the token in `demos_token`. |

## Not yet tested

A recording with a real player (round, kill and chat metadata, the upload of a live HLTV demo, voice) has not yet run on a live server.

## Build from source

From `demos/`:

```
bash tools/build.sh                           # AMXX 1.9 (AMXX_BRANCH=1.10 for 1.10)
python3 tools/package_release.py              # dist/FluteCS16Demos.zip
```

## License

GPL-3.0, see [LICENSE](https://github.com/Flute-CMS/flute-cs16/blob/main/LICENSE).
