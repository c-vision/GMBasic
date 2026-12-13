#!/usr/bin/env bash
# Stampa il prototipo di un simbolo delle nostre lib, normalizzato per wasm.
# Chiamato da tools/sh/wasm_ffi_thunk_gen.sh.
# Cerca prima negli header (shared/libs/<lib>/include/*.h), poi nelle definizioni (src/*.c).
# Normalizzazione: puntatori/array -> double* ; scalari -> double/int (larghezza VERA: un
# parametro intero dichiarato `int` o `long` e' i32 su wasm32, NON i64);
# typedef interni della lib emessi prima del prototipo (il file generato non include header).
# Esce 0 con la dichiarazione, 1 se non trovato.
# Uso: wasm_ffi_signature.sh <simbolo> [<arit-metà-del-cast>] [<file-extra da scandire>] [<mappa>]
#   il secondo argomento (i parametri del cast emesso) serve a DISAMBIGUARE quando piu' lib
#   definiscono lo stesso nome: vince la definizione con la stessa arita'.
#   il terzo elenca file SORGENTE aggiuntivi (separati da spazi): sono le lib di test che
#   vivono accanto al MiniTest (`shared/minitests/ffi/layout_ext.c`, ...) e che sul nativo si
#   caricano come `.dylib`: i loro prototipi non stanno in `shared/libs`/`packages`, quindi
#   senza questo argomento il thunk cadrebbe sulla sola firma del cast.
#   il quarto e' l'INDICE `simbolo -> file<tab>riga` costruito da `wasm_ffi_thunk_gen.sh` in una
#   sola passata: se il simbolo c'e' si salta la scansione dei ~650 candidati (0.5 s per
#   simbolo); se manca si ricade sulla ricerca completa, quindi il risultato non cambia.
set -u
# LC_ALL=C su OGNI awk che legge file: l'awk di macOS (BWK) decodifica in UTF-8 e su una
# riga lunga con multibyte si ferma con «multibyte conversion failure», troncando la
# scansione in silenzio (stessa nota in wasm_ffi_thunk_gen.sh).
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"; cd "$ROOT"
S="${1:?symbol}"
CASTP="${2:-}"
EXTRA_SRC="${3:-}"
SIGMAP="${4:-}"

