#!/usr/bin/env bash
# Batteria FFI su wasm con il tool canonico tools/sh/wasm_test_boot.sh.
# Uso: wasm_ffi_battery.sh <workdir> [file.bas ...]
# Riepilogo: PASS (output == EXPECT) / KO / SKIP (nessun EXPECT o non linkabile).
set -u
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"; cd "$ROOT"
WD="${1:?workdir}"; shift
mkdir -p "$WD"

if [ "$#" -gt 0 ]; then
  FILES=("$@")
else
  FILES=()
  for d in stats finance bits; do
    for f in shared/minitests/$d/*.bas; do
      case "$f" in *.gen*) continue ;; esac
      FILES+=("$f")
    done
  done
fi

pass=0; ko=0; skip=0
: > "$WD/battery.txt"
for f in "${FILES[@]}"; do
  [ -f "$f" ] || { skip=$((skip+1)); printf 'SKIP  %s (assente)\n' "$f" >> "$WD/battery.txt"; continue; }
  if [ -z "$(sed -n "s/^[[:space:]]*' EXPECT: //p" "$f" | head -1)" ]; then
    skip=$((skip+1)); printf 'SKIP  %s (nessun EXPECT)\n' "$f" >> "$WD/battery.txt"; continue
  fi
  out=$(bash "$ROOT/tools/sh/wasm_test_boot.sh" "$WD/wt" "$f" 2>&1 | tail -3)
  if printf '%s' "$out" | grep -q '=> PARI'; then
    pass=$((pass+1)); printf 'PASS  %s\n' "$f" >> "$WD/battery.txt"
  else
    # awk e non `grep -oE`: il grep ERE di sistema va in "repetition-operator invalid" su
    # righe lunghe (i comandi zig emessi) e la ragione del KO andrebbe persa.
    reason=$(printf '%s\n' "$out" | awk '
      {
        if (r == "") { p = index($0, "RuntimeError: "); if (p > 0) { r = substr($0, p, 60) } }
        if (r == "") { p = index($0, "error: "); if (p > 0) { r = substr($0, p, 72) } }
        if (r == "") { p = index($0, "ERROR 5: [FFI] simbolo "); if (p > 0) { r = substr($0, p, 90) } }
      }
      END { gsub(/[ \t]+/, " ", r); print r }')
    ko=$((ko+1)); printf 'KO    %s  <%s>\n' "$f" "$reason" >> "$WD/battery.txt"
  fi
done
cat "$WD/battery.txt"
printf '\nTOTALE: PASS=%d KO=%d SKIP=%d\n' "$pass" "$ko" "$skip"
