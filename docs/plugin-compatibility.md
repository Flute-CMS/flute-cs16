# Совместимость со сторонними AMXX-плагинами

Этот плагин можно использовать как центральный источник состояния gag/mute для других AMXX-плагинов: кастомных чатов, vote gag, меню админов, voice-хелперов и статистики.

## Основной include

```pawn
#include <flutecms_cs16_bridge>
```

### Проверки

```pawn
flute_is_ready()
flute_can_send_chat(id)
flute_can_use_voice(id)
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

`length_seconds = 0` означает бессрочно. Блокировки короче `flute_comms_persist_min_seconds` остаются локальными на карту.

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
cs16link_is_blocked(id, FLUTE_COMM_BOTH)
cs16link_block(id, admin, 600, FLUTE_COMM_BOTH, "Spam")
cs16link_unblock(id, admin)
cs16link_block_expire(id)
cs16link_block_reason(id, reason, charsmax(reason))
```

## Forwards

```pawn
forward OnFluteReady(server_id);
forward OnFluteAccessLoaded(index, user_id, admin_level, const flags[], const services[]);
forward OnFluteUserBlockAction(index, admin, FluteBlockType:type, bool:created);
```

Пример:

```pawn
public OnFluteUserBlockAction(index, admin, FluteBlockType:type, bool:created)
{
    // Обновить кеш своего chat/voice плагина.
}
```

## Рекомендации

- Кастомный чат должен вызывать `flute_can_send_chat(id)` до отправки сообщения.
- Voice/helper плагины должны проверять `flute_can_use_voice(id)`.
- Vote gag плагины должны вызывать `flute_block_user(...)`, а не держать отдельную БД блокировок.
- Админские меню могут использовать `flute_get_user_block_reason` и `flute_get_user_block_expire` для отображения статуса.
