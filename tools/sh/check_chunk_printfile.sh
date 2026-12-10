#!/usr/bin/env bash
# GMBASIC — gate I/O file della pipeline 100% C (gmbchunk → chunk GMBC → gmb_vm_host).
#
# Ogni MiniTest dichiara i byte attesi dei suoi file con righe
#     ' CHUNK-BYTES: <path> <byte 0> <byte 1> ...
# Il gate compila il test con `gmbchunk`, lo esegue con `gmb_vm_host` e confronta i byte con
# `od`. Controlla anche magic GMBC + versione 4 (PRINT # con i tag di tipo): un chunk vecchio
# la VM lo rifiuta. Un file rosso non ferma gli altri.
#
# Controlla anche l'errore esplicito di `OPEN` su un file inesistente: exit != 0, niente
# file creato, nessuna riga eseguita dopo l'errore.
#
# Uso: tools/sh/check_chunk_printfile.sh [<file.bas> ...]   (default: i quattro casi di io/)
# Exit: 0 = tutti i byte attesi, 1 = divergenza o binari mancanti.
set -u

MONO="$(cd "$(dirname "$0")/../.." && pwd)"
CHUNK="$MONO/bin/gmbchunk"
VMHOST="$MONO/bin/gmb_vm_host"
[ -x "$CHUNK" ] || CHUNK="$MONO/GMBasic/native/gmb_compiler_c/build/gmbchunk"
[ -x "$VMHOST" ] || VMHOST="$MONO/GMBasic/native/gmb_vm_c/build/gmb_vm_host"
[ -x "$CHUNK" ] || { echo "FAIL chunk gate: gmbchunk non trovato (cmake --build GMBasic/native/gmb_compiler_c/build --target gmbchunk)" >&2; exit 1; }
[ -x "$VMHOST" ] || { echo "FAIL chunk gate: gmb_vm_host non trovato (cmake --build GMBasic/native/gmb_vm_c/build --target gmb_vm_host)" >&2; exit 1; }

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

# Su macOS il loader non trova le librerie native dal solo rpath della build.
if [ "$(uname -s)" = "Darwin" ]; then
  RID="osx-arm64"
  [ "$(uname -m)" = "x86_64" ] && RID="osx-x64"
  export DYLD_LIBRARY_PATH="$MONO/GMBasic/build/libs/$RID:$HOME/.gmbasic/libs/$RID${DYLD_LIBRARY_PATH:+:$DYLD_LIBRARY_PATH}"
fi

# Byte di un file su una riga: "1 2 3"; vuoto se il file non esiste.
bytes() { [ -f "$1" ] && od -An -tu1 "$1" | tr -s ' \n' ' ' | sed -e 's/^ //' -e 's/ $//'; }

CASES=0   # casi verificati (byte + errori del lexer)
BYTES=0   # di cui casi CHUNK-BYTES
BAD=0     # casi in divergenza

