#!/usr/bin/env python3
"""Packs dist/*.amxx plus the config, sources and docs into dist/FluteCS16Demos.zip (cstrike/ layout)."""
from __future__ import annotations

import shutil
import zipfile
from pathlib import Path


def main() -> None:
    root = Path(__file__).resolve().parents[1]
    dist = root / "dist"
    stage = dist / "package"
    amxx = stage / "addons/amxmodx"
    if not (dist / "flute_cs16_demos.amxx").exists():
        raise SystemExit("Build artifact not found. Run tools/build.sh first.")
    if stage.exists():
        shutil.rmtree(stage)

    files = {
        dist / "flute_cs16_demos.amxx": amxx / "plugins/flute_cs16_demos.amxx",
        dist / "flute_cs16_demos_selftest.amxx": amxx / "plugins/flute_cs16_demos_selftest.amxx",
        root / "configs/plugins/FluteDemos/flute_demos.cfg": amxx / "configs/plugins/FluteDemos/flute_demos.cfg",
        root / "scripting/flute_cs16_demos.sma": amxx / "scripting/flute_cs16_demos.sma",
    }
    for inc in (root / "scripting/flute_demos").glob("*.inc"):
        files[inc] = amxx / "scripting/flute_demos" / inc.name
    for doc in (root.parent / "docs/demos").glob("*.md"):
        files[doc] = stage / ("" if doc.name.startswith("README") else "docs") / doc.name
    for src, dst in files.items():
        dst.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(src, dst)

    archive = dist / "FluteCS16Demos.zip"
    archive.unlink(missing_ok=True)
    with zipfile.ZipFile(archive, "w", compression=zipfile.ZIP_DEFLATED) as zf:
        for file in sorted(stage.rglob("*")):
            if file.is_file():
                zf.write(file, file.relative_to(stage))
    print(f"Package OK: {archive}")


if __name__ == "__main__":
    main()
