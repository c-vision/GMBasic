#!/usr/bin/env bash
# GMBASIC — Gate PRINT # della pipeline 100% C (`gmbchunk` + `gmb_vm_host`).
#
# PERCHE'. La gamba nativa ufficiale (C99Native) e le gambe gestite (IL/PCode/VM-C) sono
# coperte da io/printfile_line_endings.bas. La pipeline 100% C (compilatore C → chunk A1/GMBC
# → VM/C) non lo era: OPEN poteva restare un no-op, PRINT # poteva finire su un registro
# handle diverso o senza i tag di tipo, e il chunk poteva dichiarare una versione vecchia.
# Il risultato era un file vuoto o con byte diversi, SENZA nessun test rosso.
#
# COSA FA. Compila il MiniTest con `gmbchunk`, lo esegue con `gmb_vm_host` e confronta i byte
# di ogni file dichiarato nel test con la riga
#     ' CHUNK-BYTES: <path> <byte 0> <byte 1> ...
# letto con `od`. Controlla anche che il chunk dichiari la versione corrente (4 = PRINT #
# con i tag di tipo): un chunk vecchio verrebbe rifiutato dalla VM.
#
# Uso:
#   tools/sh/check_chunk_printfile.sh                  # il MiniTest predefinito
#   tools/sh/check_chunk_printfile.sh <file.bas>       # un altro MiniTest con righe CHUNK-BYTES
#
# Exit code: 0 = tutti i byte attesi, 1 = divergenza (o build/binari mancanti).
set -u

MONO="$(cd "$(dirname "$0")/../.." && pwd)"
FILE="${1:-$MONO/shared/minitests/io/printfile_chunk_bytes.bas}"
CHUNK_VER=4

CHUNK="$MONO/bin/gmbchunk"
VMHOST="$MONO/bin/gmb_vm_host"
[ -x "$CHUNK" ] || CHUNK="$MONO/GMBasic/native/gmb_compiler_c/build/gmbchunk"
[ -x "$VMHOST" ] || VMHOST="$MONO/GMBasic/native/gmb_vm_c/build/gmb_vm_host"

if [ ! -x "$CHUNK" ]; then
  echo "FAIL chunk gate: gmbchunk non trovato (build: cmake --build GMBasic/native/gmb_compiler_c/build --target gmbchunk)" >&2
  exit 1
fi
if [ ! -x "$VMHOST" ]; then
  echo "FAIL chunk gate: gmb_vm_host non trovato (build: cmake --build GMBasic/native/gmb_vm_c/build --target gmb_vm_host)" >&2
  exit 1
fi
if [ ! -f "$FILE" ]; then
  echo "FAIL chunk gate: MiniTest non trovato: $FILE" >&2
  exit 1
fi

# Le librerie native della VM: su macOS il loader non le trova dal solo rpath della build.
if [ "$(uname -s)" = "Darwin" ]; then
  RID="osx-arm64"
  [ "$(uname -m)" = "x86_64" ] && RID="osx-x64"
  export DYLD_LIBRARY_PATH="$MONO/GMBasic/build/libs/$RID:$HOME/.gmbasic/libs/$RID${DYLD_LIBRARY_PATH:+:$DYLD_LIBRARY_PATH}"
fi

NAME="${FILE#$MONO/shared/minitests/}"
WORK="$(mktemp -d "${TMPDIR:-/tmp}/gmb_chunk_gate.XXXXXX")"
trap 'rm -rf "$WORK"' EXIT
CHUNK_OUT="$WORK/case.chunk"

# I file del test non devono essere residui di un'esecuzione precedente.
grep -E "^' CHUNK-BYTES: " "$FILE" | while IFS= read -r line; do
  rest="${line#*: }"
  rm -f "${rest%% *}"
done

if ! "$CHUNK" "$FILE" "$CHUNK_OUT" >"$WORK/compile.log" 2>&1; then
  echo "FAIL $NAME (gmbchunk: $(tail -1 "$WORK/compile.log" | head -c 160))"
  exit 1
fi

# Versione del chunk: 4 byte di magic "GMBC" + 1 byte di versione.
ver="$(od -An -tu1 -N5 "$CHUNK_OUT" 2>/dev/null | tr -s ' \n' ' ' | sed -e 's/^ //' -e 's/ $//')"
want="71 77 66 67 $CHUNK_VER"
if [ "$ver" != "$want" ]; then
  echo "FAIL $NAME (chunk: $ver, atteso: $want — magic GMBC + versione $CHUNK_VER)"
  exit 1
fi

if ! "$VMHOST" "$CHUNK_OUT" >"$WORK/run.log" 2>&1; then
  echo "FAIL $NAME (gmb_vm_host: exit != 0, $(tail -1 "$WORK/run.log" | head -c 160))"
  exit 1
fi

fail=0
cases=0
while IFS= read -r line; do
  rest="${line#*: }"
  path="${rest%% *}"
  want_bytes="$(printf '%s' "${rest#"$path"}" | sed -e 's/^ *//' -e 's/ *$//')"
  got_bytes=""
  if [ -f "$path" ]; then
    got_bytes="$(od -An -tu1 "$path" | tr -s ' \n' ' ' | sed -e 's/^ //' -e 's/ $//')"
  fi
  cases=$((cases + 1))
  if [ "$got_bytes" = "$want_bytes" ]; then
    echo "PASS $NAME :: $(basename "$path")"
  else
    echo "FAIL $NAME :: $(basename "$path") byte: [$got_bytes] attesi: [$want_bytes]"
    fail=$((fail + 1))
  fi
done < <(grep -E "^' CHUNK-BYTES: " "$FILE")

if [ "$cases" -eq 0 ]; then
  echo "FAIL $NAME (nessuna riga ' CHUNK-BYTES: nel MiniTest: niente da verificare)"
  exit 1
fi

if [ "$fail" -ne 0 ]; then
  echo "chunk gate: $fail caso/i in divergenza su $cases"
  exit 1
fi
echo "chunk gate: PASS ($cases casi)"
exit 0
