#!/usr/bin/env python3
from __future__ import annotations

import argparse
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


def run(cmd: list[str], check: bool = True, capture: bool = False) -> subprocess.CompletedProcess:
    return subprocess.run(cmd, check=check, text=True, capture_output=capture)


def download(url: str, path: Path) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    if not path.exists():
        urllib.request.urlretrieve(url, path)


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
    VALIDATION.mkdir(parents=True, exist_ok=True)

    base_tar = TOOLS / "amxx-base-linux.tar.gz"
    cstrike_tar = TOOLS / "amxx-cstrike-linux.tar.gz"
    easy_zip = TOOLS / "easyhttp-linux.zip"
    reapi_zip = TOOLS / "reapi-bin.zip"

    download("https://github.com/alliedmodders/amxmodx/releases/download/1.9.0.5303/amxmodx-1.9.0-git5303-base-linux.tar.gz", base_tar)
    download("https://github.com/alliedmodders/amxmodx/releases/download/1.9.0.5303/amxmodx-1.9.0-git5303-cstrike-linux.tar.gz", cstrike_tar)
    download("https://github.com/Next21Team/AmxxEasyHttp/releases/download/1.4.0/release_linux_v1.4.0.zip", easy_zip)
    if revoice:
        download("https://github.com/rehlds/ReAPI/releases/download/5.26.0.338/reapi-bin-5.26.0.338.zip", reapi_zip)

    extract_zip_once(easy_zip, TOOLS / "easyhttp-linux/release_linux_v1.4.0/addons/amxmodx/modules/easy_http_amxx_i386.so", TOOLS / "easyhttp-linux")
    if revoice:
        extract_zip_once(reapi_zip, TOOLS / "reapi-bin/addons/amxmodx/modules/reapi_amxx_i386.so", TOOLS / "reapi-bin")

    if VALIDATION.exists():
        shutil.rmtree(VALIDATION)
    VALIDATION.mkdir(parents=True)
    with tarfile.open(base_tar, "r:gz") as tf:
        tf.extractall(VALIDATION)
    with tarfile.open(cstrike_tar, "r:gz") as tf:
        tf.extractall(VALIDATION)

    plugin_name = "flutecms_cs16_bridge_revoice.amxx" if revoice else "flutecms_cs16_bridge_engine.amxx"
    plugin_path = ROOT / "dist" / plugin_name
    if not plugin_path.exists():
        plugin_path = ROOT / plugin_name
    if not plugin_path.exists():
        raise SystemExit(f"Build artifact not found: {plugin_name}. Run tools/build.sh first.")

    shutil.copy2(plugin_path, VALIDATION / "addons/amxmodx/plugins/flutecms_cs16_bridge.amxx")
    clans_plugin = ROOT / "dist" / "flutecms_cs16_clans.amxx"
    if clans_plugin.exists():
        shutil.copy2(clans_plugin, VALIDATION / "addons/amxmodx/plugins/flutecms_cs16_clans.amxx")
    shutil.copy2(TOOLS / "easyhttp-linux/release_linux_v1.4.0/addons/amxmodx/modules/easy_http_amxx_i386.so", VALIDATION / "addons/amxmodx/modules/easy_http_amxx_i386.so")
    shutil.copy2(TOOLS / "easyhttp-linux/release_linux_v1.4.0/addons/amxmodx/data/amxx_easy_http_cacert.pem", VALIDATION / "addons/amxmodx/data/amxx_easy_http_cacert.pem")

    if revoice:
        shutil.copy2(TOOLS / "reapi-bin/addons/amxmodx/modules/reapi_amxx_i386.so", VALIDATION / "addons/amxmodx/modules/reapi_amxx_i386.so")
        with (VALIDATION / "addons/amxmodx/configs/modules.ini").open("a", encoding="utf-8") as fh:
            fh.write("\nreapi\n")

    shutil.copy2(ROOT / "data/lang/flutecms_cs16_bridge.txt", VALIDATION / "addons/amxmodx/data/lang/flutecms_cs16_bridge.txt")
    if (ROOT / "data/lang/flutecms_cs16_clans.txt").exists():
        shutil.copy2(ROOT / "data/lang/flutecms_cs16_clans.txt", VALIDATION / "addons/amxmodx/data/lang/flutecms_cs16_clans.txt")
    cfg_dir = VALIDATION / "addons/amxmodx/configs/plugins/FluteCMS"
    cfg_dir.mkdir(parents=True, exist_ok=True)
    shutil.copy2(ROOT / "configs/plugins/FluteCMS/flutecms_cs16_bridge.cfg", cfg_dir / "flutecms_cs16_bridge.cfg")
    if (ROOT / "configs/plugins/FluteCMS/flutecms_cs16_clans.cfg").exists():
        shutil.copy2(ROOT / "configs/plugins/FluteCMS/flutecms_cs16_clans.cfg", cfg_dir / "flutecms_cs16_clans.cfg")
    with (VALIDATION / "addons/amxmodx/configs/plugins.ini").open("a", encoding="utf-8") as fh:
        fh.write("\nflutecms_cs16_bridge.amxx\n")
        if clans_plugin.exists():
            fh.write("flutecms_cs16_clans.amxx\n")


