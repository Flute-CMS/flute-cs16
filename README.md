# Flute CMS CS 1.6 Bridge

AMX Mod X плагин для Counter-Strike 1.6, который связывает игровой сервер с Flute CMS.

Плагин отвечает за серверную часть интеграции: синхронизацию игроков и прав, heartbeat сервера, блокировки чата и голоса, меню gag/mute, очередь команд из CMS и audit events.

В комплекте также есть отдельный плагин кланов `flutecms_cs16_clans.amxx`: клан-профиль игрока, создание клана, топы по credits/kills/deaths/KDR, клан-чат, заявки/приглашения, роли, управление участниками, настройки клана, казна, клан-тег, shop-бонусы HP/armor/damage/speed/gravity/silent, перевод кредитов и отправка damage/kills/deaths/credits в Flute CMS.

## Что умеет

- Регистрирует сервер в Flute CMS по токену.
- Отправляет heartbeat: карта, hostname, онлайн игроки, SteamID/IP/name, команда, ping, score.
- Загружает права игрока из Flute CMS по `STEAM_`, `VALVE_`, IP и нику.
- Поддерживает gag/mute для чата, голоса или сразу обоих каналов.
- Сохраняет длительные блокировки через API.
- Не дает админам с меньшим уровнем снимать блокировки админов выше уровнем.
- Дает команды `/gag`, `/mute`, `/sorry`, `amx_gagmenu`.
- Поддерживает персональный mute по типам: chat, voice или chat+voice.
- Повторяет routing `sv_alltalk` 0..5 для чата и голоса, включая grace time после смерти.
- Реализует `+teamvoice`: живые противники не слышат командный голос.
- Умеет автоматически блокировать голос за spam voice.
- Поддерживает обычную engine-сборку, Revoice/ReAPI-сборку и VTC API-сборку.
- Экспортирует natives для сторонних AMXX-плагинов.
- Имеет compatibility include для chat/voice/menu/vote плагинов: `flutecms_cs16_compat.inc`.
- Отдельный clan-плагин экспортирует `flutecms_cs16_clans.inc`.

## Требования

- AMX Mod X 1.8.3+, рекомендуется AMXX 1.9+.
- AMXX modules: `json`, `easy_http`.
- Для обычной сборки: AMXX `engine`.
- Для Revoice: совместимые версии ReHLDS, ReGameDLL и ReAPI.
- Для VTC API: VoiceTranscoder/VTC_Api.

## Быстрая установка

Скопируйте на сервер:

```text
addons/amxmodx/plugins/flutecms_cs16_bridge.amxx
addons/amxmodx/plugins/flutecms_cs16_bridge_revoice.amxx
addons/amxmodx/plugins/flutecms_cs16_bridge_vtc.amxx
addons/amxmodx/plugins/flutecms_cs16_clans.amxx
addons/amxmodx/configs/plugins/FluteCMS/flutecms_cs16_bridge.cfg
addons/amxmodx/configs/plugins/FluteCMS/flutecms_cs16_clans.cfg
addons/amxmodx/data/lang/flutecms_cs16_bridge.txt
addons/amxmodx/data/lang/flutecms_cs16_clans.txt
addons/amxmodx/scripting/include/flutecms_cs16_bridge.inc
addons/amxmodx/scripting/include/flutecms_cs16_compat.inc
addons/amxmodx/scripting/include/flutecms_cs16_clans.inc
```

В `plugins.ini` подключайте только один бинарник: обычный `flutecms_cs16_bridge.amxx`, Revoice/ReAPI `flutecms_cs16_bridge_revoice.amxx` или VoiceTranscoder/VTC_Api `flutecms_cs16_bridge_vtc.amxx`.

Кланы подключаются отдельно:

```text
flutecms_cs16_clans.amxx
```

Добавьте в `addons/amxmodx/configs/plugins.ini`:

```text
flutecms_cs16_bridge.amxx
```

