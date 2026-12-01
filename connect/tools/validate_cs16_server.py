#!/usr/bin/env python3
"""Boots a real HLDS + AMXX 1.9 in Docker with the built plugins and checks the server log.

Loads flute_cs16_connect (engine or --revoice build) and the flute_cs16_selftest plugin, whose checks must
all pass. With --api-base the plugin is configured against that site (e.g. tools/mock_flute_api.py) and
must report "connected to Flute". --expect / --reject add log patterns (regex) that must / must not appear.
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


def extract_zip_once(archive: Path, marker: Path, dest: Path) -> None:
    if marker.exists():
        return
    if dest.exists():
        shutil.rmtree(dest)
    dest.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(archive) as zf:
        zf.extractall(dest)


def prepare_files(revoice: bool) -> None:
    TOOLS.mkdir(parents=True, exist_ok=True)
    base_tar = TOOLS / "amxx-base-linux.tar.gz"
    cstrike_tar = TOOLS / "amxx-cstrike-linux.tar.gz"
    easy_zip = TOOLS / "easyhttp-linux.zip"
    reapi_zip = TOOLS / "reapi-bin.zip"

    download("https://github.com/alliedmodders/amxmodx/releases/download/1.9.0.5303/amxmodx-1.9.0-git5303-base-linux.tar.gz", base_tar,
             "1ed6898ced2c1fcf225c288b94effc19917e987b284e42911587738ee3c93699")
    download("https://github.com/alliedmodders/amxmodx/releases/download/1.9.0.5303/amxmodx-1.9.0-git5303-cstrike-linux.tar.gz", cstrike_tar,
             "a2a5ef44bb366a90adf432c708ac49eb63b4b44d7b0de123e8cd52395d27b8e9")
    download("https://github.com/Next21Team/AmxxEasyHttp/releases/download/1.4.0/release_linux_v1.4.0.zip", easy_zip,
             "5d265398590f033900602c7e6e722d5232170f2ed2e48315f6af052e9de9082b")
    easy_root = TOOLS / "easyhttp-linux/release_linux_v1.4.0/addons/amxmodx"
    extract_zip_once(easy_zip, easy_root / "modules/easy_http_amxx_i386.so", TOOLS / "easyhttp-linux")
    if revoice:
        download("https://github.com/rehlds/ReAPI/releases/download/5.26.0.338/reapi-bin-5.26.0.338.zip", reapi_zip,
                 "0f39de7428aacd0fc6890eab0af62c616b592408dd7ab8e91aa53787fba9e08d")
        extract_zip_once(reapi_zip, TOOLS / "reapi-bin/addons/amxmodx/modules/reapi_amxx_i386.so", TOOLS / "reapi-bin")

    if VALIDATION.exists():
        shutil.rmtree(VALIDATION)
    VALIDATION.mkdir(parents=True)
    for archive in (base_tar, cstrike_tar):
        with tarfile.open(archive, "r:gz") as tf:
            tf.extractall(VALIDATION)

    dist = ROOT / "dist"
    plugin = dist / ("flute_cs16_connect_revoice.amxx" if revoice else "flute_cs16_connect.amxx")
    selftest = dist / "flute_cs16_selftest.amxx"
    for artifact in (plugin, selftest):
        if not artifact.exists():
            raise SystemExit(f"Build artifact not found: {artifact.name}. Run tools/build.sh first.")
    shutil.copy2(plugin, AMXX / "plugins/flute_cs16_connect.amxx")
    shutil.copy2(selftest, AMXX / "plugins/flute_cs16_selftest.amxx")

    shutil.copy2(easy_root / "modules/easy_http_amxx_i386.so", AMXX / "modules/easy_http_amxx_i386.so")
    shutil.copy2(easy_root / "data/amxx_easy_http_cacert.pem", AMXX / "data/amxx_easy_http_cacert.pem")
    if revoice:
        shutil.copy2(TOOLS / "reapi-bin/addons/amxmodx/modules/reapi_amxx_i386.so", AMXX / "modules/reapi_amxx_i386.so")
        with (AMXX / "configs/modules.ini").open("a", encoding="utf-8") as fh:
            fh.write("\nreapi\n")

    shutil.copy2(ROOT / "data/lang/flute_cs16_connect.txt", AMXX / "data/lang/flute_cs16_connect.txt")
    shutil.copytree(ROOT / "configs/plugins/FluteConnect", AMXX / "configs/plugins/FluteConnect")
    with (AMXX / "configs/plugins.ini").open("a", encoding="utf-8") as fh:
        fh.write("\nflute_cs16_connect.amxx debug\nflute_cs16_selftest.amxx debug\n")


def append_api_config(api_base: str, token: str) -> None:
    with (AMXX / "configs/plugins/FluteConnect/flute_connect.cfg").open("a", encoding="utf-8") as fh:
        fh.write(f'\nflute_url "{api_base}"\nflute_token "{token}"\nflute_debug "1"\n')
        # The mock is plain http on the Docker host, and the scripted batch exercises raw commands.
        fh.write('flute_allow_http "1"\nflute_allow_raw "1"\n')


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--image", default="timoxo/cs1.6:2.0.0823@sha256:8d613d7be95501ca9265fa998df8377f0a732dd579b645f5c595e723aafa7ce3")
    parser.add_argument("--container", default="flute-cs16-validation")
    parser.add_argument("--port", default="27016")
    parser.add_argument("--api-base", default="")
    parser.add_argument("--server-token", default="flute_srv_" + "ab" * 24)
    parser.add_argument("--wait-seconds", type=int, default=15)
    parser.add_argument("--revoice", action="store_true")
    parser.add_argument("--keep-running", action="store_true")
    parser.add_argument("--expect", action="append", default=[])
    parser.add_argument("--reject", action="append", default=[])
    args = parser.parse_args()

    prepare_files(args.revoice)
    if args.api_base:
        append_api_config(args.api_base, args.server_token)

    if run(["docker", "inspect", args.container], check=False, capture=True).returncode == 0:
        run(["docker", "rm", "-f", args.container], check=False, capture=True)
    if run(["docker", "image", "inspect", args.image], check=False, capture=True).returncode != 0:
        run(["docker", "pull", "--platform", "linux/amd64", args.image])
    run([
        "docker", "create", "--platform", "linux/amd64", "--security-opt", "seccomp=unconfined", "--name", args.container,
        "--add-host", "host.docker.internal:host-gateway",
        "--entrypoint", "/bin/sh", args.image, "-lc",
        f"cd /home/steam/csserver && ./hlds_run -game cstrike +port {args.port} +map de_dust2 +maxplayers 8 +sv_lan 1",
    ], capture=True)
    run(["docker", "cp", str(AMXX), f"{args.container}:/home/steam/csserver/cstrike/addons"])
    run(["docker", "start", args.container], capture=True)
    time.sleep(args.wait_seconds)

    logs = run(["docker", "logs", args.container], capture=True).stdout
    amxx_logs = run(["docker", "exec", args.container, "/bin/sh", "-lc",
                     "cat /home/steam/csserver/cstrike/addons/amxmodx/logs/*.log 2>/dev/null"], check=False, capture=True).stdout
    state = run(["docker", "exec", args.container, "/bin/sh", "-lc",
                 "cat /home/steam/csserver/cstrike/addons/amxmodx/data/flute_connect_state.json 2>/dev/null"], check=False, capture=True).stdout
    everything = logs + "\n" + amxx_logs
    print(everything[-12000:])
    print("--- state file ---\n" + state)
    (ROOT / ".validation/hlds.log").write_text(everything, encoding="utf-8")
    (ROOT / ".validation/state.json").write_text(state, encoding="utf-8")

    checks = [
        (r"AMX Mod X version 1\.9", "AMXX 1.9 did not load", True),
        (r"flute_selftest\] ALL PASSED", "selftest did not pass", True),
        (r"Run time error|Function is not present|unknown function|native .* not found", "AMXX runtime error", False),
        # Needs x86 Linux: on Apple Silicon 32-bit HLDS runs under qemu-i386 and segfaults in a Steam
        # thread right after the map loads (before the first frame), with or without these plugins.
        (r"Segmentation fault|crash_[0-9]", "HLDS crashed", False),
        (r"Failed to load plugin|failed to load", "a plugin failed to load", False),
    ]
    if args.api_base:
        checks.append((r"connected to Flute, server id 7", "the plugin did not connect to the site", True))
    checks += [(p, f"expected log pattern missing: {p}", True) for p in args.expect]
    checks += [(p, f"rejected log pattern present: {p}", False) for p in args.reject]

    failure = None
    for pattern, message, should_match in checks:
        if bool(re.search(pattern, everything, re.IGNORECASE)) != should_match:
            failure = message
            break

    if not args.keep_running:
        run(["docker", "rm", "-f", args.container], check=False, capture=True)
    if failure:
        raise SystemExit(failure)
    print("Validation OK: HLDS started, selftest passed" + (", plugin synced with the site." if args.api_base else "."))


if __name__ == "__main__":
    main()
