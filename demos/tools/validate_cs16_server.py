#!/usr/bin/env python3
"""Boots a real HLDS + AMXX 1.9 in Docker with the built plugins and checks the server log.

Loads flute_cs16_demos (must load: every native it uses resolves, incl. easy_http 1.5.0, sockets, fakemeta)
and flute_cs16_demos_selftest, whose checks must all pass.

Needs an x86-64 Linux host for anything past plugin_cfg: on Apple Silicon 32-bit HLDS runs under qemu and
segfaults in a Steam thread right after the map loads — with or without these plugins — so there only the
load + selftest part (which runs in plugin_cfg, before the crash) is meaningful.
"""
from __future__ import annotations

import argparse
import hashlib
import re
import shutil
import subprocess
import tarfile
import time
import urllib.request
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
TOOLS = ROOT / ".tools"
VALIDATION = ROOT / ".validation" / "amxx-linux"
AMXX = VALIDATION / "addons/amxmodx"


def run(cmd: list[str], check: bool = True, capture: bool = False) -> subprocess.CompletedProcess:
    return subprocess.run(cmd, check=check, text=True, capture_output=capture)


def download(url: str, path: Path, sha256: str) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    if not path.exists():
        urllib.request.urlretrieve(url, path)
    if hashlib.sha256(path.read_bytes()).hexdigest() != sha256:
        path.unlink()
        raise SystemExit(f"SHA-256 mismatch for {url}")


