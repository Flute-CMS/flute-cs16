# FluteCS16Connect

[English](README.en.md)

Плагин AMX Mod X для Counter-Strike 1.6, который подключает игровой сервер к сайту на Flute CMS через
**Flute Link** (протокол Game Link v1). Сервер сам ходит на сайт по HTTPS — открывать порты не нужно.

Что умеет:

- синхронизация с сайтом (`POST /api/v1/link/sync`): онлайн, карта, игроки (SteamID, пинг, фраги, группы),
  доставка команд с сайта и подтверждений, игровые события;
- команды с сайта: консольные (`raw`) и действия — кик, сообщения в чат и HUD, gag/mute, бан/разбан, группы
  (флаги AMXX или ваш VIP/админ-плагин), валюта (через шаблон команды), перезагрузка админов;
- гарантии доставки: повторная доставка не исполняется дважды (24 ч), `delay`, `expires_at`, команды для
  игроков офлайн выполняются при входе;
- в игре: `/link КОД` (привязка аккаунта), `/login` (ссылка входа на сайт), `/balance`, `/menu` (`/flute`) и
  `/settings` — меню сайта (магазин, профиль, настройки); всё и с `!`;
- роли сайта → флаги AMXX (`flute_groups.ini`);
- локальный движок блокировок чата и голоса (gag/mute, `/gag`, `/mute`, `/sorry`, `amx_gagmenu`, личный мут,
  маршрутизация `sv_alltalk` 0..5, `+teamvoice`, антиспам голосом), natives/forwards для других плагинов;
- необязательная подпись запросов (HMAC-SHA256).

Протокол: `app/Core/Api/GameLink/PROTOCOL.md` в репозитории Flute CMS.

## Требования

