#!/usr/bin/env bash
# GMBASIC — gate I/O file della pipeline 100% C (gmbchunk → chunk GMBC → gmb_vm_host).
#
# Ogni MiniTest dichiara i byte attesi dei suoi file con righe
#     ' CHUNK-BYTES: <path> <byte 0> <byte 1> ...
# Il gate compila il test con `gmbchunk`, lo esegue con `gmb_vm_host` e confronta i byte con
# `od`. Controlla anche magic GMBC + versione 4 (PRINT # con i tag di tipo): un chunk vecchio
# la VM lo rifiuta. Un file rosso non ferma gli altri.
#
# Controlla anche gli errori ESPLICITI della VM (OPEN su un file inesistente, GET #/CLOSE #
# su un file number mai aperto): exit != 0, messaggio giusto, niente file creato, nessuna
# riga eseguita dopo l'errore. Gli stessi tre casi passano ANCHE dalle gambe gestite IL e
# PCode (runner tools/runners/test_ilrun): la pipeline C usa solo gmb_vm_host, quindi senza
# questo una divergenza di OPEN/CLOSE #/GET # su IL o PCode non comparirebbe qui.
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

# Gambe GESTITE dei casi di errore (IL e PCode): stesso sorgente .bas, runner test_ilrun
# (--engine=il / --engine=pcode). Se il runner non è compilato si dichiara SKIP col comando
# di build, mai un verde finto.
ILRUN="$MONO/tools/runners/test_ilrun/bin/Debug/net10.0/test_ilrun.dll"
[ -f "$ILRUN" ] || ILRUN="$MONO/tools/runners/test_ilrun/bin/Release/net10.0/test_ilrun.dll"
LEGS_MISSING=0
command -v dotnet >/dev/null 2>&1 && [ -f "$ILRUN" ] || LEGS_MISSING=1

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

# ── Gamba C99Native degli stessi file ───────────────────────────────────────────────
# Il confronto dei byte qui sopra passa solo da `gmbchunk` + `gmb_vm_host`: l'emitter C
# (`gmb_c99_emit.c`) non veniva mai eseguito su questi quattro file, quindi una sua
# divergenza sui byte (PRINT #/WRITE #, zona di stampa, INPUT #, OPEN USING) restava
# invisibile. Qui lo stesso .bas si compila con l'emitter C e gira come eseguibile
# nativo, e la stessa riga `' CHUNK-BYTES:` viene confrontata una seconda volta.
NATIVE_RUN="$MONO/tools/sh/gmb_c99native_run.sh"
NATIVE_MISSING=0
[ -f "$NATIVE_RUN" ] || NATIVE_MISSING=1

check_file_native()
{
  local FILE="$1" NAME="${1#$MONO/shared/minitests/}" WORK path want got bad=0
  grep -q "^' CHUNK-BYTES: " "$FILE" || return 0   # niente byte dichiarati: niente da rifare
  if [ "$NATIVE_MISSING" = 1 ]; then
    echo "SKIP $NAME (gamba C99Native: runner assente: $NATIVE_RUN)"
    return 0
  fi
  WORK="$(mktemp -d "${TMPDIR:-/tmp}/gmb_chunk_gate_native.XXXXXX")"
  while IFS= read -r line; do path="${line#*: }"; rm -f "${path%% *}"; done \
    < <(grep -E "^' CHUNK-BYTES: " "$FILE")
  # Il runner fa `cd` sulla cartella del sorgente: serve un path ASSOLUTO (da riga di
  # comando il gate accetta anche un path relativo).
  local ABS
  ABS="$(cd "$(dirname "$FILE")" && pwd)/$(basename "$FILE")"
  if ! ( cd "$WORK" && bash "$NATIVE_RUN" "$ABS" ) >"$WORK/log" 2>&1; then
    echo "FAIL $NAME (gamba C99Native: $(tail -1 "$WORK/log"))"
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
      echo "PASS $NAME (gamba C99Native) :: $(basename "$path")"
    else
      echo "FAIL $NAME (gamba C99Native) :: $(basename "$path") byte: [$got] attesi: [$want]"
      bad=$((bad + 1))
    fi
  done < <(grep -E "^' CHUNK-BYTES: " "$FILE")
  rm -rf "$WORK"
  [ "$bad" -eq 0 ]
}

