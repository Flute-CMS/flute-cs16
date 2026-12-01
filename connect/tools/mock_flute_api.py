#!/usr/bin/env python3
"""Minimal Flute GameLink (protocol v1) site for plugin tests.

Implements /api/v1/link/{sync,commands/ack,events,players,menu,menu/action,accounts/*} with the core
envelope and the one GameLink auth mode: X-Flute-Key + X-Flute-Timestamp + X-Flute-Nonce + X-Flute-Signature over
timestamp, method, path with query, body hash and nonce; a request with a Bearer is refused with 401. Every request
is appended to --log as one JSON line: {"method", "path", "bearer", "signed", "signature_ok", "status", "body"}.
Answers are signed (PROTOCOL.md §1.5); --unsigned-answers answers like a site that does not sign. /accounts/link takes the
codes K7Q2M9XP (already linked) and PENDCODE (claimed, waiting for the owner).

The first sync receives a scripted command batch (see SCRIPT) so a real server exercises dedupe,
delay, expiry, offline deferral, unknown actions and local comms; acks are logged for assertions.
"""
from __future__ import annotations

import argparse
import hashlib
import hmac
import json
import threading
import time
from datetime import datetime, timedelta, timezone
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import parse_qs, unquote, urlparse

OFFLINE = {"type": "steam", "value": "76561197960287930"}  # STEAM_0:0:11101, never online in tests


def iso(delta_seconds: int) -> str:
    return (datetime.now(timezone.utc) + timedelta(seconds=delta_seconds)).isoformat(timespec="seconds")


def command(cid: int, kind: str, **extra) -> dict:
    base = {"id": cid, "claim_token": f"claim-{cid}", "kind": kind, "command": None, "action": None, "args": {},
            "player": None, "require_online": False, "delay": 0, "expires_at": None, "attempt": 1}
    base.update(extra)
    return base


def script() -> list[dict]:
    """Commands of the first sync and the ack each one must produce."""
    offline = {"identity": OFFLINE, "name": "Offline"}
    return [
        command(101, "raw", command="echo flute-raw-ok"),
        command(102, "action", action="message.broadcast", args={"text": "Flute link test"}),
        command(103, "action", action="teleport.moon"),
        command(104, "action", action="comms.gag", args={"reason": "test", "duration": 600}, player=offline),
        command(105, "raw", command="echo flute-delayed-ok", delay=2),
        command(106, "raw", command="echo never", expires_at=iso(-60)),
        command(107, "action", action="message.player", args={"text": "hi"}, player=offline, require_online=True),
        command(108, "raw", command="exec server.cfg"),
        command(109, "raw", command="echo a; quit"),
        command(110, "action", action="ban.apply", args={"reason": "test", "duration": 60}, player=offline),
    ]


EXPECTED_ACKS = {
    101: ("done", None), 102: ("done", None), 103: ("failed", "unsupported_action"), 104: ("done", None),
    105: ("done", None), 106: ("failed", "expired"), 107: ("deferred", "player_offline"),
    108: ("failed", "invalid_args"), 109: ("failed", "invalid_args"), 110: ("done", None),
}

MENU = {
    "version": "v1",
    "root": {"id": "root", "type": "page", "label": "Menu", "label_short": "Menu", "items": [
        {"id": "core.profile", "type": "page", "label": "Profile", "label_short": "Profile", "items": [
            {"id": "core.profile.balance", "type": "info", "label": "Balance: 120 RUB", "label_short": "Balance: 120 RUB"},
        ]},
        {"id": "shop.vip", "type": "button", "label": "VIP 30 days", "label_short": "VIP 30 days - 49.9 RUB",
         "action": {"type": "confirm", "text": "Buy VIP for 49.9?"}, "disabled": False},
        {"id": "core.settings", "type": "page", "label": "Settings", "label_short": "Settings", "items": [
            {"id": "settings.tag", "type": "toggle", "label": "Show tag", "label_short": "Show tag", "value": True},
        ]},
    ]},
}


