#!/usr/bin/env python3
from __future__ import annotations

import argparse
import json
from urllib.request import Request, urlopen


def request(method: str, url: str, token: str, body: dict | None = None) -> dict:
    payload = None if body is None else json.dumps(body, separators=(",", ":")).encode("utf-8")
    req = Request(url, data=payload, method=method)
    req.add_header("Authorization", f"Bearer {token}")
    req.add_header("X-Flute-Plugin", "flutecms-cs16-bridge")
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

    print("Contract OK: all Flute API endpoints responded.")


if __name__ == "__main__":
    main()
