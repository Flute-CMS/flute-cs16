#!/usr/bin/env python3
from __future__ import annotations

import argparse
import json
import threading
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import parse_qs, urlparse


class State:
    def __init__(self, log_path: Path, token: str, queue_mode: str) -> None:
        self.log_path = log_path
        self.token = token
        self.queue_mode = queue_mode
        self.lock = threading.Lock()
        self.command_sent = False
        self.comms: dict[int, dict] = {}
        self.next_comm_id = 55

    def write(self, entry: dict) -> None:
        with self.lock:
            with self.log_path.open("a", encoding="utf-8") as fh:
                fh.write(json.dumps(entry, ensure_ascii=False, sort_keys=True) + "\n")


class Handler(BaseHTTPRequestHandler):
    server_version = "FluteMock/1.0"

    @property
    def state(self) -> State:
        return self.server.state  # type: ignore[attr-defined]

    def log_message(self, fmt: str, *args) -> None:
        return

    def _read_json(self) -> dict:
        length = int(self.headers.get("content-length", "0") or "0")
        if length <= 0:
            return {}
        raw = self.rfile.read(length).decode("utf-8", errors="replace")
        try:
            return json.loads(raw)
        except json.JSONDecodeError:
            self._json(400, {"ok": False, "error": "invalid_json"})
            raise

    def _json(self, code: int, payload: dict) -> None:
        body = json.dumps(payload, ensure_ascii=False).encode("utf-8")
        self.send_response(code)
        self.send_header("content-type", "application/json; charset=utf-8")
        self.send_header("content-length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def _record(self, body: dict | None = None) -> None:
        parsed = urlparse(self.path)
        self.state.write(
            {
                "method": self.command,
                "path": parsed.path,
                "query": parse_qs(parsed.query),
                "auth": self.headers.get("authorization", ""),
                "body": body or {},
            }
        )

    def _authorized(self) -> bool:
        expected = f"Bearer {self.state.token}"
        got = self.headers.get("authorization", "")
        if got != expected:
            self._record()
            self._json(401, {"ok": False, "error": "unauthorized"})
            return False
        parsed = urlparse(self.path)
        path = parsed.path
        plugin = self.headers.get("x-flute-plugin", "")
        expected_plugins = {"flutecms-cs16-bridge"}
        if path.startswith("/api/cs16/clans/"):
            expected_plugins = {"flutecms-cs16-clans"}
        elif path == "/api/cs16/server":
            expected_plugins = {"flutecms-cs16-bridge", "flutecms-cs16-clans"}
        if plugin not in expected_plugins:
            self._record()
            self._json(400, {"ok": False, "error": "bad_plugin_header"})
            return False
        return True

    def do_GET(self) -> None:
        parsed = urlparse(self.path)
        path = parsed.path

        if path == "/healthz":
            self._record()
            self._json(200, {"ok": True})
            return

        if not path.startswith("/api/cs16/") or not self._authorized():
            if not path.startswith("/api/cs16/"):
                self._record()
                self._json(404, {"ok": False, "error": "not_found"})
            return

        self._record()

        if path == "/api/cs16/server":
            self._json(200, {"id": 1, "name": "Mock CS 1.6"})
            return

        if path == "/api/cs16/commands/queue":
            q = parse_qs(parsed.query)
            server_id = q.get("server_id", [""])[0]
            data = []
            if server_id == "1" and self.state.queue_mode != "empty" and not self.state.command_sent:
                self.state.command_sent = True
                if self.state.queue_mode == "raw":
                    data.append({"id": 1001, "commands": ["status", "quit"]})
                else:
                    data.append(
                        {
                            "id": 1001,
                            "name": "gag",
                            "args": {
                                "target": "STEAM_0:1:404",
                                "length": 300,
                                "type": "both",
                                "reason": "integration validation",
                            },
                        }
                    )
            self._json(200, {"data": data})
            return

        if path == "/api/cs16/players/access":
            q = parse_qs(parsed.query)
            steamid = q.get("steamid", ["STEAM_0:1:1"])[0]
            self._json(
                200,
                {
                    "steamid": steamid,
                    "user_id": 15,
                    "admin_level": 80,
                    "flags": "bcdefij",
                    "services": ["_vip", "_admin"],
                    "services_csv": "_vip,_admin",
                    "expires_at": 1770000000,
                },
            )
            return

        if path == "/api/cs16/comms/active":
            q = parse_qs(parsed.query)
            steamid = q.get("steamid", ["STEAM_0:1:1"])[0]
            self._json(200, {"authid": steamid, "active": False})
            return

        if path == "/api/cs16/clans/player":
            q = parse_qs(parsed.query)
            steamid = q.get("steamid", ["STEAM_0:1:1"])[0]
            self._json(200, {
                "steamid": steamid,
                "user_id": 15,
                "clan": {
                    "id": 7,
                    "name": "Validation Clan",
                    "tag": "VAL",
                    "role": "leader",
                    "tag_enabled": True,
                    "credits": 100,
                    "treasury": 500,
                    "health_bonus": 15,
                    "armor_bonus": 25,
                    "damage_bonus_percent": 5,
                    "speed_bonus_percent": 5,
                    "gravity_percent": 90,
                    "silent_steps": True,
                    "permissions": ["leader", "invite", "accept", "kick", "role"],
                },
            })
            return

        if path == "/api/cs16/clans/top":
            self._json(200, {"data": [
                {"id": 7, "rank": 1, "name": "Validation Clan", "tag": "VAL", "rating": 100, "members": 5},
                {"id": 8, "rank": 2, "name": "Second Clan", "tag": "SEC", "rating": 50, "members": 3},
            ]})
            return

        if path.startswith("/api/cs16/clans/") and path.endswith("/members"):
            self._json(200, {"data": [
                {"steamid": "STEAM_0:1:123", "name": "Tester", "role": "leader", "damage": 1200, "online": True},
                {"steamid": "STEAM_0:1:124", "name": "Member", "role": "member", "damage": 300, "online": False},
            ]})
            return

        self._json(404, {"ok": False, "error": "not_found"})

    def do_POST(self) -> None:
        self._handle_body_method("POST")

    def do_PATCH(self) -> None:
        self._handle_body_method("PATCH")

    def do_DELETE(self) -> None:
        self._handle_body_method("DELETE")

    def _handle_body_method(self, method: str) -> None:
        parsed = urlparse(self.path)
        path = parsed.path
        if not path.startswith("/api/cs16/") or not self._authorized():
            if not path.startswith("/api/cs16/"):
                self._record()
                self._json(404, {"ok": False, "error": "not_found"})
            return

        body = self._read_json()
        self._record(body)

        if method == "POST" and path == "/api/cs16/server/heartbeat":
            self._json(200, {"ok": True})
            return

        if method == "POST" and path.startswith("/api/cs16/commands/") and path.endswith("/complete"):
            self._json(200, {"ok": True})
            return

        if method == "POST" and path == "/api/cs16/comms":
            comm_id = self.state.next_comm_id
            self.state.next_comm_id += 1
            self.state.comms[comm_id] = body
            self._json(200, {"id": comm_id, "authid": body.get("authid", ""), "expired": 1710003600})
            return

        if method == "PATCH" and path.startswith("/api/cs16/comms/"):
            comm_id = int(path.rsplit("/", 1)[-1])
            self.state.comms[comm_id] = body
            self._json(200, {"id": comm_id, "authid": body.get("authid", ""), "expired": 1710003600})
            return

        if method == "DELETE" and path.startswith("/api/cs16/comms/"):
            comm_id = int(path.rsplit("/", 1)[-1])
            self.state.comms.pop(comm_id, None)
            self._json(200, {"ok": True})
            return

        if method == "POST" and path == "/api/cs16/events":
            self._json(200, {"ok": True})
            return

        if method == "POST" and path in {
            "/api/cs16/clans/chat",
            "/api/cs16/clans/create",
            "/api/cs16/clans/invites",
            "/api/cs16/clans/requests",
            "/api/cs16/clans/requests/accept",
            "/api/cs16/clans/requests/reject",
            "/api/cs16/clans/members/kick",
            "/api/cs16/clans/members/role",
            "/api/cs16/clans/tag",
            "/api/cs16/clans/shop/purchase",
            "/api/cs16/clans/settings",
            "/api/cs16/clans/treasury/deposit",
            "/api/cs16/clans/treasury/withdraw",
            "/api/cs16/clans/credits/transfer",
            "/api/cs16/clans/leave",
            "/api/cs16/clans/activity",
        }:
            self._json(200, {"ok": True})
            return

        self._json(404, {"ok": False, "error": "not_found"})


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--host", default="0.0.0.0")
    parser.add_argument("--port", type=int, default=18080)
    parser.add_argument("--log", required=True)
    parser.add_argument("--token", default="validation-token")
    parser.add_argument("--queue-mode", choices=["empty", "structured", "raw"], default="structured")
    args = parser.parse_args()

    log_path = Path(args.log)
    log_path.parent.mkdir(parents=True, exist_ok=True)
    log_path.write_text("", encoding="utf-8")

    server = ThreadingHTTPServer((args.host, args.port), Handler)
    server.state = State(log_path, args.token, args.queue_mode)  # type: ignore[attr-defined]
    server.serve_forever()


if __name__ == "__main__":
    main()
