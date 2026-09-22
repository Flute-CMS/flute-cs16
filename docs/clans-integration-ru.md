# Интеграция Flute CMS CS 1.6 Clans

`flutecms_cs16_clans.amxx` - отдельный AMXX-плагин кланов для CS 1.6. Он не хранит MySQL на HLDS и работает как тонкий клиент к Flute CMS API.

## Функции

- Профиль клана игрока при входе.
- Тег, название, роль и permissions игрока.
- Топ кланов через игровое меню: credits, kills, deaths, KDR.
- Список участников клана.
- Клан-чат `/c сообщение`.
- Создание клана: `/cclan <название>`.
- Включение/выключение клан-тега: `/ctag`.
- Клановый магазин: `/clanshop`, `/clanbuy <health|armor|damage|speed|gravity|silent>`.
- Кредиты клана за убийства и смерти.
- Казна клана: `/clandonate <количество>`, `/clanwithdraw <количество>`.
- Перевод кредитов между кланами: `/clantransfer <id или tag> <количество>`.
- Настройки клана: `/clanset <name|tag|description|status> <значение>`.
- Health/armor бонусы клана на возрождении.
- Приглашение игрока: `/claninvite <player>`.
- Заявка на вступление: `/clanjoin <id или tag>`.
- Принять/отклонить заявку: `/clanaccept <player>`, `/clanreject <player>`.
- Исключить игрока: `/clankick <player>`.
- Изменить роль: `/clanrole <player> <role>`.
- Выйти из клана: `/clanleave`.
- Агрегация damage/kills/deaths для рейтинга клана.
- Public natives для сторонних AMXX-плагинов.

## Установка

Скопируйте:

```text
addons/amxmodx/plugins/flutecms_cs16_clans.amxx
addons/amxmodx/configs/plugins/FluteCMS/flutecms_cs16_clans.cfg
addons/amxmodx/data/lang/flutecms_cs16_clans.txt
addons/amxmodx/scripting/include/flutecms_cs16_clans.inc
```

Добавьте в `addons/amxmodx/configs/plugins.ini`:

```text
flutecms_cs16_clans.amxx
```

Плагин кланов по-прежнему работает со старым API кланов (`<site>/api/cs16/clans/...`), а не с Flute Link, поэтому FluteCS16Connect его не настраивает. Заполните его собственные значения (пустые берутся только из устаревших cvar `flute_api_base` / `flute_server_token`, которые FluteCS16Connect больше не выставляет):

```cfg
flute_clans_api_base "https://site.example/api/cs16"
flute_clans_server_token "long-random-token"
```

Часто меняемые настройки:

```cfg
flute_clans_create_enabled "1"
flute_clans_create_cooldown_seconds "86400"
flute_clans_create_ttl_days "30"
flute_clans_credits_per_kill "1"
flute_clans_credits_per_death "-1"
flute_clans_shop_enabled "1"
flute_clans_max_health "150"
flute_clans_max_armor "150"
flute_clans_max_damage_bonus_percent "25"
flute_clans_max_speed_bonus_percent "20"
flute_clans_min_gravity_percent "70"
```

## Permissions

Плагин понимает permissions из API:

- `leader`
- `invite`
- `accept`
- `kick`
- `role`

Если API вернул роль `leader`, `deputy` или `elder`, базовые permissions будут выставлены автоматически. Явный массив `permissions` может дополнить права.

## Natives

```pawn
#include <flutecms_cs16_clans>

flute_clans_ready()
flute_clans_get_player_clan_id(id)
flute_clans_get_player_clan_name(id, buffer, charsmax(buffer))
flute_clans_get_player_clan_tag(id, buffer, charsmax(buffer))
flute_clans_get_player_role(id, buffer, charsmax(buffer))
flute_clans_has_permission(id, FluteClanPerm_Invite)
flute_clans_is_tag_active(id)
flute_clans_get_player_credits(id)
flute_clans_get_treasury(id)
flute_clans_get_health_bonus(id)
flute_clans_get_armor_bonus(id)
flute_clans_get_damage_bonus(id)
flute_clans_get_speed_bonus(id)
flute_clans_get_gravity_percent(id)
flute_clans_has_silent_steps(id)
flute_clans_reload_player(id)
```

## API

Полный контракт: [clans-api-contract.md](clans-api-contract.md).
