<a href="https://flute-cms.com">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset=".github/banner-dark.png">
    <img alt="flute-cs16, плагин для Flute CMS" src=".github/banner-light.png">
  </picture>
</a>

<p align="center">
  Связывает сервер Counter-Strike 1.6 с сайтом на Flute CMS через AMX Mod X и записывает демки матчей через HLTV. Сервер сам ходит на сайт по HTTPS, порты открывать не нужно.
</p>

<p align="center">
  <a href="LICENSE"><img alt="License: GPL-3.0" src="https://img.shields.io/badge/license-GPL--3.0-blue"></a>
  <a href="https://www.amxmodx.org"><img alt="AMX Mod X" src="https://img.shields.io/badge/AMX%20Mod%20X-1.9%20%7C%201.10-555"></a>
</p>

<p align="center"><a href="README.md">English</a> · <b>Русский</b></p>

<p align="center">
  <img src=".github/demo.gif" width="420" alt="Меню сайта в скине AMX Mod X, как его показывает предпросмотр в админке">
</p>

## Что умеет

- <img src=".github/icons/server-square.svg" width="18" height="18" align="top"> Передаёт сайту карту, игроков онлайн (SteamID, пинг, фраги, группы) и текущий матч со счётом.
- <img src=".github/icons/programming.svg" width="18" height="18" align="top"> Выполняет команды сайта: консольные команды, кик, сообщения в чат и HUD, gag и mute, баны, группы через флаги AMXX или ваш VIP-плагин, валюту через шаблон команды. Повторно присланная команда не выполняется дважды.
- <img src=".github/icons/bell.svg" width="18" height="18" align="top"> Сообщает о смертях и раундах, шлёт `player.stats`, а также gag, mute и баны Fresh Bans / Lite Bans, выданные на сервере.
- <img src=".github/icons/link-round.svg" width="18" height="18" align="top"> `/link КОД` привязывает аккаунт, `/login` даёт одноразовую ссылку для входа, `/balance` показывает баланс на сайте.
- <img src=".github/icons/flag.svg" width="18" height="18" align="top"> `/report` отправляет жалобу с матчем, раундом, счётом и последними строками чата игрока.
- <img src=".github/icons/widget.svg" width="18" height="18" align="top"> `/menu` (`/flute`) открывает меню сайта в игре.

## Что нужно на сайте

| Функция плагина | Модуль сайта | Цена |
|---|---|---|
| Привязка аккаунта, ссылка для входа, баланс, меню сайта, игроки онлайн | Ядро Flute | бесплатный |
| Баны, муты и гэги | [Sentinel](https://flute-cms.com) | платный |
| Статистика игроков | [Stats](https://flute-cms.com) | бесплатный |
| Жалобы на игроков | [Reports](https://flute-cms.com) | платный |
| Выдача групп и привилегий | [GiveCore](https://flute-cms.com) | бесплатный |
| Демки: запись, просмотр, 2D- и 3D-повтор | [Demos](https://flute-cms.com) | платный |

## Требования

- AMX Mod X 1.9 или 1.10.
- [AmxxEasyHttp](https://github.com/Next21Team/AmxxEasyHttp/releases) (`easy_http`) 1.4.0 или новее, для демок 1.5.0 или новее.
- Для управления голосом одно из трёх: чистый движок, ReHLDS + ReAPI + Revoice или VoiceTranscoder.

## Установка

1. Скачайте `flute-cs16-amxx-1.0.0.zip` из [Releases](https://github.com/Flute-CMS/flute-cs16/releases) и распакуйте в `cstrike/`.
2. Добавьте одну сборку в `addons/amxmodx/configs/plugins.ini`: `flute_cs16_connect.amxx` (чистый движок), `flute_cs16_connect_revoice.amxx` (Revoice) или `flute_cs16_connect_vtc.amxx` (VoiceTranscoder). `easy_http` должен быть включён в `modules.ini`.
3. На сайте: Админка → Серверы → ваш сервер → **GameLink** → скопируйте токен.
4. В консоли сервера:

   ```
   flute_setup https://ваш-сайт.example flute_srv_xxxxxxxx
   ```

   Команда перепишет `flute_connect.cfg` и сразу синхронизируется. Проверка: `flute_status`.

## Настройки

`addons/amxmodx/configs/plugins/FluteConnect/flute_connect.cfg`. Что меняют в первую очередь:

| cvar | По умолчанию | Смысл |
|---|---|---|
| `flute_allow_raw` | `0` | выполнять консольные команды сайта |
| `flute_allow_http` | `0` | разрешить адрес сайта с `http://` (только для сайта на этой же машине) |
| `flute_group_forbidden_flags`, `flute_group_forbidden_names` | `lh`, `root,rcon,owner,superadmin` | флаги AMXX и имена групп, которые сайт никогда не выдаёт |
| `flute_ban_cmd`, `flute_unban_cmd` | `amx_ban …`, `amx_unban …` | команды для `ban.apply` и `ban.lift` |
| `flute_group_vip_add_cmd`, `flute_group_vip_remove_cmd` | `""` | команды вашего VIP-плагина для групп `vip:<имя>` |
| `flute_economy_deposit_cmd`, `flute_economy_withdraw_cmd` | `""` | команды вашего магазина; пусто значит, что `economy.*` сайту не предлагается |

Токен не покидает сервер: в каждом запросе id ключа и подпись, а из неподписанного ответа плагин ничего не выполняет. `flute_setup` работает только в консоли сервера.

Роли сайта переводятся во флаги AMXX в `flute_groups.ini`. Все cvar, команды, интеграции, игроки без Steam и решение проблем: [docs/connect](docs/connect/README.ru.md).

## Демки

Для просмотра и работы демок на сайте нужен платный модуль [Demos](https://flute-cms.com).

Второй плагин записывает демки матчей через HLTV-прокси, добавляет данные по раундам (убийства, хедшоты, урон, чат, счёт) и загружает их на сайт. Протокол загрузки тот же, что у записи демок для CS2 и Source. HLTV должен работать на той же машине и писать в папку `cstrike/` этого сервера.

1. Скачайте `flute-cs16-demos-amxx-1.0.0.zip` из [Releases](https://github.com/Flute-CMS/flute-cs16/releases), распакуйте в `cstrike/` и добавьте `flute_cs16_demos.amxx` в `plugins.ini`. Нужны `easy_http` 1.5.0 или новее, `sockets` и `fakemeta`.
2. Запустите рядом с сервером HLTV-прокси с `connect 127.0.0.1:27015` и `adminpassword` в `hltv.cfg`.
3. Заполните `addons/amxmodx/configs/plugins/FluteDemos/flute_demos.cfg`: `demos_site`, `demos_token`, `demos_hltv_address`, `demos_hltv_password`.
4. Смените карту. `demos_status` покажет `hltv_connected=1`, а со следующего раунда начнётся запись.

Подробности и ограничения записи на GoldSrc: [docs/demos](docs/demos/README.ru.md).

## Ссылки

[Flute CMS](https://flute-cms.com) · [Все плагины](https://github.com/Flute-CMS) · [Документация связи](docs/connect/README.ru.md) · [Документация демок](docs/demos/README.ru.md) · Лицензия: [GPL-3.0](LICENSE)
