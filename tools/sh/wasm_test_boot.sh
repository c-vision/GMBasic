#!/usr/bin/env bash
# wasm_test_boot.sh — la prova minima e canonica dell'affermazione "un programma GMBASIC
# gira su wasm32-wasi via risoluzione FFI statica".
#
# 1) emette il C di un MiniTest che importa una nostra lib (default: stats/ztest)
# 2) genera la tabella nome->puntatore DAL C EMESSO
# 3) compile il runtime per wasm (tools/sh/wasm_probe.sh runtime-lib — unica fonte delle
#    esclusioni) e le nostre lib FFI per wasm (src. + shared-src.txt, stesso modello di
#    tools/sh/gmb_lib.sh)
# 4) linka, esegue con node:wasi e confronta con l'oracolo ' EXPECT:
#
# Uso: tools/sh/wasm_test_boot.sh [--no-oracle] [--preopen <guest>=<host>]... <workdir> [file.bas] [argomenti del programma...]
# Exit 0 = output IDENTICO all'EXPECT. Non tocca il repo (tutto in <workdir>).
# --no-oracle: nessun confronto con l'`EXPECT` — stampa l'output del programma e propaga il suo
#   codice d'uscita. È la modalità usata da `gmb_c99native_run.sh --rid wasm32-wasi` (F1), dove il
#   contratto è «esegui», non «confronta con l'oracolo».
# --preopen <guest>=<host>: monta una cartella host nello spazio WASI (ripetibile). Default:
#   NESSUN preopen (ambiente minimo). Serve ai programmi che leggono fixture o scrivono file:
#   senza, `fopen`/`mkdir` falliscono con ENOENT — è una capability di WASI, non un difetto
#   del programma. La mappa la dichiara il chiamante (es. `--preopen /samples=<repo>/shared/samples`).
set -u
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"; cd "$ROOT"

ORACLE=1
PREOPENS=()
# UI del profilo (F12 passo B): `headless` (default, il `.wasm` importa SOLO
# wasi_snapshot_preview1) oppure `canvas` (aggiunge gli import `gmbui.*`, presenti solo se il
# glue JS del browser li fornisce). La modalita' NON cambia l'output del programma: cambia il
# canale di presentazione, che e' fuori dall'oracolo stdout.
UI_MODE=headless
# REPO-FS: ambiente file-system equivalente al nativo (vedi il blocco piu' sotto).
REPO_FS=0
while [ "$#" -gt 0 ]; do
  case "$1" in
    --no-oracle) ORACLE=0; shift ;;
    --repo-fs) REPO_FS=1; shift ;;
    --preopen)
      [ "$#" -ge 2 ] || { echo "wasm_test_boot: --preopen vuole <guest>=<host>" >&2; exit 2; }
      PREOPENS+=("$2"); shift 2 ;;
    --ui|--ui=*)
      if [ "$1" = --ui ]; then
        [ "$#" -ge 2 ] || { echo "wasm_test_boot: --ui vuole 'headless' o 'canvas'" >&2; exit 2; }
        UI_MODE="$2"; shift 2
      else
        UI_MODE="${1#--ui=}"; shift
      fi
      case "$UI_MODE" in
        headless|canvas) ;;
        *) echo "wasm_test_boot: --ui vuole 'headless' o 'canvas', ricevuto '$UI_MODE'" >&2; exit 2 ;;
      esac
      ;;
    *) break ;;
  esac
done

WD="${1:?workdir}"; FILE="${2:-shared/minitests/stats/ztest.bas}"
shift 1; [ "$#" -gt 0 ] && shift 1
PROG_ARGS=("$@")

# SORGENTE MANCANTE = errore DICHIARATO, non un PASS. Senza questo controllo un percorso
# sbagliato (file rinominato upstream, typo in una lista) non apriva nulla: `EXPECT` e
# `OTTENUTO` uscivano ENTRAMBI vuoti e il confronto stampava `=> PARI`. Misurato il
# 2026-12-10: `shared/minitests/control/nonesiste.bas` (cartella inesistente) dava PASS.
# Un'assenza non e' un verde.
[ -f "$FILE" ] || { echo "SORGENTE MANCANTE: $FILE" >&2; exit 2; }

# PREOPEN DICHIARATI DAL PROGRAMMA. Un test che legge fixture o scrive file li dichiara
# accanto all'EXPECT (`' WASM PREOPEN: <guest>=<host>`, host relativo alla radice del
# monorepo): il requisito di capability sta con il programma, non in una lista cablata nel
# tool e non in una bandiera da ricordare a mano. I `--preopen` da riga di comando hanno la
# precedenza per lo stesso `guest` (non si duplica la mappa).
if [ -f "$FILE" ]; then
  while IFS= read -r _line; do
    case "$_line" in
      "' WASM PREOPEN:"*|"; WASM PREOPEN:"*)
        _spec="${_line#*WASM PREOPEN:}"
        _spec="$(printf '%s' "$_spec" | sed 's/^[[:space:]]*//; s/[[:space:]]*$//')"
        [ -n "$_spec" ] || continue
        _guest="${_spec%%=*}"
        _dup=0
        for _p in ${PREOPENS[@]+"${PREOPENS[@]}"}; do [ "${_p%%=*}" = "$_guest" ] && _dup=1; done
        [ "$_dup" = 0 ] && PREOPENS+=("$_spec")
        ;;
    esac
  done < <(head -80 "$FILE")
fi

# REPO-FS (2026-12-09) — ambiente file-system UGUALE al nativo. Sul nativo il runner esegue il
# programma con CWD = cartella del sample (`Directory.SetCurrentDirectory`); WASI preview1 NON
# ha cwd: libc parte da "/" e un path che risale (`../../samples/Fixtures/...`, 216 usi nel
# corpus) viene rifiutato PRIMA della syscall (misurato: nessun `path_open`, quindi nessuna
# intercettazione lato host puo' rimediare). Qui si riproduce la stessa semantica col
# linguaggio: radice del repo montata su "/" e `CHDIR` alla cartella del sample in testa al
# sorgente compilato. Non e' un ambiente diverso: e' lo stesso file system del nativo.
if [ "$REPO_FS" = 1 ]; then
  for _spec in "/=$ROOT" "/tmp=/tmp" "/samples=$ROOT/shared/samples"; do
    _guest="${_spec%%=*}"; _dup=0
    for _p in ${PREOPENS[@]+"${PREOPENS[@]}"}; do [ "${_p%%=*}" = "$_guest" ] && _dup=1; done
    [ "$_dup" = 0 ] && PREOPENS+=("$_spec")
  done
fi

ZIG="$(bash tools/sh/zigcc.sh --print-zig)" || { echo "zig non trovato (gmbadmin first-use)" >&2; exit 1; }
LIBS="stats math compute finance bits neural graph flow opt quant geo pgm kdtree wsp signal"

mkdir -p "$WD"; WD="$(cd "$WD" && pwd)"
# Sorgente con la cwd dichiarata (solo con --repo-fs): una riga `CHDIR` in testa e poi il
# programma INTATTO. L'oracolo (`EXPECT`) resta letto dal file originale.
SRC="$FILE"
if [ "$REPO_FS" = 1 ]; then
  _dir="$(dirname "$FILE")"; [ "$_dir" = "." ] && _dir=""
  SRC="$WD/src.bas"
  # NIENTE riga in PIÙ, quando si può: un `CHDIR` anteposto sposta di 1 ogni numero di riga
  # e gli errori che citano la riga (`@L52`, `(riga 40)`) diventavano DIFF FALSI sulla sola
  # gamba wasm (misurato: `constructs/err_number_description`, `exceptions/stack_trace`).
  # Se la prima riga è un commento o è vuota ci sta il `CHDIR` SOPRA la stessa riga
  # (`CHDIR "…" : ' commento`, oppure al posto della riga vuota): il conteggio resta quello
  # del file originale. Solo per i file che iniziano con codice (es. `IMPORT AI`) si antepone
  # una riga, perché `IMPORT` deve restare la prima istruzione.
  _first="$(head -1 "$FILE")"
  case "$_first" in
    "'"*) { printf 'CHDIR "/%s" : %s\n' "$_dir" "$_first"; tail -n +2 "$FILE"; } > "$SRC" ;;
    "")   { printf 'CHDIR "/%s"\n' "$_dir"; tail -n +2 "$FILE"; } > "$SRC" ;;
    *)    { printf 'CHDIR "/%s"\n' "$_dir"; cat "$FILE"; } > "$SRC" ;;
  esac
