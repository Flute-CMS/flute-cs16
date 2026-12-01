# FluteCS16Connect

[English version](README.md)

Плагин AMX Mod X для Counter-Strike 1.6, который подключает игровой сервер к сайту на Flute CMS через
GameLink (протокол GameLink v1). Сервер сам ходит на сайт по HTTPS, открывать порты не нужно.

Что умеет:

- синхронизация с сайтом (`POST /api/v1/link/sync`): онлайн, карта, игроки (SteamID, пинг, фраги, группы),
  доставка команд с сайта и подтверждений, игровые события;
- команды с сайта: консольные (`raw`) и действия: кик, сообщения в чат и HUD, gag/mute, бан/разбан, группы
  (флаги AMXX или ваш VIP/админ-плагин), валюта (через шаблон команды), перезагрузка админов;
- гарантии доставки: повторная доставка не исполняется дважды (24 ч), `delay`, `expires_at`, команды для
  игроков офлайн выполняются при входе;
- в игре: `/link КОД` (привязка аккаунта), `/login` (ссылка входа на сайт), `/balance`, `/menu` (`/flute`) и
  `/settings` открывают меню сайта (магазин, профиль, настройки); всё и с `!`;
- роли сайта → флаги AMXX (`flute_groups.ini`);
- локальный движок блокировок чата и голоса (gag/mute, `/gag`, `/mute`, `/sorry`, `amx_gagmenu`, личный мут,
  маршрутизация `sv_alltalk` 0..5, `+teamvoice`, антиспам голосом), natives/forwards для других плагинов;
- статистика игроков: выстрелы, попадания, урон, бомбы, заложники, тимкиллы и самоубийства событием
  `player.stats`, первое убийство раунда идёт меткой в `player.death`;
- жалобы игроков: `/report` (и `!report`, `flute_report` в консоли) отправляет на сайт `chat.report` с матчем, раундом,
  счётом и последними строками чата того, на кого жалуются;
- текущий матч (id, карта, раунд, счёт команд) в каждой синхронизации, native `flute_get_match_id` для других плагинов;
- санкции с сервера: gag/mute, выданные или снятые админом в игре, и баны Fresh Bans / Lite Bans уходят на сайт;
- токен не уходит в сеть: запросы несут его key id и подпись HMAC-SHA256, ответы сайта проверяются по подписи.

## Требования

