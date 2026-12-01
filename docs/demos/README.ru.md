# FluteCS16Demos

[English version](README.md)

Плагин AMX Mod X для Counter-Strike 1.6: пишет демки матчей через HLTV-прокси, собирает метаданные по
раундам (убийства, хедшоты, урон, чат, счёт, игроки с SteamID64/authid) и загружает всё на HTTP-эндпоинт. Это порт
[плагина демок для CS2](https://github.com/Flute-CMS/flute-cs2/blob/main/docs/demos/README.ru.md) на GoldSrc с теми же шагами загрузки и той же
схемой метаданных: один бэкенд принимает демки CS2, Source
([FluteSourceDemos](https://github.com/Flute-CMS/flute-source)) и CS 1.6.

В GoldSrc нет серверной записи демок, поэтому демку пишет HLTV-прокси, которым плагин управляет через rcon HLTV.
HLTV должен работать на той же машине и писать в папку `cstrike/` этого сервера. Почему так и все
ограничения: [Как идёт запись](#как-идёт-запись) и [Ограничения](#ограничения).

## Возможности

- Запись начинается сама на старте раунда через HLTV (`record` / `stoprecording` по rcon) и останавливается в
  конце карты (интермиссия, смена карты) или по `demos_stoprecord`.
- JSON-метаданные по раундам: убийства (оружие, хедшот), чат, убийства, смерти, урон и хедшоты игроков, счёт.
- Голос: HLTV «слышит» всех игроков (`blockvoice 0` и подмена прослушивания), поэтому голос попадает в `.dem`.
- Загрузка по шагам: `init`, части по 2 МиБ, `complete`, один запрос за раз, повторы через 2/5/15/30/60 с, затем
  паузы по 120 с; ответ 4xx окончательный.
- Восстановление после падения: снимок метаданных пишется каждый раунд, хвосты догружаются на следующей карте.
- Запись, в которую не зашёл ни один живой игрок, удаляется, а не загружается.
- Предупреждение при очереди больше 5 загрузок, ошибка при 64.
- Битые байты UTF-8 (старые клиенты шлют cp1251) вырезаются из ников и чата.
- `demos_status` показывает очередь, состояние HLTV и записи в консоли или через RCON.

## Требования

| Что | Версия |
|---|---|
| HLDS или ReHLDS, Counter-Strike 1.6 | Linux |
| AMX Mod X | 1.9 или 1.10, модули `sockets`, `fakemeta` |
| [AmxxEasyHttp](https://github.com/Next21Team/AmxxEasyHttp/releases) | 1.5.0+ (бинарное тело запроса) |
| HLTV-прокси (`hltv`, идёт в комплекте HLDS) | на той же машине, подключён к этому серверу |

## Установка

1. Поставьте easy_http 1.5.0 (`addons/amxmodx/modules/easy_http_amxx_i386.so` + `data/amxx_easy_http_cacert.pem`),
   при необходимости добавьте `easy_http` в `modules.ini`; включите `sockets` и `fakemeta`.
2. Скачайте `flute-cs16-demos-amxx-<version>.zip` из [Releases](https://github.com/Flute-CMS/flute-cs16/releases), распакуйте в `cstrike/` и добавьте `flute_cs16_demos.amxx` в `configs/plugins.ini`
   (плагин самотеста ставится по желанию).
3. HLTV (`hltv.cfg` рядом с `hltv` в корне HLDS):
   ```
   connect 127.0.0.1:27015
   adminpassword "hltv-secret"
   delay 0
   autoretry 1
   ```
   Запуск: `./hltv` (он сам читает `hltv.cfg`; порт rcon по умолчанию 27020).
4. `addons/amxmodx/configs/plugins/FluteDemos/flute_demos.cfg`:
   ```
   demos_site  "https://ваш-сайт/api/v1/demos/upload"
   demos_token "flute_srv_..."
   demos_hltv_address  "127.0.0.1:27020"
   demos_hltv_password "hltv-secret"
   ```
5. Смените карту. `demos_status` → `hltv_connected=1`, `url=https://...`. Запись начнётся со следующего раунда.

## Настройка

| Cvar | По умолчанию | Описание |
|---|---|---|
| `demos_site` | `""` | Адрес эндпоинта, `https://<сайт>/api/v1/demos/upload`; дописывается `?action=...`. Пусто = демки остаются на диске. |
| `demos_token` | `""` | Токен GameLink этого сервера (`flute_srv_…`). В сеть не уходит, см. «Подписанная загрузка». |
| `demos_allow_http` | `0` | `1` = разрешить `demos_site` с `http://` (только для сайта на этой же машине). |
| `demos_dir` | `addons/amxmodx/data/demos` | Папка относительно `cstrike/`, общая для плагина и HLTV (`record <dir>/<uuid>`). Без `..`, `:`, `\` и `/` в начале (HLTV их не принимает). |
| `demos_hltv_address` | `127.0.0.1:27020` | Адрес rcon HLTV. |
| `demos_hltv_password` | `""` | `adminpassword` HLTV. |
| `demos_voice_capture` | `1` | HLTV слышит всех игроков во время записи. |
| `demos_voice_privacy_notice` | `1` | Флаг `voice.privacy_notice_required` в метаданных. |

Читается на каждой смене карты (`OnConfigsExecuted`). Размер чанка, повторы, таймауты и лимиты очереди такие же, как в
CS2 (`scripting/flute_demos/pure.inc`, `upload.inc`).

## Команды (консоль сервера / RCON)

| Команда | Что делает |
|---|---|
| `demos_status` | `[Demos] queue=N running=0/1 hltv=ip:port hltv_connected=0/1 voice_capture=0/1 url=...`, строка на задачу и текущая запись |
| `demos_record` | начать управляемую запись сейчас (в CS2 это `tv_record` без аргументов) |
| `demos_stoprecord` | остановить, дописать метаданные, поставить загрузку (в CS2 это `tv_stoprecord`) |
| `demos_selftest` | плагин самотеста: прогнать проверки ещё раз |

## Файлы

`cstrike/<demos_dir>/`: `<uuid>-<дата>-<карта>.dem` (пишет HLTV во время записи), `<uuid>.dem` (после остановки;
удаляется после успешной загрузки), `<uuid>.json` (остаётся как история), `<uuid>.rounds` (текущая запись),
`*.json.tmp` (временный).

## Как идёт запись

В GoldSrc нет серверной записи демок: `record` это команда клиента, и ни HLDS, ни ReHLDS, ни ReGameDLL, ни ReAPI не
дают записывать демку. Плагины, которые заставляют записывать клиент каждого игрока, оставляют файлы на компьютерах
игроков. Единственный серверный источник полной демки матча (все игроки, вид зрителя, голос) это HLTV-прокси из
комплекта HLDS, поэтому плагин управляет HLTV и загружает файл, который записал HLTV.

1. Старт раунда → плагин проверяет, что подключён клиент HLTV (`is_user_hltv`), затем по rcon на `demos_hltv_address` с `demos_hltv_password` (`adminpassword` прокси): `blockvoice 0` (захват голоса), `stoprecording`, `record <demos_dir>/<uuid>`. HLTV отвечает `Recording initialized.` и пишет `<demos_dir>/<uuid>-<date>-<map>.dem` относительно своей папки игры.
2. Плагин пишет `<uuid>.json` (снимок каждый раунд) в тот же `demos_dir` относительно `cstrike/` этого сервера. Отсюда требование: оба пути должны вести в одну папку.
3. Карта закончилась (intermission или конец карты) или `demos_stoprecord` → rcon `stoprecording`, файл HLTV переименовывается в `<uuid>.dem` (в Linux переименование безопасно, даже пока HLTV держит файл открытым), пишется итоговый JSON.
4. Загрузка как в CS2: `init` / `chunk` по 2 МиБ / `complete` через easy_http. Смена карты выгружает плагины AMXX и отменяет текущий запрос; проход на следующей карте начинает заново с `init`.

Обмен по rcon с HLTV (`challenge rcon` → `challenge rcon <n>` → `rcon <n> "<pw>" <cmd>`) взят из Valve HLTV 3378 и есть также в HLTV из ReHLDS (`Proxy::ProcessConnectionlessMessage`). В ответе HLTV перед текстом идёт один неинициализированный байт (`ExecuteRcon` отправляет `outputbuf` с 0, а пишет с 1); если он равен 0, ответ пустой, поэтому пустой ответ на `record` перепроверяется через `status`.

## Ограничения

- HLTV на том же хосте и пишет в папку `cstrike/` этого сервера: установите `hltv` в корень HLDS (он идёт вместе с HLDS) или сделайте symlink либо NFS-монтирование его папки, чтобы `cstrike/<demos_dir>` был тем же каталогом. Только Linux (из-за переименования открытого файла в шаге 3; сама загрузка переносима).
- Один выделенный HLTV на игровой сервер, подключённый к нему (`connect <ip:port>` в `hltv.cfg`, `autoretry 1`). Плагин отправляет `stoprecording` при каждом старте карты и перед каждой записью, вручную на нём не записывайте.
- `delay 0` на этом HLTV. HLTV записывает задержанный поток: при задержке по умолчанию к моменту `stoprecording` в конце карты последних `delay` секунд матча в файле нет.
- На HLTV должен быть задан `adminpassword`; это пароль rcon (`demos_hltv_password`).
- rcon синхронный (до 250 мс на шаг, когда HLTV не отвечает). После неудачного старта плагин не повторяет попытку до следующей карты, поэтому мёртвый прокси стоит около секунды за карту.
- Загрузка идёт, пока идёт карта; очень большая демка на медленном канале, не успевшая загрузиться за одну карту, на следующей начинается заново с `init`.
- Нужен AMX Mod X 1.9/1.10 с модулями `sockets` и `fakemeta` и easy_http 1.5.0+ (`ezhttp_option_append_body_binary`: строки AMXX упираются в нативный буфер 16 КиБ и обрываются на NUL, поэтому тело формы и бинарные части передаются потоком байтов).

## Отличия метаданных от CS2

Всё, что не перечислено, совпадает со [схемой метаданных](https://github.com/Flute-CMS/flute-cs2/blob/main/docs/demos/reference.ru.md#схема-метаданных) плагина для CS2.

| Поле | CS2 | CS 1.6 |
|---|---|---|
| `platform` | нет | `"goldsrc"` (новое, необязательное; отсутствие = `"cs2"`) |
| `game` | нет | папка мода: `"cstrike"` (или `"czero"`) |
| `match_id` | — | необязательное; id `sync.match`, который был у плагина связи Flute (`flute_cs16_connect`) в момент начала записи (если его не было, запрашивается снова при первом старте раунда), до 64 символов. Хранится в снимке `<uuid>.json`, поэтому загрузка, законченная или восстановленная на более поздней карте, его сохраняет. Отсутствует без плагина связи или без матча. |
| `map_source` | — | необязательное `{"fastdl":"<sv_downloadurl>","size":<bytes>,"crc32":"<8 hex>"}`, когда `sv_downloadurl` это адрес http(s): `size` и `crc32` (IEEE, `hash_file`) файла `maps/<map>.bsp`, снятые при начале записи. Платформа сайта скачивает оттуда нестандартную карту, чтобы нарисовать её радар. |
| `end_time`, `ct_score`, `t_score` | только в итоговом JSON | так же; счёт берётся из сообщения `TeamScore` |
| объекты игроков (жертва и атакующий в событиях, чат, `players[]`, `participants[]`) | `name`, `steamid64` | плюс `authid` (исходный id GoldSrc: `STEAM_0:1:…`, `VALVE_…`, `STEAM_ID_LAN`). `steamid64` равен `"0"` у клиентов без Steam. |
| `participants` | только игроки Steam | каждый настоящий игрок (не боты и не HLTV), в том числе без Steam, иначе сервер без Steam отбрасывал бы каждую демку как пустую. Есть и при выключенном голосе. |
| `rounds[].round_num` | сыгранные раунды | победы CT + победы T на текущий момент (в 1.6 нет счётчика сыгранных раундов) |
| `rounds[].warmup` | из правил игры | всегда `false` (в 1.6 нет разминки) |
| `rounds[].winner` | `"CT"`/`"T"`/`""` | по радиосообщению конца раунда (`%!MRAD_ctwin` / `terwin` / `rounddraw` → `""`) |
| `rounds[]` | добавляется, если в раунде есть убийства | добавляется, если есть убийства или чат |
| `players[].team` | `"CT"`/`"T"` | команда 2 → `"CT"`, команда 1 → `"T"`; зрители не перечисляются |
| `players[].data` | 13 показателей матча CS2 | `kills`, `deaths`, `damage`, `headshot_kills`, которые плагин считает по `DeathMsg`/`Damage` с начала записи. Без `assists` (в GoldSrc нет события помощи) и без экономических показателей CS2. |
| `events[].data` | полный набор CS2 | `victim`, `attacker`, `assister` (всегда `null`), `weapon`, `headshot` |
| `voice.storage` / `capture_source` | `embedded_in_sourcetv_demo` / `SourceTV/GOTV` | `embedded_in_hltv_demo` / `HLTV` |
| `voice.server_auto_config` | 4 cvar SourceTV | `["blockvoice 0 (HLTV rcon)"]` |
| `voice.sourcetv_listen_all` | SourceTV принудительно слышит игроков | ключ оставлен для совместимости; здесь принудительно слышит игроков HLTV (переопределение `Voice_SetClientListening`) |
| `voice.playback_console` | cvar CS2 | нет |
| `voice.participants[].slot` | слот игрока | индекс клиента − 1 |

## Бэкенд

Протокол загрузки и схема метаданных: разделы [Протокол загрузки](https://github.com/Flute-CMS/flute-cs2/blob/main/docs/demos/reference.ru.md#протокол-загрузки) и
[Схема метаданных](https://github.com/Flute-CMS/flute-cs2/blob/main/docs/demos/reference.ru.md#схема-метаданных) справочника плагина для CS2. Плагин добавляет
`platform: "goldsrc"`, `game: "cstrike"` и `authid` у объектов игроков, см.
[Отличия метаданных от CS2](#отличия-метаданных-от-cs2). `demos/tools/mock_demos.py` в этом репозитории служит рабочим
эталонным приёмником.

### Подписанная загрузка

Маршруты загрузки закрыты тем же guard, что и GameLink: ни `X-API-KEY`, ни
`Authorization`. Каждый запрос несёт `X-Flute-Key` (первые 32 hex от sha256(K), K = sha256(токена)),
`X-Flute-Timestamp`, свежий `X-Flute-Nonce` и `X-Flute-Signature`: HMAC-SHA256 с K от времени, `POST`, пути с query,
sha256 точных байтов тела и nonce. Каждый ответ имеет вид `{"signed", "signature"}`, подпись берётся над nonce, статусом и внутренним телом
(`{"ok":true}` или конверт ошибки); ответ без верной подписи считается сбоем сети и повторяется, обычный `401` значит, что
сайт не знает токен. Пока запрос собирается, тело дублируется в `<uuid>.body`, чтобы хэш считал `hash_file`; файл
удаляется до отправки.

С плагином связи Flute (`flute_cs16_connect`) на сервере каждая запись получает `match_id` текущего матча, и сайт
привязывает демку к матчу точно. Без него поле просто не пишется, остальное работает как раньше.

## Если что-то не так

| Строка лога или признак | Причина |
|---|---|
| `no HLTV connected` (раз за карту) | К серверу не подключён клиент HLTV. Проверьте `connect` и `autoretry 1` в `hltv.cfg`. |
| `HLTV did not start recording` (раз за карту) | Неверный `demos_hltv_password` или HLTV недоступен по `demos_hltv_address`. |
| `discarding <uuid> — no players connected` | За время записи играли только боты; такие демки удаляются намеренно. |
| В конце матча не хватает последних секунд | HLTV пишет с задержкой; поставьте `delay 0` в `hltv.cfg`. |
| `<stage> http=401 (terminal)` | Сайт не знает токен из `demos_token`. |

## Что ещё не проверено

Запись с живым игроком (данные раундов, убийств и чата, загрузка живой демки HLTV, голос) на живом сервере ещё не запускалась.

## Сборка из исходников

Из папки `demos/`:

```
bash tools/build.sh                                  # AMXX 1.9 (AMXX_BRANCH=1.10 для 1.10)
python3 tools/package_release.py                     # dist/FluteCS16Demos.zip
```

## Лицензия

GPL-3.0, см. [LICENSE](https://github.com/Flute-CMS/flute-cs16/blob/main/LICENSE).
