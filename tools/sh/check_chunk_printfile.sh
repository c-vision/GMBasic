#!/usr/bin/env bash
# GMBASIC — Gate I/O file della pipeline 100% C (`gmbchunk` + `gmb_vm_host`).
#
# PERCHE'. La gamba nativa ufficiale (C99Native) e le gambe gestite (IL/PCode/VM-C) sono
# coperte dai MiniTest di `io/`. La pipeline 100% C (compilatore C → chunk A1/GMBC → VM/C) non
# lo era: `OPEN` poteva restare un no-op o aprire con la modalità sbagliata, `PRINT #` poteva
# finire su un registro handle diverso o senza i tag di tipo, `WRITE #` poteva usare la syscall
# di PRINT (niente virgolette, niente virgole) e `USING F = OPEN(...)` poteva non compilare.
# Ogni difetto dava un file vuoto o con byte diversi, SENZA nessun test rosso.
#
# COSA FA. Compila ogni MiniTest con `gmbchunk`, lo esegue con `gmb_vm_host` e confronta i byte
# di ogni file dichiarato nel test con la riga
#     ' CHUNK-BYTES: <path> <byte 0> <byte 1> ...
# letto con `od`. Controlla anche che il chunk dichiari la versione corrente (4 = PRINT # con i
# tag di tipo): un chunk vecchio verrebbe rifiutato dalla VM.
#
# COPERTURA DEI QUATTRO CASI PREDEFINITI.
#   io/printfile_chunk_bytes.bas   PRINT #: tag di tipo, zona ',' di 14 colonne, print_hold
#   io/writefile_chunk_bytes.bas   WRITE #: virgolette, virgole, 0 e 1 come DATI (syscall 19)
#   io/openusing_chunk_bytes.bas   OPEN OUTPUT/APPEND/INPUT e USING F = OPEN(path, MODE)
#   io/inputfile_dim_type_chunk_bytes.bas  INPUT #/LINE INPUT #: tipo dal DIM (AS STRING),
#                                          suffisso `$` come fallback (syscall 17/18)
#
# Uso:
#   tools/sh/check_chunk_printfile.sh                  # i quattro MiniTest predefiniti
#   tools/sh/check_chunk_printfile.sh <file.bas> ...   # uno o più MiniTest con righe CHUNK-BYTES
#
# Exit code: 0 = tutti i byte attesi, 1 = divergenza (o build/binari mancanti).
set -u

MONO="$(cd "$(dirname "$0")/../.." && pwd)"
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

if [ "$#" -gt 0 ]; then
  FILES=("$@")
else
  FILES=(
    "$MONO/shared/minitests/io/printfile_chunk_bytes.bas"
    "$MONO/shared/minitests/io/writefile_chunk_bytes.bas"
    "$MONO/shared/minitests/io/openusing_chunk_bytes.bas"
    "$MONO/shared/minitests/io/inputfile_dim_type_chunk_bytes.bas"
  )
fi

# Le librerie native della VM: su macOS il loader non le trova dal solo rpath della build.
if [ "$(uname -s)" = "Darwin" ]; then
  RID="osx-arm64"
  [ "$(uname -m)" = "x86_64" ] && RID="osx-x64"
  export DYLD_LIBRARY_PATH="$MONO/GMBasic/build/libs/$RID:$HOME/.gmbasic/libs/$RID${DYLD_LIBRARY_PATH:+:$DYLD_LIBRARY_PATH}"
fi

CASES=0     # casi CHUNK-BYTES verificati, su tutti i file
BAD=0       # file in divergenza

# Un MiniTest: compila, esegue, confronta. Aggiorna CASES. Ritorna 0 se tutto torna.
check_file()
{
  local FILE="$1"
  local NAME="${FILE#$MONO/shared/minitests/}"
  local WORK CHUNK_OUT fail=0 cases=0

  if [ ! -f "$FILE" ]; then
    echo "FAIL chunk gate: MiniTest non trovato: $FILE" >&2
    return 1
  fi
  if ! grep -q "^' CHUNK-BYTES: " "$FILE"; then
    echo "FAIL $NAME (nessuna riga ' CHUNK-BYTES: nel MiniTest: niente da verificare)"
    return 1
  fi

  WORK="$(mktemp -d "${TMPDIR:-/tmp}/gmb_chunk_gate.XXXXXX")"
  CHUNK_OUT="$WORK/case.chunk"

  # I file del test non devono essere residui di un'esecuzione precedente.
  while IFS= read -r line; do
    local rest="${line#*: }"
    rm -f "${rest%% *}"
  done < <(grep -E "^' CHUNK-BYTES: " "$FILE")

  if ! "$CHUNK" "$FILE" "$CHUNK_OUT" >"$WORK/compile.log" 2>&1; then
    echo "FAIL $NAME (gmbchunk: $(tail -1 "$WORK/compile.log" | head -c 160))"
    rm -rf "$WORK"
    return 1
  fi

  # Versione del chunk: 4 byte di magic "GMBC" + 1 byte di versione.
  local ver want
  ver="$(od -An -tu1 -N5 "$CHUNK_OUT" 2>/dev/null | tr -s ' \n' ' ' | sed -e 's/^ //' -e 's/ $//')"
  want="71 77 66 67 $CHUNK_VER"
  if [ "$ver" != "$want" ]; then
    echo "FAIL $NAME (chunk: $ver, atteso: $want — magic GMBC + versione $CHUNK_VER)"
    rm -rf "$WORK"
    return 1
  fi

  if ! "$VMHOST" "$CHUNK_OUT" >"$WORK/run.log" 2>&1; then
    echo "FAIL $NAME (gmb_vm_host: exit != 0, $(tail -1 "$WORK/run.log" | head -c 160))"
    rm -rf "$WORK"
    return 1
  fi

  while IFS= read -r line; do
    local rest path want_bytes got_bytes=""
    rest="${line#*: }"
    path="${rest%% *}"
    want_bytes="$(printf '%s' "${rest#"$path"}" | sed -e 's/^ *//' -e 's/ *$//')"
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

  rm -rf "$WORK"
  CASES=$((CASES + cases))
  if [ "$fail" -ne 0 ]; then
    echo "chunk gate: $fail caso/i in divergenza su $cases ($NAME)"
    return 1
  fi
  return 0
}

for f in "${FILES[@]}"; do
  check_file "$f" || BAD=$((BAD + 1))
done

if [ "$CASES" -eq 0 ]; then
  echo "FAIL chunk gate: nessun caso verificato"
  exit 1
fi
if [ "$BAD" -ne 0 ]; then
  echo "chunk gate: $BAD file in divergenza su ${#FILES[@]}"
  exit 1
fi
echo "chunk gate: PASS (${#FILES[@]} file, $CASES casi)"
exit 0
