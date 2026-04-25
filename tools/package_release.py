#!/usr/bin/env python3
from __future__ import annotations

import argparse
import shutil
import zipfile
from pathlib import Path


def copy_file(src: Path, dst: Path) -> None:
    dst.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(src, dst)


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--build-dir", default="dist")
    parser.add_argument("--name", default="flutecms-cs16-bridge.zip")
    args = parser.parse_args()

    root = Path(__file__).resolve().parents[1]
    dist = root / args.build_dir
    package_root = dist / "package"
    archive = dist / args.name

    main_plugin = dist / "flutecms_cs16_bridge.amxx"
    if not main_plugin.exists():
        raise SystemExit("Build artifact not found. Run tools/build.sh first.")

    if package_root.exists():
        shutil.rmtree(package_root)
    package_root.mkdir(parents=True)

    copy_file(main_plugin, package_root / "addons/amxmodx/plugins/flutecms_cs16_bridge.amxx")

    clans = dist / "flutecms_cs16_clans.amxx"
    if clans.exists():
        copy_file(clans, package_root / "addons/amxmodx/plugins/flutecms_cs16_clans.amxx")

    revoice = dist / "flutecms_cs16_bridge_revoice.amxx"
    if revoice.exists():
        copy_file(revoice, package_root / "addons/amxmodx/plugins/flutecms_cs16_bridge_revoice.amxx")

    vtc = dist / "flutecms_cs16_bridge_vtc.amxx"
    if vtc.exists():
        copy_file(vtc, package_root / "addons/amxmodx/plugins/flutecms_cs16_bridge_vtc.amxx")

    copy_file(root / "configs/plugins/FluteCMS/flutecms_cs16_bridge.cfg", package_root / "addons/amxmodx/configs/plugins/FluteCMS/flutecms_cs16_bridge.cfg")
    copy_file(root / "configs/plugins/FluteCMS/flutecms_cs16_clans.cfg", package_root / "addons/amxmodx/configs/plugins/FluteCMS/flutecms_cs16_clans.cfg")
    copy_file(root / "data/lang/flutecms_cs16_bridge.txt", package_root / "addons/amxmodx/data/lang/flutecms_cs16_bridge.txt")
    copy_file(root / "data/lang/flutecms_cs16_clans.txt", package_root / "addons/amxmodx/data/lang/flutecms_cs16_clans.txt")
    copy_file(root / "scripting/include/flutecms_cs16_bridge.inc", package_root / "addons/amxmodx/scripting/include/flutecms_cs16_bridge.inc")
    copy_file(root / "scripting/include/flutecms_cs16_compat.inc", package_root / "addons/amxmodx/scripting/include/flutecms_cs16_compat.inc")
    copy_file(root / "scripting/include/flutecms_cs16_clans.inc", package_root / "addons/amxmodx/scripting/include/flutecms_cs16_clans.inc")
    copy_file(root / "README.md", package_root / "README.md")

    docs_dst = package_root / "docs"
    docs_dst.mkdir(parents=True, exist_ok=True)
    for doc in (root / "docs").glob("*.md"):
        copy_file(doc, docs_dst / doc.name)

    if archive.exists():
        archive.unlink()

    with zipfile.ZipFile(archive, "w", compression=zipfile.ZIP_DEFLATED) as zf:
        for file in package_root.rglob("*"):
            if file.is_file():
                zf.write(file, file.relative_to(package_root))

    print(f"Package OK: {archive}")


if __name__ == "__main__":
    main()
