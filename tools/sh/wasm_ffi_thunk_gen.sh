#!/usr/bin/env bash
# Genera la tabella FFI statica per wasm a partire dal C EMESSO.
# Chiamato da tools/sh/wasm_test_boot.sh (fase 2).
#
# REGOLA (dimostrata sperimentalmente, vedi piano §7bis):
#   il PUNTO INDIRETTO del C emesso ha la firma del CAST:
#       gmb_double_t (*__ffi_fn)(gmb_double_t*, gmb_int_t) = (gmb_double_t (*)(...))gmb_ffi_dl_sym(...)
#   wasm confronta la firma del thunk con QUELLA: se differisce anche di una sola
#   larghezza (gmb_int_t = i64 vs int = i32) il linker crea un bitcast_invalid e a
#   runtime trap. Quindi il thunk replica ESATTAMENTE la firma del cast, e dentro
#   converte gli argomenti e chiama la funzione vera (firma da header/.c).
#
# Uso: wasm_ffi_thunk_gen.sh <file.c-emesso> <famiglie> <root>
set -u
# NOTA: niente `set -f` (servono le glob degli header); i tipi (`double*`) si leggono
# SEMPRE riga per riga da un heredoc, mai con `for x in $(...)`, cosi' non si espandono.
C="${1:?c-emesso}"; FAM="${2:-}"; ROOT="${3:?root}"; SIGEXTRA="${4:-}"
cd "$ROOT"
SDIR="$(dirname "$C")"
TAB=$(printf '\t')
# File di lavoro PER PROGRAMMA (nome del C emesso): due programmi emessi nella stessa
# cartella — anche in parallelo — non devono sovrascriversi la lista dei simboli.
BS="$(basename "$C" .c)"
STSV="$SDIR/$BS.ffi_sigtsv.txt"
SYMS="$SDIR/$BS.ffi_syms.txt"
SIGMAP="$SDIR/$BS.ffi_sigmap.txt"

echo '/* tabella FFI statica: generata da wasm_ffi_thunk_gen.sh — NON modificare a mano */'
echo '#include <stdint.h>'
echo '#include <string.h>   /* memcpy: ritorno aggregato (UDT) fra due typedef omologhi */'
echo '#include "gmb_runtime.h"   /* gmb_double_t / gmb_int_t: la firma del cast emesso */'