def prepare_files() -> None:
    base_tar = TOOLS / "amxx-base-linux-1.9.tar.gz"
    cstrike_tar = TOOLS / "amxx-cstrike-linux-1.9.tar.gz"
    easy_zip = TOOLS / "easyhttp-1.5.0-linux.zip"
    download("https://github.com/alliedmodders/amxmodx/releases/download/1.9.0.5303/amxmodx-1.9.0-git5303-base-linux.tar.gz", base_tar,
             "1ed6898ced2c1fcf225c288b94effc19917e987b284e42911587738ee3c93699")
    download("https://github.com/alliedmodders/amxmodx/releases/download/1.9.0.5303/amxmodx-1.9.0-git5303-cstrike-linux.tar.gz", cstrike_tar,
             "a2a5ef44bb366a90adf432c708ac49eb63b4b44d7b0de123e8cd52395d27b8e9")
    download("https://github.com/Next21Team/AmxxEasyHttp/releases/download/1.5.0/AmxxEasyHttp-1.5.0-linux-i386.zip", easy_zip,
             "be2cbcf41c61d1efc6edda8f16f093a7c990e53e079f1754a05e18a90015339a")

    if VALIDATION.exists():
        shutil.rmtree(VALIDATION)
    VALIDATION.mkdir(parents=True)
    for archive in (base_tar, cstrike_tar):
        with tarfile.open(archive, "r:gz") as tf:
            tf.extractall(VALIDATION)
    with zipfile.ZipFile(easy_zip) as zf:
        zf.extractall(VALIDATION)

    for name in ("flute_cs16_demos.amxx", "flute_cs16_demos_selftest.amxx"):
        artifact = ROOT / "dist" / name
        if not artifact.exists():
            raise SystemExit(f"Build artifact not found: {name}. Run tools/build.sh first.")
        shutil.copy2(artifact, AMXX / "plugins" / name)
    with (AMXX / "configs/modules.ini").open("a", encoding="utf-8") as fh:
        fh.write("\nsockets\nfakemeta\n")
    shutil.copytree(ROOT / "configs/plugins/FluteDemos", AMXX / "configs/plugins/FluteDemos")
    with (AMXX / "configs/plugins.ini").open("a", encoding="utf-8") as fh:
        fh.write("\nflute_cs16_demos.amxx debug\nflute_cs16_demos_selftest.amxx debug\n")


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--image", default="timoxo/cs1.6:2.0.0823@sha256:8d613d7be95501ca9265fa998df8377f0a732dd579b645f5c595e723aafa7ce3")
    parser.add_argument("--container", default="flute-cs16-demos-validation")
    parser.add_argument("--wait-seconds", type=int, default=25)
    parser.add_argument("--with-hltv", action="store_true",
                        help="also start the image's HLTV proxy; the plugin's plugin_cfg must reach it over rcon")
    args = parser.parse_args()

    prepare_files()
    start = "cd /home/steam/csserver && "
    if args.with_hltv:
        # the selftest drives this HLTV over rcon from plugin_cfg (see scripting/tests/*_selftest.sma)
        (AMXX / "data/demos_selftest_hltv.txt").write_text("127.0.0.1:27020 selftest\n", encoding="utf-8")
        # HLTV only prints its console to a terminal: run it under script(1) to get a log.
        start += "(LD_LIBRARY_PATH=. script -qfc './hltv -port 27020 +adminpassword selftest' /tmp/hltv.log >/dev/null 2>&1 &) ; sleep 6; "
    run(["docker", "rm", "-f", args.container], check=False, capture=True)
    if run(["docker", "image", "inspect", args.image], check=False, capture=True).returncode != 0:
        run(["docker", "pull", "--platform", "linux/amd64", args.image])
    run([
        "docker", "create", "--platform", "linux/amd64", "--security-opt", "seccomp=unconfined", "--name", args.container,
        "--entrypoint", "/bin/sh", args.image, "-lc",
        start + "./hlds_run -game cstrike +port 27016 +map de_dust2 +maxplayers 8 +sv_lan 1",
    ], capture=True)
    run(["docker", "cp", str(AMXX), f"{args.container}:/home/steam/csserver/cstrike/addons"])
    run(["docker", "start", args.container], capture=True)
    time.sleep(args.wait_seconds)

    logs = run(["docker", "logs", args.container], capture=True).stdout
    amxx_logs = run(["docker", "exec", args.container, "/bin/sh", "-lc",
                     "cat /home/steam/csserver/cstrike/addons/amxmodx/logs/*.log 2>/dev/null"], check=False, capture=True).stdout
    hltv_log = run(["docker", "exec", args.container, "/bin/sh", "-lc", "cat /tmp/hltv.log 2>/dev/null"], check=False, capture=True).stdout
    everything = logs + "\n" + amxx_logs + "\n--- hltv ---\n" + hltv_log
    print(everything[-12000:])
    (ROOT / ".validation/hlds.log").write_text(everything, encoding="utf-8")
    run(["docker", "rm", "-f", args.container], check=False, capture=True)

    checks = [
        (r"AMX Mod X version 1\.9", "AMXX 1.9 did not load", True),
        (r"demos_selftest\] ALL PASSED", "selftest did not pass", True),
        # the plugin's own work starts in OnConfigsExecuted, which qemu never reaches; any load/native problem
        # of flute_cs16_demos.amxx would be logged against it
        (r"flute_cs16_demos\.amxx\].*(error|fail)|\[flute_cs16_demos\.amxx\] Run time", "the plugin logged an error", False),
        (r"Run time error|Function is not present|unknown function|native .* not found|bad load|Plugin uses an unknown function", "AMXX load/runtime error", False),
        (r"Failed to load plugin|failed to load", "a plugin failed to load", False),
    ]
    if args.with_hltv:
        checks.append((r"demos_selftest\] PASS hltv record accepted", "HLTV did not accept the plugin's rcon record", True))
        checks.append((r'Executing rcon "record addons/amxmodx/data/demos/1729012345000001"', "HLTV log does not show the rcon", True))
        checks.append((r"Invalid rcon password", "HLTV did not refuse the wrong password", True))
    for pattern, message, should_match in checks:
        if bool(re.search(pattern, everything, re.IGNORECASE)) != should_match:
            raise SystemExit(message)
    print("Validation OK: HLDS loaded AMXX 1.9, the plugin loaded, selftest passed.")


if __name__ == "__main__":
    main()
