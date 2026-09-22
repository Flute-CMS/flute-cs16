# Совместимость со сторонними AMXX-плагинами

Этот плагин можно использовать как центральный источник gag/mute для кастомных чатов, vote gag, меню админов, voice-хелперов, статистики и старых локальных gag/mute решений.

FluteCS16Connect сохраняет API бывшего FluteCMS CS16 Bridge без изменений: те же natives, forwards, include-файлы
и имя библиотеки `flutecms_cs16_bridge` (дополнительно зарегистрирована `flute_cs16_connect`). Что изменилось по смыслу:

- блокировки хранятся локально (`addons/amxmodx/data/flute_connect_state.json`, по SteamID), а не в API сайта;
  `block_id` / `flute_get_user_block_id()` теперь всегда `0`;
- `flute_is_ready()` / `OnFluteReady(server_id)` — первая успешная синхронизация с Flute Link (`POST /link/sync`);
  движок блокировок работает и без неё, `FluteResult_NotReady` больше не возвращается;
- `OnFluteAccessLoaded`: `user_id` — id привязанного аккаунта сайта (0 если не привязан), `admin_level` — наибольший
  `priority` ролей игрока, `flags` — итоговые флаги Flute (роли + выданные группы, см. `flute_groups.ini`),
  `services` — имена ролей в виде `,VIP,Admin,`; `flute_user_has_service(id, "VIP")` проверяет роль;
- `flute_reload_user(id)` перечитывает локальную блокировку, флаги и карточку игрока с сайта.

## Основной include

```pawn
#include <flutecms_cs16_bridge>
```

### Проверки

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

### Информация о блокировке

```pawn
flute_get_user_block_id(id)
flute_get_user_block_type(id)
flute_get_user_block_expire(id)
flute_get_user_block_length(id)
flute_get_user_block_reason(id, reason, charsmax(reason))
flute_get_user_block_admin(id, admin, charsmax(admin))
```

### Управление блокировками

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

## Compatibility include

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

## Forwards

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

## Командные алиасы

Для совместимости с локальными gag/mute меню доступны команды:

```text
flute_gag <target> <minutes> <chat|voice|both> <reason>
flute_ungag <target>
amx_gag <target> <minutes> <chat|voice|both> <reason>
amx_ungag <target>
amx_mute <target> <minutes> <reason>
amx_unmute <target>
```

## Рекомендации

- Кастомный чат должен вызывать `flute_can_send_chat(id)` до отправки сообщения.
- Voice/helper плагины должны проверять `flute_can_use_voice(id)`.
- Vote gag плагины должны вызывать `flute_block_user(...)`, а не держать отдельную БД блокировок.
- Админские меню могут использовать `flute_get_user_block_reason` и `flute_get_user_block_expire` для отображения статуса.