# Le firme possono essere SPEZZATE su piu' righe: si raccoglie la prima riga che contiene il
# simbolo e, se la parentesi non si chiude, si aggiungono le righe successive fino a `)`.
proto=""
join_lines() {   # $1 = file, $2 = numero riga della prima riga
  local f="$1" ln="$2" out acc
  acc=$(sed -n "${ln}p" "$f")
  local n=0
  while : ; do
    [ "$(printf '%s' "$acc" | tr -cd '(' | wc -c)" -le "$(printf '%s' "$acc" | tr -cd ')' | wc -c)" ] && break
    n=$((n + 1)); [ "$n" -gt 12 ] && break
    ln=$((ln + 1))
    out=$(sed -n "${ln}p" "$f")
    [ -z "$out" ] && break
    acc="$acc $(printf '%s' "$out" | sed 's/^[[:space:]]*//')"
  done
  printf '%s' "$acc"
}
find_proto() {   # $@ = glob, in ORDINE di priorita'; imposta PROTO e PROTOF (file trovato)
  local glob="$*" hit f
  # UN SOLO `awk` su TUTTI i file (FILENAME/FNR), non un processo per file: quando il prototipo
  # non e' in nessun header (es. `gs_basic_*` vive solo in `stats/src/gs_basic_abi.c`) la
  # scansione tocca ~650 candidati, e fork+exec di `awk` per ognuno costava ~10 s PER SIMBOLO
  # (~25 min per la famiglia `stats`: vedi `Bugs/(solved) - Wasm-FFI-Thunk-Gen-Lento-Simboli-Senza-Header`).
  # Il match e' ancorato a INIZIO DI RIGA (^) e a parola intera: il nome del simbolo puo
  # contenere caratteri di regex, e il grep ERE di sistema riparte da ogni posizione cercando il
  # pattern in tutto il file (anche nei commenti: `t[0..n]` produce "repetition-operator invalid").
  # NOTA: niente apostrofi nei commenti DENTRO la stringa awk (spezzerebbero gli apici singoli).
  hit=$(LC_ALL=C awk -v s="$S" '
    $0 ~ "^[A-Za-z_][A-Za-z0-9_ *]*[ *]" s "[[:space:]]*\\(" { print FILENAME "\t" FNR; exit }' \
    $glob 2>/dev/null)
  [ -n "$hit" ] || return 1
  f=${hit%%$'\t'*}; PROTOF="$f"
  PROTO=$(join_lines "$f" "${hit##*$'\t'}")
  return 0
}
# Prima gli HEADER di tutte le lib (e dei pacchetti FFI), poi le DEFINIZIONI, poi le lib di test
# accanto al MiniTest (cross-compilate da wasm_test_boot.sh): il loro sorgente e' l'unica fonte
# del prototipo vero, non essendo una lib di `shared/libs`.
PROTOF=""
PROTO=""
# 1) INDICE: una sola passata fatta da `wasm_ffi_thunk_gen.sh` (simbolo -> file<tab>riga).
#    Evita ~650 `fopen` per simbolo quando il prototipo non e' in nessun header.
if [ -n "$SIGMAP" ] && [ -r "$SIGMAP" ]; then
  _hit=$(LC_ALL=C awk -v s="$S" '$1 == s { print $2 "\t" $3; exit }' "$SIGMAP" 2>/dev/null)
  if [ -n "$_hit" ]; then
    PROTOF=${_hit%%$'\t'*}
    PROTO=$(join_lines "$PROTOF" "${_hit##*$'\t'}")
  fi
fi
# 2) FALLBACK (simbolo non nell'indice, o riga non piu' valida): ricerca completa, stesso
#    ordine di priorita' di sempre.
if [ -z "$PROTO" ]; then
  PROTOF=""
  find_proto "shared/libs/*/include/*.h" "packages/*/*/include/*.h" \
            "shared/libs/*/src/*.c" "packages/*/*/src/*.c" ${EXTRA_SRC:+$EXTRA_SRC} || PROTO=""
fi
proto="$PROTO"
[ -z "$proto" ] && exit 1

# TABELLA dei typedef SCALARI (nome -> tipo base) da tutti gli header: i parametri/ritorni che
# usano un typedef (`gc_real x`) vanno risolti al tipo vero, o il thunk li tronca a int.
TYPEDEFS=$(LC_ALL=C awk '/^[ \t]*typedef[ \t]/ && $0 !~ /\(/ && $0 ~ /;[ \t]*$/ {
    line = $0; sub(/^[ \t]*typedef[ \t]+/, "", line); sub(/;.*$/, "", line)
    gsub(/[ \t]+/, " ", line); n = split(line, w, " ")
    if (n >= 2 && w[n] ~ /^[A-Za-z_][A-Za-z0-9_]*$/ && w[n-1] ~ /^[A-Za-z_][A-Za-z0-9_]*$/ && line !~ /\*/)
      print w[n] "\t" w[n-1]
  }' shared/libs/*/include/*.h packages/*/*/include/*.h 2>/dev/null | sort -u)

# NOMI dei typedef PUNTATORE A FUNZIONE (`typedef double (*gor_optb_fx)(double);`): NON sono
# scalari da risolvere — sono un tipo a se e vanno CONSERVATI col loro nome. Senza questa
# tabella un parametro `gor_optb_fx f` cadeva nel ramo finale e diventava `int`, e il thunk
# passava `(int)a1` a una funzione che vuole un puntatore (errore di compilazione del C
# generato: caso reale `opt/mt41_brent`).
FPTYPEDEFS=$(LC_ALL=C awk '/^[ \t]*typedef[ \t]/ && $0 ~ /\(\*/ {
    line = $0; sub(/^[ \t]*typedef[ \t]+/, "", line)
    p = index(line, "(*"); if (p == 0) next
    nm = substr(line, p + 2); sub(/^[ \t]*/, "", nm); sub(/[ \t]*\).*$/, "", nm); sub(/.*\*/, "", nm)
    if (nm ~ /^[A-Za-z_][A-Za-z0-9_]*$/) print nm
  }' shared/libs/*/include/*.h packages/*/*/include/*.h 2>/dev/null | sort -u)

