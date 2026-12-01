<a href="https://flute-cms.com">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset=".github/banner-dark.png">
    <img alt="flute-cs16, plugin for Flute CMS" src=".github/banner-light.png">
  </picture>
</a>

<p align="center">
  Connects a Counter-Strike 1.6 server to a Flute CMS site through AMX Mod X, and records match demos through HLTV. The server calls the site over HTTPS, no open ports.
</p>

<p align="center">
  <a href="LICENSE"><img alt="License: GPL-3.0" src="https://img.shields.io/badge/license-GPL--3.0-blue"></a>
  <a href="https://www.amxmodx.org"><img alt="AMX Mod X" src="https://img.shields.io/badge/AMX%20Mod%20X-1.9%20%7C%201.10-555"></a>
</p>

<p align="center"><b>English</b> · <a href="README.ru.md">Русский</a></p>

<p align="center">
  <img src=".github/demo.gif" width="420" alt="The site menu in the AMX Mod X skin, as the admin panel previews it">
</p>

## Features

- <img src=".github/icons/server-square.svg" width="18" height="18" align="top"> Sends the site the map, online players (SteamID, ping, frags, groups) and the current match with its score.
- <img src=".github/icons/programming.svg" width="18" height="18" align="top"> Runs site commands: console commands, kick, chat and HUD messages, gag and mute, bans, groups through AMXX flags or your VIP plugin, currency through a command template. A repeated command never runs twice.
- <img src=".github/icons/bell.svg" width="18" height="18" align="top"> Reports deaths, rounds, `player.stats`, and gags, mutes and Fresh Bans / Lite Bans bans issued on the server.
- <img src=".github/icons/link-round.svg" width="18" height="18" align="top"> `/link CODE` links the account, `/login` gives a one-time sign-in link, `/balance` shows the site balance.
- <img src=".github/icons/flag.svg" width="18" height="18" align="top"> `/report` sends a report with the match, round, score and the target's last chat lines.
- <img src=".github/icons/widget.svg" width="18" height="18" align="top"> `/menu` (`/flute`) opens the site menu in the game.

## What the site needs

| Plugin feature | Site module | Price |
|---|---|---|
| Account linking, sign-in link, site balance, site menu, online players | Flute core | free |
| Bans, mutes and gags | [Sentinel](https://flute-cms.com) | paid |
| Player statistics | [Stats](https://flute-cms.com) | free |
| Player reports | [Reports](https://flute-cms.com) | paid |
| Granting groups and privileges | [GiveCore](https://flute-cms.com) | free |
| Demos: recording, viewing, 2D and 3D replay | [Demos](https://flute-cms.com) | paid |

## Requirements

- AMX Mod X 1.9 or 1.10.
- [AmxxEasyHttp](https://github.com/Next21Team/AmxxEasyHttp/releases) (`easy_http`) 1.4.0 or newer, 1.5.0 or newer for demos.
- For voice control, one of: the plain engine, ReHLDS + ReAPI + Revoice, or VoiceTranscoder.

## Install

1. Download `flute-cs16-amxx-1.0.0.zip` from [Releases](https://github.com/Flute-CMS/flute-cs16/releases) and unpack it into `cstrike/`.
2. Add one build to `addons/amxmodx/configs/plugins.ini`: `flute_cs16_connect.amxx` (plain engine), `flute_cs16_connect_revoice.amxx` (Revoice) or `flute_cs16_connect_vtc.amxx` (VoiceTranscoder). `easy_http` must be on in `modules.ini`.
3. On the site: Admin → Servers → your server → **GameLink** → copy the token.
4. In the server console:

   ```
   flute_setup https://your-site.example flute_srv_xxxxxxxx
   ```

   It writes `flute_connect.cfg` and syncs right away. Check with `flute_status`.

## Settings

`addons/amxmodx/configs/plugins/FluteConnect/flute_connect.cfg`. The cvars you change first:

| cvar | Default | Meaning |
|---|---|---|
| `flute_allow_raw` | `0` | run console commands from the site |
| `flute_allow_http` | `0` | allow an `http://` site address (only for a site on this machine) |
| `flute_group_forbidden_flags`, `flute_group_forbidden_names` | `lh`, `root,rcon,owner,superadmin` | AMXX flags and group names the site never grants |
| `flute_ban_cmd`, `flute_unban_cmd` | `amx_ban …`, `amx_unban …` | commands behind `ban.apply` and `ban.lift` |
| `flute_group_vip_add_cmd`, `flute_group_vip_remove_cmd` | `""` | your VIP plugin's commands for `vip:<name>` groups |
| `flute_economy_deposit_cmd`, `flute_economy_withdraw_cmd` | `""` | your shop's commands; empty means the site is not offered `economy.*` |

The token never leaves the server: every request carries the key id and a signature, and the plugin runs nothing from an unsigned answer. `flute_setup` works only in the server console.

Site roles map to AMXX flags in `flute_groups.ini`. Every cvar, commands, integrations, non-Steam players and troubleshooting: [docs/connect](docs/connect/README.md).

## Demos

Viewing and handling demos on the site needs the paid [Demos](https://flute-cms.com) module.

A second plugin records match demos through an HLTV proxy, adds per-round metadata (kills, headshots, damage, chat, scores) and uploads them to the site. It speaks the same upload protocol as the CS2 and Source recorders. HLTV must run on the same machine and write into this server's `cstrike/` folder.

1. Download `flute-cs16-demos-amxx-1.0.0.zip` from [Releases](https://github.com/Flute-CMS/flute-cs16/releases), unpack it into `cstrike/` and add `flute_cs16_demos.amxx` to `plugins.ini`. It needs `easy_http` 1.5.0 or newer, `sockets` and `fakemeta`.
2. Start an HLTV proxy next to the server with `connect 127.0.0.1:27015` and an `adminpassword` in `hltv.cfg`.
3. Fill `addons/amxmodx/configs/plugins/FluteDemos/flute_demos.cfg`: `demos_site`, `demos_token`, `demos_hltv_address`, `demos_hltv_password`.
4. Change map. `demos_status` shows `hltv_connected=1`, and the next round start begins a recording.

Details and the limits of GoldSrc recording: [docs/demos](docs/demos/README.md).

## Links

[Flute CMS](https://flute-cms.com) · [All plugins](https://github.com/Flute-CMS) · [Connect docs](docs/connect/README.md) · [Demos docs](docs/demos/README.md) · License: [GPL-3.0](LICENSE)