# Firme richieste dal C emesso: "<sym>\t<ritorno del cast>\t<parametri del cast>".
# Il cast non e' sempre gmb_double_t: per gli UDT e' gmb_ffi_udt_<nome>_t.
# La lista dei parametri puo' contenere parentesi (un PUNTATORE A FUNZIONE), quindi `[^)]*`
# si fermerebbe al primo `)` interno e il simbolo sparirebbe dalla tabella: l'estrazione e'
# fatta con un bilanciamento delle parentesi, non con una regex.
# (l'ago si passa con -v da un heredoc: dentro un awk tra apici singoli `\"` non e' un escape)
read -r NEEDLE <<'NEEDLE_EOF'
gmb_ffi_dl_sym(__ffi_lib_h, "
NEEDLE_EOF
# (nome `NP`, NON `NAME_PREFIX`: in zsh `$NAME` e' una variabile speciale e awk-x la riduce a
#  vuota vedendo `NAME` + `_PREFIX`)
read -r NP <<'NP_EOF'
gmb_ffi_dl_sym(__ffi_lib_h, "
NP_EOF
# LC_ALL=C: l'awk di macOS (BWK) DECODIFICA i byte in UTF-8 e si ferma con «multibyte
# conversion failure» sulle righe lunghe del C emesso che contengono caratteri multibyte
# (es. `─` dei commenti `.inc` finiti nel C). Il file verrebbe scandito a metà: simboli e
# typedef dopo quel punto sparivano in silenzio. In locale C l'awk legge i BYTE, che è
# tutto ciò che serve qui (identificatori e tipi C sono ASCII).
LC_ALL=C awk -v NEEDLE="$NEEDLE" -v NP="$NP" '
  # commenti SENZA apostrofi e nomi awk propri (`n`, `i`, `d`, `j`, `k` sono spesso anche di
  # bash e awk le prenderebbe dall ambiente)
  {
    I0 = 1
    while ((P0 = index(substr($0, I0), NEEDLE)) > 0) {
      S0 = substr($0, I0 + P0 - 1)                     # da "gmb_ffi_dl_sym("
      NAME0 = substr(S0, length(NP) + 1)
      sub(/".*$/, "", NAME0)
      # risalita alla parentesi aperta del cast, partendo dal suo ")" finale
      Q0 = I0 + P0 - 2                                 # posizione del ")" finale del cast
      D0 = 1; J0 = Q0 - 1
      while (J0 >= 1) {
        C0 = substr($0, J0, 1)
        if (C0 == ")") D0++
        else if (C0 == "(") { D0--; if (D0 == 0) break }
        J0--
      }
      # la cast termina col ")" SUBITO PRIMA di "gmb_ffi_dl_sym": si parte da Q0, il suo ")"
      # finale, e si risale. Non c e ambiguita: il "__ffi_fn" (punto indiretto) sta prima.
      if (J0 >= 1) inner = substr($0, J0 + 1, Q0 - J0 - 1)   # "T (*)(params)"
      # SPLIT sul PRIMO " (*)(" : e la cast. Un puntatore a funzione NEI parametri ha lo
      # stesso testo, ma viene dopo (e viene preservato da split_params).
      CPOS = index(inner, " (*)(")
      if (CPOS > 0) {
        RT0 = substr(inner, 1, CPOS - 1)
        PM0 = substr(inner, CPOS + 5)
        sub(/\)$/, "", PM0)
        print NAME0 "\t" RT0 "\t" PM0
      }
      I0 = I0 + P0 + 40
    }
  }' "$C" | sort -u | awk -F'\t' '
    # Lo STESSO simbolo puo comparire con ARITA DIVERSE nello stesso C emesso: la DECLARE
    # usa il rango minimo (es. `a()` -> buffer + d0) mentre la CHIAMATA reale appende una
    # estensione per ogni dimensione (`a(1,1)` -> buffer + d0 + d1). La tabella ha un solo
    # thunk per nome, quindi deve avere l arita MASSIMA: e quella del punto di chiamata che
    # viene davvero eseguito (il puntatore della DECLARE, se di arita minore, non viene
    # chiamato in un programma che usa il rango maggiore). Reale: `ffi_matrix_2d`/`sum2`.
    function arity(s,   d,k,c,n) {
      if (s == "" || s == "void") return 0
      d = 0; k = 1
      for (n = 1; n <= length(s); n++) {
        c = substr(s, n, 1)
        if (c == "(") d++
        else if (c == ")") d--
        else if (c == "," && d == 0) k++
      }
      return k
    }
    { a = arity($3); if (!($1 in BEST) || a > BEST[$1]) { BEST[$1] = a; LINE[$1] = $0 } }
    END { for (s in LINE) print LINE[s] }' | sort > "$STSV"

# ── header da includere: SOLO quelli che dichiarano un simbolo della tabella ─────────────────
# Includere tutti gli header di tutte le famiglie metteva nello stesso TU definizioni omonime e
# DIVERSE (es. `gm_status` e `int` in opt/opt_linalg.h, enum in gametheory/gm_linalg.h,
# `typedef gc_status` in math/gm_core.h): il file generato non compilava. Si includono quindi
# solo gli header NECESSARI (quelli che dichiarano un simbolo usato), col percorso ASSOLUTO
# (basenames omonimi fra lib, es. `gc_core.h` in compute e neural, non sono intercambiabili).
cut -f1 "$STSV" > "$SYMS"

# ── indice simbolo -> "file:riga", costruito UNA volta (non una scansione per simbolo) ─────
# `wasm_ffi_signature.sh` veniva chiamato una volta per simbolo e, quando il prototipo non e'
# in nessun header (es. `gs_basic_*`: vive solo in `stats/src/gs_basic_abi.c`), scandiva ~650
# file con un `awk` per file: ~0.5 s PER SIMBOLO, cioe' minuti su una famiglia (`stats/anova`,
# 288 simboli: vedi `Bugs/(solved) - Wasm-FFI-Thunk-Gen-Lento-Simboli-Senza-Header`). Qui si fa UNA
# passata su tutti i candidati NELLO STESSO ORDINE di priorita' della ricerca (prima gli header,
# poi i sorgenti) e si tiene la PRIMA occorrenza per simbolo: la firma scelta e' identica.
# Prerequisito del match, identico alla regex di `find_proto`: riga che inizia col tipo (colonna
# 0), nome per ultimo prima della `(`, spazio o `*` prima del nome.
if [ -s "$SYMS" ]; then
  LC_ALL=C awk -v syms="$SYMS" '
    BEGIN { while ((getline nm < syms) > 0) if (nm != "") NEED[nm] = 1 }
    {
      if ($0 !~ /^[A-Za-z_]/) next
      p = index($0, "("); if (p == 0) next
      head = substr($0, 1, p - 1)
      n = split(head, w, /[^A-Za-z0-9_]+/)
      while (n > 0 && w[n] == "") n--
      if (n == 0) next
      nm = w[n]
      if (!(nm in NEED) || (nm in HIT)) next
      # STESSA regex di `find_proto` (il nome preceduto da spazio o `*`, tipo a inizio riga)
      if ($0 ~ ("^[A-Za-z_][A-Za-z0-9_ *]*[ *]" nm "[[:space:]]*\\(")) HIT[nm] = FILENAME "\t" FNR
    }
    END { for (nm in HIT) print nm "\t" HIT[nm] }' \
    "$ROOT"/shared/libs/*/include/*.h "$ROOT"/packages/*/*/include/*.h \
    "$ROOT"/GMBasic/native/*/include/*.h \
    "$ROOT"/shared/libs/*/src/*.c "$ROOT"/packages/*/*/src/*.c \
    ${SIGEXTRA:-} 2>/dev/null > "$SIGMAP" || true
else
  :> "$SIGMAP"
fi
# F8: i domini FFI possono essere PACCHETTI (`packages/<nome>/<ver>/include/`), non solo
# `shared/libs/`: senza i loro header il thunk non conosce la firma vera (`ofx_cp_algorithms`
# finiva con la firma del cast, e wasm-opt rifiutava il modulo per mismatch di tipo).
# Dal 2026-12-08 si scansionano anche gli header del runtime (`GMBasic/native/*/include`):
# simboli come `gmb_world_moving` (gmb_3d.h, parametro `int`) sono chiamati ANCHE dal runtime
# nativo (i32); senza l'header il thunk prende la firma del cast (`int64_t`, i64) e wasm-ld
# crea un bitcast_invalid che trappa a runtime (`function signature mismatch`).
INCS=$(grep -lwF -f "$SYMS" \
  "$ROOT"/shared/libs/*/include/*.h \
  "$ROOT"/packages/*/*/include/*.h \
  "$ROOT"/GMBasic/native/*/include/*.h 2>/dev/null | sort -u)
# Testo degli header inclusi: un typedef che vi compare non si ri-emette.
FAMHDR=""
for h in $INCS; do
  echo "#include \"$h\""
  FAMHDR="$FAMHDR
$(cat "$h" 2>/dev/null)"
done
echo 'typedef struct { const char* n; void* p; } gmb_ffimap_t;'
echo ''
# Nomi dichiarati dagli header inclusi (una passata, non un grep per simbolo).
# Se non ci sono header (programma senza FFI) `awk` leggerebbe stdin e resterebbe appeso:
# il caso vuoto si gestisce esplicitamente.
DECL_SYMS=""
[ -n "$INCS" ] && DECL_SYMS=$(LC_ALL=C awk '
  { p = index($0, "("); if (!p) next
    head = substr($0, 1, p - 1)
    n = split(head, w, /[^A-Za-z0-9_]+/)
    if (n > 0 && w[n] != "") print w[n] }' $INCS 2>/dev/null | sort -u)

# tipo del CAST -> tipo C con la STESSA rappresentazione wasm
cast_ctype() {
  case "$1" in
    # PUNTATORE A FUNZIONE (`R (*)(A, B)` oppure `R (*nome)(A, B)`): la testa `R` e i
    # parametri A/B sono tipi del CAST e vanno mappati uno per uno (la forma in se' resta
    # identica: stesso abi su wasm). Il NOME del parametro interno (`(*cb)`) va tolto: in un
    # cast o in una dichiarazione astratta non e' ammesso, e lasciava il tipo non mappato
    # (`long (*cb)(long)`) — LINK FALLITO su `ffi/ffi_callback`.
    # Nel PARAMETRO di un thunk serve il puntatore NUDO `R (*)(A,B) a1`, non un tipo funzione.
    *'(*'*)
      _fn=$(printf '%s' "$1" | sed 's/(\*[A-Za-z_][A-Za-z0-9_]*)/(*)/')
      _fh=${_fn%%'(*)'*}               # "gmb_double_t " (con spazio finale)
      _fh=$(cast_ctype "${_fh% }")
      _fp=${_fn#*'(*)'}                # "): (A, B)" oppure "(): ()"
      _fp=${_fp#*(}                    # "A, B)"
      _fp=${_fp%)}                     # "A, B"
      _fa=""
      if [ -n "$_fp" ]; then
        while IFS= read -r _a; do
          [ -z "$_a" ] && continue
          _fa="${_fa:+$_fa, }$(cast_ctype "$_a")"
        done <<EOP
$(split_params "$_fp")
EOP
      fi
      echo "${_fh} (*)(${_fa})" ;;
    # tipo GIA' C (firma VERA o typedef di ritorno): il puntatore a funzione resta tal quale
    # (i suoi tipi sono gia' quelli della lib, quindi identici nel cast e nella definizione).
    'double (*'*|'int64_t (*'*|'int (*'*|'void (*'*|'char (*'*) echo "$1" ;;
    # TYPEDEF di un puntatore a funzione (`ofx_sim_fv`): il NOME resta NOME (si emette il suo
    # `typedef` prima del thunk). In C il typedef e il tipo inline NON sono lo stesso tipo.
    ofx_*_fv)      echo "$1" ;;
    # ATTENZIONE: in `case` il `*` finale e' un WILDCARD, non un asterisco: `gmb_int_t*` combacia
    # con `gmb_int_t`. Gli SCALARI si provano quindi PRIMA dei puntatori omonimi.
    'long long'|'long long int'|'unsigned long long'|unsigned' 'long' 'long) echo int64_t ;;  # i64
    long)          echo int ;;          # i32: NON i64 (su wasm32 long = 32 bit)
    gmb_double_t)  echo double ;;
    gmb_int_t)     echo int64_t ;;
    gmb_string_t)  echo 'char*' ;;
    gmb_double_t\*) echo 'double*' ;;
    gmb_int_t\*)    echo 'int64_t*' ;;
    gmb_string_t\*) echo 'char*' ;;
    '')            echo void ;;
    double\*)      echo 'double*' ;;     # gia' normalizzato (firma VERA di wasm_ffi_signature.sh)
    int64_t\*)     echo 'int64_t*' ;;
    char\*)        echo 'char*' ;;
    *)             echo "$1" ;;
  esac
}

# SCRORCIATOIE DI TIPO DELLE NOSTRE LIB (`i64`, `u32`, `f64`, …).
# Le firme vere si leggono dai sorgenti/header delle lib, dove questi nomi sono typedef locali
# (`typedef long long i64;` in `shared/libs/*/src/*_ffi.c`). L'`extern` e l'adattatore che
# emettiamo NOI non includono quel header, quindi il nome resta ignoto al C:
# `ffimap.c:67: unknown type name 'i64'` (NOLINK di `analysis/{differentiate,ode,analysis_all}`).
# La sostituzione e' SEMANTICAMENTE neutra: `i64` E' `int64_t` (long long a 64 bit su ogni
# target). Si normalizza il TESTO della firma, non i tipi (un typedef emesso in ffimap.c
# duplicherebbe quello della lib, che l'`extern` potrebbe trascinarsi dietro).
norm_shorthand() {
  printf '%s' "$1" | sed -E \
    -e 's/(^|[^A-Za-z0-9_])i64([^A-Za-z0-9_]|$)/\1int64_t\2/g' \
    -e 's/(^|[^A-Za-z0-9_])u64([^A-Za-z0-9_]|$)/\1uint64_t\2/g' \
    -e 's/(^|[^A-Za-z0-9_])i32([^A-Za-z0-9_]|$)/\1int32_t\2/g' \
    -e 's/(^|[^A-Za-z0-9_])u32([^A-Za-z0-9_]|$)/\1uint32_t\2/g' \
    -e 's/(^|[^A-Za-z0-9_])i16([^A-Za-z0-9_]|$)/\1int16_t\2/g' \
    -e 's/(^|[^A-Za-z0-9_])u16([^A-Za-z0-9_]|$)/\1uint16_t\2/g' \
    -e 's/(^|[^A-Za-z0-9_])i8([^A-Za-z0-9_]|$)/\1int8_t\2/g' \
    -e 's/(^|[^A-Za-z0-9_])u8([^A-Za-z0-9_]|$)/\1uint8_t\2/g' \
    -e 's/(^|[^A-Za-z0-9_])f32([^A-Za-z0-9_]|$)/\1float\2/g' \
    -e 's/(^|[^A-Za-z0-9_])f64([^A-Za-z0-9_]|$)/\1double\2/g'
}

# Un tipo e' un typedef STRUCT/UNION (UDT passato PER VALORE)? Le due definizioni (quella del
# C emesso `gmb_ffi_udt_X_t` e quella della lib `X`) sono tipi C DIVERSI anche con lo stesso
# layout: in C non c'e' conversione implicita. Il thunk ne crea una copia con memcpy.
UDT_NO=""; UDT_YES=""   # memoizzazione di `is_udt` (inizializzata qui: `set -u`)
is_udt() {
  local nm="$1"
  # SCORCIATOIA: un tipo base o un PUNTATORE non e' mai un typedef struct/union (un parametro
  # `double` non puo' essere un UDT). Senza, questa funzione scandiva ~650 file per OGNI
  # parametro di OGNI simbolo (~0.15 s l'una: 720 chiamate su `stats/anova` = ~2 minuti).
  case "$nm" in
    ''|void|int|long|double|float|char|int64_t|uint32_t|uint64_t|int32_t|size_t|intptr_t|\
    gmb_double_t|gmb_int_t|gmb_string_t) return 1 ;;
    *'*'*|*'('*|*'['*) return 1 ;;
  esac
  # MEMOIZZAZIONE per nome: i parametri UDT si ripetono fra i simboli.
  case " $UDT_NO " in *" $nm "*) return 1 ;; esac
  case " $UDT_YES " in *" $nm "*) return 0 ;; esac
  # Accumulo brace-aware: un UDT su PIU' righe (`typedef struct {` … `} Wide64;`) non si
  # riconosceva (il vecchio pattern voleva `}` e il nome sulla STESSA riga) e il parametro
  # finiva passato nudo: `incompatible pointer types`/tipo sbagliato al link.
  if LC_ALL=C awk -v nm="$nm" '
    {
      if (buf == "") { if ($0 !~ /^[ \t]*typedef[ \t]+(struct|union)[ \t]/) next; buf = $0 }
      else buf = buf "\n" $0
      l = $0
      depth += gsub(/\{/, "{", l); depth -= gsub(/\}/, "}", l)
      if (depth > 0) next
      if (buf !~ /;[ \t]*$/) next
      x = buf; sub(/^.*}[ \t]*/, "", x); sub(/[ \t]*;.*$/, "", x)
      if (x == nm) { f = 1; exit }
      buf = ""; depth = 0
    }
    END { exit (f?0:1) }' "$C" $ROOT/shared/libs/*/include/*.h $ROOT/shared/libs/*/src/*.c \
        $ROOT/packages/*/*/include/*.h $ROOT/packages/*/*/src/*.c $SIGEXTRA 2>/dev/null; then
    UDT_YES="$UDT_YES $nm"; return 0
  fi
  UDT_NO="$UDT_NO $nm"; return 1
}

