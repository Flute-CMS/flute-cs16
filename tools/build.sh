#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
TOOLS="$ROOT/.tools"
DIST="$ROOT/dist"
SKIP_REVOICE="${SKIP_REVOICE:-0}"
SKIP_VTC="${SKIP_VTC:-0}"

mkdir -p "$TOOLS" "$DIST"

download() {
  local url="$1"
  local out="$2"
  if [[ ! -f "$out" ]]; then
    curl -fsSL "$url" -o "$out"
  fi
}

AMXX_ARCHIVE="$TOOLS/amxx-base-linux.tar.gz"
AMXX_DIR="$TOOLS/amxx-base-linux"
download "https://github.com/alliedmodders/amxmodx/releases/download/1.9.0.5303/amxmodx-1.9.0-git5303-base-linux.tar.gz" "$AMXX_ARCHIVE"
if [[ ! -x "$AMXX_DIR/addons/amxmodx/scripting/amxxpc" ]]; then
  rm -rf "$AMXX_DIR"
  mkdir -p "$AMXX_DIR"
  tar -xzf "$AMXX_ARCHIVE" -C "$AMXX_DIR"
  chmod +x "$AMXX_DIR/addons/amxmodx/scripting/amxxpc"
fi

EASYHTTP_ARCHIVE="$TOOLS/easyhttp-source.zip"
EASYHTTP_DIR="$TOOLS/easyhttp-source"
download "https://github.com/Next21Team/AmxxEasyHttp/archive/refs/heads/main.zip" "$EASYHTTP_ARCHIVE"
if [[ ! -f "$EASYHTTP_DIR/AmxxEasyHttp-main/amxx/scripting/include/easy_http.inc" ]]; then
  rm -rf "$EASYHTTP_DIR"
  mkdir -p "$EASYHTTP_DIR"
  unzip -q "$EASYHTTP_ARCHIVE" -d "$EASYHTTP_DIR"
fi

REAPI_ARCHIVE="$TOOLS/reapi-bin.zip"
REAPI_DIR="$TOOLS/reapi-bin"
if [[ "$SKIP_REVOICE" != "1" ]]; then
  download "https://github.com/rehlds/ReAPI/releases/download/5.26.0.338/reapi-bin-5.26.0.338.zip" "$REAPI_ARCHIVE"
  if [[ ! -f "$REAPI_DIR/addons/amxmodx/scripting/include/reapi.inc" ]]; then
    rm -rf "$REAPI_DIR"
    mkdir -p "$REAPI_DIR"
    unzip -q "$REAPI_ARCHIVE" -d "$REAPI_DIR"
  fi
fi

COMPILER="$AMXX_DIR/addons/amxmodx/scripting/amxxpc"
COMPILER_DIR="$(dirname "$COMPILER")"
COMMON_INCLUDES=(
  "-iscripting"
  "-iscripting/include"
  "-iscripting/flutecms_cs16"
  "-i$EASYHTTP_DIR/AmxxEasyHttp-main/amxx/scripting/include"
)

(
  cd "$ROOT"
  LD_LIBRARY_PATH="$COMPILER_DIR:${LD_LIBRARY_PATH:-}" "$COMPILER" "scripting/flutecms_cs16_bridge.sma" "-odist/flutecms_cs16_bridge_engine.amxx" "${COMMON_INCLUDES[@]}"
)

(
  cd "$ROOT"
  LD_LIBRARY_PATH="$COMPILER_DIR:${LD_LIBRARY_PATH:-}" "$COMPILER" "scripting/flutecms_cs16_clans.sma" "-odist/flutecms_cs16_clans.amxx" "${COMMON_INCLUDES[@]}"
)

if [[ "$SKIP_REVOICE" != "1" ]]; then
  (
    cd "$ROOT"
    LD_LIBRARY_PATH="$COMPILER_DIR:${LD_LIBRARY_PATH:-}" "$COMPILER" "scripting/flutecms_cs16_bridge.sma" "FLUTE_USE_REAPI_VTC=1" "-odist/flutecms_cs16_bridge_revoice.amxx" "${COMMON_INCLUDES[@]}" "-i$REAPI_DIR/addons/amxmodx/scripting/include"
  )
fi

if [[ "$SKIP_VTC" != "1" ]]; then
  (
    cd "$ROOT"
    LD_LIBRARY_PATH="$COMPILER_DIR:${LD_LIBRARY_PATH:-}" "$COMPILER" "scripting/flutecms_cs16_bridge.sma" "FLUTE_USE_VTC_API=1" "-odist/flutecms_cs16_bridge_vtc.amxx" "${COMMON_INCLUDES[@]}"
  )
fi

cp -f "$DIST/flutecms_cs16_bridge_engine.amxx" "$DIST/flutecms_cs16_bridge.amxx"
echo "Build OK: $DIST"