# NOMI dei typedef STRUCT/UNION (UDT passati PER VALORE). Non sono scalari: vanno CONSERVATI
# col loro nome, o un parametro `Int3 v` cadrebbe nel ramo finale e diventerebbe `int` (i32),
# mentre il punto di chiamata passa una struct (wasm: un puntatore) => link/trap. Gli UDT
# delle lib di test vivono nel loro `.c` accanto al MiniTest (EXTRA_SRC), non in shared/libs.
UDTS=$(LC_ALL=C awk '
  # Accumulo brace-aware: gli UDT su PIU di una riga (`typedef struct {` … `} Wide64;`) non si
  # riconoscevano (il pattern chiedeva `}` e il nome sulla STESSA riga), quindi il parametro
  # cadeva nel ramo finale e diventava `int` (i32) mentre il punto di chiamata passa una
  # struct: `extern double wide64_sum(int);` contro `double wide64_sum(Wide64 w)`.
  {
    if (buf == "") { if ($0 !~ /^[ \t]*typedef[ \t]+(struct|union)[ \t]/) next; buf = $0 }
    else buf = buf "\n" $0
    l = $0
    depth += gsub(/\{/, "{", l); depth -= gsub(/\}/, "}", l)
    if (depth > 0) next
    if (buf !~ /;[ \t]*$/) next
    nm = buf; sub(/^.*}[ \t]*/, "", nm); sub(/[ \t]*;.*$/, "", nm)
    buf = ""; depth = 0
    if (nm ~ /^[A-Za-z_][A-Za-z0-9_]*$/) print nm
  }' shared/libs/*/include/*.h packages/*/*/include/*.h \
     shared/libs/*/src/*.c packages/*/*/src/*.c $EXTRA_SRC 2>/dev/null | sort -u)