Заполните в конфиге два обязательных значения:

```cfg
flute_api_base "https://your-domain.example/api/cs16"
flute_server_token "long-random-token-from-flute"
```

Основной конфиг специально короткий. Все дополнительные CVAR описаны в [docs/config-reference.md](docs/config-reference.md).

Если установлен plugin кланов, его `flute_clans_api_base` и `flute_clans_server_token` можно оставить пустыми: он возьмет URL и token из bridge-конфига.

## Сборка

Собрать engine и Revoice/ReAPI варианты:

```bash
bash tools/build.sh
```

На Linux/WSL компилятору AMXX нужен 32-bit runtime. Для Ubuntu:

```bash
sudo dpkg --add-architecture i386
sudo apt-get update
sudo apt-get install -y libc6:i386 libstdc++6:i386 unzip
```

Собрать ZIP для релиза:

```bash
python3 tools/package_release.py
```

Ручная AMXX-сборка:

```bash
amxxpc flutecms_cs16_bridge.sma -iinclude
```

Revoice/ReAPI:

```bash
amxxpc flutecms_cs16_bridge.sma FLUTE_USE_REAPI_VTC=1 -iinclude -i/path/to/reapi/include
```

VTC API:

```bash
amxxpc flutecms_cs16_bridge.sma FLUTE_USE_VTC_API=1 -iinclude
```

## Проверка

Проверить API contract и запуск плагина на Docker CS 1.6:

```bash
python3 tools/validate_integration.py
```

Проверить только запуск HLDS/AMXX/плагина:

```bash
python3 tools/validate_cs16_server.py
```

Проверить Revoice/ReAPI бинарь:

```bash
python3 tools/validate_cs16_server.py --revoice --container flute-cs16-validation-revoice --port 27017
```

Проверка поднимает mock Flute API, дергает API endpoints, запускает HLDS в Docker, проверяет загрузку AMXX, `easy_http`, плагина, отсутствие AMXX runtime errors и отсутствие crash/restart за время проверки.

## API Flute CMS

Плагину нужны endpoints:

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

Полный контракт: [docs/flute-api-contract.md](docs/flute-api-contract.md).

Контракт кланов: [docs/clans-api-contract.md](docs/clans-api-contract.md).

Инструкция по кланам: [docs/clans-integration-ru.md](docs/clans-integration-ru.md), [docs/clans-integration-en.md](docs/clans-integration-en.md).

Что нужно реализовать на стороне Flute CMS перед production: [docs/flute-backend-checklist.md](docs/flute-backend-checklist.md).

## Совместимость со сторонними плагинами

Для новых интеграций используйте основной include. Он дает стабильные enum, result-коды, forwards и доступ к полному состоянию блока:

```pawn
#include <flutecms_cs16_bridge>

if (!flute_can_send_chat(id)) {
    return PLUGIN_HANDLED;
}

new FluteResult:result = flute_block_user_ex(target, admin, 600, FluteBlock_Both, "Spam", true);
```

Для короткой адаптации существующих chat/voice/menu/vote/admin плагинов есть wrapper:

```pawn
#include <flutecms_cs16_compat>

if (!cs16link_can_chat(id)) {
    return PLUGIN_HANDLED;
}
```

Доступны проверки chat/voice, routing-проверки receiver/sender, personal mute API, причина/время/админ блока, создание, exact-update и частичное снятие блокировок с кодами ошибок, событие `OnFluteCommsChanged`, а также командные алиасы `amx_gag`, `amx_ungag`, `amx_mute`, `amx_unmute`. Подробности: [docs/plugin-compatibility.md](docs/plugin-compatibility.md).

## CI/CD

В репе есть GitHub Actions:

- `.github/workflows/ci.yml` - сборка обеих AMXX-версий, API contract validation, загрузка artifacts.
- `.github/workflows/release.yml` - сборка и публикация release assets при пуше тега `v*`.

В workflow используются только `bash` и `python3`.
