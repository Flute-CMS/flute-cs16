#!/usr/bin/env python3
from __future__ import annotations

import argparse
import json
from urllib.request import Request, urlopen


def request(method: str, url: str, token: str, body: dict | None = None, plugin: str = "flutecms-cs16-bridge") -> dict:
    payload = None if body is None else json.dumps(body, separators=(",", ":")).encode("utf-8")
    req = Request(url, data=payload, method=method)
    req.add_header("Authorization", f"Bearer {token}")
    req.add_header("X-Flute-Plugin", plugin)
    req.add_header("Content-Type", "application/json")
    with urlopen(req, timeout=8) as resp:
        raw = resp.read().decode("utf-8")
        return json.loads(raw) if raw else {}


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--base-url", default="http://127.0.0.1:18080/api/cs16")
    parser.add_argument("--token", default="validation-token")
    args = parser.parse_args()

    base = args.base_url.rstrip("/")
    token = args.token

    request("GET", f"{base}/server", token)
    request("POST", f"{base}/server/heartbeat", token, {
        "server_id": 1,
        "plugin_version": "contract-test",
        "map": "de_dust2",
        "hostname": "Contract Test",
        "players": [],
    })
    request("GET", f"{base}/players/access?server_id=1&steamid=VALVE_0:1:123&ip=127.0.0.1&name=Tester", token)
    request("GET", f"{base}/comms/active?server_id=1&steamid=STEAM_0:1:123&ip=127.0.0.1", token)
    request("POST", f"{base}/comms", token, {
        "server_id": 1,
        "authid": "STEAM_0:1:123",
        "ip": "127.0.0.1",
        "name": "Tester",
        "type": 3,
        "length": 600,
        "reason": "Contract",
        "admin_id": 15,
        "admin_nick": "Admin",
        "admin_level": 80,
    })
    request("PATCH", f"{base}/comms/55", token, {
        "server_id": 1,
        "authid": "STEAM_0:1:123",
        "ip": "127.0.0.1",
        "name": "Tester",
        "type": 1,
        "length": 300,
        "reason": "Edited",
        "admin_id": 15,
        "admin_nick": "Admin",
        "admin_level": 80,
    })
    request("DELETE", f"{base}/comms/55", token, {
        "server_id": 1,
        "admin_id": 15,
        "admin_nick": "Admin",
    })
    request("GET", f"{base}/commands/queue?server_id=999", token)
    request("POST", f"{base}/commands/1001/complete", token, {
        "server_id": 1,
        "status": "success",
        "message": "contract",
    })
    request("POST", f"{base}/events", token, {
        "server_id": 1,
        "level": "info",
        "code": "contract",
        "message": "contract test",
    })
    clans_plugin = "flutecms-cs16-clans"
    request("GET", f"{base}/clans/player?server_id=1&steamid=STEAM_0:1:123&ip=127.0.0.1&name=Tester", token, plugin=clans_plugin)
    for metric in ("credits", "kills", "deaths", "kdr"):
        request("GET", f"{base}/clans/top?server_id=1&limit=10&metric={metric}", token, plugin=clans_plugin)
    request("GET", f"{base}/clans/7/members?server_id=1", token, plugin=clans_plugin)
    request("POST", f"{base}/clans/create", token, {
        "server_id": 1,
        "steamid": "STEAM_0:1:125",
        "name": "Creator",
        "clan_name": "Contract Clan",
        "ttl_days": 30,
    }, plugin=clans_plugin)
    request("POST", f"{base}/clans/invites", token, {
        "server_id": 1,
        "clan_id": 7,
        "inviter_steamid": "STEAM_0:1:123",
        "target_steamid": "STEAM_0:1:124",
        "target_name": "Target",
    }, plugin=clans_plugin)
    request("POST", f"{base}/clans/requests", token, {
        "server_id": 1,
        "steamid": "STEAM_0:1:124",
        "name": "Target",
        "clan": "VAL",
    }, plugin=clans_plugin)
    request("POST", f"{base}/clans/requests/accept", token, {
        "server_id": 1,
        "clan_id": 7,
        "admin_steamid": "STEAM_0:1:123",
        "target_steamid": "STEAM_0:1:124",
        "target_name": "Target",
        "role": "",
    }, plugin=clans_plugin)
    request("POST", f"{base}/clans/members/kick", token, {
        "server_id": 1,
        "clan_id": 7,
        "admin_steamid": "STEAM_0:1:123",
        "target_steamid": "STEAM_0:1:124",
        "target_name": "Target",
        "role": "",
    }, plugin=clans_plugin)
    request("POST", f"{base}/clans/members/role", token, {
        "server_id": 1,
        "clan_id": 7,
        "admin_steamid": "STEAM_0:1:123",
        "target_steamid": "STEAM_0:1:124",
        "target_name": "Target",
        "role": "elder",
    }, plugin=clans_plugin)
    request("POST", f"{base}/clans/tag", token, {
        "server_id": 1,
        "clan_id": 7,
        "steamid": "STEAM_0:1:123",
        "enabled": True,
    }, plugin=clans_plugin)
    request("POST", f"{base}/clans/shop/purchase", token, {
        "server_id": 1,
        "clan_id": 7,
        "steamid": "STEAM_0:1:123",
        "upgrade": "health",
    }, plugin=clans_plugin)
    for upgrade in ("armor", "damage", "speed", "gravity", "silent"):
        request("POST", f"{base}/clans/shop/purchase", token, {
            "server_id": 1,
            "clan_id": 7,
            "steamid": "STEAM_0:1:123",
            "upgrade": upgrade,
        }, plugin=clans_plugin)
    request("POST", f"{base}/clans/treasury/deposit", token, {
        "server_id": 1,
        "clan_id": 7,
        "steamid": "STEAM_0:1:123",
        "amount": 25,
        "action": "deposit",
    }, plugin=clans_plugin)
    request("POST", f"{base}/clans/treasury/withdraw", token, {
        "server_id": 1,
        "clan_id": 7,
        "steamid": "STEAM_0:1:123",
        "amount": 10,
        "action": "withdraw",
    }, plugin=clans_plugin)
    request("POST", f"{base}/clans/settings", token, {
        "server_id": 1,
        "clan_id": 7,
        "steamid": "STEAM_0:1:123",
        "field": "status",
        "value": "open",
    }, plugin=clans_plugin)
    request("POST", f"{base}/clans/credits/transfer", token, {
        "server_id": 1,
        "from_clan_id": 7,
        "steamid": "STEAM_0:1:123",
        "target_clan": "SEC",
        "amount": 10,
    }, plugin=clans_plugin)
    request("POST", f"{base}/clans/chat", token, {
        "server_id": 1,
        "clan_id": 7,
        "steamid": "STEAM_0:1:123",
        "name": "Tester",
        "message": "hello",
    }, plugin=clans_plugin)
    request("POST", f"{base}/clans/activity", token, {
        "server_id": 1,
        "players": [{
            "steamid": "STEAM_0:1:123",
            "ip": "127.0.0.1",
            "name": "Tester",
            "clan_id": 7,
            "damage": 100,
            "kills": 1,
            "deaths": 0,
            "credits_delta": 1,
        }],
    }, plugin=clans_plugin)

    print("Contract OK: all Flute API endpoints responded.")


if __name__ == "__main__":
    main()