fi
# F3: i flag del target wasm vivono SOLO nella tabella del RID (`gmb_link_set.sh`), insieme a
# triple, dylib e terze parti. Qui non si elencano: si leggono. Per i RID nativi la lista è
# vuota (i cflags vengono dai settings del compilatore), quindi nulla cambia altrove.
eval "$(bash "$ROOT/tools/sh/gmb_link_set.sh" --rid wasm32-wasi)" || {
  echo "wasm_test_boot: gmb_link_set.sh non ha emesso il set del RID wasm32-wasi" >&2; exit 3; }
WASM_CC=(${LS_CFLAGS[@]+"${LS_CFLAGS[@]}"})

# ── F8: terze parti per wasm (archivi + header) ──────────────────────────────────────────────
# Fonte unica: `tools/sh/libs_wasm_thirdparty.sh print` (vedi `build`). Se la cache del RID
# wasm non c'e', i moduli che ne dipendono restano fuori dal profilo e il link di un programma
# che li usa fallisce con l'undefined vero: nessuno stub.
TP_INC=(); TP_LIB=(); TP_CFLAGS=()
TP_HAS_COMPRESSION=0; TP_HAS_PCRE2=0; TP_HAS_SQLITE=0; TP_STATUS=missing
eval "$(bash "$ROOT/tools/sh/libs_wasm_thirdparty.sh" print 2>/dev/null)"
TP_NOW="c=$TP_HAS_COMPRESSION p=$TP_HAS_PCRE2 s=$TP_HAS_SQLITE"

# ── 1) C emesso ───────────────────────────────────────────────────────────────────────────────
BASE="$(printf '%s' "$FILE" | tr '/' '_' | sed 's/\.bas$//')"
# `--profile core` (F1): il C emesso per wasm include solo gli header del perimetro. Il profilo
# completo resta il default nativo, quindi l'emissione della gamba C non cambia.
# CWD = cartella del SORGENTE per l'emissione: i percorsi COMPILE-TIME (EMBEDFILE "...", che
# legge il file DURANTE la compilazione) sono relativi al programma, come su ogni altra gamba
# (AGENTS §9.1). Con la CWD del repo `../../samples/Fixtures/embed_binary.bin` cadeva FUORI dal
# repo e il negativo `constructs/embedfile_binary` veniva rifiutato per "file non leggibile"
# invece che per il byte NUL che doveva dimostrare (falso PASS, non piu' verde).
_SRC_DIR="$(cd "$(dirname "$FILE")" && pwd)"
( cd "$_SRC_DIR" && "$ROOT/bin/gmbnative" "$SRC" "$WD/$BASE.c" --no-exe --profile core >/dev/null 2>"$WD/emit.err" ) \
  || {
    echo "EMISSIONE FALLITA: $FILE" >&2
    # Il motivo NON si butta (prima era `2>&1 >/dev/null`): serve a distinguere un rifiuto
    # VOLUTO (i MiniTest negativi `' EXPECT: COMPILE ERROR:`) da un difetto dell'emitter, che
    # altrimenti resta indistinguibile — misurato: `matrix/mat_param_in_write` usciva con la
    # sola riga `EMISSIONE FALLITA` e non si sapeva ne' cosa ne' perche'.
    sed -n '1,6p' "$WD/emit.err" >&2
    exit 2
  }
echo "[1/5] C emesso: $(wc -l < "$WD/$BASE.c" | tr -d ' ') righe"

# ── 2) tabella FFI statica ────────────────────────────────────────────────────────────────────
# I nomi si prendono dal C emesso: nessuna lista a mano, nessuna divergenza possibile.
# (awk e non `grep -o`: su una riga lunga con cast a puntatore a funzione il `grep -o`
#  di sistema si inceppa con "repetition-operator operand invalid"; LC_ALL=C perche' l'awk di
#  macOS su una riga lunga con multibyte si ferma con "multibyte conversion failure" e la
#  scansione si troncherebbe in silenzio — vedi la nota in wasm_ffi_thunk_gen.sh)
LC_ALL=C awk '
  {
    i = 1
    while ((p = index(substr($0, i), "gmb_ffi_dl_sym(__ffi_lib_h, ")) > 0) {
      s = substr($0, i + p + 27); sub(/^"/, "", s); sub(/".*$/, "", s)
      if (s ~ /^[A-Za-z0-9_]+$/) print s
      i = i + p + 27
    }
  }' "$WD/$BASE.c" | sort -u > "$WD/syms.txt"
