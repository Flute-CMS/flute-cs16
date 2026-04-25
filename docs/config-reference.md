# Configuration Reference

The shipped `flutecms_cs16_bridge.cfg` contains only the settings most servers need. The plugin still registers all CVARs below, so you can add any of them to the config file when needed.

## Required

```cfg
flute_api_base "https://your-domain.example/api/cs16"
flute_server_token "long-random-token"
```

`flute_api_base` must not end with `/`.

## Server Sync

```cfg
flute_server_id "0"
flute_poll_interval "30.0"
flute_http_timeout_ms "8000"
flute_connect_timeout_ms "3000"
flute_fail_backoff_seconds "120.0"
```

- `flute_server_id`: keep `0` to resolve the server by token.
- `flute_poll_interval`: heartbeat and command queue interval. The plugin clamps it to at least 10 seconds.
- Timeout values are milliseconds.

## Command Queue

```cfg
flute_queue_enabled "1"
flute_queue_allow_raw "0"
flute_queue_allow_prefixes "flute_kick,flute_gag,flute_ungag,amx_gag,amx_ungag,amx_mute,amx_unmute,amx_ban,amx_unban"
```

Use structured queue commands whenever possible. Keep raw commands disabled in production unless you have a strict allowlist and audit trail.

## Access Sync

```cfg
flute_access_enabled "1"
flute_access_cache_seconds "300"
flute_default_admin_level "0"
flute_delete_expired_access "0"
```

The plugin loads player access on join and caches it for the configured period.

## Communication Blocks

```cfg
flute_comms_enabled "1"
flute_comms_persist_min_seconds "-1"
flute_gag_times "1i,5i,10i,30i,1h,1d,1w,1m"
flute_gag_reasons "Flood/Spam,Insults,Microphone spam,Advertising,Admin decision"
flute_gag_immunity_flags "a"
flute_gag_high_access "l"
flute_gag_access "d"
flute_gag_manage_own_level_only "1"
```

- Block type `1` means chat.
- Block type `2` means voice.
- Block type `3` means chat and voice.
- `flute_comms_persist_min_seconds "-1"` persists permanent blocks and blocks longer than the current map time left.
- Set `flute_comms_persist_min_seconds` to `0` or higher to use a fixed minimum duration in seconds.

## Chat And Voice

```cfg
flute_chat_intercept "1"
flute_voice_enabled "1"
flute_teamvoice_enabled "1"
flute_dead_info_grace_seconds "5"
flute_voice_spam_window "8.0"
flute_voice_spam_max_starts "8"
flute_voice_spam_block_seconds "300"
```

If your server uses a custom chat plugin, keep `flute_chat_intercept "1"` and test chat formatting. Some chat plugins fully replace `say` handling and may need native calls instead.

Chat and voice routing follows `sv_alltalk` values `0..5` from ReGameDLL. `flute_dead_info_grace_seconds` treats a recently killed sender as alive for that many seconds, so alive teammates can still receive short information when the selected `sv_alltalk` mode allows alive-to-alive communication.

`+teamvoice` uses the same routing layer and additionally hides the speaker from alive enemy players while the key is held.

## Messages

```cfg
flute_prefix "[Flute]"
flute_sorry_cooldown "60"
flute_debug "0"
```

Enable `flute_debug "1"` only while diagnosing integration problems.
