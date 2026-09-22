# Flute CS 1.6 Clans API Contract

Base URL is the legacy CS 1.6 API (the old FluteCMS CS16 Bridge base; FluteCS16Connect itself uses Flute Link), for example:

```text
https://site.example/api/cs16
```

Every request uses:

```http
Authorization: Bearer <server token>
X-Flute-Plugin: flutecms-cs16-clans
Content-Type: application/json
```

## Player Clan Profile

### `GET /clans/player?server_id=1&steamid=STEAM_0:1:123&ip=127.0.0.1&name=Player`

Returns clan state for the connected player.

```json
{
  "steamid": "STEAM_0:1:123",
  "user_id": 15,
  "clan": {
    "id": 7,
    "name": "Validation Clan",
    "tag": "VAL",
    "role": "leader",
    "tag_enabled": true,
    "credits": 100,
    "treasury": 500,
    "health_bonus": 15,
    "armor_bonus": 25,
    "damage_bonus_percent": 5,
    "speed_bonus_percent": 5,
    "gravity_percent": 90,
    "silent_steps": true,
    "permissions": ["leader", "invite", "accept", "kick", "role"]
  }
}
```

Use `"clan": null` or omit `clan` when the player has no clan.

## Top And Members

### `GET /clans/top?server_id=1&limit=10&metric=credits`

`metric` can be `credits`, `kills`, `deaths`, or `kdr`.

```json
{
  "data": [
    { "id": 7, "rank": 1, "name": "Validation Clan", "tag": "VAL", "rating": 100, "members": 5 }
  ]
}
```

### `GET /clans/{clan_id}/members?server_id=1`

```json
{
  "data": [
    { "steamid": "STEAM_0:1:123", "name": "Player", "role": "leader", "damage": 1200, "online": true }
  ]
}
```

## Actions

### `POST /clans/create`

```json
{
  "server_id": 1,
  "steamid": "STEAM_0:1:123",
  "name": "Player",
  "clan_name": "New Clan",
  "ttl_days": 30
}
```

### `POST /clans/invites`

```json
{
  "server_id": 1,
  "clan_id": 7,
  "inviter_steamid": "STEAM_0:1:123",
  "target_steamid": "STEAM_0:1:124",
  "target_name": "Target"
}
```

### `POST /clans/requests`

```json
{
  "server_id": 1,
  "steamid": "STEAM_0:1:124",
  "name": "Target",
  "clan": "VAL"
}
```

### `POST /clans/requests/accept`

### `POST /clans/requests/reject`

### `POST /clans/members/kick`

### `POST /clans/members/role`

These member-management endpoints receive the same payload shape:

```json
{
  "server_id": 1,
  "clan_id": 7,
  "admin_steamid": "STEAM_0:1:123",
  "target_steamid": "STEAM_0:1:124",
  "target_name": "Target",
  "role": "elder"
}
```

`role` can be empty except for `/clans/members/role`.

### `POST /clans/tag`

```json
{
  "server_id": 1,
  "clan_id": 7,
  "steamid": "STEAM_0:1:123",
  "enabled": true
}
```

### `POST /clans/shop/purchase`

```json
{
  "server_id": 1,
  "clan_id": 7,
  "steamid": "STEAM_0:1:123",
  "upgrade": "health"
}
```

`upgrade` can be `health`, `armor`, `damage`, `speed`, `gravity`, or `silent`.

### `POST /clans/treasury/deposit`

### `POST /clans/treasury/withdraw`

```json
{
  "server_id": 1,
  "clan_id": 7,
  "steamid": "STEAM_0:1:123",
  "amount": 25,
  "action": "deposit"
}
```

### `POST /clans/settings`

```json
{
  "server_id": 1,
  "clan_id": 7,
  "steamid": "STEAM_0:1:123",
  "field": "status",
  "value": "open"
}
```

`field` can be `name`, `tag`, `description`, or `status`.

### `POST /clans/credits/transfer`

```json
{
  "server_id": 1,
  "from_clan_id": 7,
  "steamid": "STEAM_0:1:123",
  "target_clan": "SEC",
  "amount": 10
}
```

### `POST /clans/leave`

```json
{
  "server_id": 1,
  "clan_id": 7,
  "steamid": "STEAM_0:1:123"
}
```

## Clan Chat

### `POST /clans/chat`

Used as an audit/log hook. The AMXX plugin also sends the chat message locally to online clan members.

```json
{
  "server_id": 1,
  "clan_id": 7,
  "steamid": "STEAM_0:1:123",
  "name": "Player",
  "message": "hello"
}
```

## Activity

### `POST /clans/activity`

The plugin aggregates damage/kills/deaths and flushes them periodically.

```json
{
  "server_id": 1,
  "players": [
    {
      "steamid": "STEAM_0:1:123",
      "ip": "127.0.0.1",
      "name": "Player",
      "clan_id": 7,
      "damage": 100,
      "kills": 1,
      "deaths": 0,
      "credits_delta": 1
    }
  ]
}
```