NSYM=$(wc -l < "$WD/syms.txt" | tr -d ' ')
echo "[2/5] simboli FFI richiesti: $NSYM"
# La tabella usa il PROTOTIPO REALE quando l'header della lib lo dichiara, altrimenti lo
# dichiara compatibile con il cast emesso (double). MAI un prototipo "inventato": su wasm la
# firma fa parte del tipo e un prototipo sbagliato genera <sym>_bitcast_invalid (trap a runtime).
# famiglie (lib) realmente usate: il C emesso usa il nome della dylib ("gmbfinance",
# "gmbstats"), la cartella in shared/libs si chiama senza il prefisso gmb ("finance").
# Estrazione col `index()` di awk e NON con `grep -oE`: il grep ERE di sistema va in
# "repetition-operator operand invalid" sulle righe lunghe del C emesso (i cast a puntatore
# di funzione), e una lista vuota qui produrrebbe una tabella senza thunk (mismatch a runtime).
FAM=""; LIBS_RAW=""
for lib in $(LC_ALL=C awk '
  {
    i = 1
    # `gmb_ffi_dl_open("` e lunga 17 caratteri PRIMA del nome (il nome inizia quindi a
    # `i + p + 16`, non `+ 17`: con un offset sbagliato si perdeva la `g` iniziale — "mbaviation" —
    # la cartella non esisteva e la lista delle famiglie restava VUOTA).
    while ((p = index(substr($0, i), "gmb_ffi_dl_open(\"")) > 0) {
      s = substr($0, i + p + 16); sub(/".*$/, "", s)
      if (s ~ /^[A-Za-z0-9_]+$/) print s
      i = i + p + 16
    }
  }' "$WD/$BASE.c" | sort -u); do
  LIBS_RAW="$LIBS_RAW $lib"
  for cand in "$lib" "${lib#gmb}" "${lib#gmb_}"; do
    if [ -d "$ROOT/shared/libs/$cand/include" ]; then FAM="$FAM $cand"; break; fi
    # F8: i domini FFI distribuiti come PACCHETTO (`packages/<nome>/<ver>/`) — es.
    # `gmbcompression` — hanno lo stesso contratto di build (src/ + include/) ma un altro
    # percorso. Prima restavano fuori dal profilo wasm e i MiniTest COMPRESSION non linkavano
    # (`undefined symbol: ofx_cp_*`), pur avendo il runtime i codec.
    if [ -d "$ROOT/packages/$cand" ]; then FAM="$FAM $cand"; break; fi
  done
done

# ── 2b) sorgenti FFI "di test" accanto al MiniTest ───────────────────────────────────────────
# I MiniTest FFI portano accanto una lib nativa precompilata (`lib<name>.dylib`) e il suo
# SORGENTE `<name>.c` (`shared/minitests/ffi/build_testlibs.sh`). Sul nativo la dylib si
# carica a runtime (dlopen); su wasm `dlopen` non esiste e il simbolo deve venire dallo STESSO
# sorgente: si cross-compila qui e si aggiunge all'archivio unico del link (niente seconda
# implementazione, come per gli adattatori). Se il sorgente non c'e', il link resta fail-loud
# con l'undefined vero: nessuno stub.
# `libvec_module` e' il caso storico: il suo sorgente canonico (lo stesso che compila la
# `Makefile` del sample) vive in `shared/samples/FFI/NativeVec/vec_module.c`, non accanto al test.
CASE_DIR="$(cd "$(dirname "$FILE")" 2>/dev/null && pwd)"
CASE_FFI_SRCS=()
for lib in $LIBS_RAW; do
  for base in "$lib" "${lib#lib}"; do
    for cand in "$CASE_DIR/$base.c" "$CASE_DIR/lib$base.c"; do
      [ -f "$cand" ] || continue
      _dup=0
      for _e in ${CASE_FFI_SRCS[@]+"${CASE_FFI_SRCS[@]}"}; do [ "$_e" = "$cand" ] && _dup=1; done
      [ "$_dup" = 0 ] && CASE_FFI_SRCS+=("$cand")
    done
  done
  if [ "${lib#lib}" = "vec_module" ] && [ -f "$ROOT/shared/samples/FFI/NativeVec/vec_module.c" ]; then
    CASE_FFI_SRCS+=("$ROOT/shared/samples/FFI/NativeVec/vec_module.c")
  fi
done
[ ${#CASE_FFI_SRCS[@]} -gt 0 ] && echo "      FFI di test: $(printf '%s ' "${CASE_FFI_SRCS[@]##*/}")"

# FIRMA VERA anche per gli FFI che vivono in MODULI nativi (non in `shared/libs/`):
# `gmb_speed_ffi.c`/`gmb_ledger_ffi.c` definiscono `ofx_speed_*`/`ofx_ledger_*` e il prototipo
# non e' in nessun header. Senza, il thunk prende la firma del cast (`int64_t`) mentre la lib
# ritorna `int`: wasm-ld segnala "function signature mismatch" sulla tabella FFI e il boot
# fallisce fail-loud (corretto, ma il difetto e' del generatore). Questi file si passano come
# SIGEXTRA in SOLA LETTURA delle firme: non si compilano qui, sono gia' in libgmb_db_wasm.a.
SIG_EXTRA=(${CASE_FFI_SRCS[@]+"${CASE_FFI_SRCS[@]}"})
for _f in "$ROOT/GMBasic/native/gmb_db_c/src/"*ffi*.c; do
  [ -f "$_f" ] && SIG_EXTRA+=("$_f")
done

bash "$ROOT/tools/sh/wasm_ffi_thunk_gen.sh" "$WD/$BASE.c" "$FAM" "$ROOT" "${SIG_EXTRA[*]:-}" > "$WD/ffimap.c"
echo "      tabella: $(grep -c '^  {' "$WD/ffimap.c") simboli"
# stub comuni: UI nulla + FFI statica (il nome non conta, il processo contiene tutto)
cat > "$WD/stubs.c" <<'EOF'
#include <stddef.h>
#include <setjmp.h>
/* F5: le facce UI (`gmb_render_screen`, `gmb_clipper_global_state`, `gmb_ui_gfx`) NON
   sono più stub di questo file: le fornisce il runtime wasm
   (`src/gmb_ui_null_core.c` + `src/gmb_ui_gfx.c` in WASM_EXTRA), che è la loro
   definizione dichiarata.
   F6: anche il "loader" FFI statico (`gmb_ffi_dl_open/sym/set_quiet`) viene dal runtime
   (`src/gmb_ffi_dl_wasm.c`): qui non si duplica. */
/* F2/F4: wasm non ha la coppia setjmp/longjmp (il profilo usa -fwasm-exceptions).
   `longjmp` TRAPA (fail-loud: nessuno può fingere di aver gestito l'errore);
   `setjmp` è inerte e torna 0 (primo ingresso, nessun handler attivo).
   F4a: il runtime non chiama più `longjmp` su wasm (gmb_raise_error e RESUME NEXT
   escono con il codice dell'errore, vedi gmb_core.c), quindi questo `longjmp` è
   solo una guardia di link: se qualcuno lo reintroducesse, il trap lo direbbe.
   F7: la GPM gira su wasm via Asyncify, quindi un programma GPM arriva qui solo se
   qualcuno REINTRODUCE `longjmp` sul percorso wasm: il trap è la guardia di link che lo dice. */
_Noreturn void longjmp(jmp_buf b, int v) { (void)b; (void)v; __builtin_trap(); }
int setjmp(jmp_buf b) { (void)b; return 0; }
EOF

# ── 3) runtime + nostre lib per wasm ──────────────────────────────────────────────────────────
# `llm.status` è il marcatore del closure LLM (MODEL COMPILER): senza, un runtime già
# archiviato da un'esecuzione precedente nasconderebbe l'aggiunta (o l'assenza) degli oggetti
# LLM e il link userebbe uno stato vecchio.
# `.src.status` è l'impronta del CONTENUTO del kernel (sorgenti+header del runtime e i
# sorgenti extra): senza, un edit a `gmb_runtime_c/src` non veniva visto (lo stato
# `.ui.status`/`.tp.status` combaciava e `runtime-lib` non era nemmeno invocato → si
# riusava l'archivio VECCHIO: misurato con `gmb_audio_mix.c`). Il confronto costa ~0,07 s.
if [ ! -f "$WD/rt/libgmb_runtime_wasm.a" ] || [ ! -f "$WD/rt/llm.status" ] \
   || [ "$(cat "$WD/rt/obj/.tp.status" 2>/dev/null)" != "$TP_NOW" ] \
   || [ "$(cat "$WD/rt/obj/.ui.status" 2>/dev/null)" != "$UI_MODE" ] \
   || [ "$(cat "$WD/rt/obj/.src.status" 2>/dev/null)" != "$(bash tools/sh/wasm_probe.sh src-stamp 2>/dev/null)" ]; then
  bash tools/sh/wasm_probe.sh runtime-lib "$WD/rt" --ui "$UI_MODE" > "$WD/rt.log" 2>&1
fi
[ -f "$WD/rt/libgmb_runtime_wasm.a" ] || { echo "runtime wasm non compilato (vedi $WD/rt.log)" >&2; exit 3; }
echo "[3/5] runtime wasm ok (ui=$UI_MODE)$( [ -f "$WD/rt/libgmb_llm_wasm.a" ] && echo " + LLM (model compiler)" )"

# ── 3a) VALUTATORE a runtime (compilatore C + VM/C) per wasm ─────────────────────────────────
# Su WASI non c'è `dlopen`: il valutatore è lo STESSO codice delle altre gambe
# (`gmb_vm_c/gmb_eval_lib.c`), linkato DENTRO il `.wasm`. Gli oggetti entrano nell'archivio
# unico del link (sotto), così la catena runtime→eval e eval→runtime si chiude in un solo
# archivio senza dipendere dall'ordine sulla riga di link.
# `eval-lib` è idempotente: con l'impronta dei sorgenti/header invariata non ricompila
# (`eval compilati: 0`) e si limita a riarchiviare — quindi lo si chiama sempre, senza
# duplicare qui la logica dell'impronta.
bash tools/sh/wasm_probe.sh eval-lib "$WD/rt/eval" > "$WD/rt/eval.log" 2>&1
[ -f "$WD/rt/eval/libgmb_eval_wasm.a" ] || { echo "valutatore wasm non compilato (vedi $WD/rt/eval.log)" >&2; exit 3; }
echo "[3a/5] valutatore wasm ok (compilatore C + VM/C)"

# ── 3b) motore DB (DBF/ISAM/LEDGER/SPEED) per wasm ──────────────────────────────────────────
# `gmb_db_c` NON e' nel runtime (`gmb_runtime_c` non lo include: il confine e' del target
# CMake `gmb_db`), quindi il suo archivio si costruisce qui, SOLO per i programmi che
# chiamano davvero `gmb_db_*`: la stragrande maggioranza dei campioni non lo usa e pagherebbe
# ~130 oggetti per nulla.
# Dipendenze dichiarate:
#   - sqlite3 wasm (cache F8): `gmb_rdd` e' il ponte cell-store di RECNO/LASTREC e il motore
#     ISAM lo usa; senza, il link fallirebbe con l'undefined vero (non c'e' uno stub);
#   - il compat WASI in `src/common/gmb_db_port_wasm.c`: mkstemp/mkdtemp (O_EXCL/mkdir+retry)
#     e flock no-op. quei simboli NON esistono in wasi-libc preview1.
# I sorgenti fuori perimetro restano esclusi e dichiarati: `siginfo_t` in
# `Locks/CrossProcessLockManager.c` e `socket` nelle 3 `Replication/ReplicationTcp*`.
# `isam/FileHandle.c` NON e' piu' escluso: il suo unico blocco era `fcntl(F_SETLKW)` e dal
# 2026-12-06 usa lo STESSO ramo «niente lock» gia' scelto per Windows (`__wasm32__`), quindi
# anche ISAM entra nel profilo. Un programma che tocca cio' che resta fuori e' fuori perimetro.
DBLIB=""
DBSRC="$ROOT/GMBasic/native/gmb_db_c"
DB_EXCL='/Locks/CrossProcessLockManager\.c$|/Replication/ReplicationTcp(Receiver|Shipper|Protocol)\.c$'
# Costruzione dell'archivio DB, come FUNZIONE: la chiama il primo giro quando il C emesso
# nomina `gmb_db_*`, e la chiama ANCHE il retry del link quando scopro che il VALUTATORE
# (VM/C, dentro `$MERGE`) referenzia il motore DB (`ev_gmb_syscall_db.o` →
# `gmb_db_isam_open_schema`, …). In quel caso l'archivio non c'era perché il programma non
# usa DB direttamente, ma la VM lo può comunque eseguire a runtime (`AI REPLAY` riesegue
# istruzioni registrate) — quindi va linkato lo stesso.
build_dblib() {
  if [ "$TP_HAS_SQLITE" != 1 ]; then
    echo "[3b/5] DB: serve il motore DB ma sqlite3 wasm non e' nella cache" >&2
    echo "        rimedio: tools/sh/libs_wasm_thirdparty.sh build" >&2
    exit 3
  fi
  DBOBJ="$WD/db/obj"; mkdir -p "$DBOBJ"
  dbinc=(-I "$DBSRC/include" -I "$DBSRC/src/common" -I "$ROOT/GMBasic/native/gmb_runtime_c/include"
         -I "$ROOT/GMBasic/native/gmb_runtime_c/src" -I "$ROOT/shared/include"
         ${TP_INC[@]+"${TP_INC[@]}"})
  # STANTIEZZA (2026-12-10). Gli oggetti si riusavano per sola ESISTENZA: correggere un `.c`
  # del motore e rilanciare lasciava l'oggetto VECCHIO e `ar` non rimpiazza una voce gia'
  # inserita — il fix sembrava non avere effetto (misurato: `gmb_speed_query.c` corretto, la
  # query continuava a comportarsi come prima). Il resto del runtime aveva gia' questa
  # regola dal 2026-12-06; qui mancava. Impronta del CONTENUTO su sorgenti+header: un header
  # toccato invalida anche i `.c` non modificati.
  local dbstamp nskip=0 _f _bn _o
  dbstamp="$( { find "$DBSRC/src" "$DBSRC/include" -type f \( -name '*.c' -o -name '*.h' \) -print; } |
              LC_ALL=C sort | xargs shasum -a 1 2>/dev/null | shasum | cut -c1-16)"
  if [ ! -f "$DBOBJ/.src.status" ] || [ "$(cat "$DBOBJ/.src.status")" != "$dbstamp" ]; then
    rm -f "$DBOBJ"/*.o
    echo "[3b/5] motore DB: sorgenti/header cambiati (o primo giro), oggetti ricompilati da zero"
  fi
  while IFS= read -r _f; do
    printf '%s' "$_f" | grep -qE "$DB_EXCL" && { nskip=$((nskip+1)); continue; }
    _bn="$(printf '%s' "${_f#"$DBSRC/src/"}" | tr '/' '_')"; _o="$DBOBJ/${_bn%.c}.o"
    if [ -f "$_o" ] && [ ! "$_o" -nt "$_f" ]; then rm -f "$_o"; fi
    [ -f "$_o" ] && continue
    "$ZIG" cc "${WASM_CC[@]}" ${TP_CFLAGS[@]+"${TP_CFLAGS[@]}"} "${dbinc[@]}" -c "$_f" -o "$_o" 2> "$WD/db/err.txt" \
      || { echo "[3b/5] DB COMPILE FALLITO: ${_f#"$ROOT/"}" >&2; grep -m3 'error:' "$WD/db/err.txt" >&2; exit 3; }
  done < <(find "$DBSRC/src" -name '*.c' | sort)
  DBLIB="$WD/db/libgmb_db_wasm.a"
  rm -f "$DBLIB"
  "$ZIG" ar rcs "$DBLIB" "$DBOBJ"/*.o
  printf '%s\n' "$dbstamp" > "$DBOBJ/.src.status"
  echo "[3b/5] motore DB wasm: $(find "$DBOBJ" -name '*.o' | wc -l | tr -d ' ') oggetti ($nskip sorgenti fuori perimetro), $(basename "$DBLIB")"
}
if grep -q 'gmb_db_' "$WD/$BASE.c" 2>/dev/null; then
  build_dblib
fi

# Famiglie da archiviare = base storica UNIONE famiglie realmente aperte dal C emesso (`FAM`).
# La base resta perché alcuni simboli si risolvono fra lib imparentate; `FAM` è indispensabile
# perché il programma può aprire famiglie fuori dalla lista (es. `opt/mt41_brent`: gmbopt, gmbor,
# gmbaviation, gmbconic, gmbgametheory, gmblagrangian, gmblocalsearch, gmbmathprog, gmbscheduling).
# Prima il link falliva con «undefined symbol: ofx_…__nat» proprio per la lista a mano.
ALL_LIBS="$LIBS"
for _l in $FAM; do
  case " $ALL_LIBS " in *" $_l "*) ;; *) ALL_LIBS="$ALL_LIBS $_l" ;; esac
done
# Adattatori FFI che NON stanno nel runtime e NON hanno dipendenze terze (F8b).
# `gmb_brains_ffi.c` è l'adattatore di `LIB "gmb_bsp"` per il namespace BRAINS, separato da
# `gmb_cua_ffi.c` (che trascina CUA/compress/grep, fuori perimetro wasm). Compilarlo qui dà
# al profilo wasm gli `ofx_brains_*` dallo STESSO sorgente del target `gmb_bsp`: nessuna
# seconda implementazione, nessuna lista di simboli a mano.
# `gmb_archive_ffi.c` è lo stesso per ARCHIVE (ZIP/UNZIP): dipende solo da `gmb_compress.c`.
WASM_ADAPTERS=(GMBasic/native/gmb_vm_c/gmb_brains_ffi.c)
# ARCHIVE però chiama `gmb_zip_files_semicolon`/`gmb_unzip_files` di `gmb_compress.c`, che
# entra nel profilo solo insieme alle terze parti wasm (`TP_HAS_COMPRESSION`). Senza la cache,
# compilare l'adattatore sarebbe un `undefined symbol` su OGNI campione: si compila quando il
# modulo c'è davvero.
[ "$TP_HAS_COMPRESSION" = 1 ] && WASM_ADAPTERS+=(GMBasic/native/gmb_vm_c/gmb_archive_ffi.c)
# Closure LLM (MODEL COMPILER): `LLM MODEL CONVERT` è un builtin inline, quindi i suoi
# oggetti fanno parte del profilo. Entrano nell'archivio unico del link (un solo `ar`:
# gli oggetti LLM chiamano la runtime e viceversa, e due archivi in cascata non si
# risolverebbero senza un gruppo). La lista entra nell'impronta del nome, così aggiungere
# o togliere un oggetto LLM invalida l'archivio costruito prima.
LLMOBJS=()
for _lo in "$WD/rt/llm"/*.o; do [ -f "$_lo" ] && LLMOBJS+=("$_lo"); done
# VALUTATORE a runtime (compilatore C + VM/C): stesse ragioni degli oggetti LLM — un solo
# archivio, così le due direzioni (runtime→eval per `gmb_eval_run_env`, eval→runtime per
# tutto il resto) si risolvono senza dipendere dall'ordine. Il `cksum` dell'archivio entra
# nella chiave `MERGE`: un valutatore ricompilato deve produrre un archivio nuovo.
EVALOBJS=()
for _eo in "$WD/rt/eval/obj"/*.o; do [ -f "$_eo" ] && EVALOBJS+=("$_eo"); done
EVALSIG="$(cksum "$WD/rt/eval/libgmb_eval_wasm.a" 2>/dev/null)"
# `$UI_MODE` entra nell'impronta: `wasm_probe.sh` ricompila SOLO i cinque oggetti UI fra i due
# profili, quindi senza la modalita' nella chiave un cambio `headless`→`canvas` nello stesso
# WD riuserebbe l'archivio costruito per l'altro profilo (`[canvas] frames=0`, nessun
# import `gmbui`): un verde/rosso vacuo. Misurato il 2026-12-06.
# La chiave porta anche il `cksum` dell'ARCHIVIO runtime: gli oggetti si riusano per
# esistenza (`[ -f "$o" ] && continue`), quindi fra due giri lo stesso insieme di file puo'
# avere contenuto diverso (cambio modalita', sorgente modificata) e un archivio `merge` con
# la stessa chiave ma oggetti vecchi e' invisibile (`duplicate symbol`, o peggio un esito
# vacuo). Il `cksum` di un archivio e' ~50 ms: si paga volentieri.
RTSIG="$(cksum "$WD/rt/libgmb_runtime_wasm.a" 2>/dev/null)"
# Impronta dei SORGENTI delle lib/pacchetti chiesti. La chiave dell'archivio portava solo i
# NOMI delle lib: cambiare un `.c` non la invalidava e si riusava un oggetto VECCHIO.
# Misurato il 2026-12-10 (modifica a `packages/crypto/src/crypto_core.c` seguita da
# "[4/5] archivio gia' presente (riuso)"). Nome+dimensione+mtime: `cksum` del listato.
# Cartella della versione PIU' ALTA di un pacchetto (`packages/<nome>/<versione>/`).
# Una versione comincia con una CIFRA (`0.1.0`, `1.5.6`): `latest/` NON e' una versione.
# Misurato il 2026-12-10: `packages/crypto/latest/` (cartella VUOTA, residuo di un giro di
# packaging) vinceva `sort -V` su `0.1.0`, `find "$d/src"` trovava ZERO sorgenti e la lib
# spariva in silenzio dal profilo wasm -> `undefined symbol: ofx_crypto_*` sul link.
pkg_ver_dir() {
  ls -d "$ROOT/packages/$1"/[0-9]*/ 2>/dev/null | sort -V | tail -1 | sed 's:/$::'
}
LIBSIG=""
for _l in $ALL_LIBS; do
  _d="$ROOT/shared/libs/$_l"
  if [ ! -d "$_d" ]; then
    _d="$(pkg_ver_dir "$_l")"
  fi
  [ -d "$_d" ] || continue
  LIBSIG="$LIBSIG$( { printf '%s\n' "$_d"; find "$_d/src" -name '*.c' -exec ls -l {} + 2>/dev/null; } | cksum | cut -d' ' -f1)"
done
MERGE="$WD/merge.$( { printf '%s\n' "$ALL_LIBS" "$LIBSIG" "objscheme=2"; printf '%s\n' "$UI_MODE" "$RTSIG" "$EVALSIG"; printf '%s\n' "$TP_NOW" ${TP_LIB[@]+"${TP_LIB[@]}"}; for _a in ${WASM_ADAPTERS[@]+"${WASM_ADAPTERS[@]}"}; do [ -f "$ROOT/$_a" ] && cat "$ROOT/$_a"; done; for _s in ${CASE_FFI_SRCS[@]+"${CASE_FFI_SRCS[@]}"}; do [ -f "$_s" ] && cat "$_s"; done; printf '%s\n' ${LLMOBJS[@]+"${LLMOBJS[@]}"}; printf '%s\n' ${EVALOBJS[@]+"${EVALOBJS[@]}"}; } | cksum | cut -d' ' -f1).a"
if [ ! -f "$MERGE" ]; then
  LIBSDIR="$ROOT/shared/libs"; objs=()
  for lib in $ALL_LIBS; do
    d="$LIBSDIR/$lib"
    # F8: se non e' una delle nostre lib in `shared/libs`, prova il PACCHETTO
    # (`packages/<nome>/<versione>/`, la versione piu' alta): stesso contratto src/+include/.
    if [ ! -d "$d" ] && [ -d "$ROOT/packages/$lib" ]; then
      d="$(pkg_ver_dir "$lib")"
    fi
    [ -d "$d" ] || continue
    # Gli oggetti delle nostre lib stanno sotto la LORO IMPRONTA (`$LIBSIG`): il riuso era
    # per sola ESISTENZA (`[ ! -f "$o" ]`) e un `.c` modificato conviveva col `.o` vecchio —
    # l'archivio si ricostruiva (la chiave `MERGE` ha `LIBSIG`) ma dai sorgenti di PRIMA.
    # Misurato il 2026-12-10: fix a `shared/libs/stats/src/ofx_ts3.c` e il MiniTest
    # `analysis/arima_hw` continuava a stampare il risultato vecchio. Con l'impronta nel
    # percorso cambia anche un HEADER: tutti gli oggetti di quella impronta si ricompilano.
    _objdir="$WD/ffi/${LIBSIG:-nolibs}/$lib"
    mkdir -p "$_objdir"
    _srcn=0; _built=0
    # F8: le nostre lib e i pacchetti FFI si compilano con gli header delle terze parti
    # wasm (`TP_INC`) e i loro `-D`, come sul nativo (dove `gmb_lib.sh` aggiunge la cache
    # del RID). Senza, un `__has_include(<brotli/encode.h>)` dentro `packages/compression`
    # era FALSO e `BROTLI`/`BZIP2` restituivano NULL: il MiniTest stampava una riga vuota.
    inc=(-I "$d/include" -I "$d/src" ${TP_INC[@]+"${TP_INC[@]}"}); srcs=()
    # `src/**/*.c` (ricorsivo), come il build nativo: `src/*.c` da solo perde le sottocartelle
    while IFS= read -r cf; do srcs+=("$cf"); done < <(find "$d/src" -name '*.c' 2>/dev/null | sort)
    if [ -f "$d/shared-src.txt" ]; then
      while IFS= read -r sd; do
        case "$sd" in ''|\#*) continue ;; esac
        case "$sd" in
          */*.c) srcs+=("$LIBSDIR/$sd"); inc+=(-I "$LIBSDIR/${sd%%/*}/include" -I "$LIBSDIR/${sd%%/*}/src") ;;
          *)     srcs+=("$LIBSDIR/$sd"/src/*.c); inc+=(-I "$LIBSDIR/$sd/include" -I "$LIBSDIR/$sd/src") ;;
        esac
      done < "$d/shared-src.txt"
    fi
    # `${srcs[@]+...}`: con bash 3.2 (quello di macOS) e `set -u`, un array VUOTO
    # fa esplodere l'espansione. Succede per le lib che non hanno `src/*.c` (es.
    # header-only) e bloccava il link di interi programmi con un errore inutile.
    for f in ${srcs[@]+"${srcs[@]}"}; do
      [ -f "$f" ] || continue
      _srcn=$((_srcn + 1))
      # RICORSIVO come il build nativo (tools/sh/gmb_lib.sh: `find src -name *.c`): le
      # sottocartelle (es. math/src/amos, le Bessel speciali zbesy/zbesk) sono PARTE della lib
      o="$_objdir/$(basename "$f" .c).o"
      if [ ! -f "$o" ]; then
        # Il diagnostico NON si butta (prima era `2>/dev/null`): un pacchetto che non
        # compila perche' manca una terza parte wasm (misurato: `packages/crypto` ->
        # OpenSSL non e' fra le terze parti cross-compilate) spariva IN SILENZIO e il
        # programma moriva dopo con una parete di `undefined symbol`, senza dire il perche'.
        if ! _err="$("$ZIG" cc "${WASM_CC[@]}" "${inc[@]}" -c "$f" -o "$o" 2>&1)"; then
          printf '%s\n' "$_err" >&2
          echo "LIB NON COMPILABILE: $lib — $f: $(printf '%s\n' "$_err" | grep -m1 'error:')"
          exit 1
        fi
      fi
      if [ -f "$o" ]; then objs+=("$o"); _built=$((_built + 1)); fi
    done
    # Una lib CHIESTA dal programma (sta in ALL_LIBS, viene dalle `LIB` delle DECLARE) che
    # non produce NESSUN oggetto non e' "niente da fare": o le sorgenti non ci sono, o non
    # compilano. In entrambi i casi il link finirebbe in `undefined symbol`: lo si dice qui,
    # dove la causa e' ancora visibile.
    if [ "$_srcn" -gt 0 ] && [ "$_built" -eq 0 ]; then
      echo "LIB NON COMPILABILE: $lib — nessun oggetto prodotto da $_srcn sorgenti"
      exit 1
    fi
  done
  # Adattatori (sempre ricompilati: sono pochi file e una modifica deve contare subito,
  # l'oggetto condiviso per nome resterebbe stantio).
  for _a in ${WASM_ADAPTERS[@]+"${WASM_ADAPTERS[@]}"}; do
    [ -f "$ROOT/$_a" ] || continue
    mkdir -p "$WD/ffi/adapters"
    _o="$WD/ffi/adapters/$(basename "$_a" .c).o"
    "$ZIG" cc "${WASM_CC[@]}" -I "$ROOT/GMBasic/native/gmb_runtime_c/include" \
      -I "$ROOT/GMBasic/native/gmb_runtime_c/src" -I "$ROOT/GMBasic/native/gmb_vm_c" \
      -c "$ROOT/$_a" -o "$_o" 2>/dev/null
    [ -f "$_o" ] && objs+=("$_o")
  done
  # Sorgenti FFI di test (sibling del MiniTest / sample `vec_module`): stessi flag del profilo,
  # include la loro cartella (header locali) e quella del sample canonico.
  for _s in ${CASE_FFI_SRCS[@]+"${CASE_FFI_SRCS[@]}"}; do
    [ -f "$_s" ] || continue
    mkdir -p "$WD/ffi/case"
    _o="$WD/ffi/case/$(basename "$_s" .c).o"
    "$ZIG" cc "${WASM_CC[@]}" -I "$(dirname "$_s")" -I "$ROOT/shared/samples/FFI/NativeVec" \
      -I "$ROOT/GMBasic/native/gmb_runtime_c/include" -I "$ROOT/GMBasic/native/gmb_runtime_c/src" \
      ${TP_INC[@]+"${TP_INC[@]}"} -c "$_s" -o "$_o" 2>/dev/null
    [ -f "$_o" ] && objs+=("$_o")
  done
  # OGGETTI OMONIMI FRA LIB DIVERSE: l'archivio e' unico e i membri si chiamano come il file
  # sorgente. Il linker prende il PRIMO membro che definisce il simbolo cercato, quindi se due
  # lib hanno `gor_pack.c` (or e aviation) e le copie DIVERGONO, una fixa l'altra no e l'esito
  # dipende dall'ordine dei membri: misurato il 2026-12-10 — `shared/libs/aviation/src/gor_pack.c`
  # era la copia vecchia (ricostruzione 5+2) e `orffi/pack_assign2` stampava `ss= 1 :7` sul wasm
  # contro 9 sul nativo. Non e' un errore (le copie per-lib servono alle dylib autonome, e alcune
  # divergono per ragioni storiche) ma va DETTO, una volta per impronta: un `lib*.c` fixato in una
  # sola copia produce un verde/rosso invisibile.
  _dup="$(for _o in ${objs[@]+"${objs[@]}"}; do printf '%s %s\n' "$(basename "$_o")" "$_o"; done \
          | sort | awk '{n[$1]++; p[$1] = p[$1] " " $2} END { for (k in n) if (n[k] > 1) print k p[k] }')"
  if [ -n "$_dup" ]; then
    _bad=""
    while read -r _bn _paths; do
      [ -n "$_bn" ] || continue
      _h="$(for _p in $_paths; do shasum -a 256 "$_p" | cut -d' ' -f1; done | sort -u | wc -l | tr -d ' ')"
      [ "$_h" -gt 1 ] && _bad="$_bad $_bn"
    done <<EOF
$_dup
EOF
    [ -n "$_bad" ] && echo "      ATTENZIONE: oggetti omonimi con contenuto DIVERSO (shadowing nell'archivio):$_bad" >&2
  fi
  rm -f "$MERGE"
  "$ZIG" ar rcs "$MERGE" "$WD/rt/obj/"*.o ${LLMOBJS[@]+"${LLMOBJS[@]}"} \
    ${EVALOBJS[@]+"${EVALOBJS[@]}"} "${objs[@]}"
  echo "[4/5] archivio runtime+FFI: ${#objs[@]} oggetti nostre lib (+ runtime), $(basename "$MERGE")"
else
  echo "[4/5] archivio gia' presente (riuso): $(basename "$MERGE")"
fi

# ── 4) link + esecuzione + confronto ─────────────────────────────────────────────────────────
INC=(-I "$ROOT/shared/include" -I "$ROOT/GMBasic/native/gmb_runtime_c/include"
     -I "$ROOT/GMBasic/native/gmb_runtime_c/src" -I "$ROOT/shared/libs/graphics/include"
     -I "$ROOT/shared/libs/math/include" -I "$ROOT/shared/libs/compute/include"
     -I "$ROOT/GMBasic/native/gmb_chart/include" -I "$ROOT/GMBasic/native/gmb_compiler_c/include"
     -I "$ROOT/GMBasic/native/gmb_agent_runtime" -I "$ROOT/GMBasic/native/gmb_db_c/include"
     -I "$ROOT/GMBasic/native/gmb_torch/include" -I "$ROOT/GMBasic/native/gmb_doc_c/include"
     -I "$ROOT/GMBasic/gmbllm/include")
INC+=(${TP_INC[@]+"${TP_INC[@]}"})
# F2 nel repo: nessuna maschera `ucontext.h`. La gamba wasm prende il ramo
# `__wasm32__` di `gmb_c99gpm.h` (gmb_ctx_wasm.h), quindi se un `<ucontext.h>`
# ricomparisse sul percorso wasm la compilazione DEVE fallire, non essere nascosta.
for d in "$ROOT"/shared/libs/*/include "$ROOT"/shared/libs/*/src; do [ -d "$d" ] && INC+=(-I "$d"); done
LL="${LLMENV:-$ROOT/../LLMEnv}"
[ -d "$LL" ] && INC+=(-I "$LL/LLMCodec/include" -I "$LL/LLMEngine/include" -I "$LL/LLMEngine/plugin")

# ── LINK (con il motore DB in GRUPPO quando c'è) ───────────────────────────────────────────
# `wasm-ld` (come ogni linker statico) estrae un membro d'archivio solo se in QUEL momento esiste
# un simbolo non risolto che lo nomina, e le due direzioni esistono entrambe: il motore DB chiama
# il runtime (`gmb_eval_filter_env`) e il VALUTATORE (dentro `$MERGE`) chiama il motore DB
# (`ev_gmb_syscall_db.o` → `gmb_db_isam_open_schema`, …). In sequenza una delle due resta
# scoperta — misurato il 2026-12-10 su `ai/replay_auto`. `--start-group` fa rileggere gli
# archivi finché non nascono più risoluzioni, in QUALUNQUE ordine (a zig va come `-Wl,`).
link_prog() {
  if [ -n "$DBLIB" ]; then
    "$ZIG" cc "${WASM_CC[@]}" "${INC[@]}" "$WD/$BASE.c" "$WD/ffimap.c" "$WD/stubs.c" \
      -Wl,--start-group "$DBLIB" "$MERGE" -Wl,--end-group \
      ${TP_LIB[@]+"${TP_LIB[@]}"} -o "$WD/prog.wasm"
  else
    "$ZIG" cc "${WASM_CC[@]}" "${INC[@]}" "$WD/$BASE.c" "$WD/ffimap.c" "$WD/stubs.c" \
      "$MERGE" ${TP_LIB[@]+"${TP_LIB[@]}"} -o "$WD/prog.wasm"
  fi
}
if ! link_prog 2> "$WD/link.err"; then
  # RETRY: (a) il valutatore (VM/C) referenzia il motore DB anche quando il PROGRAMMA non lo usa
  # (la VM lo può eseguire a runtime: `AI REPLAY` riesegue istruzioni registrate); (b) `gmb_fetch`
  # usa `flock`, che su wasm è definito SOLO dal compat del motore DB
  # (`gmb_db_c/src/common/gmb_db_port_wasm.c`: una sola definizione, per non avere
  # `duplicate symbol`). Il C emesso non dice nessuna delle due cose, lo dice il link: si
  # costruisce l'archivio DB e si riprova UNA volta.
  if [ -z "$DBLIB" ] && grep -qE 'ev_gmb_syscall_db\.o.*undefined symbol|undefined symbol: flock' "$WD/link.err"; then
    echo "[4/5] il valutatore referenzia il motore DB: linko l'archivio DB (retry)"
    build_dblib
    link_prog 2> "$WD/link.err" || {
      echo "LINK FALLITO:" >&2; grep -m5 -E "error" "$WD/link.err" >&2; exit 4; }
  else
    echo "LINK FALLITO:" >&2; grep -m5 -E "error" "$WD/link.err" >&2; exit 4
  fi
fi
# `wasm-ld` NON fallisce sui mismatch di firma: crea uno stub che trap a runtime. Qui il link
# diventa fail-loud SOLO per i mismatch che riguardano la nostra tabella (`ffimap.c`): quelli
# sono il difetto che il generatore deve escludere. I mismatch FRA DUE OGGETTI delle nostre lib
# (es. `long *` in gm_signal.c contro `gmb_int_t*` in gmi_math.c) sono un difetto delle lib,
# non della tabella: si elencano esplicitamente e non si confondono con un errore del thunk.
NMIS=$(grep -c "function signature mismatch" "$WD/link.err" || true)
if [ "$NMIS" -gt 0 ]; then
  if grep -A2 "function signature mismatch" "$WD/link.err" | grep -q "ffimap\.o"; then
    echo "FIRMA INCONGRUENTE (tabella FFI):" >&2
    grep -A2 "function signature mismatch" "$WD/link.err" | head -12 >&2
    exit 5
  fi
  echo "ATTENZIONE: $NMIS mismatch di firma INTERNI alle lib (fuori dalla tabella FFI):"
  grep "function signature mismatch" "$WD/link.err" | sed 's/.*mismatch: */  - /' | head -10
fi

# Esecuzione: UNA implementazione (`tools/sh/wasm_run.mjs`), condivisa con
# `gmb_c99native_run.sh --rid wasm32-wasi`. Il codice d'uscita del programma si conserva
# separato dall'output: la modalità `--no-oracle` deve propagarlo (`proc_exit`).
# ── F7: GPM su wasm via Asyncify (binaryen) ───────────────────────────────────────────────
# Il pass instrumenta l'intero call graph: si applica SOLO ai moduli che IMPORTANO il
# protocollo (`asyncify.*`). Il criterio è il modulo LINKATO, non una riga del C emesso:
# anche un programma senza `gmb_gpm_start` (es. `AWAIT`/`gmb_yield`) tira dentro
# `gmb_ctx_wasm.o` e quindi gli import vanno risolti dal pass. Fuori da quei casi è costo
# puro in dimensione e tempo.
if grep -aq 'start_unwind' "$WD/prog.wasm" 2>/dev/null; then
  WASMOPT="$(bash "$ROOT/tools/sh/binaryen.sh" --print-wasm-opt)" || {
    echo "wasm-opt (binaryen) non trovato: tools/sh/binaryen.sh fetch" >&2; exit 6; }
  # FEATURE di wasm-opt: i moduli con GPM usano `memory.copy`/`memory.fill` (bulk-memory),
  # emessi dalla libc/runtime compilati per `wasm32-wasi`, e il modulo linkato NON porta una
  # sezione `target_features` da cui dedurli (misurato: `wasm-dis … --all-features` non mostra
  # alcun `(feature …)`). Senza `--enable-…` wasm-opt rifiuta il modulo con «STRIP-DWARF
  # FALLITO»: la diagnosi del 2026-12-08 di quei 10 DIFF era sbagliata (non era DWARF).
  # Ricetta misurata: `--strip-dwarf` + `--enable-bulk-memory` = rc 0. Gli altri feature
  # (SIMD, reference-types, …) restano OFF: il default di wasm-opt non li accetta, e se un
  # giorno servissero il messaggio d'errore vero va letto, non silenziato con --all-features.
  FEAT_ARGS=(--enable-bulk-memory)
  # `i64.trunc_sat_*` / `i32.trunc_sat_*` (nontrapping-float-to-int): emissione di default di
  # clang per `wasm32` quando una conversione `double` -> intero satura (misurato su
  # `sleep_async_park_single_worker`: il modulo usa `i64.trunc_sat_f64_s`). Se il feature e'
  # usato e wasm-opt non lo sa, il pass si ferma; se il feature NON e' usato, l'opzione in piu'
  # e' innocua (wasm-opt 123 la accetta sempre).
  FEAT_ARGS+=(--enable-nontrapping-float-to-int)
  SZ_PRIMA=$(wc -c < "$WD/prog.wasm" | tr -d ' ')
  # `--strip-dwarf`: il pass Asyncify non ha bisogno del debug e il modulo da strumentare e'
  # piu' piccolo. (NON e' la causa di un errore di validazione: quella del 2026-12-08 era
  # mancanza di feature, vedi sopra.)
  if ! "$WASMOPT" "$WD/prog.wasm" -o "$WD/prog.nodebug.wasm" --strip-dwarf \
       ${FEAT_ARGS[@]+"${FEAT_ARGS[@]}"} 2> "$WD/stripdwarf.err"; then
    echo "STRIP-DWARF FALLITO:" >&2; head -20 "$WD/stripdwarf.err" >&2; exit 6
  fi
  if ! "$WASMOPT" "$WD/prog.nodebug.wasm" -o "$WD/prog.asyncify.wasm" --asyncify \
       ${FEAT_ARGS[@]+"${FEAT_ARGS[@]}"} 2> "$WD/asyncify.err"; then
    echo "ASYNCIFY FALLITO:" >&2; head -20 "$WD/asyncify.err" >&2; exit 6
  fi
  mv "$WD/prog.asyncify.wasm" "$WD/prog.wasm"
  rm -f "$WD/prog.nodebug.wasm"
  # ── TETTO DI 50.000 LOCALI PER FUNZIONE (V8/Node) ───────────────────────────────────────
  # Asyncify assegna un locale NUOVO per ogni (call site × locale vivo). Su una funzione
  # enorme questo esplode: misurato su `vm_run` (9.300 righe) 131 locali → 50.482, oltre il
  # tetto, e Node rifiuta il modulo con `local count too large` — che NON è un errore di
  # validazione wasm (il modulo non strumentato compila). La causa si cura a monte
  # (`gmb_vm_core.c` compilato `-Oz` in `wasm_probe.sh eval-lib`), ma il tetto dipende dal
  # PROGRAMMA linkato, non da una regola fissa: questa guardia è la rete che trasforma un
  # futuro `<CompileError>` opaco in una riga di log, e che ripara da sola col rimedio
  # documentato da binaryen («remember to optimize while running Asyncify»).
  # `--coalesce-locals` fonde i locali con vite disgiunte (è esattamente il caso: i salvataggi
  # di call site diversi non si sovrappongono). Costa ~4 min su un modulo da 20 MB, quindi si
  # esegue SOLO se serve; riconoscere la condizione costa ~0,5 s perché wasm-opt la segnala
  # già in LETTURA («Some VMs may not accept this binary because it has a large number of
  # locals in function N»). Si controlla solo per i moduli che linkano il valutatore
  # (`gmb_eval_*`): è l'unico closure che porta una funzione enorme.
  if grep -aq 'gmb_eval_abi' "$WD/prog.wasm" 2>/dev/null; then
    if "$WASMOPT" "$WD/prog.wasm" -o /dev/null ${FEAT_ARGS[@]+"${FEAT_ARGS[@]}"} \
         2> "$WD/localchk.err" && grep -q 'large number of locals' "$WD/localchk.err"; then
      _t0=$(date +%s)
      if ! "$WASMOPT" "$WD/prog.wasm" -o "$WD/prog.coal.wasm" --coalesce-locals \
           ${FEAT_ARGS[@]+"${FEAT_ARGS[@]}"} 2> "$WD/coal.err"; then
        echo "COALESCE-LOCALS FALLITO:" >&2; head -20 "$WD/coal.err" >&2; exit 6
      fi
      mv "$WD/prog.coal.wasm" "$WD/prog.wasm"
      echo "[4b/5] locali oltre il tetto V8: --coalesce-locals applicato ($(( $(date +%s) - _t0 )) s)"
    fi
  fi
  SZ_DOPO=$(wc -c < "$WD/prog.wasm" | tr -d ' ')
  echo "[4b/5] Asyncify applicato (GPM): modulo ${SZ_PRIMA} -> ${SZ_DOPO} byte"
fi
PRE_ARGS=()
for _p in ${PREOPENS[@]+"${PREOPENS[@]}"}; do PRE_ARGS+=(--preopen "$_p"); done
# STDOUT e STDERR separati: l'`EXPECT` e' l'OUTPUT DEL PROGRAMMA (stdout), non i
# DIAGNOSTICI del runtime. Sul nativo la gamba scrive i suoi avvisi sul terminale senza
# entrare nel confronto; qui `[ui] build testuale: API UI no-op` (present senza finestra)
# e' un avviso legittimo del profilo headless e non deve trasformare un test corretto in
# DIVERSO. `RAW` resta la somma dei due flussi: serve ai riconoscimenti fail-loud sotto,
# che cercano il testo d'errore del runtime (stderr).
# F12 passo B: in modalita' `canvas` il present del browser non esiste fuori dal browser, e
# `wasm_run.mjs` fornisce un `gmbui` FINTO che conta i frame e (con `--canvas-log`) stampa una
# riga su STDERR (`[canvas] present WxH sum=…`). Su stdout non cambia nulla: l'oracolo resta
# l'output del programma.
# F12 passo D: lo stesso per l'audio — `--audio-log` stampa `[audio] tot blocks=… frames=…
# peak=…` su STDERR (fuori dal browser non c'è device, ma i campioni ci sono e si contano).
UI_ARGS=()
[ "$UI_MODE" = canvas ] && UI_ARGS=(--canvas-log --audio-log)
# TIME LIMIT (2026-12-09). `wasi.start()` è sincrono: un programma appeso blocca Node e
# nessun timer JS scatterebbe. Il limite è del PROCESSO figlio (`timeout`, coreutils; su
# macOS senza coreutils si usa `gtimeout` se presente, altrimenti nessun limite ma lo si
# dichiara). Il codice 124 è riconosciuto da `wasm_probe.sh run` come classe `SLOW`.
# Limite FISSO: nessuna variabile d'ambiente per governare il comportamento (AGENTS).
WASM_TIME_LIMIT=120
TO_CMD=()
if command -v timeout >/dev/null 2>&1; then TO_CMD=(timeout "$WASM_TIME_LIMIT")
elif command -v gtimeout >/dev/null 2>&1; then TO_CMD=(gtimeout "$WASM_TIME_LIMIT"); fi
${TO_CMD[@]+"${TO_CMD[@]}"} node "$ROOT/tools/sh/wasm_run.mjs" ${UI_ARGS[@]+"${UI_ARGS[@]}"} ${PRE_ARGS[@]+"${PRE_ARGS[@]}"} "$WD/prog.wasm" ${PROG_ARGS[@]+"${PROG_ARGS[@]}"} > "$WD/prog.stdout" 2> "$WD/prog.stderr"
RC=$?
if [ "$RC" -eq 124 ] && [ ${#TO_CMD[@]} -gt 0 ]; then
  echo "[TIME LIMIT ${WASM_TIME_LIMIT}s] il programma non è terminato" >> "$WD/prog.stderr"
fi
RAW="$(cat "$WD/prog.stdout" "$WD/prog.stderr")"
GOT=$(grep -v "Warning\|trace-warn" "$WD/prog.stdout" \
      | awk '{ gsub(/^[ \t]+|[ \t]+$/, "", $0); if (length($0)) { if (n++) printf "|"; printf "%s", $0 } }')
if [ "$ORACLE" = 0 ]; then
  # RUN: l'output del programma così com'è (stdout + diagnostici, senza i warning di Node).
  { cat "$WD/prog.stdout" "$WD/prog.stderr"; } | grep -v "Warning\|trace-warn"
  exit "$RC"
fi
# F7: la GPM gira su wasm (Asyncify). Restano fail-loud con il codice d'uscita dedicato (69)
# i casi che Asyncify NON sa riavvolgere — la commutazione di contesto task→task (generatori)
# e l'esaurimento del buffer Asyncify: esito DICHIARATO, non un diff.
if [ "$RC" = "69" ] && printf '%s\n' "$RAW" | grep -q "^\[GMBASIC\] wasm32-wasi:"; then
  echo "[5/5] NON SUPPORTATO (atteso): task→task/generatori o memoria Asyncify — fail-loud (F7)"
  printf '%s\n' "$RAW" | grep -v "Warning\|trace-warn"
  exit 0
fi
# F4b: gli errori GESTITI (ON ERROR / TRY-CATCH / RESUME NEXT) vengono presi in carico dal
# polling dell'errore e l'output si confronta con l'EXPECT come le altre gambe. Questa riga
# riguarda invece un errore NON GESTITO (nessun handler attivo): il profilo si ferma col
# CODICE dell'errore.
# 2026-12-10: NON è un "NON SUPPORTATO (atteso)". Un errore non gestito significa che il
# programma NON ha prodotto l'output che l'oracolo si aspetta: sul nativo lo stesso errore
# farebbe fallire il test, quindi qui è un DIFF (esito DICHIARATO come errore, non come
# "feature assente"). Prima ogni errore non gestito finiva in UNSUP e spariva dal conto dei
# difetti: misurato con `speed/select`, che senza valutatore stampava 0 righe in silenzio
# (DIFF) e dopo il fail-loud sarebbe diventato "atteso" — cioè il difetto sarebbe stato
# nascosto proprio dal fix che lo rende visibile.
if printf '%s' "$RAW" | grep -q "wasm32: ON ERROR/TRY-CATCH non disponibile in questo profilo"; then
  _err=$(printf '%s\n' "$RAW" | sed -n 's/.*ERROR \([0-9][0-9]*\):.*/\1/p' | head -1)
  [ -n "$_err" ] || _err=$(printf '%s\n' "$RAW" | sed -n 's/.*RESUME NEXT.*ERROR \([0-9][0-9]*\).*/\1/p' | head -1)
  echo "[5/5] ERRORE BASIC NON GESTITO: il programma si è fermato (codice ${_err:-$RC})"
  printf '%s\n' "$RAW" | grep -v "Warning\|trace-warn"
  exit 2
fi
# TIME LIMIT (2026-12-09): il processo è stato ucciso da `timeout` (codice 124). Esito
# DICHIARATO, non un diff e non un verde: un programma che non termina su wasm32-wasi.
if [ "$RC" = "124" ] && printf '%s\n' "$RAW" | grep -q "^\[TIME LIMIT"; then
  echo "[5/5] TIME LIMIT (${WASM_TIME_LIMIT}s): il programma non è terminato"
  printf '%s\n' "$RAW" | grep -v "Warning\|trace-warn" | tail -5
  exit 0
fi
# L'EXPECT si normalizza come l'oracolo ufficiale (`tools/sh/test_minitests_c99native`,
# riga ~989: `sed -e 's/[[:space:]]*$//'`). Senza, un EXPECT che finisce con uno spazio
# (`flowffi/flow_core`: `circ= 1 `) non poteva MAI combaciare con l'output, che invece è
# trimmato riga per riga: due DIFF falsi (flowffi/flow_core, mathprogffi/mathprog_core).
EXP=$(sed -n "s/^[[:space:]]*' EXPECT: //p" "$FILE" | head -1 | sed -e 's/[[:space:]]*$//')
echo "[5/5] EXPECT:   [$EXP]"
echo "      OTTENUTO: [$GOT]"
# SENZA ORACOLO: la gamba nativa ufficiale NON confronta (`if [ -n "$EXPECT" ] && ...` in
# `tools/sh/test_minitests_c99native`): il MiniTest dichiara solo l'exit code. Qui si fa lo
# stesso, ma l'uscita deve comunque essere 0 — il vecchio confronto "vuoto vs output"
# produceva DIFF falsi (misurato: `console/cprint_parity`, che non ha `EXPECT`).
if [ -z "$EXP" ]; then
  if [ "$RC" = 0 ]; then echo "=> PARI (MiniTest senza oracolo: vale l'exit code, come la gamba nativa)"; exit 0; fi
  echo "=> DIVERSO (MiniTest senza oracolo e uscita $RC)"; exit 1
fi
if [ "$GOT" = "$EXP" ]; then echo "=> PARI"; exit 0; fi
echo "=> DIVERSO"; exit 1
