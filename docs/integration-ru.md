# Интеграция Flute CMS CS 1.6 Bridge

Документ описывает установку AMXX-плагина, контракт API Flute CMS и проверку перед production.

## Что делает плагин

- Синхронизирует сервер CS 1.6 с Flute CMS через HTTP API.
- Передает heartbeat, карту, hostname и список игроков.
- Загружает права игрока по `SteamID/IP/name`.
- Поддерживает `STEAM_`, `VALVE_`, `LAN`, `PENDING`.
- Создает, изменяет и удаляет chat/voice блокировки.
- Блокирует чат, голос, персональный mute по типам и spam voice.
- Повторяет routing `sv_alltalk` 0..5 для чата и голоса.
- Дает меню `/gag`, `amx_gagmenu`, `/mute`, `/sorry`.
- Принимает очередь команд из Flute CMS.
- Отправляет audit events на `/events`.
- Имеет публичные natives для сторонних AMXX-плагинов.

## Требования

- AMX Mod X `1.8.3+`, рекомендуется `1.9.0+`.
- AMXX modules: `json`, `easy_http`.
- Для базовой voice-блокировки: AMXX `engine`.
- Для Revoice/ReAPI варианта: актуальные ReHLDS/ReGameDLL/ReAPI одной совместимой линейки.
- Для VTC API варианта: VoiceTranscoder/VTC_Api и сборка с `FLUTE_USE_VTC_API=1`.

## Установка

1. Скомпилируйте нужный вариант. Самый простой способ:

```bash
bash tools/build.sh
```

На Linux/WSL компилятору AMXX нужен 32-bit runtime:

```bash
sudo dpkg --add-architecture i386
sudo apt-get update
sudo apt-get install -y libc6:i386 libstdc++6:i386 unzip
```

Готовые `.amxx` появятся в `dist/`.

Ручная сборка Revoice/ReAPI, если используете свой AMXX compiler:

```bash
amxxpc flutecms_cs16_bridge.sma FLUTE_USE_REAPI_VTC=1 -iinclude -i/path/to/reapi/include
```

2. Скопируйте файлы на сервер:

```text
addons/amxmodx/plugins/flutecms_cs16_bridge.amxx
addons/amxmodx/plugins/flutecms_cs16_bridge_revoice.amxx
addons/amxmodx/plugins/flutecms_cs16_bridge_vtc.amxx
addons/amxmodx/configs/plugins/FluteCMS/flutecms_cs16_bridge.cfg
addons/amxmodx/data/lang/flutecms_cs16_bridge.txt
addons/amxmodx/scripting/include/flutecms_cs16_bridge.inc
addons/amxmodx/scripting/include/flutecms_cs16_compat.inc
```

Скопируйте все бинарники или только нужный, но в `plugins.ini` подключайте один вариант:

- `flutecms_cs16_bridge.amxx` - обычный engine voice.
- `flutecms_cs16_bridge_revoice.amxx` - Revoice/ReAPI.
- `flutecms_cs16_bridge_vtc.amxx` - VoiceTranscoder/VTC_Api.

3. Добавьте в `addons/amxmodx/configs/plugins.ini`:

```text
flutecms_cs16_bridge.amxx
```

4. Настройте API:

```cfg
flute_api_base "https://site.example/api/cs16"
flute_server_token "long-random-server-token"
```

## Основные CVAR

Основной конфиг специально короткий. Обычно достаточно заполнить URL, token, меню gag и включение chat/voice. Все дополнительные параметры описаны в [config-reference.md](config-reference.md).

## API endpoints

Полный контракт описан в [flute-api-contract.md](flute-api-contract.md).

Плагин использует:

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

Все запросы должны принимать:

```http
Authorization: Bearer <flute_server_token>
X-Flute-Plugin: flutecms-cs16-bridge
Content-Type: application/json
```

## Безопасность

- Используйте только HTTPS между сервером и Flute CMS.
- Токен должен быть длинным, случайным и привязанным к конкретному серверу.
- Не логируйте `flute_server_token`.
- Ограничьте API rate limit'ами и allowlist'ом IP серверов, если возможно.
- Оставьте `flute_queue_allow_raw "0"`, если нет строгой необходимости.
- Если raw-команды включены, держите короткий `flute_queue_allow_prefixes`; опасные команды дополнительно блокируются в коде.
- Flute CMS должен проверять права администратора на своей стороне до постановки команды в queue.
- API должен хранить audit trail для create/update/delete comms и queue complete.

## Проверка

Сборка без warning:

```bash
bash tools/build.sh
```

Полный mock API + Docker CS 1.6 validation:

```bash
python3 tools/validate_integration.py
```

Revoice/ReAPI validation:

```bash
python3 tools/validate_cs16_server.py --revoice --wait-seconds 18
```

Текущий validation поднимает mock Flute API, прогоняет все HTTP endpoints напрямую, запускает HLDS в Docker, проверяет загрузку AMXX/easy_http/плагина, отсутствие AMXX runtime errors, отсутствие crash/restart и реальные запросы плагина: `/server`, `/server/heartbeat`, `/commands/queue`, `/commands/{id}/complete`, `/events`.

В Docker-образе `timoxo/cs1.6:2.0.0823` нет подключенного живого клиента/бота, поэтому `/players/access` и `/comms/active` проверяются прямым API contract test. Для полного live-player теста на production-like стенде добавьте PodBot или реальный клиент и проверьте вход игрока, `/gag`, `/mute`, голос и чат.

## Совместимость со сторонними плагинами

Для новых AMXX-интеграций подключайте `flutecms_cs16_bridge.inc`. Для быстрых адаптаций старых chat/voice/menu/vote/admin плагинов подключайте `flutecms_cs16_compat.inc`.

Основные точки интеграции:

- `flute_can_send_chat(id)` и `flute_can_use_voice(id)` для кастомных чатов и voice-хелперов.
- `flute_can_receive_comms(receiver, sender, type, team_only)` для плагинов, которые сами форматируют чат или голос.
- `flute_get_personal_mute(...)` и `flute_set_personal_mute(...)` для своих mute-меню.
- `flute_block_user_ex(...)` и `flute_unblock_user_ex(...)` для vote gag/mute и админских меню; возвращают `FluteResult`, а не только `true/false`.
- `flute_get_user_block_info(...)` для меню, HUD и логов.
- `OnFluteCommsChanged(...)` для синхронизации кеша при создании, снятии или истечении блока.
- `amx_gag`, `amx_ungag`, `amx_mute`, `amx_unmute` как командные алиасы.

Подробный контракт для сторонних плагинов: [plugin-compatibility.md](plugin-compatibility.md).

## Revoice/ReAPI

Revoice/ReAPI сборка компилируется отдельно. На production сервере версии ReHLDS, ReGameDLL и ReAPI должны совпадать по ожидаемым API minor versions. Если в логах есть сообщения вида `ReHLDS API minor version mismatch` или `ReGameDLL API minor version mismatch`, обновите серверные бинарники. В Docker validation такие warning'и относятся к базовому образу и не означают ошибку AMXX-плагина.

## Диагностика

- `flute_status` - состояние bridge, server id и voice backend.
- `flute_players` - JSON-снимок игроков.
- AMXX logs: `addons/amxmodx/logs/`.
- Включите `flute_debug "1"` только на время диагностики.
- Если API недоступен, плагин не должен крашить сервер; он логирует ошибку и уходит в backoff.
