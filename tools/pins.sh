# Toolchain of both plugins, sourced by connect/tools/build.sh and demos/tools/build.sh. Every download is
# checked against its SHA-256, so a moved tag or a replaced release file fails the build instead of shipping.
AMXX_19_URL="https://github.com/alliedmodders/amxmodx/releases/download/1.9.0.5303/amxmodx-1.9.0-git5303-base-linux.tar.gz"
AMXX_19_SHA256="1ed6898ced2c1fcf225c288b94effc19917e987b284e42911587738ee3c93699"
AMXX_110_URL="https://www.amxmodx.org/amxxdrop/1.10/amxmodx-1.10.0-git5488-base-linux.tar.gz"
AMXX_110_SHA256="b537f5c5972294afcd5b022e5ffc44627738dfb029ad1b2eab5dc482c8812391"
REAPI_URL="https://github.com/rehlds/ReAPI/releases/download/5.26.0.338/reapi-bin-5.26.0.338.zip"
REAPI_SHA256="0f39de7428aacd0fc6890eab0af62c616b592408dd7ab8e91aa53787fba9e08d"
# 1.5.0 adds ezhttp_option_append_body_binary (demos); the connect plugin needs 1.4.0+ at run time
EASYHTTP_TAG="1.5.0"
EASYHTTP_INC_SHA256="31b2e852ceaa2012bdfc8725f8dad41cbf0b67a271c7c97ea60c130807af9bdd"
EASYHTTP_JSON_INC_SHA256="9b804efd85b2d2b1bc9fa125e0de4789db84bcdd1f964ebb2f2faec8ed4f831d"

sha256_of() {
  if command -v sha256sum >/dev/null; then sha256sum "$1" | cut -d' ' -f1; else shasum -a 256 "$1" | cut -d' ' -f1; fi
}

# fetch <url> <file> <sha256>: downloads once, checks the hash every time
fetch() {
  local url="$1" out="$2" sha="$3"
  if [[ ! -f "$out" ]]; then
    mkdir -p "$(dirname "$out")"
    curl -fsSL "$url" -o "$out.part"
    mv "$out.part" "$out"
  fi
  if [[ "$(sha256_of "$out")" != "$sha" ]]; then
    echo "SHA-256 mismatch for $url" >&2
    rm -f "$out"
    exit 1
  fi
}

# fetch_easyhttp_includes <dir>
fetch_easyhttp_includes() {
  local base="https://raw.githubusercontent.com/Next21Team/AmxxEasyHttp/$EASYHTTP_TAG/amxx/scripting/include"
  fetch "$base/easy_http.inc" "$1/easy_http.inc" "$EASYHTTP_INC_SHA256"
  fetch "$base/easy_http_json.inc" "$1/easy_http_json.inc" "$EASYHTTP_JSON_INC_SHA256"
}
