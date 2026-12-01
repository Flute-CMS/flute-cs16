#!/usr/bin/env bash
# Speaks the upload protocol by hand (curl + openssl) against tools/mock_demos.py: signed requests, out-of-order
# chunks, early complete, a legacy X-API-KEY and a bad signature refused, a signed answer, then checks the
# assembled demo is byte-identical. Guards the reference receiver used for e2e tests.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
DIR="$(mktemp -d)"
TOKEN="flute_srv_$(printf 'ef%.0s' {1..24})"
python3 "$ROOT/tools/mock_demos.py" --port 18091 --token "$TOKEN" --dir "$DIR" >/dev/null 2>&1 &
PID=$!
trap 'kill $PID; rm -rf "$DIR"' EXIT
sleep 1
head -c 3000000 /dev/urandom > "$DIR/demo.bin"
head -c 2097152 "$DIR/demo.bin" > "$DIR/c0"
tail -c +2097153 "$DIR/demo.bin" > "$DIR/c1"
U=1729012345000001
SITE=http://127.0.0.1:18091
P=/api/v1/demos/upload
hex() { if command -v sha256sum >/dev/null; then sha256sum | cut -d' ' -f1; else shasum -a 256 | cut -d' ' -f1; fi; }
K="$(printf '%s' "$TOKEN" | hex)"
KEY_ID="$(printf '%s' "$K" | hex | cut -c1-32)"
SEQ=0
expect() { [[ "$2" == "$1" ]] || { echo "FAIL $3: got $2 want $1"; exit 1; }; echo "ok $3"; }

# send <target> <body file> [extra curl args...]: a signed POST, prints the HTTP status. SIGN_TARGET signs another path.
send() {
  local target="$1" body="$2"; shift 2
  SEQ=$((SEQ + 1))
  local ts nonce sig
  ts="$(($(date +%s) * 1000 + SEQ))"
  nonce="$(printf 'nonce%027d' "$SEQ")"
  sig="$(printf '%s\nPOST\n%s\n%s\n%s' "$ts" "${SIGN_TARGET:-$target}" "$(hex < "$body")" "$nonce" | openssl dgst -sha256 -hmac "$K" | sed 's/^.*= *//')"
  curl -s -o "$DIR/answer" -w "%{http_code}" -H "X-Flute-Key: $KEY_ID" -H "X-Flute-Timestamp: $ts" -H "X-Flute-Nonce: $nonce" \
    -H "X-Flute-Signature: sha256=$sig" --data-binary @"$body" "$@" "$SITE$target"
}

printf 'upload_id=%s&total_size=3000000&json_data=%s' "$U" '%7B%22demo_uuid%22%3A1729012345000001%2C%22map%22%3A%22de_dust2%22%7D' > "$DIR/init"
printf 'upload_id=%s&total_chunks=2' "$U" > "$DIR/complete"
expect 200 "$(send "$P?action=init" "$DIR/init" -H 'Content-Type: application/x-www-form-urlencoded')" init
grep -q '"signature": "sha256=' "$DIR/answer" && echo "ok answer is signed"
expect 503 "$(send "$P?action=complete" "$DIR/complete")" "complete before chunks"
expect 200 "$(send "$P?action=chunk&upload_id=$U&chunk=1" "$DIR/c1" -H 'Content-Type: application/octet-stream')" chunk1
expect 200 "$(send "$P?action=chunk&upload_id=$U&chunk=0" "$DIR/c0" -H 'Content-Type: application/octet-stream')" chunk0
expect 401 "$(curl -s -o /dev/null -w "%{http_code}" -H "X-API-KEY: $TOKEN" --data-binary @"$DIR/complete" "$SITE$P?action=complete")" "legacy X-API-KEY"
expect 401 "$(SIGN_TARGET="$P?action=init" send "$P?action=complete" "$DIR/complete")" "signature over another path"
expect 200 "$(send "$P?action=complete" "$DIR/complete")" complete
cmp "$DIR/demo.bin" "$DIR/$U/demo.dem" && echo "ok assembled demo identical"