# Il NOME del typedef con cui la lib dichiara un certo puntatore a funzione IN LINEA.
# Serve perche' il C emesso scrive il tipo inline (`double (*)(double*, int64_t)`) mentre la
# lib usa `ofx_sim_fv`: in C i due NON sono lo stesso tipo. Se la lib non ne ha uno, o se
# l'abbi e' diverso, si tiene il tipo del cast (firma identica => nessun mismatch wasm).
lib_fp_typedef() {
  local t c
  t="$1"
  case "$t" in *'(*)'*) ;; *) cast_ctype "$t"; return ;; esac
  c=$(cast_ctype "$t")
  for lib in $FAM; do
    ld=$(LC_ALL=C awk -v ct="$c" '
      /^[ \t]*typedef[ \t]/ && $0 ~ /\(\*/ {
        line = $0
        sub(/^[ \t]*typedef[ \t]+/, "", line)
        p = index(line, "(*")
        if (p == 0) next
        nm = substr(line, p + 2); sub(/^[ \t]*/, "", nm); sub(/[ \t]*\).*$/, "", nm); sub(/.*\*/, "", nm)
        # forma del puntatore dopo il nome: `)(params)` (senza la parentesi di chiusura)
        f = line; sub(/^.*\)\(/, "", f); sub(/[ \t]*\)[ \t]*;.*$/, "", f)
        f = f; gsub(/const[ \t]+/, "", f); gsub(/[ \t]\*/, "*", f)
        gsub(/[ \t]+/, " ", f); sub(/^ /, "", f); sub(/ $/, "", f)
        # togli i NOMI dei parametri (solo in coda a ogni argomento), uno per uno
        nf = split(f, pa, /,/); ff = ""
        for (k = 1; k <= nf; k++) { q = pa[k]; gsub(/^[ \t]+|[ \t]+$/, "", q)
          sub(/ [A-Za-z_][A-Za-z0-9_]*$/, "", q)
          ff = ff (k > 1 ? ", " : "") q }
        rtype = substr(line, 1, p - 1); gsub(/[ \t]+$/, "", rtype); sub(/^const /, "", rtype)
        sig = rtype " (*)(" ff ")"
        if (sig == ct && nm != "") { print nm; exit }
      }' "$ROOT/shared/libs/$lib/include/"*.h "$ROOT/packages/$lib/"*/include/*.h 2>/dev/null)
    # SOLO header: un typedef dichiarato in un `.c` (es. `ffx_mask_cb` in
    # gametheory/src/game_ffi.c) non e' visibile nel TU generato; usarlo produceva
    # «unknown type name». Se il typedef non e' in un header, si tiene la forma INLINE del cast
    # (stesso tipo in C, stessa abi su wasm).
    [ -n "$ld" ] && { echo "$ld"; return; }
  done
  echo "$c"
}

# NOMI dei typedef PUNTATORE A FUNZIONE di TUTTE le lib, calcolati UNA volta: la ricerca va
# fatta in memoria, non scandendo migliaia di file per ogni parametro (era il collo di
# bottiglia: ~7 minuti su `mt41_brent`). SOLO header: un typedef dichiarato in un `.c`
# (es. `ffx_mask_cb` in gametheory/src/game_ffi.c) non e' visibile nel TU generato e usarlo
# produce «unknown type name».
FP_NAMES=$(LC_ALL=C awk '/^[ \t]*typedef[ \t]/ && $0 ~ /\(\*/ {
    line = $0; sub(/^[ \t]*typedef[ \t]+/, "", line)
    p = index(line, "(*"); if (p == 0) next
    x = substr(line, p + 2); sub(/^[ \t]*/, "", x); sub(/[ \t]*\).*$/, "", x); sub(/.*\*/, "", x)
    if (x ~ /^[A-Za-z_][A-Za-z0-9_]*$/) print x
  }' "$ROOT/shared/libs/"*/include/*.h "$ROOT/packages/"*/*/include/*.h 2>/dev/null | sort -u)

