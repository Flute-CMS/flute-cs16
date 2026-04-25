# Communication Routing

The plugin has one routing layer for text chat, voice, personal mute, and `+teamvoice`.

## Block Types

```pawn
FluteBlock_Chat  = 1
FluteBlock_Voice = 2
FluteBlock_Both  = 3
```

Personal mute uses the same values. `/mute` lets a player choose whether to mute another player in chat, voice, or both.

## sv_alltalk

`sv_alltalk` remains the main server setting for alive/dead/team visibility. Values `0..5` are supported. The plugin applies the same decision to intercepted text chat and voice routing.

Use `flute_dead_info_grace_seconds` to allow a recently killed player to pass short information before the plugin treats them as dead for routing.

## Team Voice

Players can bind:

```text
bind KEY +teamvoice
```

While the key is held, alive enemy players cannot hear the speaker. Normal global voice block, personal mute, and `sv_alltalk` checks still apply.

## Third-party Plugins

Custom chat and voice plugins should use the public receiver/sender check instead of duplicating the rules:

```pawn
if (!flute_can_receive_comms(receiver, sender, FluteBlock_Chat, teamOnly)) {
    return;
}
```

For quick adapters:

```pawn
if (!cs16link_can_receive_chat(receiver, sender, teamOnly)) {
    return;
}
```