for f in "${FILES[@]}"; do
  check_file "$f" || BAD=$((BAD + 1))
  check_file_native "$f" || BAD=$((BAD + 1))
done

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

# ── Casi di ERRORE della VM ─────────────────────────────────────────────────────────
# Un errore non deve essere un silenzio: exit != 0, messaggio giusto, nessun file creato
# e nessuna riga eseguita dopo l'errore. Gli stessi casi passano anche dalle gambe gestite
# IL e PCode (test_ilrun): la pipeline C usa solo gmb_vm_host.

# Rende stabile una riga di log: al posto delle cartelle mktemp mette segnaposti. Due run
# A/B (cc vs zcc, hook pre-commit) hanno cartelle diverse e la riga PASS non deve divergere.
# $WORK e $MISSING sono locali di check_vm_error (bash: visibili qui per scope dinamico).
stable() {
  local s="$1"
  [ -n "${MISSING:-}" ] && s="${s//$MISSING/<file inesistente>}"
  printf '%s' "${s//$WORK/<tmp>}"
}

# Verifica il log di un errore (l'uscita != 0 l'ha già controllata il chiamante).
# $1 = etichetta, $2 = testo atteso, $3 = file che NON deve esistere (facoltativo),
# $4 = file di log.
check_error_output() {
  local LABEL="$1" WANT="$2" NOFILE="$3" LOG="$4"
  if ! grep -qF "$WANT" "$LOG"; then
    echo "FAIL $LABEL: errore senza il motivo giusto: $(tail -1 "$LOG")"
    BAD=$((BAD + 1))
  elif [ -n "$NOFILE" ] && [ -f "$NOFILE" ]; then
    echo "FAIL $LABEL: file creato lo stesso"
    BAD=$((BAD + 1))
  elif grep -q "dopo-errore" "$LOG"; then
    echo "FAIL $LABEL: il programma continua dopo l'errore"
    BAD=$((BAD + 1))
  else
    echo "PASS $LABEL :: $(stable "$(grep -m1 -F "$WANT" "$LOG")")"
  fi
}

# $1 = nome del caso, $2 = testo atteso nel messaggio, $3 = righe BASIC da provare,
# $4 = file che NON deve esistere (facoltativo).
check_vm_error()
{
  local NAME="$1" WANT="$2" BODY="$3" NOFILE="${4:-}" WORK SRC OUT LEG ENGINE
  WORK="$(mktemp -d "${TMPDIR:-/tmp}/gmb_chunk_gate.XXXXXX")"
  SRC="$WORK/case.bas"
  OUT="$WORK/case.chunk"
  CASES=$((CASES + 1))
  printf '%s\nPRINT "dopo-errore"\n' "$BODY" > "$SRC"
  if ! "$CHUNK" "$SRC" "$OUT" >"$WORK/log" 2>&1; then
    echo "FAIL $NAME: gmbchunk: $(tail -1 "$WORK/log")"
    BAD=$((BAD + 1))
  elif "$VMHOST" "$OUT" >"$WORK/log" 2>&1; then
    echo "FAIL $NAME: gmb_vm_host esce 0"
    BAD=$((BAD + 1))
  else
    check_error_output "$NAME" "$WANT" "$NOFILE" "$WORK/log"
  fi
  if [ "$LEGS_MISSING" = 0 ]; then
    for LEG in IL PCode; do
      ENGINE=il
      [ "$LEG" = "PCode" ] && ENGINE=pcode
      CASES=$((CASES + 1))
      if ( cd "$MONO" && dotnet "$ILRUN" --engine=$ENGINE "$SRC" ) >"$WORK/$ENGINE.log" 2>&1; then
        echo "FAIL $NAME (gamba $LEG): il runner esce 0"
        BAD=$((BAD + 1))
      else
        check_error_output "$NAME (gamba $LEG)" "$WANT" "$NOFILE" "$WORK/$ENGINE.log"
      fi
    done
  fi
  rm -rf "$WORK"
}