# Nome di un typedef PUNTATORE A FUNZIONE dichiarato dalle lib, o fallimento. Serve a usare il
# NOME della firma VERA (`gor_optb_fx`) anche quando il tipo del cast e' la forma INLINE
# (`double (*)(double)`): in C i due sono lo stesso tipo, e il thunk deve dichiarare quello che
# l'`extern` della funzione vera usa, altrimenti la chiamata passa un intero.
fp_typedef_name() {
  case "$1" in ''|*'*'*|*' '*) return 1 ;; esac
  case "$(printf '\n%s\n' "$FP_NAMES")" in
    *$'\n'"$1"$'\n'*) echo "$1"; return 0 ;;
  esac
  return 1
}

# Split di una lista di parametri in UN TIPO PER RIGA. La virgola separa gli argomenti SOLO a
# profondita' di parentesi 0: un PUNTATORE A FUNZIONE e' un tipo UNICO che contiene virgole
# (`gmb_double_t (*)(gmb_double_t*, gmb_int_t)`): con un `tr ','` si spezzerebbe in due
# argomenti inesistenti e la firma del thunk smetterebbe di combaciare con il cast.
# Ogni tipo e' poi compattato (`const double *` -> `double*`).
# Emette un TIPO PER RIGA, gia' compatto, cosi' ogni riga e' un argomento completo.
split_params() {
  # (niente apostrofi nei commenti: spezzerebbero la stringa awk tra apici singoli)
  printf '%s' "$1" | awk '
  function emit(t,   p, head, tail) {
    gsub(/[ \t]+/, " ", t); sub(/^ /, "", t); sub(/ $/, "", t)
    # PUNTATORE A FUNZIONE (R (*)(A, B)): si compatta SOLO la testa, i parametri restano.
    # NOTA: niente significati di espansione shell nei commenti di un awk tra apici singoli.
    p = index(t, " (*)(")
    if (p > 0) { head = substr(t, 1, p - 1); tail = substr(t, p)
      gsub(/[ \t]\*/, "*", head); sub(/^const /, "", head); t = head tail }
    # il gsub dell asterisco NON si applica a un RITORNO a puntatore a funzione: li il " *"
    # appartiene a " (*)", non e un asterisco di puntatore.
    if (p == 0) { sub(/ [A-Za-z_][A-Za-z0-9_]*$/, "", t); sub(/^const /, "", t)
      q = index(t, "(*)")
      if (q > 0) { head = substr(t, 1, q - 1); gsub(/[ \t]\*/, "*", head)
        t = head "(*)" substr(t, q + 3) }
      else gsub(/[ \t]\*/, "*", t) }
    if (t != "") print t
  }
  {
    LEN = length($0); depth = 0; cur = ""
    for (ii = 1; ii <= LEN; ii++) {
      c = substr($0, ii, 1)
      if (c == "(") { depth++; cur = cur c; continue }
      if (c == ")") { depth--; cur = cur c; continue }
      if (c == "," && depth == 0) { emit(cur); cur = ""; continue }
      cur = cur c
    }
    emit(cur)
  }'
}

# arita' di una lista di parametri (normalizzata, separata da virgole)
arity() {
  [ -z "$1" ] && { echo 0; return; }
  # `(void)` = nessun parametro (un prototipo C senza argomenti): contarlo come 1 faceva
  # credere che la firma vera avesse un argomento e il thunk passava `a1` a una `(void)`.
  case "$1" in void) echo 0; return ;; esac
  split_params "$1" | grep -c .
}

# n-esimo tipo di una lista separata da virgole (stessa regola di split_params)
nth() { split_params "$1" | sed -n "${2}p"; }

# Spezza un PUNTATORE A FUNZIONE astratto `R (*)(P1, P2, ...)` in `R<TAB>P1, P2, ...`.
# Serve al thunk per confrontare la firma del CAST (quella che wasm controlla al punto
# indiretto) con quella VERA della lib e generare un adattatore quando differiscono.
cb_split() {
  printf '%s' "$1" | awk '{
    p = index($0, "(*)"); if (p == 0) { print "\t"; exit }
    ret = substr($0, 1, p - 1); sub(/[ \t]+$/, "", ret)
    rest = substr($0, p + 3)
    if (substr(rest, 1, 1) != "(") { print "\t"; exit }
    d = 0; n = length(rest); s = ""
    for (i = 1; i <= n; i++) {
      c = substr(rest, i, 1)
      if (c == "(") { d++; if (d == 1) continue }
      if (c == ")") { d--; if (d == 0) break }
      s = s c
    }
    gsub(/^[ \t]+|[ \t]+$/, "", s)
    print ret "\t" s
  }'
}

# NOME del TIPO PUNTATO di un parametro VERO: `Pt2 *a` -> `Pt2`, `const GeoPoint *p` -> `GeoPoint`.
# Il nome di un typedef non porta mai asterischi, qualificatori ne' il nome del parametro: cercarlo
# con quelli non trova niente (`index($0,"Pt2*a")` sulla riga `typedef … } Pt2;` vale 0 — era il
# NOLINK di `ffi_udt_array`/`ffi_udt_combo`: `extern void pts_scale(Pt2*a, …)` senza `typedef … Pt2;`).
# `wasm_ffi_signature.sh` CONSERVA il nome del parametro (serve al puntatore a funzione): qui si
# toglie, con la stessa regola del ritorno (`s/[[:space:]]*[A-Za-z_][A-Za-z0-9_]*[[:space:]]*$/`),
# ma solo se e' preceduto da spazio o `*` — altrimenti `Pt2` nudo verrebbe svuotato.
strip_ptr() {
  local t="$1"
  case "$t" in *'(*'*) ;; *) t="$(printf '%s' "$t" | sed -E 's/([[:space:]*])[A-Za-z_][A-Za-z0-9_]*[[:space:]]*$/\1/')" ;; esac
  t="${t#const }"; t="${t#volatile }"
  while :; do case "$t" in
    *' ') t="${t% }" ;;
    *'*') t="${t%\*}" ;;
    *) break ;;
  esac; done
  printf '%s' "$t"
}

# TIPO di un parametro VERO senza il NOME: `Pt2 *a` -> `Pt2 *`, `int64_t n` -> `int64_t`,
# `double (*cb)(int)` -> invariato (il nome, li', fa parte del dichiaratore). Serve al `case`
# sul tipo e al `memcpy` della copia UDT: con il nome attaccato NESSUN ramo combaciava e
# l'argomento finiva nudo (`ffimap.c:11: incompatible pointer types passing
# 'gmb_ffi_udt_Pt2_t *' to parameter of type 'Pt2 *'`).
strip_pname() {
  local t="$1"
  case "$t" in *'(*'*) printf '%s' "$t"; return ;; esac
  printf '%s' "$(printf '%s' "$t" | sed -E 's/([[:space:]*])[A-Za-z_][A-Za-z0-9_]*[[:space:]]*$/\1/')"
}