def append_api_config(api_base: str, token: str) -> None:
    cfg = VALIDATION / "addons/amxmodx/configs/plugins/FluteCMS/flutecms_cs16_bridge.cfg"
    with cfg.open("a", encoding="utf-8") as fh:
        fh.write(f'\nflute_api_base "{api_base}"\n')
        fh.write(f'flute_server_token "{token}"\n')
        fh.write('flute_poll_interval "10.0"\n')
        fh.write('flute_debug "1"\n')
    clans_cfg = VALIDATION / "addons/amxmodx/configs/plugins/FluteCMS/flutecms_cs16_clans.cfg"
    if clans_cfg.exists():
        with clans_cfg.open("a", encoding="utf-8") as fh:
            fh.write(f'\nflute_clans_api_base "{api_base}"\n')
            fh.write(f'flute_clans_server_token "{token}"\n')
            fh.write('flute_clans_debug "1"\n')


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--image", default="timoxo/cs1.6:2.0.0823")
    parser.add_argument("--container", default="flute-cs16-validation")
    parser.add_argument("--port", default="27016")
    parser.add_argument("--api-base", default="")
    parser.add_argument("--server-token", default="validation-token")
    parser.add_argument("--wait-seconds", type=int, default=12)
    parser.add_argument("--revoice", action="store_true")
    parser.add_argument("--keep-running", action="store_true")
    args = parser.parse_args()

    prepare_files(args.revoice)
    if args.api_base:
        append_api_config(args.api_base, args.server_token)

    inspected = run(["docker", "inspect", args.container], check=False, capture=True)
    if inspected.returncode == 0:
        run(["docker", "rm", "-f", args.container], check=False)

    image_present = run(["docker", "image", "inspect", args.image], check=False, capture=True)
    if image_present.returncode != 0:
        run(["docker", "pull", args.image])
    run([
        "docker", "create",
        "--name", args.container,
        "--entrypoint", "/bin/sh",
        args.image,
        "-lc",
        f"cd /home/steam/csserver && ./hlds_run -game cstrike +port {args.port} +map de_dust2 +maxplayers 8 +log on +sv_lan 1",
    ])
    run(["docker", "cp", str(VALIDATION / "addons" / "amxmodx"), f"{args.container}:/home/steam/csserver/cstrike/addons"])
    run(["docker", "start", args.container])
    time.sleep(args.wait_seconds)

    logs = run(["docker", "logs", args.container, "--tail", "320"], capture=True).stdout
    print(logs)

    failure = None
    checks = [
        (r"AMX Mod X version 1\.9\.0\.5303", "AMXX 1.9 did not load", True),
        (r"Amxx Easy Http", "easy_http module did not load", True),
        (r"flutecms_cs16_bridge\.amxx", "Flute plugin did not execute", True),
        (r"unknown function|Run time error|Function is not present", "AMXX reported a runtime error", False),
        (r"Segmentation fault|Server restart in 10 seconds|crash_[0-9]", "HLDS crashed during validation", False),
        (r"Failed to load plugin 'flutecms|Failed to load plugin 'easy|plugin .*flutecms.*failed to load", "AMXX/Metamod failed to load a required plugin", False),
    ]
    for pattern, message, should_match in checks:
        matched = re.search(pattern, logs, re.IGNORECASE)
        if should_match and not matched:
            failure = message
            break
        if not should_match and matched:
            failure = message
            break

    if not failure and args.api_base and "connected to Flute CMS" not in logs:
        failure = "Flute API handshake did not complete"
    if not failure and args.revoice and "ReAPI" not in logs:
        failure = "ReAPI did not load for Revoice build"

    if not args.keep_running:
        run(["docker", "stop", args.container], check=False)

    if failure:
        raise SystemExit(failure)

    print("Validation OK: server started and Flute plugin executed.")


if __name__ == "__main__":
    main()
