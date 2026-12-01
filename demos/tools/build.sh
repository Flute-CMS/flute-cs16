#!/usr/bin/env bash
# Builds dist/flute_cs16_demos.amxx and dist/flute_cs16_demos_selftest.amxx (Linux; amxxpc is 32-bit, needs
# libc6:i386 — on macOS/arm run it in an amd64 container).
#   tools/build.sh                 # AMXX 1.9 compiler
#   AMXX_BRANCH=1.10 tools/build.sh
#   AMXXPC_DIR=/path/to/addons/amxmodx/scripting tools/build.sh
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
TOOLS="$ROOT/.tools"
DIST="$ROOT/dist"
AMXX_BRANCH="${AMXX_BRANCH:-1.9}"
mkdir -p "$TOOLS" "$DIST"
source "$ROOT/../tools/pins.sh"

if [[ -z "${AMXXPC_DIR:-}" ]]; then
  AMXX_DIR="$TOOLS/amxx-$AMXX_BRANCH"
  case "$AMXX_BRANCH" in
    1.9) fetch "$AMXX_19_URL" "$TOOLS/amxx-1.9.tar.gz" "$AMXX_19_SHA256" ;;
    1.10) fetch "$AMXX_110_URL" "$TOOLS/amxx-1.10.tar.gz" "$AMXX_110_SHA256" ;;
    *) echo "AMXX_BRANCH must be 1.9 or 1.10" >&2; exit 1 ;;
  esac
  if [[ ! -x "$AMXX_DIR/addons/amxmodx/scripting/amxxpc" ]]; then
    mkdir -p "$AMXX_DIR"
    tar -xzf "$TOOLS/amxx-$AMXX_BRANCH.tar.gz" -C "$AMXX_DIR"
    chmod +x "$AMXX_DIR/addons/amxmodx/scripting/amxxpc"
  fi
  AMXXPC_DIR="$AMXX_DIR/addons/amxmodx/scripting"
fi

EZ_INC="$TOOLS/easyhttp-$EASYHTTP_TAG/include"
fetch_easyhttp_includes "$EZ_INC"

compile() {
  local src="$1" out="$2"
  echo "== $out"
  (cd "$ROOT" && LD_LIBRARY_PATH="$AMXXPC_DIR:${LD_LIBRARY_PATH:-}" "$AMXXPC_DIR/amxxpc" "$src" "-o$DIST/$out" -iscripting "-i$ROOT/../connect/scripting/flute_connect" "-i$EZ_INC")
}

compile scripting/flute_cs16_demos.sma flute_cs16_demos.amxx
compile scripting/tests/flute_cs16_demos_selftest.sma flute_cs16_demos_selftest.amxx
echo "Build OK (AMXX $AMXX_BRANCH): $DIST"
