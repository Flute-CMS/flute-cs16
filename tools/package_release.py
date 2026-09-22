#!/usr/bin/env python3
"""Packs dist/*.amxx plus configs, lang files and includes into dist/FluteCS16Connect.zip (server layout)."""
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
    parser.add_argument("--name", default="FluteCS16Connect.zip")
    args = parser.parse_args()

    root = Path(__file__).resolve().parents[1]
    dist = root / args.build_dir
    package_root = dist / "package"
    archive = dist / args.name
    amxx = package_root / "addons/amxmodx"

    if not (dist / "flute_cs16_connect.amxx").exists():
        raise SystemExit("Build artifact not found. Run tools/build.sh first.")

    if package_root.exists():
        shutil.rmtree(package_root)
    package_root.mkdir(parents=True)

    # Only one of the three flute_cs16_connect*.amxx may be enabled in plugins.ini (see README).
    for name in ("flute_cs16_connect.amxx", "flute_cs16_connect_revoice.amxx", "flute_cs16_connect_vtc.amxx",
                 "flutecms_cs16_clans.amxx", "flute_cs16_selftest.amxx"):
        if (dist / name).exists():
            copy_file(dist / name, amxx / "plugins" / name)

    for cfg in (root / "configs/plugins/FluteConnect").iterdir():
        copy_file(cfg, amxx / "configs/plugins/FluteConnect" / cfg.name)
    copy_file(root / "configs/plugins/FluteCMS/flutecms_cs16_clans.cfg", amxx / "configs/plugins/FluteCMS/flutecms_cs16_clans.cfg")
    for lang in (root / "data/lang").glob("*.txt"):
        copy_file(lang, amxx / "data/lang" / lang.name)
    for inc in (root / "scripting/include").glob("*.inc"):
        copy_file(inc, amxx / "scripting/include" / inc.name)
    for doc in ("README.md", "README.en.md"):
        copy_file(root / doc, package_root / doc)
    for doc in (root / "docs").glob("*.md"):
        copy_file(doc, package_root / "docs" / doc.name)

    if archive.exists():
        archive.unlink()
    with zipfile.ZipFile(archive, "w", compression=zipfile.ZIP_DEFLATED) as zf:
        for file in sorted(package_root.rglob("*")):
            if file.is_file():
                zf.write(file, file.relative_to(package_root))

    print(f"Package OK: {archive}")


if __name__ == "__main__":
    main()