- AMX Mod X 1.9 или 1.10.
- Модуль [AmxxEasyHttp](https://github.com/Next21Team/AmxxEasyHttp) (`easy_http`) 1.4.0+ для HTTP и JSON.
- Модули `engine`, `fakemeta`, `cstrike` (стандартные); `hamsandwich` (стандартный, необязательный) нужен для выстрелов,
  попаданий и урона.
- Голос, на выбор (подключите **один** бинарник):
  - `flute_cs16_connect.amxx`: обычный движок (`engine`);
  - `flute_cs16_connect_revoice.amxx`: ReHLDS + ReAPI + Revoice (`reapi_vtc`);
  - `flute_cs16_connect_vtc.amxx`: VoiceTranscoder (VTC_Api).
- Игроки без Steam (ReUnion / dproto) уходят на сайт как непроверенные `steam_offline`, см. «Игроки без Steam».
  `STEAM_ID_LAN`, `STEAM_ID_PENDING`, HLTV и боты на сайт не попадают совсем.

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
3. На сайте: Админка → Серверы → сервер → **GameLink** → скопируйте токен (`flute_srv_…`).
4. В консоли сервера:

   ```text
   flute_setup https://ваш-сайт.ru flute_srv_ваш_токен
   ```

   Команда выставит `flute_url`/`flute_token`, перепишет `flute_connect.cfg` и сразу синхронизируется.
   Проверка: `flute_status`.

Подключение GameLink на странице сервера в админке Flute (Серверы → сервер → Плагины):

![Подключение GameLink в админке Flute](../images/connect-ru.webp)

Игроки привязывают игровой аккаунт в профиле: Настройки → Привязанные аккаунты → «Получить код».

![Привязка игрового аккаунта в профиле](../images/profile-link-ru.gif)

## Настройки (`configs/plugins/FluteConnect/flute_connect.cfg`)

| cvar | по умолчанию | что делает |
|---|---|---|
| `flute_url` | `""` | адрес сайта, например `https://example.com` (без `/api`), подкаталог допустим |
| `flute_token` | `""` | токен сервера `flute_srv_…`; никому не показывайте, в логи не пишется |
| `flute_allow_http` | `0` | `1` = разрешить `flute_url` с `http://` (только для сайта на этой же машине) |
| `flute_sync_min` / `flute_sync_max` | `3` / `120` | границы для `next_sync` сайта и для паузы после ошибок, секунды |
| `flute_http_timeout_ms` / `flute_connect_timeout_ms` | `8000` / `3000` | таймауты HTTP |
| `flute_allow_raw` | `0` | выполнять консольные команды с сайта |
| `flute_command_blacklist` | `sv_password,quit,exit,restart,_restart,killserver,writeid,writeip,writecfg,log,logaddress,sv_upload` (`changelevel` разрешён) | запрещённые префиксы первого слова (через запятую, без учёта регистра, слово в кавычках тоже) сверх встроенного списка: `rcon*` (с `rcon_password`), `exec*`, `alias`, `bind`, `sv_cheats`, `meta`, `amxx`, `amx_rcon`, `amx_cvar`, `amx_cfg`, `amx_exec*`, `amx_pause*`, `localinfo`, `motd*`, `servercfgfile`, `lservercfgfile`, `mapchangecfgfile`, `flute_*`; `;`, переносы строк, управляющие и не-ASCII символы запрещены всегда |
| `flute_events` | `player.join,player.quit,player.death,round.end,map.start` | какие события отправлять на сайт |
| `flute_access_enabled` | `1` | загружать роли сайта при входе и выдавать флаги по `flute_groups.ini` |
| `flute_group_forbidden_flags` | `lh` | флаги AMXX, которые сайт не выдаст ни через `group.add`, ни через роли (`l` = rcon, `h` = `amx_cfg`); `group.add` с такой группой получает `failed invalid_args` и строку в логе; пусто = разрешить. Флаги из `users.ini` не трогаются |
| `flute_group_forbidden_names` | `root,rcon,owner,superadmin` | имена групп (и после `vip:` / `admin:`), которые `group.add` отклоняет; пусто = разрешить |
| `flute_access_cache_seconds` | `300` | как долго не перезапрашивать роли игрока |
| `flute_default_admin_level` | `0` | уровень админа для блокировок, выданных сайтом/консолью |
| `flute_ban_cmd` | `amx_ban #{userid} {minutes} '{reason}'` | `ban.apply` для игрока онлайн |
| `flute_ban_offline_cmd` | `amx_addban '{steam2}' {minutes} '{reason}'` | `ban.apply` для игрока офлайн |
| `flute_unban_cmd` | `amx_unban '{steam2}'` | `ban.lift` |
| `flute_group_vip_add_cmd` / `_remove_cmd` | `""` | `group.add/remove` для групп `vip:<имя>` (ваш VIP-плагин) |
| `flute_group_admin_add_cmd` / `_remove_cmd` | `""` | то же для `admin:<имя>` |
| `flute_economy_deposit_cmd` / `flute_economy_withdraw_cmd` | `""` | `economy.*` (ваш магазин); пусто = сайт не будет их отправлять |
| `flute_admin_reload_cmd` | `amx_reloadadmins` | `admin.reload` |
| `flute_vip_reload_cmd` | `""` | `vip.reload`; пусто = не поддерживается |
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
| `flute_stats` | `1` | отправлять `player.stats` (см. «Статистика игроков») |
| `flute_report_command` | `report` | команда жалобы в чате: `!report`, `/report`; пусто = выключено (и `flute_report` в консоли тоже) |
| `flute_report_reasons` | `cheat,aim,abuse,grief,other` | коды причин, которые получает сайт (см. «Жалобы игроков») |
| `flute_report_same_target_seconds` | `300` | одна жалоба на одного и того же игрока за столько секунд |
| `flute_report_max` / `flute_report_window_seconds` | `3` / `600` | не больше стольких жалоб от игрока за столько секунд |
| `flute_trust_steam_ids` | `1` | только без ReUnion: `1` = любой `STEAM_` считается настоящим Steam, `0` = сервер пускает игроков без Steam, все id уходят как `steam_offline` |

Игрок офлайн: команда подтверждается `deferred` и локально **не** хранится, источником истины остаётся сайт. Вход игрока
запускает синхронизацию примерно через секунду, сайт присылает `require_online`-команды заново (для них `retry_in`
не отправляется; прочие отложенные из-за игрока идут с `retry_in: 60`), поэтому команда, отменённая или истёкшая на
сайте за это время, не выполнится.

Шаблоны команд обрезают `{reason}` до 128 символов, `{name}` и `{admin}` до 64 и убирают из них кавычки, `;`,
`\`, фигурные скобки, переносы строк и прочие управляющие символы.

Шаблоны команд: одинарная кавычка `'` превращается в `"` при выполнении (в cfg HL нельзя вложить `"`).
Подстановки: `{userid}`, `{steam2}` (`STEAM_0:Y:Z`), `{name}`, `{reason}`, `{seconds}`, `{minutes}`
(округление вверх, `0` = навсегда), `{group}`, `{amount}`, `{currency}`; в шаблонах бана и разбана ещё `{admin}`
(имя модератора сайта, `Flute`, если сайт его не прислал) и `{ref}` (идентификатор санкции на сайте, может быть
пустым). Значения очищаются от `" ' ; \`. Готовые шаблоны `{admin}` не используют: `amx_ban`, `amx_addban` и
`amx_unban` (AMXX, Lite Bans) не принимают имя админа, поэтому бан с сайта записывается на консоль; если ваша бан-система
умеет больше, добавьте `{admin}` в шаблон сами. Встроенный gag/mute с сайта записывается на модератора сайта.
Для AMXBans 6 / FreshBans (порядок «время, игрок»): `flute_ban_cmd "amx_ban {minutes} #{userid} '{reason}'"`;
офлайн-бан и разбан у этих систем зависят от версии, проверьте синтаксис своей сборки.

`flute_groups.ini` сопоставляет имя группы или роли сайта с флагами AMXX:

```ini
"VIP"    "t"
"Admin"  "bcdefijmnopqrsu"
```

Используется для ролей игрока (при входе) и для `group.add`/`group.remove` без префикса. Плагин снимает только
флаги, которые выдал сам, поэтому админы из `users.ini` свои сохраняют. Выдачи со сроком хранятся локально и
применяются при каждом входе; после `amx_reloadadmins` и смены ника флаги возвращаются автоматически.

## Игроки без Steam

Под ReUnion и dproto клиенты без Steam тоже получают id вида `STEAM_0:1:123` или `VALVE_0:1:123`, и такой id
можно подделать. Поэтому плагин отправляет на сайт тип `steam` только для игроков, которых проверил Steam, а
остальных отправляет как `steam_offline` с authid как есть (в верхнем регистре).

- ReUnion есть (ReAPI загружен, `has_reunion()`): плагин спрашивает у ReUnion тип авторизации. Steam даёт
  `steam`, любой эмулятор с нормальным id даёт `steam_offline`, HLTV не отправляется. Квар `flute_trust_steam_ids`
  в этом случае не читается. ReAPI для этого не обязателен: без него плагин грузится как обычно.
- ReUnion нет: решает `flute_trust_steam_ids`. При `1` (по умолчанию, чистый Steam-сервер) всё как раньше:
  `STEAM_` это `steam`, `VALVE_` не отправляется. Если сервер пускает игроков без Steam чем-то, о чём плагин
  спросить не может (старый dproto), поставьте `0`: тогда любой корректный id уходит как `steam_offline`.
- Сайт принимает таких игроков, только если у сервера режим авторизации `mixed` (смешанный) или `offline`. В
  режиме `online` (только Steam) сайт их отбрасывает.
- Id игрока без Steam зависит от настроек ReUnion на конкретном сервере (схема id, соль), поэтому у одного
  человека на разных серверах могут быть разные id.
- Аккаунт они привязывают только через `/link КОД`. Войти на сайт из игры (`/login`) и тратить баланс они не
  могут, это сайт отклоняет сам.
- Выдачи флагов, gag/mute и ожидаемые подтверждения санкций хранятся отдельно для `steam` и `steam_offline`:
  клиент без Steam с тем же id не получит то, что выдано Steam-аккаунту. Шаблоны команд (бан, VIP, админка,
  экономика) работают по authid, как и раньше: сторонний плагин тип не различает. В `{steam2}` для игрока без
  Steam подставляется его id как есть.
- Бан из Fresh Bans для игрока не на сервере, если это не ответ на команду сайта, плагин классифицирует так же,
  как без ReUnion: при ReUnion или `flute_trust_steam_ids 0` такой id уходит как `steam_offline`.
- Тип определяется при входе: новое значение `flute_trust_steam_ids` действует на тех, кто зайдёт после.

Проверка игроков для сервера настраивается там же, в блоке «Для опытных»:

![Настройка проверки игроков](../images/auth-ru.webp)

## Команды

| команда | кто | что делает |
|---|---|---|
| `flute_setup <url> <token>` | только консоль сервера / RCON (из игры нельзя, даже админу) | подключить сервер |
| `flute_status` | консоль / RCON | состояние: соединение, последняя ошибка, очереди |
| `flute_sync` | консоль / RCON | синхронизироваться сейчас |
| `flute_sync_access` | консоль / RCON | перечитать роли игроков онлайн |
| `flute_players` | консоль / RCON | список игроков, как он уходит на сайт |
| `flute_kick`, `flute_gag`/`amx_gag`, `flute_ungag`/`amx_ungag`, `amx_mute`, `amx_unmute`, `amx_gagmenu` | админ | модерация |
| `/link КОД`, `/login`, `/balance`, `/menu`, `/flute`, `/settings` (и с `!`) | игрок | аккаунт и меню сайта |
| `/gag`, `/mute`, `/sorry` | игрок / админ | блокировки и личный мут |
| `/report [ник]`, `!report`, `flute_report [ник]` в консоли | игрок | пожаловаться на игрока (имя в чате: `flute_report_command`) |

Ссылки в чате CS 1.6 не кликабельны: `/login` и ссылки из меню дублируются в консоль игрока (`~`).

Привязка `/link КОД` идёт в два шага: команда только заявляет код, владелец аккаунта подтверждает её на сайте. До
подтверждения игрок видит сообщение сайта, а не «привязано»; результат приходит в чат отдельным сообщением.

## Интеграции

- Бан-системы, VIP, магазины: через шаблоны команд выше; пустой шаблон = действие не заявляется сайту.
- Другие плагины: include `flutecms_cs16_bridge.inc` (natives/forwards) и `flutecms_cs16_compat.inc`;
  библиотека `flutecms_cs16_bridge` зарегистрирована как раньше. Подробно: [API для других плагинов](#api-для-других-плагинов),
  маршрутизация чата и голоса: [Маршрутизация чата и голоса](#маршрутизация-чата-и-голоса).
- id текущего матча: `native flute_get_match_id(output[], len)` пишет id и возвращает `1` или `0`, если матча ещё нет
  (или плагин старой версии). Чтобы ваш плагин работал и без FluteCS16Connect, объявите native необязательным:

  ```pawn
  #include <flutecms_cs16_bridge>

  public plugin_natives() { set_native_filter("FluteNatives"); }
  // Без FluteCS16Connect (или со старой версией) native вернёт 0, а не ошибку.
  public FluteNatives(const name[], index, trap) { return equal(name, "flute_get_match_id") ? PLUGIN_HANDLED : PLUGIN_CONTINUE; }

  new match[17];
  if (flute_get_match_id(match, charsmax(match))) { /* … */ }
  ```

## Маршрутизация чата и голоса

У плагина один слой маршрутизации для текстового чата, голоса, личного mute и `+teamvoice`.

### Типы блокировки

```pawn
FluteBlock_Chat  = 1
FluteBlock_Voice = 2
FluteBlock_Both  = 3
```

Личный mute использует те же значения. `/mute` позволяет игроку выбрать, заглушить другого игрока в чате, в голосе или везде.

### sv_alltalk

`sv_alltalk` остаётся главной настройкой сервера для того, кто кого видит и слышит среди живых, мёртвых и команд. Поддерживаются значения `0..5`. Плагин применяет одно и то же решение к перехваченному текстовому чату и к маршрутизации голоса.

`flute_dead_info_grace_seconds` даёт только что убитому игроку коротко передать информацию, прежде чем плагин начнёт считать его мёртвым при маршрутизации.

### Командный голос

Игроки могут забиндить:

```text
bind KEY +teamvoice
```

Пока клавиша зажата, живые противники говорящего не слышат. Обычная глобальная блокировка голоса, личный mute и проверки `sv_alltalk` при этом действуют.

### Сторонние плагины

Свои плагины чата и голоса должны вызывать публичную проверку получателя и отправителя, а не повторять правила:

```pawn
if (!flute_can_receive_comms(receiver, sender, FluteBlock_Chat, teamOnly)) {
    return;
}
```

Для быстрых адаптеров:

```pawn
if (!cs16link_can_receive_chat(receiver, sender, teamOnly)) {
    return;
}
```

## API для других плагинов

Этот плагин можно использовать как центральный источник gag/mute для кастомных чатов, vote gag, меню админов, voice-хелперов, статистики и старых локальных gag/mute решений.

FluteCS16Connect сохраняет API бывшего FluteCMS CS16 Bridge без изменений: те же natives, forwards, include-файлы
и имя библиотеки `flutecms_cs16_bridge` (дополнительно зарегистрирована `flute_cs16_connect`). Что изменилось по смыслу:

- блокировки хранятся локально (`addons/amxmodx/data/flute_connect_state.json`, по SteamID), а не в API сайта;
  `block_id` / `flute_get_user_block_id()` теперь всегда `0`;
- `flute_is_ready()` / `OnFluteReady(server_id)` означают первую успешную синхронизацию с GameLink (`POST /link/sync`);
  движок блокировок работает и без неё, `FluteResult_NotReady` больше не возвращается;
- `OnFluteAccessLoaded`: `user_id` это id привязанного аккаунта сайта (0 если не привязан), `admin_level` это наибольший
  `priority` ролей игрока, `flags` это итоговые флаги Flute (роли + выданные группы, см. `flute_groups.ini`),
  `services` это имена ролей в виде `,VIP,Admin,`; `flute_user_has_service(id, "VIP")` проверяет роль;
- `flute_reload_user(id)` перечитывает локальную блокировку, флаги и карточку игрока с сайта.

### Основной include

```pawn
#include <flutecms_cs16_bridge>
```

#### Проверки

```pawn
flute_is_ready()
flute_can_send_chat(id)
flute_can_use_voice(id)
flute_can_receive_comms(receiver, sender, FluteBlock_Chat, false)
flute_is_chat_blocked(id)
flute_is_voice_blocked(id)
flute_is_user_blocked(id, FluteBlock_Both)
```

Пример для кастомного chat-плагина:

```pawn
public my_chat_handler(id)
{
    if (!flute_can_send_chat(id)) {
        return PLUGIN_HANDLED;
    }

    return PLUGIN_CONTINUE;
}
```

#### Информация о блокировке

```pawn
flute_get_user_block_id(id)
flute_get_user_block_type(id)
flute_get_user_block_expire(id)
flute_get_user_block_length(id)
flute_get_user_block_reason(id, reason, charsmax(reason))
flute_get_user_block_admin(id, admin, charsmax(admin))
```

#### Управление блокировками

```pawn
flute_block_user(target, admin, 600, FluteBlock_Both, "Spam")
flute_unblock_user(target, admin)
flute_reload_user(target)
```

`length_seconds = 0` означает бессрочно. С `persist = true` блокировка сохраняется в локальный файл и переживает реконнект и смену карты.

Для новых интеграций лучше использовать расширенные natives: они возвращают причину отказа, а не просто `true/false`.

```pawn
new FluteResult:result = flute_block_user_ex(target, admin, 600, FluteBlock_Both, "Spam", true);

if (result != FluteResult_Ok) {
    // InvalidPlayer, Disabled, NoAccess, NotBlocked, Error
}
```

Для изменения уже активной блокировки используйте exact-update native. Он не объединяет типы, а выставляет переданный тип как итоговый:

```pawn
flute_update_user_block_ex(target, admin, 900, FluteBlock_Chat, "Edited", true)
```

Для снятия только одного канала используйте partial-unblock native. Так `FluteBlock_Voice` не снимает chat gag:

```pawn
flute_unblock_user_type(target, admin, FluteBlock_Voice, true)
```

Полное состояние блока можно получить одним вызовом:

```pawn
new blockId, created, expired, length, adminId, adminLevel;
new FluteBlockType:type;
new adminName[32], reason[96];

if (flute_get_user_block_info(id, blockId, type, created, expired, length, adminId, adminLevel, adminName, charsmax(adminName), reason, charsmax(reason))) {
    // type, expired, length, adminName, reason готовы для меню или HUD.
}
```

### Compatibility include

Для быстрых адаптаций можно подключить wrapper:

```pawn
#include <flutecms_cs16_compat>
```

Он дает короткие stock-функции:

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

Пример:

```pawn
public OnFluteUserBlockAction(index, admin, FluteBlockType:type, bool:created)
{
    // Обновить кеш своего chat/voice плагина.
}
```

`OnFluteCommsChanged` удобнее для новых плагинов: он различает создание, снятие и истечение блока.

```pawn
public OnFluteCommsChanged(index, admin, FluteBlockAction:action, FluteBlockType:type, block_id, expired, const reason[])
{
    if (action == FluteBlockAction_Expired) {
        // Локальный кеш можно очистить без дополнительного запроса.
    }
}
```

### Командные алиасы

Для совместимости с локальными gag/mute меню доступны команды:

```text
flute_gag <target> <minutes> <chat|voice|both> <reason>
flute_ungag <target>
amx_gag <target> <minutes> <chat|voice|both> <reason>
amx_ungag <target>
amx_mute <target> <minutes> <reason>
amx_unmute <target>
```

### Рекомендации

- Кастомный чат должен вызывать `flute_can_send_chat(id)` до отправки сообщения.
- Voice/helper плагины должны проверять `flute_can_use_voice(id)`.
- Vote gag плагины должны вызывать `flute_block_user(...)`, а не держать отдельную БД блокировок.
- Админские меню могут использовать `flute_get_user_block_reason` и `flute_get_user_block_expire` для отображения статуса.

## Санкции, выданные на сервере

Блокировка чата/голоса или бан, которые админ выдал или снял на сервере, уходят на сайт событиями `ban.issued`,
`comms.issued`, `comms.lifted`: игрок, причина, срок в секундах, админ, `source`. Эти события отправляются всегда,
`flute_events` на них не действует. Источником служат только настоящие события, набранные команды плагин не перехватывает.

| Источник | Что видит плагин | `source` |
|---|---|---|
| встроенный движок gag/mute (`amx_gag`, `amx_mute`, `amx_gagmenu`, `/gag`, natives для других плагинов) | выдачу, изменение и снятие блокировки чата и голоса | `flutecs16` |
| Fresh Bans (`fbans_player_banned_pre_f`) | бан онлайн и оффлайн | `freshbans` |
| Lite Bans (`user_banned_pre`) | бан игрока онлайн | `litebans` |

Чего плагин не видит: `amx_ban` / `amx_addban` / `amx_unban` самого AMX Mod X, Advanced Bans и AMXBans ни о чём не
сообщают другим плагинам; **разбан не сообщает ни одна бан-система**, поэтому `ban.lifted` с сервера CS 1.6 не
приходит. Истёкшие блокировки и автоматический антиспам голосом не отправляются.

Санкция, которую сервер применил по действию сайта, возвращается тем же событием. Плагин 30 секунд помнит такое
действие: событие уходит на сайт с `ref` действия (сайт считает его подтверждением), а если `ref` не было, не
уходит вовсе. `ref` также хранится со встроенной блокировкой в файле состояния.

## Статистика игроков

Кроме смертей плагин отправляет то, чего в смерти нет, событием `player.stats`:

| слово | что считается | откуда |
|---|---|---|
| `shots` | выстрелы из огнестрела (в очереди каждая пуля, у дробовика один на выстрел; нож и гранаты не выстрелы) | событие выстрела оружия (`fakemeta`) |
| `hits` | пули, снявшие здоровье противнику (одна на жертву за выстрел) | `Ham_TakeDamage` |
| `damage` | здоровье, снятое с противников любым оружием (броня и урон сверх остатка не считаются) | `Ham_TakeDamage` |
| `bombs_planted`, `bombs_defused` | бомба поставлена / обезврежена | строки лога `Planted_The_Bomb`, `Defused_The_Bomb` |
| `bombs_exploded` | взрыв, выигравший раунд; засчитывается тому, кто ставил | строка лога `Target_Bombed` |
| `hostages` | спасённые заложники | строка лога `Rescued_A_Hostage` |
| `teamkills`, `suicides` | убийство союзника (и бота) / самого себя (`kill`, своя граната; падение не считается) | `DeathMsg` |

```json
{"type":"player.stats","id":"s-6553f1a0beef-14-STEAM_0:1:12345","at":1790000000,"identity":{"type":"steam","value":"STEAM_0:1:12345"},"name":"Player","data":{"counters":{"shots":41,"hits":12,"damage":356}}}
```

- Счётчики считают прирост с прошлого `player.stats` этого игрока; уходят только изменившиеся и только у тех, у кого
  что-то изменилось. Срез делается в конце каждого раунда, при выходе игрока и при смене карты (тогда выходят все), через
  ту же очередь событий. Пока сайт недоступен, срез в конце раунда ждёт, цифры копятся в памяти.
- `id` = `s-<запуск>-<срез>-<authid>`: запуск меняется с каждой картой, номер среза растёт на один, поэтому
  повтор пачки сайт отбросит, а два среза одного игрока не совпадут.
- Смена карты выгружает плагин: оставшиеся события уходят последним запросом, который easy_http доводит уже без
  плагина (ответ не читается). Если он не дошёл, эти события теряются, как и раньше.
- За ботов ничего не отправляется. Разминки в CS 1.6 нет, поэтому считается каждый раунд (смерти тоже).
- `player.death` первого убийства противника в раунде несёт `"tags": ["first_blood"]`. О выстреле без прицела,
  через дым, сквозь стену и об ослеплённом убийце CS 1.6 плагину не сообщает, MVP, доминирования и мести в ней нет:
  эти слова не отправляются. Убийства, хедшоты и оружие остаются только в `player.death`.
- `flute_stats 0` выключает `player.stats`; метка `first_blood` входит в `player.death` и подчиняется `flute_events`. Для выстрелов, попаданий и урона нужен модуль `hamsandwich` (входит в
  AMX Mod X): без него плагин грузится и шлёт остальные слова. `csx` не используется: он стал бы обязательным
  модулем, а его итоги за раунд пришлось бы вручную превращать в приросты.

## Жалобы игроков

`/report` (или `!report`, `flute_report` в консоли; просто `report` в консоли это радиокоманда игры, её плагин не трогает) открывает список игроков онлайн, кроме самого игрока, ботов и тех, у
кого нет id (LAN). Игроки без Steam (`steam_offline`) в списке есть и сами тоже могут жаловаться. `/report часть_ника`
сужает список, а при одном совпадении сразу открывает причины. После выбора причины на сайт уходит событие
`chat.report` через общую очередь событий, со своим `id`; `flute_events` на него не действует.

```json
{"type":"chat.report","id":"6553f1a0beef-9","at":1790000000,"identity":{"type":"steam","value":"STEAM_0:1:12345"},"name":"Reporter","data":{"target":{"type":"steam_offline","value":"VALVE_0:1:777"},"target_name":"Suspect","reason":"cheat","map":"de_dust2","match_id":"c1f0c1f0c1f0c1f0","round":14,"target_stats":{"kills":21,"deaths":4},"recent_chat":[{"at":"2026-09-21T14:13:20Z","text":"ez","team":false}]}}
```

- `reason`: код из `flute_report_reasons`. Подпись в меню берётся из lang-файла (`FLUTE_REPORT_REASON_<КОД>`, en/ru/uk),
  для своего кода без перевода показывается сам код. `cheat`, `abuse`, `grief` и `other` это категории сайта,
  остальные коды сайт относит к «другому».
- `target_stats`: фраги и смерти с табло. `recent_chat`: до 10 последних строк чата нарушителя за 5 минут, от старых к
  новым; хранятся только в памяти и стираются, когда он выходит. `tick` не отправляется: в CS 1.6 его нет.
- Лимиты: одна жалоба на одного игрока за 5 минут и не больше трёх за 10 минут от одного игрока. Они считаются по id,
  поэтому перезаход их не сбрасывает, а смена карты сбрасывает. Игрок видит, сколько секунд ждать, и сообщение об отправке.
  Если сервер не подключён к сайту, жалоба не принимается.

## Текущий матч

С каждой картой начинается новый матч: id из 16 hex-символов, карта и время начала. Каждая синхронизация несёт блок
`match`: `id`, `map`, `started_at`, `round` и команды `ct`/`t` со счётом. Раунд считается так же, как
`round_num` в демо FluteCS16Demos: выигранные обеими командами раунды плюс текущий, если он идёт. `mp_restartgame`
обнуляет счёт и номер. До первого начала раунда на карте `round` не отправляется. Расхождение одно: раунд, который
закончится ничьей, демо записывает с номером предыдущего, а жалоба во время него получает следующий номер.

## Подпись запросов и ответов

Токен не уходит в сеть. Каждый запрос несёт `X-Flute-Key` (первые 32 hex от sha256 ключа подписи; ни токен, ни
ключ из него не восстановить), `X-Flute-Timestamp`, свежий `X-Flute-Nonce` и `X-Flute-Signature`: HMAC-SHA256 с
K = sha256(токена) от времени, метода, пути с query, хэша тела и nonce. Заголовка `Authorization` нет, и выключать
здесь нечего.

Каждый ответ должен нести верную подпись сайта над nonce, статусом и телом (сравнение за постоянное время, разбор
тела после проверки). Ответ без подписи или с неверной считается сбоем сети: из него ничего не выполняется,
очередь подтверждений и событий сохраняется, повтор идёт с растущей паузой. Обычным `401` сайт отвечает на
неизвестный ключ, в лог пишется `unauthorized`. Подписанная ошибка (`401`, `429`) тоже ведёт только к повтору с паузой:
ни очередь, ни настройки из-за неё не сбрасываются.

easy_http проверяет TLS-сертификат сайта (libcurl; на Linux по своему набору CA `amxx_easy_http_cacert.pem`), но
по `http://` или через прокси, которому вы не доверяете, токен прочитали бы по дороге; когда в сети только id ключа
и подписи, подделать ответ нечем. `http://` по умолчанию отклоняется (`flute_allow_http 1` только для сайта на
этой же машине). Подписанный ответ читается в буфер 64 КБ, больший отвергается (в логе будет строка); тело длиннее
16 КБ разбирается через временный файл `data/flute_connect_answer.json`, потому что строки AMXX длиннее в модуль не
передаются.

## Переход с FluteCMS CS16 Bridge

Старый API (`/api/cs16`) и его токен с GameLink не работают, нужен новый токен `flute_srv_…`.

1. Удалите `flutecms_cs16_bridge*.amxx` из `plugins/` и `plugins.ini`, поставьте `flute_cs16_connect*.amxx`.
2. Выполните `flute_setup <url> <token>`. Старый `configs/plugins/FluteCMS/flutecms_cs16_bridge.cfg` можно удалить
   (пока он есть, а новый не настроен, плагин пишет в лог подсказку MIGRATION).
3. Перенесите свои значения:

| было | стало |
|---|---|
| `flute_api_base` (`https://site/api/cs16`) | `flute_url` (`https://site`) |
| `flute_server_token` | `flute_token` (новый, `flute_srv_…`) |
| `flute_server_id` | не нужен, id приходит с сайта |
| `flute_poll_interval`, `flute_fail_backoff_seconds` | `flute_sync_min`, `flute_sync_max` (интервал задаёт сайт) |
| `flute_queue_enabled` | нет (команды приходят всегда) |
| `flute_queue_allow_raw` (было `0`) | `flute_allow_raw` (по умолчанию `0`) |
| `flute_queue_allow_prefixes` (разрешённые) | `flute_command_blacklist` (запрещённые) |
| `flute_comms_persist_min_seconds`, `flute_delete_expired_access` | нет (блокировки хранятся локально всегда) |
| остальные `flute_gag_*`, `flute_voice_*`, `flute_chat_intercept`, `flute_prefix`, `flute_debug`, `flute_access_*` | без изменений |
| `data/lang/flutecms_cs16_bridge.txt` | `data/lang/flute_cs16_connect.txt` |

Блокировки, сохранённые через старый API (`/comms`), автоматически не переносятся. Новые блокировки хранятся в
`addons/amxmodx/data/flute_connect_state.json`.

## Частые проблемы

- `sync refused: unauthorized`: неверный токен или его сбросили в админке (старый умирает сразу): возьмите
  новый и снова `flute_setup`.
- `invalid_signature`: проверьте часы сервера (`date`): допуск ±60 с, синхронизируйте через NTP.
- `unsigned_answer`: ответ пришёл не от сайта, либо сайт не подписывает ответы. Ничего из такого ответа не
  выполняется.
- `too_many_requests` (429): плагин сам ждёт `Retry-After`; если повторяется, не ставьте `flute_sync_max`
  слишком маленьким и проверьте, не работают ли два сервера с одним токеном.
- `network` / `http_5xx`: сайт недоступен; плагин повторяет с нарастающей паузой до `flute_sync_max`,
  подтверждения команд копятся локально и уйдут позже.
- Игрок не виден на сайте или `/link` пишет про Steam ID: у клиента нет id (LAN, PENDING) или это игрок без
  Steam, а у сервера на сайте режим `online` (см. «Игроки без Steam»).
- Меню пустое или «нет меню»: меню выключено на сайте (Админка → Серверы → «Игровое меню») или сайт ещё не
  прислал `menu_enabled`; проверьте `flute_status` и что синхронизация проходит.
- Команды с сайта не выполняются: проверьте `flute_status` (ошибка, очередь), `flute_debug 1` покажет каждую
  команду; `raw` выключен по умолчанию (`flute_allow_raw 1`) и блокируется встроенным списком, `flute_command_blacklist` и символом `;`.

## Сборка из исходников

Из папки `connect/`:

```bash
bash tools/build.sh                       # AMXX 1.9: все варианты + selftest в dist/
AMXXPC_DIR=/path/to/amxx-1.10/addons/amxmodx/scripting bash tools/build.sh   # компилятор 1.10
python3 tools/package_release.py          # dist/FluteCS16Connect.zip
```

Сборка также создаёт `flute_cs16_selftest.amxx`: он прогоняет самопроверки плагина при загрузке и по команде `flute_selftest`.