class State:
    def __init__(self, log_path: Path, token: str, unsigned_answers: bool = False) -> None:
        self.log_path = log_path
        self.token = token
        self.key = hashlib.sha256(token.encode()).hexdigest()
        self.key_id = hashlib.sha256(self.key.encode()).hexdigest()[:32]
        self.unsigned_answers = unsigned_answers
        self.lock = threading.Lock()
        self.syncs = 0
        self.seen: set[tuple[str, str]] = set()

    def write(self, entry: dict) -> None:
        with self.lock, self.log_path.open("a", encoding="utf-8") as fh:
            fh.write(json.dumps(entry, ensure_ascii=False, sort_keys=True) + "\n")


class Handler(BaseHTTPRequestHandler):
    server_version = "FluteMock/2.0"

    @property
    def state(self) -> State:
        return self.server.state  # type: ignore[attr-defined]

    def log_message(self, fmt: str, *args) -> None:
        return

    def do_GET(self) -> None:
        self._handle("GET")

    def do_POST(self) -> None:
        self._handle("POST")

    def _send(self, status: int, data, code: str | None = None, headers: dict | None = None) -> int:
        payload = {"data": data if code is None else None, "meta": {},
                   "errors": [] if code is None else [{"code": code, "message": code}]}
        nonce = self.headers.get("X-Flute-Nonce")
        # An unknown token gets the plain 401: the site has no key to sign with.
        if nonce and code != "unauthorized" and not self.state.unsigned_answers:
            signed = json.dumps(payload, ensure_ascii=False)
            message = f"response\n{nonce}\n{status}\n{hashlib.sha256(signed.encode()).hexdigest()}"
            payload = {"signed": signed,
                       "signature": "sha256=" + hmac.new(self.state.key.encode(), message.encode(), hashlib.sha256).hexdigest()}
        raw = json.dumps(payload, ensure_ascii=False).encode()
        self.send_response(status)
        self.send_header("Content-Type", "application/json; charset=utf-8")
        self.send_header("Content-Length", str(len(raw)))
        for k, v in (headers or {}).items():
            self.send_header(k, v)
        self.end_headers()
        self.wfile.write(raw)
        return status

    def _signature(self, raw: bytes) -> tuple[bool, bool | None]:
        ts = self.headers.get("X-Flute-Timestamp")
        sig = self.headers.get("X-Flute-Signature")
        if not ts and not sig:
            return False, None
        body_hash = hashlib.sha256(raw).hexdigest()
        message = f"{ts}\n{self.command.upper()}\n{self.path}\n{body_hash}\n{self.headers.get('X-Flute-Nonce') or ''}"
        expected = "sha256=" + hmac.new(self.state.key.encode(), message.encode(), hashlib.sha256).hexdigest()
        ok = bool(sig) and hmac.compare_digest(expected, sig.lower())
        try:
            skew_ok = abs(int(ts) - time.time() * 1000) <= 60_000
        except (TypeError, ValueError):
            skew_ok = False
        replay = (ts, sig) in self.state.seen
        self.state.seen.add((ts, sig))
        return True, ok and skew_ok and not replay

    def _handle(self, method: str) -> None:
        url = urlparse(self.path)
        if url.path == "/healthz":
            self._send(200, {"ok": True})
            return

        raw = self.rfile.read(int(self.headers.get("Content-Length") or 0))
        body = None
        if raw:
            try:
                body = json.loads(raw)
            except json.JSONDecodeError:
                body = {"_invalid_json": raw.decode(errors="replace")}
        signed, sig_ok = self._signature(raw)
        status = self._route(method, url, body, signed, sig_ok)
        self.state.write({"method": method, "path": self.path, "bearer": "Authorization" in self.headers,
                          "signed": signed, "signature_ok": sig_ok,
                          "status": status, "body": body})

    def _route(self, method: str, url, body, signed: bool, sig_ok) -> int:
        if "Authorization" in self.headers or self.headers.get("X-Flute-Key") != self.state.key_id:
            return self._send(401, None, "unauthorized")
        if not signed or not sig_ok or not self.headers.get("X-Flute-Nonce"):
            return self._send(401, None, "invalid_signature")
        if isinstance(body, dict) and "_invalid_json" in body:
            return self._send(400, None, "bad_request")

        path = url.path.removeprefix("/api/v1/link")
        if method == "POST" and path == "/sync":
            with self.state.lock:
                self.state.syncs += 1
                n = self.state.syncs
            commands = script() if n == 1 else []
            if n == 2:
                commands = [command(101, "raw", command="echo flute-raw-duplicate", claim_token="claim-101b")]
            return self._send(200, {"server_id": 7, "server_time": iso(0), "next_sync": 3, "maintenance": False,
                                    "commands": commands, "data": {}, "menu_version": "v1"})
        if method == "POST" and path == "/commands/ack":
            acks = (body or {}).get("acks", [])
            return self._send(200, {"results": [{"id": a.get("id"), "status": a.get("status")} for a in acks]})
        if method == "POST" and path == "/events":
            return self._send(200, {"accepted": len((body or {}).get("events", []))})
        if method == "GET" and path.startswith("/players/"):
            ident = unquote(path.removeprefix("/players/"))
            return self._send(200, {"identity": {"type": "steam", "value": ident.split(":", 1)[-1]}, "linked": True,
                                    "user_id": 5, "name": "Tester", "roles": [{"id": 2, "name": "VIP", "priority": 10}],
                                    "balance": 120.5, "currency": "RUB", "banned": False})
        if method == "GET" and path == "/menu":
            if "identity" not in parse_qs(url.query):
                return self._send(400, None, "bad_request")
            return self._send(200, MENU)
        if method == "POST" and path == "/menu/action":
            payload = (body or {}).get("payload", {})
            if (body or {}).get("item_id") == "shop.vip" and not payload.get("confirmed"):
                return self._send(200, {"result": "confirm", "confirm": {"text": "Buy VIP for 49.9?"}})
            return self._send(200, {"result": "ok", "message": "Purchased!", "notify": {"title": "Shop", "text": "VIP 30 days"},
                                    "refresh": True, "open_url": None, "confirm": None})
        if method == "POST" and path == "/accounts/link":
            if str((body or {}).get("code", "")).upper() == "PENDCODE":
                return self._send(200, {"user_id": 5, "name": "Tester", "linked": False, "pending": True,
                                        "message": "Almost done! Confirm the link on the website.",
                                        "profile_url": "http://example/u/5"})
            if str((body or {}).get("code", "")).upper() != "K7Q2M9XP":
                return self._send(422, None, "link_code_invalid")
            return self._send(200, {"user_id": 5, "name": "Tester", "linked": True, "pending": False,
                                    "profile_url": "http://example/u/5"})
        if method == "POST" and path == "/accounts/login-url":
            return self._send(200, {"url": "http://example/link/login/abc", "expires_at": iso(600)})
        return self._send(404, None, "not_found")


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--port", type=int, default=18080)
    parser.add_argument("--log", default=".validation/flute-api-requests.jsonl")
    parser.add_argument("--token", default="flute_srv_" + "ab" * 24)
    parser.add_argument("--unsigned-answers", action="store_true")
    args = parser.parse_args()

    log_path = Path(args.log)
    log_path.parent.mkdir(parents=True, exist_ok=True)
    log_path.write_text("", encoding="utf-8")
    server = ThreadingHTTPServer(("0.0.0.0", args.port), Handler)
    server.state = State(log_path, args.token, args.unsigned_answers)  # type: ignore[attr-defined]
    print(f"Flute GameLink mock on :{args.port}, log {log_path}", flush=True)
    server.serve_forever()


if __name__ == "__main__":
    main()