# ALTRI SIMBOLI CON LO STESSO NOME IN ALTRE LIB.
# Un nome come `ofx_kmeans` NON e' unico: la definizione di `stats` (ofx_mv2.c, 5 parametri)
# e quella di `or` (or_ffi.c, 10) coesistono, e il C emesso chiama quella della lib che il
# `DECLARE NATIVE ... LIB "gmbstats"` nomina. Firmare con la definizione sbagliata fa dire al
# linker che la firma e' diversa -> thunk troncato a runtime. Si raccolgono TUTTE le definizioni
# il cui nome NON e' quello del file (una funzione omonima al file e' il simbolo principale)
# e si sceglie per AFFINITA' di arita' con il cast emesso.
OTHERS=$(LC_ALL=C awk -v s="$S" '
  FNR == 1 { fn = FILENAME; sub(/^.*\//, "", fn); sub(/\.c$/, "", fn) }
  $0 ~ "^[A-Za-z_][A-Za-z0-9_ ]*[ *]" s "[[:space:]]*\\(" {
    if (fn != s) print FILENAME ":" FNR
  }' shared/libs/*/src/*.c packages/*/*/src/*.c 2>/dev/null | sort -u)

# l'arità (numero di parametri di primo livello) del cast emesso e del prototipo proposto
cast_arity() {
  printf '%s' "$1" | awk '
    { s = $0; p = index(s, "(")
      if (p == 0) { t = s } else { t = substr(s, p + 1); sub(/[ \t]*\).*$/, "", t) }
      if (t == "" || t == "void") { print 0; exit }
      d = 0; k = 1
      for (n = 1; n <= length(t); n++) { c = substr(t, n, 1)
        if (c == "(") d++; if (c == ")") d--
        if (c == "," && d == 0) k++ }
      print k }'
}
# DISAMBIGUAZIONE fra lib omonime: se il cast ha una arità nota e un altro file definisce lo
# stesso nome con QUELLA arità, vince quello (il C emesso chiama la lib del DECLARE NATIVE).
if [ -n "$CASTP" ]; then
  want=$(cast_arity "$CASTP")
  if [ "$want" -ge 0 ] && [ -n "$OTHERS" ]; then
    while IFS= read -r loc; do
      [ -z "$loc" ] && continue
      of="${loc%%:*}"; ol="${loc##*:}"
      cp=$(join_lines "$of" "$ol")
      if [ "$(cast_arity "$cp")" = "$want" ]; then
        PROTO="$cp"; PROTOF="$of"; proto="$cp"
        break
      fi
    done <<EOF
$OTHERS
EOF
  fi
fi

PROTO="$proto" S="$S" TYPEDEFS="$TYPEDEFS" FPTYPEDEFS="$FPTYPEDEFS" UDTNAMES="$UDTS" PROTOF="$PROTOF" awk 'BEGIN {
  s = ENVIRON["S"]; line = ENVIRON["PROTO"]
  nt = split(ENVIRON["TYPEDEFS"], tl, "\n")
  for (t = 1; t <= nt; t++) { split(tl[t], kv, "\t"); if (kv[1] != "") TYPEDEF[kv[1]] = kv[2] }
  nf = split(ENVIRON["FPTYPEDEFS"], fl, "\n")
  for (t = 1; t <= nf; t++) if (fl[t] != "") FPT[fl[t]] = 1
  nu = split(ENVIRON["UDTNAMES"], ul, "\n")
  for (t = 1; t <= nu; t++) if (ul[t] != "") UDT[ul[t]] = 1
  sub(/^extern[ \t]+/, "", line)
  if (match(line, /typedef[^;]*;/)) { print substr(line, RSTART, RLENGTH); exit }

  i = index(line, "(")
  if (i == 0) exit 1
  head = substr(line, 1, i - 1)
  body = substr(line, i + 1)
  # La lista dei parametri finisce alla parentesi che CHIUDE quella aperta dopo il nome, non
  # alla PRIMA `)`: un parametro PUNTATORE A FUNZIONE ne contiene di sue
  # (`double (*fit)(double *, long long)`), e tagliando alla prima il prototipo usciva
  # troncato (`...,double (*fit);`): il C generato non compilava e il MiniTest finiva NOLINK
  # (reale: `neural/neural_norm_drop`, `ofx_nn_gp_eval__nat`).
  {
    depth = 1; cut = 0
    for (k = 1; k <= length(body); k++) {
      c = substr(body, k, 1)
      if (c == "(") depth++
      else if (c == ")") { depth--; if (depth == 0) { cut = k; break } }
    }
    if (cut > 0) body = substr(body, 1, cut - 1)
  }

  # togli il nome (attaccato o no all ultimo carattere di head)
  sub("[ \t]*[*]*" s "[ \t]*$", "", head)
  gsub(/^[ \t]+|[ \t]+$/, "", head)
  if (head == "") head = "double"

  # la CODA "long long"/"short int" e un tipo, non un nome: si tiene attaccata al tipo
  # (altrimenti `long long f(...)` lascerebbe `long` = i32 invece di i64).
  # (solo nomi LUNGHI: con `[A-Za-z_]` un "*r" del parametro farebbe sparire il tipo)
  # `unsigned long long` = "unsigned" (nome tolto) + "long long" (tipo a 2 parole)
  tail2 = ""
  if (match(head, /long[ \t]+long[ \t]+int$|long[ \t]+long$|short[ \t]+int$/)) {
    tail2 = substr(head, RSTART)
    gsub(/[ \t]+/, " ", tail2)
    head = substr(head, 1, RSTART - 1)
  }
  nret = split(head, hr, /[ \t]+/)
  { ret = hr[nret]
    if (tail2 != "") ret = tail2
    if (ret ~ /^(static|const|extern|inline|volatile)$/ && nret > 1) ret = hr[nret - 1] }
  # TYPEDEF SCALARE nel ritorno (`gc_real f(...)`): si RISOLVE, altrimenti cade a `int` (i32)
  # e un `double`/`long long` torna troncato.
  if ((ret in TYPEDEF) && nret > 1) ret = TYPEDEF[ret]
  # larghezza VERA del ritorno (su wasm32 `long` = i32; `i64`/`long long` = i64).
  # (il `$` DOPO la parentesi non funziona: in mawk `|` e `$` hanno la stessa precedenza)
  if (ret ~ /[ *]$/) ret = "void*"
  else if (ret == "long long" || ret == "long long int" || ret == "unsigned long long" || \
           ret ~ /^(i64|u64|int64|uint64|int64_t|uint64_t)$/) ret = "int64_t"
  else if (ret ~ /^(i32|u32|int32|uint32|int32_t|uint32_t)$/) ret = "int"

  out = ret " " s "("
  gsub(/^[ \t]+|[ \t]+$/, "", body)
  if (body == "" || body == "void") { print out "void);"; exit }
  # i parametri si separano sulle virgole di PROFONDITA 0: un PUNTATORE A FUNZIONE contiene
  # virgole proprie (`double (*)(double*, int64_t)`)
  m = 0; depth = 0; cur = ""
  for (k = 1; k <= length(body); k++) {
    c = substr(body, k, 1)
    if (c == "(") depth++ ; if (c == ")") depth--
    if (c == "," && depth == 0) { a[++m] = cur; cur = ""; continue }
    cur = cur c
  }
  if (cur != "") a[++m] = cur
  for (j = 1; j <= m; j++) {
    p = a[j]; gsub(/^[ \t]+|[ \t]+$/, "", p)
    # PUNTATORE A FUNZIONE (inline o typedef noto): si tiene INTERO nome/forma, in C e un tipo
    # a se (l abi su wasm e comunque quello di un i32); il nome del parametro si scarta.
    if (p ~ /\(\*/) { sub(/ [A-Za-z_][A-Za-z0-9_]*$/, "", p); out = out p; if (j < m) out = out ","; continue }
    if (p ~ /^ofx_[A-Za-z0-9_]+[ \t]+[A-Za-z_][A-Za-z0-9_]*$/) { sub(/[ \t]+[A-Za-z_][A-Za-z0-9_]*$/, "", p); out = out p; if (j < m) out = out ","; continue }
    # TYPEDEF PUNTATORE A FUNZIONE (`gor_optb_fx`): si conserva il NOME (il typedef viene emesso
    # dal generatore di thunk). Se lo si lascia cadere nel ramo finale diventa `int` e la chiamata
    # passa un intero dove serve un puntatore.
    if (match(p, /^[A-Za-z_][A-Za-z0-9_]*([ \t]|$)/)) {
      tn = substr(p, 1, RLENGTH); gsub(/[ \t]+$/, "", tn)
      if (tn in FPT) { out = out tn; if (j < m) out = out ","; continue }
    }
    # i TYPEDEF scalari della lib (`gc_real` = double, `gc_index` = long) vanno RISOLTI: senza,
    # `gc_real x` cadrebbe nel ramo finale e diventerebbe `int` (firma +x troncata a i32).
    if (match(p, /^[A-Za-z_][A-Za-z0-9_]*([ \t]|$)/)) {
      tn = substr(p, 1, RLENGTH); gsub(/[ \t]+$/, "", tn)
      # risoluzione ITERATIVA: un typedef puo puntare a un altro (gc_real -> gc_float ...)
      lim = 0
      while ((tn in TYPEDEF) && lim++ < 8) {
        rest = substr(p, length(tn) + 1); p = TYPEDEF[tn] rest; tn = TYPEDEF[tn]
      }
    }
    # il POINTEE conta: una stringa (char *) non e un buffer di double
    if (match(p, /^[A-Za-z_][A-Za-z0-9_]*([ \t]|$)/)) {
      tn = substr(p, 1, RLENGTH); gsub(/[ \t]+$/, "", tn)
      if (tn in UDT) { sub(/[ \t]+[A-Za-z_][A-Za-z0-9_]*$/, "", p); out = out p; if (j < m) out = out ","; continue }
    }
    if ((p ~ /\*/ || p ~ /\[\]/) && p ~ /(^|[^A-Za-z0-9_])(char|gmb_string_t)([^A-Za-z0-9_]|$)/) out = out "char*"
    else if (p ~ /\*/ || p ~ /\[\]/) out = out "double*"
    else if (p ~ /float|double/) out = out "double"
    else if (p ~ /(^|[^A-Za-z0-9_])(int64_t|uint64_t|int64|uint64|i64|u64|intptr_t)([^A-Za-z0-9_]|$)/) out = out "int64_t"
    # `long long` (anche `long long int`) e i64; `long` da SOLO e i32 su wasm32
    else if (p ~ /(^|[^A-Za-z0-9_])long[ \t]+long([^A-Za-z0-9_]|$)/) out = out "int64_t"
    else if (p ~ /(^|[^A-Za-z0-9_])(gmb_int_t|size_t|intmax_t)([^A-Za-z0-9_]|$)/) out = out "int64_t"
    else out = out "int"
    if (j < m) out = out ","
  }
  print out ");"
}'