- AMX Mod X **1.9** или **1.10**.
- Модуль [AmxxEasyHttp](https://github.com/Next21Team/AmxxEasyHttp) (`easy_http`) 1.4.0+ — HTTP и JSON.
- Модули `engine`, `fakemeta`, `cstrike` (стандартные).
- Голос, на выбор (подключите **один** бинарник):
  - `flute_cs16_connect.amxx` — обычный движок (`engine`);
  - `flute_cs16_connect_revoice.amxx` — ReHLDS + ReAPI + Revoice (`reapi_vtc`);
  - `flute_cs16_connect_vtc.amxx` — VoiceTranscoder (VTC_Api).
- Игроки без Steam (VALVE_*, STEAM_ID_LAN, PENDING) протоколом не поддерживаются: они играют как обычно,
  но не попадают в список игроков на сайте и не могут пользоваться `/link`, `/menu` и т. п.

## Установка

1. Скопируйте из архива релиза `addons/` на сервер:

   ```text
   addons/amxmodx/plugins/flute_cs16_connect.amxx            (или _revoice / _vtc)
   addons/amxmodx/configs/plugins/FluteConnect/flute_connect.cfg
   addons/amxmodx/configs/plugins/FluteConnect/flute_groups.ini
   addons/amxmodx/data/lang/flute_cs16_connect.txt
   addons/amxmodx/scripting/include/flutecms_cs16_*.inc      (для разработчиков плагинов)
   ```

2. В `addons/amxmodx/configs/plugins.ini` добавьте одну строку: `flute_cs16_connect.amxx`
   (или `flute_cs16_connect_revoice.amxx` / `flute_cs16_connect_vtc.amxx`). Модуль `easy_http` должен быть
   включён в `modules.ini`.
3. На сайте: Админка → Серверы → сервер → **Flute Link** → скопируйте токен (`flute_srv_…`).
4. В консоли сервера:

   ```text
   flute_setup https://ваш-сайт.ru flute_srv_ваш_токен
   ```

   Команда выставит `flute_url`/`flute_token`, перепишет `flute_connect.cfg` и сразу синхронизируется.
   Проверка: `flute_status`.

## Настройки (`configs/plugins/FluteConnect/flute_connect.cfg`)

| cvar | по умолчанию | что делает |
|---|---|---|
| `flute_url` | `""` | адрес сайта, например `https://example.com` (без `/api`), подкаталог допустим |
| `flute_token` | `""` | токен сервера `flute_srv_…`; никому не показывайте, в логи не пишется |
| `flute_sign_requests` | `0` | `1` — подписывать запросы; обязательно, если на сайте включено «Требовать подпись» |
| `flute_sync_min` / `flute_sync_max` | `3` / `120` | границы для `next_sync` сайта и для паузы после ошибок, секунды |
| `flute_http_timeout_ms` / `flute_connect_timeout_ms` | `8000` / `3000` | таймауты HTTP |
| `flute_allow_raw` | `1` | выполнять консольные команды с сайта |
| `flute_command_blacklist` | `rcon_password,rcon,sv_password,quit,exit,restart,_restart,killserver,exec,alias,sv_cheats,writeid,writeip,writecfg,meta,amxx,log,logaddress,sv_upload,flute_` (`changelevel` разрешён) | запрещённые префиксы первой команды (через запятую); `;` и переносы строк запрещены всегда |
| `flute_events` | `player.join,player.quit,player.death,round.end,map.start` | какие события отправлять на сайт |
| `flute_access_enabled` | `1` | загружать роли сайта при входе и выдавать флаги по `flute_groups.ini` |
| `flute_access_cache_seconds` | `300` | как долго не перезапрашивать роли игрока |
| `flute_default_admin_level` | `0` | уровень админа для блокировок, выданных сайтом/консолью |
| `flute_ban_cmd` | `amx_ban #{userid} {minutes} '{reason}'` | `ban.apply` для игрока онлайн |
| `flute_ban_offline_cmd` | `amx_addban '{steam2}' {minutes} '{reason}'` | `ban.apply` для игрока офлайн |
| `flute_unban_cmd` | `amx_unban '{steam2}'` | `ban.lift` |
| `flute_group_vip_add_cmd` / `_remove_cmd` | `""` | `group.add/remove` для групп `vip:<имя>` (ваш VIP-плагин) |
| `flute_group_admin_add_cmd` / `_remove_cmd` | `""` | то же для `admin:<имя>` |
| `flute_economy_deposit_cmd` / `flute_economy_withdraw_cmd` | `""` | `economy.*` (ваш магазин); пусто — сайт не будет их отправлять |
| `flute_admin_reload_cmd` | `amx_reloadadmins` | `admin.reload` |
| `flute_vip_reload_cmd` | `""` | `vip.reload`; пусто — не поддерживается |
| `flute_comms_enabled` | `1` | движок gag/mute (и действия `comms.*`) |
| `flute_gag_times`, `flute_gag_reasons` | | пункты меню `/gag` (`i` минуты, `h`, `d`, `w`, `m` = 30 дн.) |
| `flute_gag_access` / `flute_gag_high_access` / `flute_gag_immunity_flags` | `d` / `l` / `a` | флаги: право gag, «старший» админ, иммунитет |
| `flute_gag_manage_own_level_only` | `1` | нельзя снять блокировку админа уровнем выше |
| `flute_chat_intercept` | `1` | плагин сам рассылает чат (нужно для личного мута и alltalk-маршрутизации) |
| `flute_voice_enabled`, `flute_teamvoice_enabled` | `1` | управление голосом и `+teamvoice` |
| `flute_dead_info_grace_seconds` | `5` | сколько секунд после смерти игрок ещё «жив» для маршрутизации |
| `flute_voice_spam_window` / `_max_starts` / `_block_seconds` | `8.0` / `8` / `300` | антиспам голосом |
| `flute_sorry_cooldown` | `60` | пауза между `/sorry` |
| `flute_prefix` | `[Flute]` | префикс сообщений в чате |
| `flute_debug` | `0` | подробный лог (токен не пишется никогда) |

Игрок офлайн: команда подтверждается `deferred` и локально **не** хранится — источник истины сайт. Вход игрока
запускает синхронизацию примерно через секунду, сайт присылает `require_online`-команды заново (для них `retry_in`
не отправляется; прочие отложенные из-за игрока идут с `retry_in: 60`), поэтому команда, отменённая или истёкшая на
сайте за это время, не выполнится. Изменено в этой версии: квар `flute_offline_retry` и список `deferred` в
`flute_connect_state.json` (локальные копии до 7 дней) удалены — уберите `flute_offline_retry` из
`flute_connect.cfg`; старые копии удаляются при загрузке. В чёрный список по умолчанию добавлены `rcon_password` и
`sv_cheats`.

**Шаблоны команд.** Одинарная кавычка `'` превращается в `"` при выполнении (в cfg HL нельзя вложить `"`).
Подстановки: `{userid}`, `{steam2}` (`STEAM_0:Y:Z`), `{name}`, `{reason}`, `{seconds}`, `{minutes}`
(округление вверх, `0` = навсегда), `{group}`, `{amount}`, `{currency}`. Значения очищаются от `" ' ; \`.
Для AMXBans 6 / FreshBans (порядок «время, игрок»): `flute_ban_cmd "amx_ban {minutes} #{userid} '{reason}'"`;
офлайн-бан и разбан у этих систем зависят от версии — проверьте синтаксис своей сборки.

**`flute_groups.ini`** — «имя группы/роли сайта» → флаги AMXX:

```ini
"VIP"    "t"
"Admin"  "bcdefijmnopqrsu"
```

Используется для ролей игрока (при входе) и для `group.add`/`group.remove` без префикса. Плагин снимает только
флаги, которые выдал сам, — админы из `users.ini` свои сохраняют. Выдачи со сроком хранятся локально и
применяются при каждом входе; после `amx_reloadadmins` и смены ника флаги возвращаются автоматически.

## Команды

| команда | кто | что делает |
|---|---|---|
| `flute_setup <url> <token>` | консоль / RCON | подключить сервер |
| `flute_status` | консоль / RCON | состояние: соединение, последняя ошибка, очереди |
| `flute_sync` | консоль / RCON | синхронизироваться сейчас |
| `flute_sync_access` | консоль / RCON | перечитать роли игроков онлайн |
| `flute_players` | консоль / RCON | список игроков, как он уходит на сайт |
| `flute_kick`, `flute_gag`/`amx_gag`, `flute_ungag`/`amx_ungag`, `amx_mute`, `amx_unmute`, `amx_gagmenu` | админ | модерация |
| `/link КОД`, `/login`, `/balance`, `/menu`, `/flute`, `/settings` (и с `!`) | игрок | аккаунт и меню сайта |
| `/gag`, `/mute`, `/sorry` | игрок / админ | блокировки и личный мут |

Ссылки в чате CS 1.6 не кликабельны: `/login` и ссылки из меню дублируются в консоль игрока (`~`).

## Интеграции

- **Бан-системы, VIP, магазины** — через шаблоны команд выше; пустой шаблон = действие не заявляется сайту.
- **Другие плагины** — include `flutecms_cs16_bridge.inc` (natives/forwards) и `flutecms_cs16_compat.inc`;
  библиотека `flutecms_cs16_bridge` зарегистрирована как раньше. Подробно: [docs/plugin-compatibility.md](docs/plugin-compatibility.md),
  маршрутизация чата/голоса: [docs/communication-routing.md](docs/communication-routing.md).
- **Кланы** (`flutecms_cs16_clans.amxx`) — отдельный плагин со своим старым API кланов
  (`flute_clans_api_base`, `flute_clans_server_token` обязательны): [docs/clans-integration-ru.md](docs/clans-integration-ru.md).

## Переход с FluteCMS CS16 Bridge

Старый API (`/api/cs16`) и его токен с Flute Link не работают — нужен новый токен `flute_srv_…`.

1. Удалите `flutecms_cs16_bridge*.amxx` из `plugins/` и `plugins.ini`, поставьте `flute_cs16_connect*.amxx`.
2. Выполните `flute_setup <url> <token>`. Старый `configs/plugins/FluteCMS/flutecms_cs16_bridge.cfg` можно удалить
   (пока он есть, а новый не настроен, плагин пишет в лог подсказку MIGRATION).
3. Перенесите свои значения:

| было | стало |
|---|---|
| `flute_api_base` (`https://site/api/cs16`) | `flute_url` (`https://site`) |
| `flute_server_token` | `flute_token` (новый, `flute_srv_…`) |
| `flute_server_id` | не нужен — id приходит с сайта |
| `flute_poll_interval`, `flute_fail_backoff_seconds` | `flute_sync_min`, `flute_sync_max` (интервал задаёт сайт) |
| `flute_queue_enabled` | — (команды приходят всегда) |
| `flute_queue_allow_raw` (было `0`) | `flute_allow_raw` (по умолчанию `1`) |
| `flute_queue_allow_prefixes` (разрешённые) | `flute_command_blacklist` (запрещённые) |
| `flute_comms_persist_min_seconds`, `flute_delete_expired_access` | — (блокировки хранятся локально всегда) |
| остальные `flute_gag_*`, `flute_voice_*`, `flute_chat_intercept`, `flute_prefix`, `flute_debug`, `flute_access_*` | без изменений |
| `data/lang/flutecms_cs16_bridge.txt` | `data/lang/flute_cs16_connect.txt` |

Блокировки, сохранённые через старый API (`/comms`), автоматически не переносятся. Новые блокировки хранятся в
`addons/amxmodx/data/flute_connect_state.json`.

## Частые проблемы

- **`sync refused: unauthorized`** — неверный токен или его сбросили в админке (старый умирает сразу). Возьмите
  новый и снова `flute_setup`.
- **`invalid_signature`** — на сайте включена обязательная подпись: `flute_sign_requests 1`. Если уже включено —
  проверьте часы сервера (`date`): допуск ±60 с, синхронизируйте через NTP.
- **`too_many_requests` (429)** — плагин сам ждёт `Retry-After`; если повторяется, не ставьте `flute_sync_max`
  слишком маленьким и проверьте, не работают ли два сервера с одним токеном.
- **`network` / `http_5xx`** — сайт недоступен; плагин повторяет с нарастающей паузой до `flute_sync_max`,
  подтверждения команд копятся локально и уйдут позже.
- **Игрок не виден на сайте / `/link` пишет про Steam ID** — клиент без Steam (non-Steam, LAN): такие игроки не
  поддерживаются протоколом.
- **Меню пустое или «нет меню»** — меню выключено на сайте (Админка → Серверы → «Игровое меню») или сайт ещё не
  прислал `menu_enabled`; проверьте `flute_status` и что синхронизация проходит.
- **Команды с сайта не выполняются** — `flute_status` (ошибка, очередь), `flute_debug 1` покажет каждую
  команду; `raw` блокируется `flute_command_blacklist` и символом `;`.

## Сборка и проверка

```bash
bash tools/build.sh                       # AMXX 1.9: все варианты + кланы + selftest в dist/
AMXXPC_DIR=/path/to/amxx-1.10/addons/amxmodx/scripting bash tools/build.sh   # компилятор 1.10
python3 tools/package_release.py          # dist/FluteCS16Connect.zip
```

Ручной план проверки и автотесты: [docs/testing.md](docs/testing.md).
