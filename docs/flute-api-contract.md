# Flute CS 1.6 API Contract

Base URL is configured by `flute_api_base`, for example:

```text
https://site.test/api/cs16
```

## Auth IDs

The plugin sends normalized auth ids. Supported input identities are:

- `STEAM_0:*:*`
- `VALVE_0:*:*`
- `LAN`
- `PENDING`
- player IP
- current nickname

Flute should store the original auth id if useful, but matching should be case-insensitive and should not assume only `STEAM_` ids exist.

Every request includes:

```http
Authorization: Bearer <flute_server_token>
X-Flute-Plugin: flutecms-cs16-bridge
Content-Type: application/json
```

## Server

### `GET /server`

Returns the server identity for the token.

```json
{ "id": 1, "name": "Public CS 1.6" }
```

### `POST /server/heartbeat`

Payload contains server and online player snapshot.

```json
{
  "server_id": 1,
  "plugin_version": "0.1.3",
  "map": "de_dust2",
  "hostname": "Server",
  "players": [
    {
      "slot": 1,
      "userid": 42,
      "name": "Player",
      "steamid": "STEAM_0:1:123",
      "ip": "127.0.0.1",
      "frags": 10,
      "deaths": 3,
      "ping": 22,
      "team": 2,
      "joined_at": 1710000000
    }
  ]
}
```

Expected response:

```json
{ "ok": true }
```

## Access

### `GET /players/access?server_id=1&steamid=...&ip=...&name=...`

Returns access metadata for the connecting player.

```json
{
  "steamid": "STEAM_0:1:123",
  "user_id": 15,
  "admin_level": 80,
  "flags": "bcdefij",
  "services": ["_vip", "_admin"],
  "services_csv": "_vip,_admin",
  "expires_at": 1770000000
}
```

The plugin caches this for `flute_access_cache_seconds` and applies AMXX flags.

## Command Queue

### `GET /commands/queue?server_id=1`

Preferred response:

```json
{
  "data": [
    {
      "id": 1001,
      "name": "kick",
      "args": {
        "target": "STEAM_0:1:123",
        "reason": "Rule violation"
      }
    },
    {
      "id": 1002,
      "name": "gag",
      "args": {
        "target": "STEAM_0:1:123",
        "length": 600,
        "type": "both",
        "reason": "Spam"
      }
    },
    {
      "id": 1003,
      "name": "unmute",
      "args": {
        "target": "STEAM_0:1:123",
        "type": "voice"
      }
    }
  ]
}
```

Structured command names:

- `kick` requires `target` and optional `reason`.
- `gag` creates or extends a comms block. `type` can be `chat`, `voice`, or `both`; default is `both`.
- `mute` creates or extends a voice block. `type` can override the default.
- `ungag` removes a block. Default is `both` for compatibility with older CMS queues; set `type: "chat"` for chat-only removal.
- `unmute` removes a voice block by default; set `type` if a CMS action needs different behavior.
- `unblock` removes the whole active block.

Legacy raw command shape is accepted only when `flute_queue_allow_raw=1`:

```json
{ "data": [{ "id": 1, "commands": ["flute_kick STEAM_0:1:123 test"] }] }
```

### `POST /commands/{id}/complete`

```json
{ "server_id": 1, "status": "success", "message": "executed" }
```

## Communications

Block type is a bitmask:

- `1` chat
- `2` voice
- `3` both

### `GET /comms/active?server_id=1&steamid=...&ip=...`

```json
{
  "authid": "STEAM_0:1:123",
  "active": true,
  "block": {
    "id": 55,
    "type": 3,
    "created": 1710000000,
    "expired": 1710003600,
    "length": 3600,
    "reason": "Spam",
    "admin_id": 15,
    "admin_nick": "Admin",
    "admin_level": 80
  }
}
```

### `POST /comms`

```json
{
  "server_id": 1,
  "authid": "STEAM_0:1:123",
  "ip": "127.0.0.1",
  "name": "Player",
  "type": 3,
  "length": 600,
  "reason": "Spam",
  "admin_id": 15,
  "admin_nick": "Admin",
  "admin_level": 80
}
```

Expected response:

```json
{ "id": 55, "authid": "STEAM_0:1:123", "expired": 1710003600 }
```

### `PATCH /comms/{id}`

Same fields as create. The plugin uses this when an already active block is changed locally or through the command queue.

### `DELETE /comms/{id}`

```json
{ "server_id": 1, "admin_id": 15, "admin_nick": "Admin" }
```

## Events

### `POST /events`

Generic audit/event sink. The plugin sends queue processing failures and can use this endpoint for degraded-mode warnings or future local audit events.
