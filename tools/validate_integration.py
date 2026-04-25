#!/usr/bin/env python3
from __future__ import annotations

import argparse
import json
import subprocess
import sys
import time
from pathlib import Path
from urllib.request import urlopen


ROOT = Path(__file__).resolve().parents[1]


def run(cmd: list[str]) -> None:
    subprocess.run(cmd, check=True)


def wait_for_health(url: str) -> None:
    for _ in range(30):
        try:
            with urlopen(url, timeout=1):
                return
        except Exception:
            time.sleep(0.25)
    raise SystemExit("mock API did not start")


def read_paths(log_path: Path, skip: int = 0) -> list[str]:
    lines = log_path.read_text(encoding="utf-8").splitlines()[skip:]
    return [json.loads(line)["path"] for line in lines if line.strip()]


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--api-port", type=int, default=18080)
    parser.add_argument("--token", default="validation-token")
    args = parser.parse_args()

    log_path = ROOT / ".validation/flute-api-requests.jsonl"
    log_path.parent.mkdir(parents=True, exist_ok=True)
    api_base_local = f"http://127.0.0.1:{args.api_port}/api/cs16"
    api_base_docker = f"http://host.docker.internal:{args.api_port}/api/cs16"

    server = subprocess.Popen([
        sys.executable,
        str(ROOT / "tools/mock_flute_api.py"),
        "--port", str(args.api_port),
        "--log", str(log_path),
        "--token", args.token,
        "--queue-mode", "structured",
    ])

    try:
        wait_for_health(f"http://127.0.0.1:{args.api_port}/healthz")
        run([sys.executable, str(ROOT / "tools/validate_api_contract.py"), "--base-url", api_base_local, "--token", args.token])

        before_count = len(log_path.read_text(encoding="utf-8").splitlines())
        run([
            sys.executable,
            str(ROOT / "tools/validate_cs16_server.py"),
            "--api-base", api_base_docker,
            "--server-token", args.token,
            "--wait-seconds", "28",
        ])

        paths = read_paths(log_path)
        required = [
            "/api/cs16/server",
            "/api/cs16/server/heartbeat",
            "/api/cs16/commands/queue",
            "/api/cs16/commands/1001/complete",
            "/api/cs16/players/access",
            "/api/cs16/comms/active",
            "/api/cs16/comms",
            "/api/cs16/comms/55",
            "/api/cs16/events",
        ]
        for path in required:
            if path not in paths:
                raise SystemExit(f"endpoint was not exercised: {path}")

        plugin_paths = read_paths(log_path, before_count)
        plugin_required = [
            "/api/cs16/server",
            "/api/cs16/server/heartbeat",
            "/api/cs16/commands/queue",
            "/api/cs16/events",
            "/api/cs16/commands/1001/complete",
        ]
        for path in plugin_required:
            if path not in plugin_paths:
                raise SystemExit(f"plugin did not exercise endpoint: {path}")

        print("Integration OK: contract endpoints and CS 1.6 plugin HTTP flow passed.")
        print(f"Request log: {log_path}")
    finally:
        server.terminate()
        try:
            server.wait(timeout=5)
        except subprocess.TimeoutExpired:
            server.kill()


if __name__ == "__main__":
    main()
