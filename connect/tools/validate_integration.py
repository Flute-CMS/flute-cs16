#!/usr/bin/env python3
"""End-to-end check: real HLDS + AMXX + FluteCS16Connect against tools/mock_flute_api.py.

The mock accepts only key id + nonce + signature requests and signs every answer, so every request also proves the
Pawn SHA-256/HMAC implementation, the key id and the answer check.
Asserts the sync body shape, the ack of every scripted command (dedupe, delay, expiry, offline deferral,
unknown action, raw guard) and the console side effects. Needs Docker; run tools/build.sh first.
"""
from __future__ import annotations

import argparse
import json
import subprocess
import sys
import time
from pathlib import Path
from urllib.request import urlopen

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
from mock_flute_api import EXPECTED_ACKS  # noqa: E402


def wait_for_health(url: str) -> None:
    for _ in range(40):
        try:
            with urlopen(url, timeout=1):
                return
        except Exception:
            time.sleep(0.25)
    raise SystemExit("mock API did not start")


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--api-port", type=int, default=18080)
    parser.add_argument("--wait-seconds", type=int, default=30)
    args = parser.parse_args()

    token = "flute_srv_" + "ab" * 24
    log_path = ROOT / ".validation/flute-api-requests.jsonl"
    server = subprocess.Popen([sys.executable, str(ROOT / "tools/mock_flute_api.py"), "--port", str(args.api_port),
                               "--log", str(log_path), "--token", token])
    try:
        wait_for_health(f"http://127.0.0.1:{args.api_port}/healthz")
        subprocess.run([
            sys.executable, str(ROOT / "tools/validate_cs16_server.py"),
            "--api-base", f"http://host.docker.internal:{args.api_port}",
            "--server-token", token, "--wait-seconds", str(args.wait_seconds),
            "--expect", "flute-raw-ok", "--expect", "flute-delayed-ok",
            "--reject", "flute-raw-duplicate", "--reject", "echo never",
        ], check=True)
    finally:
        server.terminate()
        server.wait(timeout=5)

    entries = [json.loads(line) for line in log_path.read_text(encoding="utf-8").splitlines() if line.strip()]
    syncs = [e for e in entries if e["path"] == "/api/v1/link/sync"]
    if len(syncs) < 3:
        raise SystemExit(f"expected at least 3 syncs, got {len(syncs)}")
    bad = [e for e in entries if e["bearer"] or not e["signed"] or not e["signature_ok"] or e["status"] != 200]
    if bad:
        raise SystemExit(f"bearer-carrying, unsigned, badly signed or failed requests: {bad[:3]}")

    first = syncs[0]["body"]
    platform = first["platform"]
    assert platform["game"] == "cs16" and platform["plugin"].startswith("FluteCS16Connect/"), platform
    actions = platform["capabilities"]["actions"]
    for name in ("raw", "player.kick", "message.player", "comms.gag", "ban.apply", "menu.refresh"):
        assert name in actions, f"capability {name} missing: {actions}"
    assert "economy.deposit" not in actions and "vip.reload" not in actions, actions
    assert platform["capabilities"]["link"] is True and platform["capabilities"]["menu"]["max_items_per_page"] == 7
    assert first["full"] is True and first["players"] == [], first
    events = [ev["type"] for s in syncs for ev in s["body"].get("events", [])]
    assert "map.start" in events, events

    acks: dict[int, list[dict]] = {}
    for s in syncs:
        for ack in s["body"].get("acks", []):
            acks.setdefault(ack["id"], []).append(ack)
    for cid, (status, reason) in EXPECTED_ACKS.items():
        got = acks.get(cid)
        if not got:
            raise SystemExit(f"no ack for command {cid}")
        first_ack = got[0]
        if first_ack["status"] != status or (reason and first_ack.get("reason") != reason):
            raise SystemExit(f"command {cid}: ack {first_ack}, expected {status}/{reason}")
        if first_ack["claim_token"] != f"claim-{cid}":
            raise SystemExit(f"command {cid}: claim token not echoed: {first_ack}")
    dedupe = [a for a in acks[101] if a["claim_token"] == "claim-101b"]
    if not dedupe or dedupe[0]["status"] != "done":
        raise SystemExit(f"re-delivered command 101 not answered done: {acks[101]}")
    deferred = acks[107][0]
    assert "retry_in" not in deferred, deferred  # require_online: the site re-delivers after the join

    state = json.loads((ROOT / ".validation/state.json").read_text(encoding="utf-8") or "{}")
    assert "STEAM_0:0:11101" in state.get("comms", {}), "offline gag not stored locally"
    assert "deferred" not in state, "offline command must not be kept locally"
    assert "107" not in state.get("done", {}), "deferred command must not count as executed"
    assert "101" in state.get("done", {}), "executed id not remembered"

    print(f"Integration OK: {len(syncs)} signed syncs, {len(EXPECTED_ACKS)} scripted commands acked as expected.")


if __name__ == "__main__":
    main()