if [ "$LEGS_MISSING" = 1 ]; then
  echo "SKIP casi di errore gambe IL/PCode (runner assente: $ILRUN — dotnet build tools/runners/test_ilrun)"
fi

MISSING_DIR="$(mktemp -d "${TMPDIR:-/tmp}/gmb_chunk_gate.XXXXXX")"
MISSING="$MISSING_DIR/assente.txt"   # la cartella è nuova: il file NON esiste
check_vm_error "OPEN file inesistente" "impossibile aprire" \
  "DIM P AS STRING
P = \"$MISSING\"
OPEN P FOR INPUT AS #1" "$MISSING"
rm -rf "$MISSING_DIR"
check_vm_error "GET # file number mai aperto" "GET #: file number 7 non aperto" \
  "DIM B(4) AS BYTE
GET #7, , B"
check_vm_error "CLOSE # file number mai aperto" "CLOSE #: file number 7 non aperto" \
  "CLOSE #7"
check_vm_error "PRINT # file number mai aperto" "PRINT #: file number 7 non aperto" \
  'PRINT #7, "x"'
check_vm_error "WRITE # file number mai aperto" "WRITE #: file number 7 non aperto" \
  'WRITE #7, "x"'
check_vm_error "PUT # file number mai aperto" "PUT #: file number 7 non aperto" \
  'PUT #7, , "x"'
check_vm_error "INPUT # file number mai aperto" "INPUT #: file number 7 non aperto" \
  "DIM S AS STRING
INPUT #7, S"
check_vm_error "SEEK file number mai aperto" "SEEK: file number 7 non aperto" \
  "SEEK 7, 1"
check_vm_error "LINE INPUT # file number mai aperto" "LINE INPUT #: file number 7 non aperto" \
  "DIM S AS STRING
LINE INPUT #7, S"
# Errori 55/54: testo canonico identico su VM/C, IL, PCode e C99Native (MiniTest
# io/io_open_mode_errors.bas). L'apertura fallita non deve lasciare il file aperto.
check_vm_error "OPEN file number già aperto" "OPEN: file number 1 già aperto" \
  'OPEN "gmb_gate_reopen.txt" FOR OUTPUT AS #1
OPEN "gmb_gate_reopen.txt" FOR OUTPUT AS #1'
check_vm_error "PRINT # su file aperto FOR INPUT" "PRINT #: file number 1 aperto in sola lettura" \
  'OPEN "gmb_gate_mode.txt" FOR OUTPUT AS #1
CLOSE #1
OPEN "gmb_gate_mode.txt" FOR INPUT AS #1
PRINT #1, "x"'
check_vm_error "INPUT # su file aperto FOR OUTPUT" "INPUT #: file number 1 aperto in sola scrittura" \
  'DIM S AS STRING
OPEN "gmb_gate_mode2.txt" FOR OUTPUT AS #1
INPUT #1, S'

