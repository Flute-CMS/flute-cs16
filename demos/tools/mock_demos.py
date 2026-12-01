#!/usr/bin/env python3
"""Reference receiver for the Demos upload protocol (Flute-CMS/flute-cs2 docs/demos/reference.md), for local tests.

    python3 tools/mock_demos.py --port 18090 --token flute_srv_... --dir /tmp/demos-mock
    # plugin: demos_site "http://<host>:18090/api/v1/demos/upload"  demos_token "flute_srv_..."  demos_allow_http "1"

init/chunk/complete like the site: the GameLink guard (X-Flute-Key + timestamp + nonce + signature over the path
with query and the exact body; a Bearer or X-API-KEY gets 401), form fields on init and complete, chunk n written at
offset n * 2 MiB, complete answers 503 until the file has total_size bytes. Every answer is signed:
{"signed": "<{\"ok\":true} or an error envelope>", "signature": "sha256=..."}.
Every request is appended to <dir>/requests.jsonl. --fail-first N answers 503 to the first N requests
(retry/backoff test); --terminal-first N answers 401 to them (terminal-failure test).
"""
from __future__ import annotations

import argparse
import hashlib
import hmac
import json
import re
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import parse_qs, urlparse

CHUNK = 2 * 1024 * 1024


class Handler(BaseHTTPRequestHandler):
    cfg: argparse.Namespace
    served = 0

    def log(self, **entry) -> None:
        entry["t"] = time.time()
        with (Path(self.cfg.dir) / "requests.jsonl").open("a", encoding="utf-8") as fh:
            fh.write(json.dumps(entry, ensure_ascii=False) + "\n")

    def reply(self, code: int, body: str = "ok", signed: bool = True) -> None:
        inner = json.dumps({"ok": True} if code == 200 else {"data": None, "meta": {}, "errors": [{"code": body, "message": body}]})
        nonce = self.headers.get("X-Flute-Nonce", "")
        payload = inner
        if signed:
            message = f"response\n{nonce}\n{code}\n{hashlib.sha256(inner.encode()).hexdigest()}"
            payload = json.dumps({"signed": inner, "signature": "sha256=" + hmac.new(self.key.encode(), message.encode(), hashlib.sha256).hexdigest()})
        self.send_response(code)
        self.send_header("Content-Type", "application/json")
        self.end_headers()
        self.wfile.write(payload.encode())

    @property
    def key(self) -> str:
        return hashlib.sha256(self.cfg.token.encode()).hexdigest()

    def authorized(self, raw: bytes) -> bool:
        key_id = hashlib.sha256(self.key.encode()).hexdigest()[:32]
        if "Authorization" in self.headers or "X-API-KEY" in self.headers or self.headers.get("X-Flute-Key") != key_id:
            return False
        ts, nonce = self.headers.get("X-Flute-Timestamp", ""), self.headers.get("X-Flute-Nonce", "")
        message = f"{ts}\n{self.command}\n{self.path}\n{hashlib.sha256(raw).hexdigest()}\n{nonce}"
        want = "sha256=" + hmac.new(self.key.encode(), message.encode(), hashlib.sha256).hexdigest()
        try:
            fresh = abs(int(ts) - time.time() * 1000) <= 60_000
        except ValueError:
            fresh = False
        return bool(nonce) and fresh and hmac.compare_digest(want, self.headers.get("X-Flute-Signature", ""))

    def do_POST(self) -> None:  # noqa: N802
        query = parse_qs(urlparse(self.path).query)
        action = query.get("action", [""])[0]
        length = int(self.headers.get("Content-Length") or 0)
        raw = self.rfile.read(length)
        Handler.served += 1
        n = Handler.served
        self.log(n=n, method=self.command, path=self.path, action=action, content_type=self.headers.get("Content-Type"), bytes=len(raw),
                 key="X-Flute-Key" in self.headers, legacy="X-API-KEY" in self.headers or "Authorization" in self.headers)

        if n <= self.cfg.terminal_first:
            return self.reply(401, "terminal test")
        if n <= self.cfg.fail_first:
            return self.reply(503, "retry test")
        if not self.authorized(raw):
            return self.reply(401, "unauthorized", signed=False)

        form = parse_qs(raw.decode("utf-8", "replace")) if action in ("init", "complete") else {}
        upload_id = query.get("upload_id", form.get("upload_id", [""]))[0]
        if not re.fullmatch(r"\d{1,20}", upload_id):
            return self.reply(400, "bad upload_id")
        target = Path(self.cfg.dir) / upload_id
        target.mkdir(parents=True, exist_ok=True)

        if action == "init":
            meta, size = form.get("json_data", [""])[0], int(form.get("total_size", ["0"])[0])
            if size <= 0 or not meta:
                return self.reply(400, "bad init")
            json.loads(meta)  # must be valid JSON, raises -> 500 otherwise
            (target / "metadata.json").write_text(meta, encoding="utf-8")
            (target / "total_size").write_text(str(size))
            (target / "demo.dem").unlink(missing_ok=True)  # idempotent restart
            return self.reply(200)
        if action == "chunk":
            index = int(query.get("chunk", ["-1"])[0])
            if index < 0 or not raw or len(raw) > CHUNK:
                return self.reply(400, "bad chunk")
            path = target / "demo.dem"
            with path.open("r+b" if path.exists() else "wb") as fh:
                fh.seek(index * CHUNK)
                fh.write(raw)
            return self.reply(200)
        if action == "complete":
            size_file = target / "total_size"
            dem = target / "demo.dem"
            if not size_file.exists() or not dem.exists() or dem.stat().st_size != int(size_file.read_text()):
                return self.reply(503, "incomplete")
            (target / "complete").write_text(form.get("total_chunks", ["0"])[0])
            return self.reply(200)
        return self.reply(400, "unknown action")

    def log_message(self, fmt: str, *args) -> None:
        print("mock:", fmt % args)


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--port", type=int, default=18090)
    parser.add_argument("--token", default="flute_srv_" + "cd" * 24)
    parser.add_argument("--dir", default="/tmp/demos-mock")
    parser.add_argument("--fail-first", type=int, default=0)
    parser.add_argument("--terminal-first", type=int, default=0)
    Handler.cfg = parser.parse_args()
    Path(Handler.cfg.dir).mkdir(parents=True, exist_ok=True)
    ThreadingHTTPServer(("0.0.0.0", Handler.cfg.port), Handler).serve_forever()


if __name__ == "__main__":
    main()