# ── INDICE DEI NOMI DI TYPEDEF (una sola passata su tutti i sorgenti) ────────────────────────
# Un identificatore che NON e' un typedef (un campo, un nome di variabile, un tipo base gia'
# noto) non deve far scandire ~650 file: l'indice si costruisce UNA volta, con lo STESSO
# criterio di `emit_typedef`, e un nome che non c'e' esce subito. Forme coperte:
# `typedef … Nome;` (nome = ultimo identificatore) e `typedef R (*Nome)(…)`.
TD_NAMES=""; TD_INDEXED=0
td_index() {
  [ "$TD_INDEXED" = 1 ] && return 0
  TD_INDEXED=1
  TD_NAMES=$(LC_ALL=C awk '
    {
      if (buf == "") { if ($0 !~ /^[ \t]*typedef[ \t]/) next; buf = $0 }
      else buf = buf "\n" $0
      l = $0
      depth += gsub(/\{/, "{", l); depth -= gsub(/\}/, "}", l)
      if (depth > 0) next
      if (buf !~ /;[ \t]*$/) next
      s = buf; buf = ""; depth = 0
      sub(/;[ \t]*$/, "", s); sub(/[ \t]+$/, "", s)
      if (match(s, /\(\*[ \t]*[A-Za-z_][A-Za-z0-9_]*[ \t]*\)/)) {
        t = substr(s, RSTART, RLENGTH); gsub(/[^A-Za-z0-9_]/, "", t); print t
      } else {
        n = split(s, p, /[^A-Za-z0-9_]+/)
        for (i = n; i >= 1; i--) if (p[i] != "") { print p[i]; break }
      }
    }' "$C" $ROOT/shared/libs/*/include/*.h $ROOT/shared/libs/*/src/*.c \
            $ROOT/packages/*/*/include/*.h $ROOT/packages/*/*/src/*.c \
            $SIGEXTRA 2>/dev/null | sort -u)
}
td_known() {
  td_index
  # indice non costruibile (nessun sorgente leggibile): si resta sul comportamento di prima
  [ -n "$TD_NAMES" ] || return 0
  case $'\n'"$TD_NAMES"$'\n' in *$'\n'"$1"$'\n'*) return 0 ;; esac
  return 1
}

# Un tipo che NON e' base va DEFINITO nel file generato: il typedef puo' stare nel C emesso
# (UDT: `gmb_ffi_udt_<nome>_t`), in un header della famiglia, o in un `.c` (es. `ofx_test_t`
# in gs_dict_abi.c) o in un header di un'ALTRA lib (es. `gc_real` in compute/gc_core.h).
UDTS_DONE=""
emit_typedef() {
  local name="$1" td lib _dep
  # puntatore a funzione scritto IN LINEA: non e' un typedef, niente da emettere
  case "$name" in '(*'*) return ;; esac
  # typedef di un puntatore a funzione con parametri (R (*)(...)): e' un tipo gia' completo
  case "$name" in *'(*'*) return ;; esac
  case "$name" in
    ''|void|int|double|float|char|char*|int64_t|uint32_t|uint64_t|int32_t|long|unsigned|\
    size_t|intptr_t|gmb_double_t|gmb_int_t|gmb_string_t|gmb_double_t'*'|gmb_int_t'*'|gmb_string_t'*') return ;;
    # PUNTATORE A FUNZIONE scritto in linea (`R (*)(A, B)`): NON e' un typedef, non si emette
    # una `typedef` per lui (la `(*)` senza nome non e' dichiarabile come typedef)
    '(*'*) return ;;
    # PUNTATORE NUDO di un tipo base (`double*` ecc.): idem, e' gia' C
    double*|int64_t*|char*|int*|void*|float*) return ;;
  esac
  # TUTTA la ricerca dei typedef e' in awk: `grep -oE` (GNU) su una riga lunga, o su un file con
  # commenti tipo `t[0..n]`, esplode con "repetition-operator invalid" e restituisce testo
  # arbitrario (una funzione chiamata `td` = typedef non e' una "regex", e' un LITERAL).
  # I tipi di UN TYPEDEF (`ofx_sim_tpe(orx_sim_fv, ...)`) si cercano come NOME, non come testo
  # inline: in C il typedef e il tipo inline `double (*)(double*, int64_t)` NON sono lo stesso
  # tipo, quindi il thunk deve usare il NOME (`ofx_sim_fv a1`) e il typedef va emesso in testa.
  # gia' nel testo degli header inclusi? allora niente: ri-emetterlo sarebbe una ridefinizione.
  # (typedef anche su PIU' righe: `typedef struct {` … `} Nome;` — l'accumulo e' brace-aware)
  printf '%s\n' "$FAMHDR" | LC_ALL=C awk -v nm="$name" '
    {
      if (buf == "") { if ($0 !~ /^[ \t]*typedef[ \t]/) next; buf = $0 }
      else buf = buf "\n" $0
      l = $0
      depth += gsub(/\{/, "{", l); depth -= gsub(/\}/, "}", l)
      if (depth > 0) next
      if (buf !~ /;[ \t]*$/) next
      p = index(buf, nm)
      if (p > 0) { r = substr(buf, p + length(nm)); if (r ~ /^[ \t]*[;)]/) F = 1 }
      buf = ""; depth = 0
    }
    END { exit (F ? 0 : 1) }' && return
  # Nome che non e' un typedef dichiarato da noi (`Pt2` si', `Pt2*a` no): inutile scandire.
  td_known "$name" || return
  case " $UDTS_DONE " in *" $name "*) return ;; esac
  UDTS_DONE="$UDTS_DONE $name"
  # (testo LETTERALE, non regex: `index` invece di `~`, il nome puo' contenere `(*)(...)`)
  # L'accumulo e' brace-aware: un typedef di struct su piu' righe finisce quando le graffe sono
  # chiuse e la riga chiude con `;` — fermarsi alla prima riga che finisce con `;` prenderebbe
  # solo i campi (`int32_t f0, …;`) e perderebbe `} Wide64;`.
  td=$(LC_ALL=C awk -v nm="$name" '
    {
      if (buf == "") { if ($0 !~ /^[ \t]*typedef[ \t]/) next; buf = $0 }
      else buf = buf "\n" $0
      l = $0
      depth += gsub(/\{/, "{", l); depth -= gsub(/\}/, "}", l)
      if (depth > 0) next
      if (buf !~ /;[ \t]*$/) next
      p = index(buf, nm)
      if (p > 0) { r = substr(buf, p + length(nm)); if (r ~ /^[ \t]*[;)]/) { print buf; exit } }
      buf = ""; depth = 0
    }' "$C" $ROOT/shared/libs/*/include/*.h $ROOT/shared/libs/*/src/*.c \
            $ROOT/packages/*/*/include/*.h $ROOT/packages/*/*/src/*.c \
            $SIGEXTRA 2>/dev/null)
  [ -n "$td" ] || return 0
  # Un typedef emesso puo' CITARE altri typedef (struct annidata: `vec_outer_t` cita
  # `vec_inner_t`, che vive in un'altra riga di un altro file): il prototipo che lo usa non
  # compila finche' anche quelli non ci sono. Si emettono PRIMA (C: dichiarazione prima dell'uso)
  # e solo se sono davvero typedef (l'indice evita le scansioni per i nomi di campo).
  for _dep in $(printf '%s' "$td" | LC_ALL=C tr -cs 'A-Za-z0-9_' '\n' | sort -u); do
    [ "$_dep" = "$name" ] && continue
    emit_typedef "$_dep"
  done
  echo "$td"
}

