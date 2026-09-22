#!/usr/bin/env bash
# Builds every plugin variant into dist/.
#   AMXXPC_DIR=/path/to/addons/amxmodx/scripting  use another compiler (e.g. AMXX 1.10) instead of 1.9
#   SKIP_REVOICE=1 / SKIP_VTC=1                   skip a variant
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

COMPILER_DIR="${AMXXPC_DIR:-$AMXX_DIR/addons/amxmodx/scripting}"
COMPILER="$COMPILER_DIR/amxxpc"
INCLUDES=(
  "-iscripting"
  "-iscripting/include"
  "-i$EASYHTTP_DIR/AmxxEasyHttp-main/amxx/scripting/include"
)

compile() {
  local src="$1" out="$2"
  shift 2
  echo "== $out"
  (
    cd "$ROOT"
    LD_LIBRARY_PATH="$COMPILER_DIR:${LD_LIBRARY_PATH:-}" "$COMPILER" "$src" "-o$DIST/$out" "${INCLUDES[@]}" "$@"
  )
}

compile scripting/flute_cs16_connect.sma flute_cs16_connect.amxx
compile scripting/flutecms_cs16_clans.sma flutecms_cs16_clans.amxx
compile scripting/tests/flute_cs16_selftest.sma flute_cs16_selftest.amxx
if [[ "$SKIP_REVOICE" != "1" ]]; then
  compile scripting/flute_cs16_connect.sma flute_cs16_connect_revoice.amxx FLUTE_USE_REAPI_VTC=1 "-i$REAPI_DIR/addons/amxmodx/scripting/include"
fi
if [[ "$SKIP_VTC" != "1" ]]; then
  compile scripting/flute_cs16_connect.sma flute_cs16_connect_vtc.amxx FLUTE_USE_VTC_API=1
fi

echo "Build OK: $DIST"
