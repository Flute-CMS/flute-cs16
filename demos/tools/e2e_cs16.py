#!/usr/bin/env python3
"""End-to-end run on x86-64 Linux (CI): HLDS + AMXX 1.9 + easy_http 1.5.0 + Valve HLTV in Docker, with
tools/mock_demos.py as the backend on the host network.

Seeds the demo folder with crash leftovers and checks what the plugin's map-start scan does with each:
  A  <uuid>.dem + final .json            -> uploaded (init/chunk/complete), bytes identical, local .dem deleted
  B  HLTV-named .dem + snapshot .json    -> renamed to <uuid>.dem, uploaded
  C  HLTV-named .dem + final .json       -> stray, deleted
  D  <uuid>.dem + .json, no participants -> both deleted (empty recording)
  E  <uuid>.dem without .json            -> deleted
Then drives a live recording over the server's rcon: demos_record makes HLTV write <uuid>-*.dem,
demos_stoprecord (no real player joined) discards it.
"""
from __future__ import annotations

import json
import os
import re
import socket
import subprocess
import sys
import tempfile
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from validate_cs16_server import AMXX, ROOT, prepare_files, run  # noqa: E402

IMAGE = "timoxo/cs1.6:2.0.0823@sha256:8d613d7be95501ca9265fa998df8377f0a732dd579b645f5c595e723aafa7ce3"
CONTAINER = "flute-cs16-demos-e2e"
TOKEN = "flute_srv_" + "e2" * 24
DEMOS = "addons/amxmodx/data/demos"
SERVER_DIR = "/home/steam/csserver/cstrike"
PARTICIPANT = {"steamid64": "76561197960265731", "authid": "STEAM_0:1:1", "name": "Игрок 👾", "slot": 0, "team": "CT"}


def meta(uuid: str, final: bool, participants: list) -> str:
    doc = {"demo_uuid": int(uuid), "platform": "goldsrc", "game": "cstrike", "map": "de_dust2", "start_time": 1729000000}
    if final:
        doc.update({"end_time": 1729000600, "ct_score": 16, "t_score": 9})
    doc["voice"] = {"enabled": False, "storage": "none", "reason": "disabled_by_config", "participants": participants}
    doc["rounds"] = [{"round_num": 1, "warmup": False, "winner": "CT", "time": 1729000100, "players": []}]
    return json.dumps(doc, ensure_ascii=False, separators=(",", ":"))


def seed(folder: Path) -> dict[str, bytes]:
    folder.mkdir(parents=True, exist_ok=True)
    blobs = {"A": os.urandom(5_000_000), "B": os.urandom(1_234_567)}
    (folder / "1729000000000001.dem").write_bytes(blobs["A"])
    (folder / "1729000000000001.json").write_text(meta("1729000000000001", True, [PARTICIPANT]), encoding="utf-8")
    (folder / "1729000000000002-2609230000-de_dust2.dem").write_bytes(blobs["B"])
    (folder / "1729000000000002.json").write_text(meta("1729000000000002", False, [PARTICIPANT]), encoding="utf-8")
    (folder / "1729000000000003-2609230000-de_dust2.dem").write_bytes(b"stray")
    (folder / "1729000000000003.json").write_text(meta("1729000000000003", True, [PARTICIPANT]), encoding="utf-8")
    (folder / "1729000000000004.dem").write_bytes(b"idle")
    (folder / "1729000000000004.json").write_text(meta("1729000000000004", True, []), encoding="utf-8")
    (folder / "1729000000000005.dem").write_bytes(b"orphan")
    return blobs


def rcon(command: str, password: str = "e2epw", port: int = 27016) -> str:
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as s:
        s.settimeout(3)
        s.connect(("127.0.0.1", port))
        s.send(b"\xff\xff\xff\xffchallenge rcon\n")
        number = s.recv(1400)[4:].split()[2]
        s.send(b"\xff\xff\xff\xffrcon " + number + b' "' + password.encode() + b'" ' + command.encode())
        try:
            return s.recv(4096)[5:].decode("utf-8", "replace")
        except socket.timeout:
            return ""


def container_ls() -> list[str]:
    out = run(["docker", "exec", CONTAINER, "ls", f"{SERVER_DIR}/{DEMOS}"], check=False, capture=True).stdout
    return sorted(out.split())


def logs() -> str:
    server = run(["docker", "logs", CONTAINER], capture=True).stdout
    amxx = run(["docker", "exec", CONTAINER, "/bin/sh", "-lc", f"cat {SERVER_DIR}/addons/amxmodx/logs/*.log 2>/dev/null"],
               check=False, capture=True).stdout
    hltv = run(["docker", "exec", CONTAINER, "/bin/sh", "-lc", "cat /tmp/hltv.log 2>/dev/null"], check=False, capture=True).stdout
    return server + "\n" + amxx + "\n--- hltv ---\n" + hltv