# Un MiniTest: compila, esegue, confronta. Aggiorna CASES.
check_file()
{
  local FILE="$1" NAME="${1#$MONO/shared/minitests/}" WORK OUT path want got bad=0

  if [ ! -f "$FILE" ]; then echo "FAIL chunk gate: MiniTest non trovato: $FILE" >&2; return 1; fi
  if ! grep -q "^' CHUNK-BYTES: " "$FILE"; then
    echo "FAIL $NAME (nessuna riga ' CHUNK-BYTES: )"
    return 1
  fi

  WORK="$(mktemp -d "${TMPDIR:-/tmp}/gmb_chunk_gate.XXXXXX")"
  OUT="$WORK/case.chunk"
  # Nessun file deve sopravvivere da un'esecuzione precedente.
  while IFS= read -r line; do path="${line#*: }"; rm -f "${path%% *}"; done \
    < <(grep -E "^' CHUNK-BYTES: " "$FILE")

  if ! "$CHUNK" "$FILE" "$OUT" >"$WORK/log" 2>&1; then
    echo "FAIL $NAME (gmbchunk: $(tail -1 "$WORK/log"))"
    rm -rf "$WORK"
    return 1
  fi
  # magic GMBC + versione 4 (PRINT # con i tag di tipo)
  want="71 77 66 67 4"
  if [ "$(od -An -tu1 -N5 "$OUT" | tr -s ' \n' ' ' | sed -e 's/^ //' -e 's/ $//')" != "$want" ]; then
    echo "FAIL $NAME (chunk senza magic/versione \"$want\")"
    rm -rf "$WORK"
    return 1
  fi
  if ! "$VMHOST" "$OUT" >"$WORK/log" 2>&1; then
    echo "FAIL $NAME (gmb_vm_host: $(tail -1 "$WORK/log"))"
    rm -rf "$WORK"
    return 1
  fi

  while IFS= read -r line; do
    path="${line#*: }"; path="${path%% *}"
    want="${line#*: }"; want="${want#"$path"}"; want="${want# }"
    got="$(bytes "$path")"
    CASES=$((CASES + 1))
    BYTES=$((BYTES + 1))
    if [ "$got" = "$want" ]; then
      echo "PASS $NAME :: $(basename "$path")"
    else
      echo "FAIL $NAME :: $(basename "$path") byte: [$got] attesi: [$want]"
      bad=$((bad + 1))
    fi
  done < <(grep -E "^' CHUNK-BYTES: " "$FILE")

  rm -rf "$WORK"
  if [ "$bad" -ne 0 ]; then echo "chunk gate: $bad caso/i in divergenza ($NAME)"; return 1; fi
  return 0
}

for f in "${FILES[@]}"; do check_file "$f" || BAD=$((BAD + 1)); done

# ── Casi di ERRORE: letterale senza chiusura ─────────────────────────────────────────
# Un letterale che arriva a EOF senza chiusura (`""""` raw, oppure `"abc`) mangerebbe il
# resto del programma: il lexer deve rifiutare il file. Prima il chunk si scriveva e la VM
# usciva 0 senza eseguire niente.
# $1 = nome del caso, $2 = la riga BASIC da provare (entrambi i messaggi dicono "non chiusa").
check_lex_error()
{
  local NAME="$1" SRC="$2" WORK LOG OUT
  WORK="$(mktemp -d "${TMPDIR:-/tmp}/gmb_chunk_gate.XXXXXX")"
  OUT="$WORK/case.chunk"
  printf 'DIM s AS STRING\n%s\nPRINT "ciao"\n' "$SRC" > "$WORK/case.bas"
  CASES=$((CASES + 1))
  if "$CHUNK" "$WORK/case.bas" "$OUT" >"$WORK/log" 2>&1; then
    echo "FAIL $NAME: gmbchunk accetta il file"
    BAD=$((BAD + 1))
  elif ! grep -q "non chiusa" "$WORK/log"; then
    echo "FAIL $NAME: errore senza il motivo giusto: $(tail -1 "$WORK/log")"
    BAD=$((BAD + 1))
  elif [ -f "$OUT" ]; then
    echo "FAIL $NAME: chunk scritto lo stesso"
    BAD=$((BAD + 1))
  else
    echo "PASS $NAME :: $(tail -1 "$WORK/log")"
  fi
  rm -rf "$WORK"
}

check_lex_error "raw string non chiusa" 's = """"'
check_lex_error "stringa non chiusa" 's = "abc'