# ── LINE INPUT # su un target NUMERICO ──────────────────────────────────────────────
# `DIM n AS INTEGER` + `LINE INPUT #1, n`: la riga intera deve passare per VAL e la
# variabile restare NUMERICA (PRINT la formatta " 123 "). IL la lasciava coi bit della
# stringa (481049403944); PCode/VM-C la lasciavano STRINGA ("123", senza gli spazi).
# $1 = nome del caso, $2 = contenuto della riga (printf %b), $3 = output atteso.
check_line_input_num()
{
  local NAME="$1" RIGA="$2" WANT="$3" WORK SRC OUT DATA LEG ENGINE
  WORK="$(mktemp -d "${TMPDIR:-/tmp}/gmb_chunk_gate.XXXXXX")"
  SRC="$WORK/case.bas"
  OUT="$WORK/case.chunk"
  DATA="$WORK/num.txt"
  printf '%b\n' "$RIGA" > "$DATA"
  CASES=$((CASES + 1))
  cat > "$SRC" <<EOF
DIM n AS INTEGER
OPEN "$DATA" FOR INPUT AS #1
LINE INPUT #1, n
CLOSE #1
PRINT "n=["; n; "]"
EOF
  if ! "$CHUNK" "$SRC" "$OUT" >"$WORK/log" 2>&1; then
    echo "FAIL $NAME: gmbchunk: $(tail -1 "$WORK/log")"
    BAD=$((BAD + 1))
  elif ! "$VMHOST" "$OUT" >"$WORK/log" 2>&1; then
    echo "FAIL $NAME (VM/C): $(tail -1 "$WORK/log")"
    BAD=$((BAD + 1))
  elif ! grep -qF "$WANT" "$WORK/log"; then
    echo "FAIL $NAME (VM/C): $(grep -m1 -F "n=[" "$WORK/log" || tail -1 "$WORK/log")"
    BAD=$((BAD + 1))
  else
    echo "PASS $NAME (VM/C) :: $WANT"
  fi
  if [ "$LEGS_MISSING" = 0 ]; then
    for LEG in IL PCode; do
      ENGINE=il
      [ "$LEG" = "PCode" ] && ENGINE=pcode
      CASES=$((CASES + 1))
      if ! ( cd "$MONO" && dotnet "$ILRUN" --engine=$ENGINE "$SRC" ) >"$WORK/$ENGINE.log" 2>&1; then
        echo "FAIL $NAME (gamba $LEG): il runner esce != 0: $(tail -1 "$WORK/$ENGINE.log")"
        BAD=$((BAD + 1))
      elif ! grep -qF "$WANT" "$WORK/$ENGINE.log"; then
        echo "FAIL $NAME (gamba $LEG): $(grep -m1 -F "n=[" "$WORK/$ENGINE.log" || tail -1 "$WORK/$ENGINE.log")"
        BAD=$((BAD + 1))
      else
        echo "PASS $NAME (gamba $LEG) :: $WANT"
      fi
    done
  fi
  rm -rf "$WORK"
}

# LINE INPUT # su un target numerico con VAL a PREFISSO ("12abc" → 12): copre sia la
# conversione numerica sia il parser VAL. Il caso base `123` su 4 gambe lo verifica gia`
# il MiniTest io/inputfile_dim_type_chunk_bytes.bas (caso `3[ 123 ]`).
check_line_input_num "LINE INPUT # con VAL a prefisso (12abc)" '12abc' 'n=[ 12 ]'

# ── Caso di RIGA LUNGA ──────────────────────────────────────────────────────────────
# gmb_file_read_line si fermava a 4095 byte e lasciava la coda nel buffer: la riga 1
# arrivava tagliata e la riga 2 era il resto della riga 1. Il caso legge una riga di
# 5000 byte e controlla che arrivi intera e che la riga dopo sia quella giusta.
check_long_line()
{
  local NAME="LINE INPUT # riga > 4095 byte" WORK SRC OUT DATA
  WORK="$(mktemp -d "${TMPDIR:-/tmp}/gmb_chunk_gate.XXXXXX")"
  SRC="$WORK/case.bas"
  OUT="$WORK/case.chunk"
  DATA="$WORK/lunga.txt"
  printf 'a%.0s' {1..5000} > "$DATA"
  printf '\ncoda\n' >> "$DATA"
  CASES=$((CASES + 1))
  cat > "$SRC" <<EOF
DIM l1 AS STRING
DIM l2 AS STRING
OPEN "$DATA" FOR INPUT AS #1
LINE INPUT #1, l1
LINE INPUT #1, l2
CLOSE #1
PRINT "len1="; LEN(l1); "|l2=["; l2; "]"
EOF
  if ! "$CHUNK" "$SRC" "$OUT" >"$WORK/log" 2>&1; then
    echo "FAIL $NAME: gmbchunk: $(tail -1 "$WORK/log")"
    BAD=$((BAD + 1))
  elif ! "$VMHOST" "$OUT" >"$WORK/log" 2>&1; then
    echo "FAIL $NAME: gmb_vm_host: $(tail -1 "$WORK/log")"
    BAD=$((BAD + 1))
  elif ! grep -qF "len1= 5000 |l2=[coda]" "$WORK/log"; then
    echo "FAIL $NAME: $(grep -m1 -F "len1=" "$WORK/log" || tail -1 "$WORK/log")"
    BAD=$((BAD + 1))
  else
    echo "PASS $NAME :: 5000 byte, riga 2 = coda"
  fi
  rm -rf "$WORK"
}

check_long_line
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