def wait_for(predicate, seconds: int, what: str):
    deadline = time.time() + seconds
    while time.time() < deadline:
        value = predicate()
        if value:
            return value
        time.sleep(1)
    print(logs()[-15000:])
    raise SystemExit(f"timed out waiting for: {what}")


def main() -> None:
    backend = Path(tempfile.mkdtemp(prefix="demos-e2e-"))
    mock = subprocess.Popen([sys.executable, str(ROOT / "tools/mock_demos.py"), "--port", "18090", "--token", TOKEN,
                             "--dir", str(backend)], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    try:
        prepare_files()
        (AMXX / "configs/plugins/FluteDemos/flute_demos.cfg").write_text(
            f'demos_site "http://127.0.0.1:18090/api/v1/demos/upload"\ndemos_token "{TOKEN}"\ndemos_allow_http "1"\n'
            'demos_hltv_address "127.0.0.1:27020"\ndemos_hltv_password "e2e"\n', encoding="utf-8")
        blobs = seed(AMXX / "data/demos")

        run(["docker", "rm", "-f", CONTAINER], check=False, capture=True)
        if run(["docker", "image", "inspect", IMAGE], check=False, capture=True).returncode != 0:
            run(["docker", "pull", "--platform", "linux/amd64", IMAGE])
        start = ("cd /home/steam/csserver && "
                 "(LD_LIBRARY_PATH=. script -qfc './hltv -port 27020 +adminpassword e2e +delay 0 +autoretry 1 "
                 "+connect 127.0.0.1:27016' /tmp/hltv.log >/dev/null 2>&1 &) ; "
                 "./hlds_run -game cstrike +port 27016 +rcon_password e2epw +map de_dust2 +maxplayers 8 +sv_lan 1")
        run(["docker", "create", "--platform", "linux/amd64", "--security-opt", "seccomp=unconfined", "--network", "host", "--name", CONTAINER,
             "--entrypoint", "/bin/sh", IMAGE, "-lc", start], capture=True)
        run(["docker", "cp", str(AMXX), f"{CONTAINER}:{SERVER_DIR}/addons"])
        run(["docker", "start", CONTAINER], capture=True)

        # 1. map-start scan + uploads
        for uuid in ("1729000000000001", "1729000000000002"):
            wait_for(lambda u=uuid: (backend / u / "complete").exists(), 120, f"upload {uuid} complete")
        requests = [json.loads(line) for line in (backend / "requests.jsonl").read_text().splitlines()]
        print(f"backend saw {len(requests)} requests")
        assert (backend / "1729000000000001/demo.dem").read_bytes() == blobs["A"], "A: uploaded bytes differ"
        assert (backend / "1729000000000002/demo.dem").read_bytes() == blobs["B"], "B: uploaded bytes differ"
        assert (backend / "1729000000000001/complete").read_text() == "3", "A: total_chunks must be 3 (5 MB / 2 MiB)"
        got_meta = json.loads((backend / "1729000000000001/metadata.json").read_text(encoding="utf-8"))
        assert got_meta["voice"]["participants"][0]["name"] == PARTICIPANT["name"], "A: json_data not byte-exact (UTF-8)"
        assert all(r["method"] == "POST" for r in requests), "every request must be POST"
        assert all(r["key"] and not r["legacy"] for r in requests), "every request must be signed by key id, no X-API-KEY / Bearer"
        chunk_types = {r["content_type"] for r in requests if r["action"] == "chunk"}
        assert chunk_types == {"application/octet-stream"}, f"chunk content type {chunk_types}"
        files = wait_for(lambda: (lambda f: f if "1729000000000001.dem" not in f else None)(container_ls()), 30, "A .dem deleted")
        print("demo folder after scan:", files)
        expected = {"1729000000000001.json", "1729000000000002.json", "1729000000000003.json"}
        assert set(files) == expected, f"after scan expected {sorted(expected)}, got {files}"

        # 2. live recording through HLTV, then discard (no real player joined)
        wait_for(lambda: "hltv_connected=1" in rcon("demos_status"), 60, "HLTV connected to the server")
        rcon("demos_record")
        uuid = wait_for(lambda: (re.findall(r"Starting demo recording (\d+)", logs()) or [None])[-1], 20, "recording started")
        wait_for(lambda: any(f.startswith(uuid + "-") for f in container_ls()), 30, "HLTV demo file created")
        rcon("demos_stoprecord")
        wait_for(lambda: f"discarding {uuid}" in logs(), 20, "empty recording discarded")
        wait_for(lambda: not any(f.startswith(uuid) for f in container_ls()), 20, "discarded files removed")
        print("E2E OK: scan + upload (A, B), stray/empty/orphan cleanup (C, D, E), HLTV record + discard")
    finally:
        text = logs() if run(["docker", "inspect", CONTAINER], check=False, capture=True).returncode == 0 else ""
        (ROOT / ".validation").mkdir(exist_ok=True)
        (ROOT / ".validation/e2e.log").write_text(text, encoding="utf-8")
        run(["docker", "rm", "-f", CONTAINER], check=False, capture=True)
        mock.terminate()


if __name__ == "__main__":
    main()