UDTS_DONE=""
UDT_NO=""; UDT_YES=""
while IFS=$TAB read -r s ret ctypes; do
  [ -z "$s" ] && continue
  # Scorciatoie di tipo delle lib (`i64`/`u32`/`f64`): l'extern e l'adattatore sono TESTO NOSTRO
  # e non includono l'header che le definisce. Vedi norm_shorthand().
  ret="$(norm_shorthand "$ret")"; ctypes="$(norm_shorthand "$ctypes")"

  # ---------- 0) firma VERA (header, poi .c), PRIMA della forma del thunk ----------
  # L'ordine conta: la forma del thunk (sotto) usa il NOME del typedef della firma vera per i
  # parametri puntatore a funzione. Calcolarla dopo rendeva `RPARAMS` non inizializzato al primo
  # simbolo e faceva cadere il typedef (reale: `opt/mt41_brent`).
  TRET=$(cast_ctype "$ret")
  # typedef del tipo di RITORNO del cast: se non e' un tipo base va definito nel file.
  emit_typedef "$ret"
  # il secondo argomento (i parametri del CAST) disambigua i nomi definiti da PIU' lib
  # (`ofx_kmeans` esiste in stats con 5 parametri e in or con 10): vince l'ariata' del cast.
  RSIG=$(bash "$ROOT/tools/sh/wasm_ffi_signature.sh" "$s" "$ctypes" "$SIGEXTRA" "$SIGMAP" 2>/dev/null | tail -1)
  # Scorciatoie di tipo delle lib anche nella firma VERA (`double (*)(double*, i64, ...)`):
  # e' il parametro PUNTATORE A FUNZIONE il punto in cui il nome resta nudo (i tipi scalari
  # passano da cast_ctype, quelli dentro un `(*)(...)` no). Vedi norm_shorthand().
  RSIG="$(norm_shorthand "$RSIG")"
  RRET=""; RPARAMS=""
  if [ -n "$RSIG" ]; then
    # Ritorno e parametri della firma vera, tagliati PAREN-AWARE: il testo fra la PRIMA `(`
    # e l'ULTIMA `)` (la chiusura esterna). Il vecchio `sed` tagliava sulla prima `(` e
    # toglieva l'ultima `)` qualunque: con un parametro PUNTATORE A FUNZIONE
    # (`double (*f)(double*, int)`) lasciava una parentesi aperta e il prototipo non
    # compilava (caso reale: `mt41_brent`).
    RRET=$(printf '%s' "$RSIG" | awk '{
      i = index($0, "("); if (!i) next
      s = substr($0, 1, i - 1)
      sub(/[[:space:]]*[A-Za-z_][A-Za-z0-9_]*[[:space:]]*$/, "", s)   # via il nome funzione
      sub(/[[:space:]]+$/, "", s); print s }')
    RPARAMS=$(printf '%s' "$RSIG" | awk '{
      i = index($0, "("); if (!i) next
      s = substr($0, i + 1)
      sub(/[[:space:];]+$/, "", s)
      if (substr(s, length(s), 1) == ")") s = substr(s, 1, length(s) - 1)
      print s }')
  fi
  # se l'arita' della definizione non torna (riga spezzata non ricomposta), non e'
  # affidabile: si ripiega sul cast, che e' la firma del punto di chiamata.
  # ATTENZIONE: il numero di parametri del CAST si ricalcola QUI. `$i` e' l'indice lasciato
  # dal ciclo del simbolo PRECEDENTE (variabile globale): confrontarli faceva scartare una
  # firma vera corretta (e quindi il typedef del puntatore a funzione) in modo intermittente
  # — caso reale `opt/mt41_brent`.
  CASTN=$(split_params "$ctypes" | grep -c .)
  # CASO `(dummy AS LONG)` con una funzione C VERA `(void)` (le .inc che aggiungono un
  # parametro fittizio per la vecchia convenzione: `MEMORY.LIST()` -> `MEMLIST(0)`, dove il C
  # e' `char* ofx_mem_list(void)`). Sul nativo l'argomento in piu' e' innocuo; il thunk wasm
  # invece CHIAMA la funzione vera, e con l'header incluso un `ofx_mem_list(a1)` e' un errore
  # di compilazione ("too many arguments"). Qui si tiene la firma vera e si SCARTANO gli
  # argomenti del cast nel corpo: il thunk conserva la firma del punto di chiamata (wasm la
  # confronta) ma invoca la funzione con i suoi parametri veri (nessuno).
  DROPARGS=0; KEEPN=""
  if [ -n "$RRET" ] && [ "$(arity "$RPARAMS")" -ne "$CASTN" ]; then
    _rn=$(arity "$RPARAMS")
    if [ "$_rn" -eq 0 ]; then
      DROPARGS=1
    elif [ "$_rn" -lt "$CASTN" ]; then
      # Il cast APPENDE le ESTENSIONI degli array restituiti/out (una `gmb_int_t` in coda,
      # vedi §FFI-N-D): la funzione C vera non le dichiara e sul nativo le ignora. Si tiene
      # la firma VERA e si scartano SOLO gli argomenti in coda oltre quelli veri (reale:
      # `cbf_scale148` — 6 nel cast, 5 nella lib).
      KEEPN="$_rn"
    else
      RRET=""; RPARAMS=""
    fi
  fi
  if [ -z "$RRET" ]; then
    RRET="$TRET"
    RPARAMS=$(printf '%s' "$ctypes" | sed 's/gmb_double_t\*/double*/g;s/gmb_int_t\*/int64_t*/g;s/gmb_double_t/double/g;s/gmb_int_t/int64_t/g')
  fi
  # normalizzazione: un tipo per posizione, compatto (`const double *` -> `double*`), con il
  # PUNTATORE A FUNZIONE tenuto intero (split_params non spezza dentro le parentesi)
  RPARAMS=$(split_params "$RPARAMS" | awk 'BEGIN{out=""} { if (out != "") out = out ","; out = out $0 } END{print out}')

  # ---------- 1) forma del thunk = firma del CAST ----------
  # OGNI `t` del cast e' un tipo COMPLETO (`gmb_int_t*`, `gmb_double_t`): non si spezza sugli
  # spazi (un pointer-to-pointer o un typedef si romperebbe) e non si fa glob.
  TDECL=""; i=0
  while IFS= read -r t; do
    [ -z "$t" ] && continue
    i=$((i + 1))
    # il tipo del parametro nel CAST puo' essere un UDT (`gmb_ffi_udt_X_t`) non definito
    # da nessun header: va emesso, altrimenti il thunk non compila. Si tolgono TUTTI gli
    # asterischi finali: per `T**` (BYREF/out di un UDT) il typedef da emettere e' `T`, non
    # `T*` (che non esiste e lasciava `unknown type name 'gmb_ffi_udt_X_t'`). Un tipo
    # puntatore-a-funzione finisce con `)`, non con `*`, quindi non viene toccato.
    _tb="$t"
    while :; do case "$_tb" in
      *' ') _tb="${_tb% }" ;;
      *'*') _tb="${_tb%\*}" ;;
      *) break ;;
    esac; done
    emit_typedef "$_tb"
    # il tipo del PARAMETRO segue il typedef della lib, quando c'e' (vedi lib_fp_typedef).
    # PUNTATORE A FUNZIONE scritto IN LINEA (`double (*)(double*, int64_t)`): il NOME va
    # DENTRO le parentesi (`double (*a1)(double*, int64_t)`). Appeso fuori
    # (`double (*)(...) a1`) la dichiarazione NON compila — caso reale: `mt41_brent`
    # (`gor_optb_basin_hopping`), dove il thunk cadeva su «expected ')'».
    # Il NOME della firma VERA ha la precedenza: l extern della funzione vera e scritto con quel
    # nome, e il thunk deve dichiarare lo stesso tipo (altrimenti passa (int) dove serve un
    # puntatore — caso reale `opt/mt41_brent`).
    RPn=$(nth "$RPARAMS" "$i")
    if _fpn=$(fp_typedef_name "$RPn"); then
      emit_typedef "$_fpn"
      TDECL="$TDECL, $_fpn a$i"
      continue
    fi
    _pt=$(lib_fp_typedef "$t")
    # `lib_fp_typedef` puo' rendere il NOME di un typedef della lib (`gor_optb_fx`): in quel
    # caso il typedef va DEFINITO in testa, o il thunk non compila («unknown type name»).
    case "$_pt" in
      ''|*'(*)'*) : ;;
      *) emit_typedef "$_pt" ;;
    esac
    case "$_pt" in
      *'(*)'*) TDECL="$TDECL, $(printf '%s' "$_pt" | sed "s/(\\*)/(*a$i)/")" ;;
      *)       TDECL="$TDECL, $_pt a$i" ;;
    esac

  done <<EOF