# ── Caso di ERRORE: OPEN di un file inesistente ─────────────────────────────────────
# Prima l'OPEN fallito pushava NIL e la VM continuava: gmb_vm_host usciva 0 e il file
# restava assente, quindi il gate non poteva vedere la differenza tra "errore" e
# "nessun byte". Ora l'errore è esplicito: exit != 0, messaggio con il path, nessun file
# creato e nessuna riga dopo l'OPEN (il programma si ferma).
check_open_error()
{
  local WORK SRC OUT MISS
  WORK="$(mktemp -d "${TMPDIR:-/tmp}/gmb_chunk_gate.XXXXXX")"
  SRC="$WORK/open_missing.bas"
  OUT="$WORK/case.chunk"
  MISS="$WORK/assente.txt"   # la cartella è nuova: il file NON esiste
  CASES=$((CASES + 1))
  printf 'DIM P AS STRING\nP = "%s"\nOPEN P FOR INPUT AS #1\nPRINT #1, "x"\nCLOSE #1\nPRINT "dopo-open"\n' "$MISS" > "$SRC"
  if ! "$CHUNK" "$SRC" "$OUT" >"$WORK/log" 2>&1; then
    echo "FAIL OPEN file inesistente: gmbchunk: $(tail -1 "$WORK/log")"
    BAD=$((BAD + 1))
  elif "$VMHOST" "$OUT" >"$WORK/log" 2>&1; then
    echo "FAIL OPEN file inesistente: gmb_vm_host esce 0"
    BAD=$((BAD + 1))
  elif ! grep -q "impossibile aprire" "$WORK/log"; then
    echo "FAIL OPEN file inesistente: errore senza il motivo giusto: $(tail -1 "$WORK/log")"
    BAD=$((BAD + 1))
  elif [ -f "$MISS" ]; then
    echo "FAIL OPEN file inesistente: file creato lo stesso"
    BAD=$((BAD + 1))
  elif grep -q "dopo-open" "$WORK/log"; then
    echo "FAIL OPEN file inesistente: il programma continua dopo l'errore"
    BAD=$((BAD + 1))
  else
    echo "PASS OPEN file inesistente :: $(grep -m1 'impossibile aprire' "$WORK/log")"
  fi
  rm -rf "$WORK"
}

# ── Casi di ERRORE: GET # e CLOSE # su un file number mai aperto ─────────────────────
# Un file number che non è mai stato aperto non è un file vuoto: la VM deve dire 56
# (Bad file number or handle) e fermarsi. Prima GET # pushava NIL e CLOSE # era un
# no-op, quindi gmb_vm_host usciva 0 senza nessun segnale.
# $1 = nome del caso, $2 = le righe BASIC da provare, $3 = testo atteso nel messaggio.
check_bad_handle()
{
  local NAME="$1" BODY="$2" WANT="$3" WORK SRC OUT
  WORK="$(mktemp -d "${TMPDIR:-/tmp}/gmb_chunk_gate.XXXXXX")"
  SRC="$WORK/bad_handle.bas"
  OUT="$WORK/case.chunk"
  CASES=$((CASES + 1))
  printf 'DIM B(4) AS BYTE\n%s\nPRINT "dopo-handle"\n' "$BODY" > "$SRC"
  if ! "$CHUNK" "$SRC" "$OUT" >"$WORK/log" 2>&1; then
    echo "FAIL $NAME: gmbchunk: $(tail -1 "$WORK/log")"
    BAD=$((BAD + 1))
  elif "$VMHOST" "$OUT" >"$WORK/log" 2>&1; then
    echo "FAIL $NAME: gmb_vm_host esce 0"
    BAD=$((BAD + 1))
  elif ! grep -q "$WANT" "$WORK/log"; then
    echo "FAIL $NAME: errore senza il motivo giusto: $(tail -1 "$WORK/log")"
    BAD=$((BAD + 1))
  elif grep -q "dopo-handle" "$WORK/log"; then
    echo "FAIL $NAME: il programma continua dopo l'errore"
    BAD=$((BAD + 1))
  else
    echo "PASS $NAME :: $(grep -m1 -F "$WANT" "$WORK/log")"
  fi
  rm -rf "$WORK"
}

check_open_error
check_bad_handle "GET # file number mai aperto" 'GET #7, , B' 'GET #: file number 7 non aperto'
check_bad_handle "CLOSE # file number mai aperto" 'CLOSE #7' 'CLOSE #: file number 7 non aperto'
# I casi di errore girano sempre: se nessun MiniTest ha prodotto byte da confrontare
# il gate non ha verificato niente e deve essere rosso lo stesso.
if [ "$BYTES" -eq 0 ]; then
  echo "FAIL chunk gate: nessun caso CHUNK-BYTES verificato"
  exit 1
fi
if [ "$BAD" -ne 0 ]; then
  echo "chunk gate: $BAD caso/i in divergenza"
  exit 1
fi
echo "chunk gate: PASS (${#FILES[@]} file, $CASES casi)"
exit 0
