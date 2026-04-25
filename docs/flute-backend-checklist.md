# Flute CMS Backend Checklist

The AMXX plugin is only one side of the integration. Before production, the Flute CMS backend should cover these items.

## Server Tokens

- Generate one long random token per game server.
- Store only a hashed token if possible.
- Allow token rotation without deleting historical moderation records.
- Bind each token to a server id, title, game, and optional IP allowlist.

## Required Endpoints

Implement and protect:

- `GET /api/cs16/server`
- `POST /api/cs16/server/heartbeat`
- `GET /api/cs16/players/access`
- `GET /api/cs16/comms/active`
- `POST /api/cs16/comms`
- `PATCH /api/cs16/comms/{id}`
- `DELETE /api/cs16/comms/{id}`
- `GET /api/cs16/commands/queue`
- `POST /api/cs16/commands/{id}/complete`
- `POST /api/cs16/events`

The contract details are in [flute-api-contract.md](flute-api-contract.md).

## Moderation Rules

- Store both original and normalized auth id.
- Match `STEAM_`, `VALVE_`, IP, and nickname carefully. SteamID should have priority over IP and nickname.
- Keep block type as a bitmask: `1` chat, `2` voice, `3` both.
- Store admin id, admin nickname, admin level, reason, duration, creation time, and expiration time.
- Enforce admin hierarchy on the backend before creating queue commands.
- Keep an immutable audit trail for create, edit, delete, queue complete, and failed queue actions.

## Queue Safety

- Prefer structured queue items:

```json
{
  "id": 1001,
  "name": "gag",
  "args": {
    "target": "STEAM_0:1:123",
    "length": 600,
    "type": "both",
    "reason": "Spam"
  }
}
```

- Do not expose arbitrary raw server commands to normal admins.
- Mark commands as delivered or completed atomically to avoid duplicate execution.
- Retry only when the command has not been completed.
- Store completion status and message from `/commands/{id}/complete`.

## Production Protection

- Require HTTPS.
- Require `Authorization: Bearer <token>`.
- Rate-limit by token and IP.
- Return small JSON responses; the AMXX plugin is not a browser and should not receive HTML error pages.
- Log request id, server id, endpoint, status code, and duration.
- Do not log bearer tokens.

## Testing Before Go-Live

- Run `python3 tools/validate_integration.py`.
- Test one real player connection and confirm `/players/access` and `/comms/active`.
- Test `/gag`, `/mute`, `/sorry`, and command queue actions on a private server.
- Test Revoice/VTC voice blocking on the same server build used in production.
- Test API downtime: the game server should keep running and retry after backoff.