$(split_params "$ctypes")
EOF

  # ---------- 2) dichiarazione della funzione vera ----------
  # Se un header della famiglia la dichiara, il prototipo c'e' gia' (incluso sopra); se non
  # c'e', serve un prototipo locale. In OGNI caso ogni tipo non base usato va DEFINITO nel
  # file generato (il typedef puo' vivere in un'altra lib o in un `.c`).
  DECLARED=0
  # ATTENZIONE: niente `$(printf '\n%s\n' "$DECL_SYMS")`. La command substitution TOGLIE le
  # newline finali: l'ultimo simbolo (in ordine alfabetico) restava senza il `\n` di chiusura
  # e non trovava mai il match -> il generatore emetteva un `extern` SUO, in conflitto con
  # l'header incluso ("conflicting types for 'ofx_cp_decompress_b64'", visto con il pacchetto
  # `compression`: `char*` nell'header, `void*` nel fallback). L'assegnazione diretta conserva
  # la newline finale.
  DECL_HAY=$'\n'"$DECL_SYMS"$'\n'
  case "$DECL_HAY" in *$'\n'"$s"$'\n'*) DECLARED=1 ;; esac
  emit_typedef "$RRET"
  _rt="$(strip_ptr "$RRET")"
  [ "$_rt" = "$RRET" ] || emit_typedef "$_rt"
  while IFS= read -r tname; do
    [ -z "$tname" ] && continue
    # il typedef del PUNTATORE A FUNZIONE dichiarato dalla lib va emesso PRIMA del prototipo
    emit_typedef "$tname"
    # ... e quello del tipo PUNTATO: il nome di un typedef non ha asterischi (`Pt2*a` -> `Pt2`).
    _tb="$(strip_ptr "$tname")"
    [ "$_tb" = "$tname" ] || emit_typedef "$_tb"
    emit_typedef "$(cast_ctype "$tname")"
  done <<EOF
$(split_params "$RPARAMS")
EOF
  # Il prototipo locale, se serve, usa i tipi della definizione VERA: ognuno MAPPATO con
  # cast_ctype. Un typedef (es. `ofx_sim_fv`) resta il typedef; un puntatore a funzione scritto
  # in linea (`const double* (*)(...)`) viene tradotto uno-a-uno.
  RPC=""
  while IFS= read -r t; do
    [ -z "$t" ] && continue
    RPC="$RPC, $(cast_ctype "$t")"
  done <<EOF
$(split_params "$RPARAMS")
EOF
  if [ "$DECLARED" -eq 0 ]; then
    case "$RRET" in
      gmb_int_t) RRET_C=int64_t ;;
      *)         RRET_C=$(cast_ctype "$RRET") ;;
    esac
    # lista vuota = funzione senza parametri: `(void)` esplicito, non una dichiarazione
    # vecchio stile `()` (che in C non e' un prototipo).
    _fd="${RPC#, }"; [ -z "$_fd" ] && _fd=void
    printf 'extern %s %s(%s);\n' "$RRET_C" "$s" "$_fd"
  fi

  # ---------- 4) corpo: converte e chiama la funzione vera ----------
  ARGS=""; k=0; PRE=""; CBPRE=""
  CASTLIST=$(printf '%s' "$ctypes" | sed 's/[[:space:]]*,[[:space:]]*/\n/g')
  while IFS= read -r t; do
    [ -z "$t" ] && continue
    k=$((k + 1))
    # firma vera senza parametri (vedi DROPARGS): gli argomenti del cast non esistono
    [ "$DROPARGS" -eq 1 ] && continue
    # estensioni array in coda al cast: oltre i parametri veri non si passano
    [ -n "$KEEPN" ] && [ "$k" -gt "$KEEPN" ] && continue
    CT=$(cast_ctype "$t")
    # Il tipo della firma vera SEMPRE senza il nome del parametro (`Pt2 *a` -> `Pt2 *`): il nome
    # attaccato rompe ogni `case` sul tipo (vedi strip_pname).
    RP=$(strip_pname "$(nth "$RPARAMS" "$k")")
    # Se manca il tipo della firma vera (non dovrebbe: c'e' per ogni simbolo) si usa il cast
    # tal quale, che e' il tipo del punto di chiamata e coincide con quello della lib.
    [ -z "$RP" ] && RP="$t"
    # Il tipo della FIRMA VERA e un typedef PUNTATORE A FUNZIONE: si passa NUDO (e un i32, non
    # un `(int)`), altrimenti il C generato non compila (reale: `gor_optb_bisection`).
    if _fpn=$(fp_typedef_name "$RP"); then ARGS="$ARGS, a$k"
    elif is_udt "$RP"; then
      # UDT PER VALORE: il cast passa `gmb_ffi_udt_X_t`, la lib vuole `X`. Copia byte a byte
      # (stesso layout, tipi C distinti) e si passa la copia.
      PRE="$PRE
  $RP __a$k; memset(&__a$k, 0, sizeof __a$k); memcpy(&__a$k, &a$k, sizeof __a$k < sizeof a$k ? sizeof __a$k : sizeof a$k);"
      ARGS="$ARGS, __a$k"
    else
    # ogni argomento si porta al tipo della funzione vera. ATTENZIONE: in `case` il pattern
    # `double*` combacia ANCHE con "double" -> i tipi SCALARI si provano PRIMA dei puntatori.
    # La FONTE autorevole e' il cast: un buffer nel cast e' un INDICE (i32) nel punto di
    # chiamata e va riconvertito in puntatore; un intero (i64) va troncato a int.
    case "$RP" in
      # PUNTATORE A FUNZIONE di cui la lib dichiara la firma VERA (`void (*cb)(...)`) mentre il
      # cast emesso ne ha un'altra compatibile per ABI ma NON per tipo (`double (*)(...)`, il
      # trampolino BASIC ritorna il numero di elementi scritti). Passare `a$k` nudo e' corretto
      # per l'ABI — il valore e' lo stesso puntatore — ma il C lo dichiara incompatibile e
      # clang >= 16 lo rende ERRORE (non piu' warning): LINK FALLITO su
      # `ffi/ffi_callback_vv_return` (`vec_cb_vv_out`). Si CASTA al tipo dichiarato dalla lib:
      # nessun cambiamento a runtime, solo la foglia di tipo che il compilatore vede.
      # Il pattern e' `(*` e non `(*)` perche' `wasm_ffi_signature.sh` conserva il NOME del
      # parametro (`void (*cb)(...)`): il nome va TOLTO, perche' in un cast il dichiaratore
      # deve essere astratto (`void (*)(...)` — `void (*cb)(...)` dentro un cast non compila).
      *'(*'*)
        _rpcast="$(printf '%s' "$RP" | sed 's/(\*[A-Za-z_][A-Za-z0-9_]*)/(*)/')"
        _rpc="$(cast_ctype "$_rpcast")"
        # Tipo con cui il parametro e' DICHIARATO in questa TU: se il prototipo vero viene da un
        # header incluso (DECLARED=1) i suoi tipi sono gia' C (`long`), e il cast deve usare
        # quelli, non la mappa wasm (`long` -> int). Se invece l'`extern` lo emettiamo noi,
        # usiamo la mappa (e' quello che l'`extern` dichiara).
        _rpdecl="$_rpcast"
        [ "$DECLARED" -eq 0 ] && _rpdecl="$_rpc"
        if [ "$_rpc" = "$CT" ]; then
          # Stessa firma ABI: nessun adattatore. Il cast al tipo dichiarato serve solo a
          # zittire il C quando i due testi differiscono (`long (*)(long)` vs `int (*)(int)`).
          ARGS="$ARGS, ($_rpdecl)a$k"
        else
          # FIRMA DIVERSA (misurato: `AS ARRAY` ritorna il numero di elementi scritti, quindi il
          # cast emesso e' `double (*)(...)`, mentre la lib dichiara `void (*cb)(...)`). Il
          # valore e' lo stesso puntatore, ma wasm CONFRONTA la firma all'indirect call: passarlo
          # cosi' com'e' trappa (`function signature mismatch`). Serve un ADATTATORE con la
          # firma della lib che chiama il puntatore BASIC convertendo gli argomenti (i64 GC
          # `gmb_int_t` <-> i32 `int`/`long`: sul nativo era mascherato dai registri a 64 bit,
          # su wasm la firma fa parte del tipo della call indiretta). Se il NUMERO di parametri
          # non coincide non si inventa nulla: si tiene il cast e l'errore vero resta visibile.
          _ctb="$(cb_split "$CT")"; _rpb="$(cb_split "$_rpc")"
          _ctr="$(printf '%s' "$_ctb" | cut -f1)"; _ctp="$(printf '%s' "$_ctb" | cut -f2)"
          _rpr="$(printf '%s' "$_rpb" | cut -f1)"; _rpp="$(printf '%s' "$_rpb" | cut -f2)"
          _ctn=$(split_params "$_ctp" | grep -c .)
          _rpn=$(split_params "$_rpp" | grep -c .)
          # ARIETA' DIVERSA fra il cast emesso e la firma vera: quasi sempre la `DECLARE`
          # del pacchetto/`.inc` non corrisponde al C (caso reale: `CTEQ` dichiarato con 2
          # stringhe su una funzione a 3 argomenti — `len` restava un registro casuale sul
          # nativo). Il C emesso qui fallisce, ma il messaggio di clang non dice QUALE
          # dichiarazione e' sbagliata: lo si dice qui. Non si adatta nulla: inventare un
          # argomento mancante produrrebbe risultati sbagliati in silenzio.
          if [ "$_ctn" != "$_rpn" ] && [ "$_rpn" -gt 0 ]; then
            echo "wasm_ffi_thunk_gen: '$s': il cast emesso ha $_ctn parametri, la firma vera ne ha $_rpn — la DECLARE non corrisponde al prototipo C" >&2
          fi
          if [ "$_ctn" = "$_rpn" ]; then
            _adn="__cbad_${s}_$k"
            # Firma dell'ADATTATORE = quella DICHIARATA in questa TU (header o extern nostro).
            _dpb="$(cb_split "$_rpdecl")"
            _dpr="$(printf '%s' "$_dpb" | cut -f1)"; _dpp="$(printf '%s' "$_dpb" | cut -f2)"
            # puntatore al trampolino BASIC (stesso tipo del cast) + adattatore con la firma lib
            _fpdecl="$(printf '%s' "$CT" | sed "s/(\\*)/(*$_adn)/")"
            _adpar=""; _adarg=""; _j=0
            while IFS= read -r _dpt; do
              [ -z "$_dpt" ] && continue
              _j=$((_j + 1))
              _ctpj="$(nth "$_ctp" "$_j")"
              _adpar="$_adpar${_adpar:+, }$_dpt __v$_j"
              if [ -n "$_ctpj" ]; then
                _adarg="$_adarg${_adarg:+, }($_ctpj)__v$_j"
              else
                _adarg="$_adarg${_adarg:+, }__v$_j"
              fi
            done <<EOF
$(split_params "$_dpp")
EOF
            if [ "$_dpr" = void ]; then
              _adbody="$_adn($_adarg);"
            else
              _adbody="return ($_dpr)$_adn($_adarg);"
            fi
            CBPRE="$CBPRE
static $_fpdecl;
static $_dpr $_adn""_ad($_adpar) { $_adbody }"
            PRE="$PRE
  $_adn = a$k;"
            ARGS="$ARGS, $_adn""_ad"
          else
            ARGS="$ARGS, ($_rpdecl)a$k"
          fi
        fi
        ;;
      ofx_sim_fv) ARGS="$ARGS, a$k" ;;
      double)  case "$CT" in double) ARGS="$ARGS, a$k" ;; *) ARGS="$ARGS, (double)a$k" ;; esac ;;
      int)     case "$CT" in *\*) ARGS="$ARGS, (int)(intptr_t)a$k" ;; *) ARGS="$ARGS, (int)a$k" ;; esac ;;
      # PUNTATORE A OGGETTO: si passa per `void*`. Su wasm32 ogni puntatore a oggetto e' un i32
      # e `void*` si converte implicitamente in QUALUNQUE puntatore a oggetto: cosi' il cast non
      # dipende dal POINTEE normalizzato da `wasm_ffi_signature.sh` (`double*`, ma anche
      # `int64_t*`/`int*`/`uint8_t*`/`size_t*`...). Con il cast al tipo normalizzato, quando il
      # header della lib e' incluso (ffimap.c lo include sempre) si otteneva
      # `incompatible pointer types`: reale su `ofx_crypto_keys_generate_pair`
      # (`int64_t*` vero, `double*` normalizzato) => LINK FALLITO di encoding/hash3 e
      # cryptography/encryptasym. I PUNTATORI A FUNZIONE non passano di qui (ramo `(*)'*` sopra).
      *\*)     case "$CT" in "$RP") ARGS="$ARGS, a$k" ;; *\*) ARGS="$ARGS, (void*)a$k" ;; *) ARGS="$ARGS, (void*)(intptr_t)a$k" ;; esac ;;
      *)       ARGS="$ARGS, a$k" ;;
    esac
    fi
  done <<EOF
$(split_params "$ctypes")
EOF
  STRUCT=0
  case "$TRET" in gmb_ffi_udt_*) STRUCT=1 ;; esac

  # adattatori di callback generati nel giro degli argomenti (firma vera != firma del cast).
  [ -n "$CBPRE" ] && printf '%s\n' "$CBPRE"

  if [ "$RRET" = "void" ] || [ -z "$RRET" ]; then
    # la funzione vera non rende nulla: il thunk deve comunque rendere TRET
    if [ "$TRET" = "void" ]; then
      printf 'static void __th_%s(%s)\n  {%s %s(%s); }\n' \
        "$s" "${TDECL#, }" "$PRE" "$s" "${ARGS#, }"
    else
      printf 'static %s __th_%s(%s)\n  {%s %s(%s); return (%s){0}; }\n' \
        "$TRET" "$s" "${TDECL#, }" "$PRE" "$s" "${ARGS#, }" "$TRET"
    fi
  elif [ "$STRUCT" -eq 1 ]; then
    # ritorno AGGREGATO (UDT): in C non si puo' fare il cast di uno struct. Le due
    # definizioni (quella del C emesso e quella della lib) hanno lo stesso layout:
    # si copia il valore. `min` fra le due dimensioni + azzeramento: se un giorno i due
    # typedef divergessero, si legge/scrive solo dentro i limiti (nessun overread).
    printf 'static %s __th_%s(%s)\n  {%s %s __r = %s(%s); %s __o; memset(&__o, 0, sizeof __o); memcpy(&__o, &__r, sizeof __o < sizeof __r ? sizeof __o : sizeof __r); return __o; }\n' \
      "$TRET" "$s" "${TDECL#, }" "$PRE" "$RRET" "$s" "${ARGS#, }" "$TRET"
  else
    printf 'static %s __th_%s(%s)\n  {%s return (%s)%s(%s); }\n' \
      "$TRET" "$s" "${TDECL#, }" "$PRE" "$TRET" "$s" "${ARGS#, }"
  fi
done < "$STSV"

echo 'static const gmb_ffimap_t g_ffimap[] = {'
cut -f1 "$STSV" | while IFS= read -r s; do
  printf '  {"%s", (void*)__th_%s},\n' "$s" "$s"
done
echo '};'
echo 'void* gmb_ffimap_lookup(const char* n) {'
echo '  for (unsigned i = 0; i < sizeof g_ffimap / sizeof g_ffimap[0]; i++) {'
echo '    const char* a = n; const char* b = g_ffimap[i].n;'
echo '    while (*a && *a == *b) { a++; b++; }'
echo '    if (!*a && !*b) return g_ffimap[i].p;'
echo '  }'
echo '  return 0;'
echo '}'
