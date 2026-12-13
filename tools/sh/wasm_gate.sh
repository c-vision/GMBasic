#!/usr/bin/env bash
# tools/sh/wasm_gate.sh — GATE ANTI-REGRESSIONE della gamba wasm32-wasi (F9 del piano
# `Piani/(open) - C99Native-Wasm32-Wasi-e-Gamba-GPM.md` §6).
#
# PERCHÉ ESISTE. Fino a F8 il wasm è stato misurato con sonde: la prima regressione
# (runtime, emitter, tabella FFI, profilo) non si sarebbe vista. Questo gate rifà, con un
# comando solo, i controlli che il piano dichiara e che NON sono uno sweep:
#   dim        `check_file_size.sh --quiet`          (dimensione file + escape BASIC)
#   stub       `tools/basic/no_stub.bas`             (niente stub nel runtime)
#   token      `tools/basic/check_enum_ids.bas`      (TokenKind unica chiave di dispatch)
#   4gambe     5 sample fissi su `parity4`           (nessuna regressione nativa)
#   ab         stesso file con `cc` e `tools/sh/zcc` (A/B obbligatorio del C)
#   wasm       244 campioni fissi (`wasm_gate_samples.txt`: 243 MiniTest + 1 sample GPM)
#              su link + node:wasi + EXPECT. Dal 2026-12-05 include i 15 MiniTest di
#              COMPRESSION e `memory/memory_all` (F8): sono la prova che le terze parti
#              cross-compilate (zlib/zstd/brotli/lz4/bzip2/xz + sqlite3) e i moduli del
#              runtime che le usano (gmb_compress/gmb_bzip2/gmb_memory) restano agganciati.
#              Dal 2026-12-06 include `graph/graph_all` e `graph/brains_ffi_abi`: il primo
#              copre le 8 funzioni BRAINS + i comandi legacy, il secondo il contratto ABI
#              degli adattatori `ofx_brains_*` (e ha scoperto che su wasm `access("")`
#              ritorna 0, corretto nella guardia condivisa del motore grafo).
#              Nello stesso giorno entra `dbf/dbf_append_blank`: il motore DB (gmb_db_c)
#              si compila per wasm e si linka come archivio SUO (`[3b/5]` di
#              wasm_test_boot.sh), quindi DBF non e' piu' «linkabile, non verificato».
#              Con lui `dbf/dbf_index_expr` (INDEX ON con espressione -> path mkstemp del
#              compat WASI) e `dbf/lock_filter` (RLOCK/FLOCK, durabilita', filtro, LOOKUP:
#              il ramo `__wasm32__` «niente lock» di isam/FileHandle.c, che ha fatto entrare
#              anche il motore ISAM): 110 campioni.
#              Lo stesso giorno entra `graphics/draw_text_screen`: PRIMO campione grafico del
#              gate, e la ragione e' precisa — il profilo wasm definisce il glifo "naturale
#              del font" con le celle, e `gmb_gfx_cell_glyph` lo CHIAMA: con un glifo che
#              richiamava `gmb_gfx_draw_cell` il cerchio si chiudeva e OGNI scritta a schermo
#              acceso moriva di stack overflow (misurato: rc=1 pre-fix, rc=0 post-fix, con
#              `DRAW TEXT` come trigger pulito su tutte e quattro le gambe). 111 campioni.
#              Dal 2026-12-07 entra `audio/sound_wav_selfmade`: la fase 2 del WAV (decoder
#              PCM + mixer software) aveva un MiniTest che legge una fixture con percorso
#              relativo al repo, irraggiungibile su wasm. Questo se lo scrive da solo in
#              `/tmp` (marcatore `WASM PREOPEN: /tmp=/tmp`), quindi copre la stessa
#              superficie audio su tutte le gambe, wasm compreso. 112 campioni.
#              Dal 2026-12-08 entra `graphicsffi/gfx3d_core`: e' la prova che il muro delle
#              "librerie esterne" non e' il cross — `shared/libs/graphics` (15 sorgenti +
#              shared-src) compila per wasm32-wasi SENZA modifiche e il campione e' PARI;
#              `hdf5` resta fuori perche' e' un pacchetto esterno (dylib), non per il cross.
#              Sempre il 2026-12-08 entrano `signal/signal_all` (tutti i 18 simboli SIGNAL:
#              le firme `long`/`int64_t` di `gm_signal.c` erano la classe del trap) e
#              `timeseries/bandstop` (l'IIR con handle: il caso che trappava su wasm).
#              115 campioni.
#              Ancora il 2026-12-08 entrano `stats/anova` e `stats/ztest`: la famiglia `stats`
#              mancava del tutto, e i suoi simboli `gs_basic_*` vivono SOLO in
#              `shared/libs/stats/src/gs_basic_abi.c` (in nessun header). Era il caso che
#              faceva sembrare bloccato il generatore dei thunk (un `awk` per file su ~650
#              candidati per simbolo, ~25 min per famiglia): la correzione e' verificata ma
#              senza questi due campioni nessuna CI la difende. 117 campioni.
#              Infine il 2026-12-10 entrano i primi campioni che ESERCITANO IL VALUTATORE a
#              runtime, che ora e' linkato DENTRO il `.wasm` (`[3a/5]`, archivio
#              `libgmb_eval_wasm.a`): `speed/select` (JOIN+GROUP BY con WHERE), i tre
#              `dbf/*` con `FOR`/filtri (`dbf_bit_replace`, `dbf_append_visibility`,
#              `dbf_condition_functions`), `clipper/aeval_block` e
#              `isam/isam_filter_quotes`. Senza, una regressione del valutatore tornerebbe a
#              «zero righe senza errore» e il gate non la vedrebbe. 123 campioni.
#              Chiude la serie `ai/replay_auto` (2026-12-10): `AI REPLAY AUTO` riesegue gli
#              eventi con `gmb_eval_env(as_stmt=0)`, l'UNICO chiamante che non passa per i
#              filtri. Sul wasm l'hook del valutatore è registrato nello STESSO modulo del
#              programma (sul nativo vive nella dylib, quindi quello del programma resta NULL)
#              e l'in-task moriva con «EVAL: nessun chunk» (un programma C99 non ha bytecode):
#              ora `eval_env_hook` sceglie lo STANDALONE per CAPACITÀ (senza task o senza
#              chunk), non per piattaforma. 124 campioni.
#              Con loro entrano i due campioni che coprono le ALTRE sotto-espressioni del
#              valutatore appena abilitato: `speed/set_filter` (`SPEED SET FILTER`) e
#              `speed/index_select` (`HAVING`, `ORDER BY` con espressione, `SEEK`), perché
#              `speed/select` esercita solo il `WHERE`. 126 campioni.
#              Il 2026-12-10 entrano i 12 campioni FFI che hanno scoperto la classe «32 bit su
#              wasm32»: le 10 `orffi/*` (OPTIMIZE/gmbor) e le 2 `aviationffi/*`. Erano 4/10 e
#              5/10 divergenti per TRE difetti distinti, tutti provati: stato RNG 64-bit
#              tipizzato `unsigned long` (32 bit su wasm -> `s >> 33` è UB e clang lo azzera:
#              ACO 0.00, DE/HC/GA/PSO fermi al punto iniziale, kmeans degenere), out-param
#              `malloc` con coda mai scritta (`vc= 2 :14897` contro `2 : 1`), e due `gor_pack.o`
#              omonimi nell'archivio unito (la copia vecchia di `aviation` shadowava quella
#              fixata di `or`: `ss= 1 :7` contro `1 :9`). Dettaglio:
#              `Bugs/(solved) - Wasm-FFI-Tipi-32bit-Out-Param-Spazzatura`. 138 campioni.
#              Lo stesso giorno la causa 4 della stessa nota: `chosen()` è dimensionato `n` dal
#              contratto ma gli algoritmi ne scrivono solo `nChosen`, e la coda restava quella
#              del chiamante — UB su TUTTE le gambe, provato con una sonda nativa che sporca
#              l'heap (`chosen=2,9187201950435737471,…`) e reso visibile dal MiniTest nuovo
#              `orffi/out_tail_zero`, che pre-carica la coda a 77 e pretende 0 (SETCOVER,
#              HITTINGSET, MAXCOVERAGE, ARCROUTING). 139 campioni.
#              Sempre il 2026-12-10, causa 5 (stessa forma, non wasm-specifica) in `graph`/`flow`:
#              MAXCLIQUE `size`, BFS/DFS `cnt`, KSHORTEST righe di `pl[i]`, ASTAR `plen`,
#              VF2-ISOMORPHIC `mapping()` (nulla se non isomorfi), GOMORYHU `weight[0]` mai
#              scritto, CIRCULATION `flow()` solo se ammissibile. Fix `copy_out_i_fill` in
#              `graph_ffi.c`, `calloc` in ISOMORPHIC/GOMORYHU, zero di `flow` in CIRCULATION, con
#              il MiniTest `graphffi/out_tail_zero` (coda a 77 → 0). Insieme entrano le altre 4
#              `graphffi/`, `flowffi/flow_core` e le 3 `mathprogffi/`: queste ultime hanno fatto
#              emergere la seconda occorrenza della causa 3 — `gor_lp.c` esiste in
#              `mathprog`/`gametheory`/`or` e solo la prima aveva il fix «colonne di slack»,
#              quindi su wasm `lp_basis_slack` dava `bas 2 = 4` invece di `0`. Le tre copie sono
#              ora allineate. Totale **148 campioni** (147 MiniTest + 1 sample GPM).
#              Sempre il 2026-12-10, altre 4 famiglie FFI provate e fatte entrare:
#              `conicffi/` (4: coni esponenziali/IPM/SOCP-SDP/forma standard), `gametheoryffi/`
#              (1), `lagrangianffi/` (1), `localsearchffi/` (1) e le 2 `schedulingffi/`.
#              Queste ultime portano la **settima occorrenza** della classe «out-param riempito
#              solo in parte»: `ofx_sched_paths_time_window` copiava solo le `r` righe trovate
#              di `paths()` (= maxPaths*n) e `lens()` (= maxPaths), lasciando la coda al
#              chiamante — MiniTest a sentinelle `schedulingffi/out_tail_zero` (coda a 77 -> 0).
#              Stessa forma trovata in `geo` `GRIDQUERY`, corretto con `geo/geo_grid_tail`.
#              Totale **244 campioni** (243 MiniTest + 1 sample GPM).
#              Sempre il 2026-12-10 entrano le **75 `ffi/` + `graphicsffi/`** che passano su wasm
#              (il livello FFI: array/byref/dims/callback/UDT/stringa) — la sonda degli 87
#              candidati non coperti dà 75 PASS / **0 DIFF** / 12 NOLINK di build-scope dichiarato
#              (hdf5 non cross-compilata; 2 negativi di ABI senza equivalente sul wasm; 2 lib
#              fixture non cross-compilate; 6 UDT di cui `ffimap.c` non dichiarava il tipo).
#              **Il buco dei thunk UDT è stato CORRETTO** (stesso giorno): `emit_typedef` riceveva
#              il tipo con il nome del parametro (`Pt2 *a`), non vedeva i typedef su più righe
#              (`Wide64`) né le dipendenze fra typedef (`vec_inner_t`), e il tipo puntato non
#              passava per `(void*)`. Ora entrano i 6 `ffi/` UDT e **tutta la famiglia `geo/`**
#              (6 file), che non linkava per lo stesso motivo. Restano fuori solo i 4 NOLINK di
#              build-scope vero (`hdf5ffi/` ×2, `ffi_libs_folder`, `ffi_manyargs`).
#              Totale **244 campioni** (243 MiniTest + 1 sample GPM).
#
# I SET SONO FISSI E PICCOLI (5 file, 1 file, 244 file): è il perimetro autorizzato dal piano
# §6. Lo sweep completo del corpus resta un'attività da chiedere esplicitamente (AGENTS §0).
#
# USO
#   tools/sh/wasm_gate.sh                 # tutti i gate (il wasm riesegue il runtime da zero)
#   tools/sh/wasm_gate.sh --quick         # tutto tranne `wasm` (nessuna compilazione wasm)
#   tools/sh/wasm_gate.sh --only ab,wasm  # solo i gate elencati
#   tools/sh/wasm_gate.sh --no-parity     # senza `4gambe` (CI senza harness .NET)
#   tools/sh/wasm_gate.sh --verbose       # stampa il log delle esecuzioni fallite
#   tools/sh/wasm_gate.sh --zig <path>    # zig esplicito (inoltrato a wasm_probe/zigcc)
#
# USCITA. 0 = tutti i gate verdi, 1 = almeno un FAIL. Un gate SKIP (prerequisito assente,
# es. harness C# non compilato) non fa fallire il gate ma resta scritto nel report.
# Report: tools/reports/wasm_gate.tsv (gate<TAB>esito<TAB>dettaglio).
#
# NIENTE VARIABILI D'AMBIENTE per il comportamento: tutto passa da argomenti.
set -u
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
cd "$ROOT" || exit 2
TOOLS="$ROOT/tools/sh"
SAMPLES="$TOOLS/wasm_gate_samples.txt"

# I cinque sample del gate 4gambe: 1 matematica, 1 stringhe, 1 DBF, 1 GPM, 1 eccezioni
# (piano §6). Stanno nel set dei MiniTest, quindi il loro oracolo `EXPECT` è già il contratto.
G4=(
  ../shared/minitests/math/math_sqrt.bas
  ../shared/minitests/strings_extra/case.bas
  ../shared/minitests/dbf/dbf_append_blank.bas
  ../shared/minitests/concurrency/bool_after_gpm.bas
  ../shared/minitests/exceptions/resume_next_statement.bas
)
# File del gate A/B: tocca le eccezioni (F4) senza GPM, quindi compila sia con cc sia con zig.
ABFILE="../shared/minitests/exceptions/resume_next_statement.bas"

GATES="dim,stub,token,4gambe,ab,wasm"
VERBOSE=0
REQUIRE_LLM=0
ZIG_ARG=()
drop_gate() {  # $1 = gate da togliere
  GATES="$(printf '%s' "$GATES" | tr ',' '\n' | grep -vx "$1" | paste -sd, -)"
}
while [ "$#" -gt 0 ]; do
  case "$1" in
    --quick)      GATES="dim,stub,token,4gambe,ab"; shift ;;
    --no-parity)  drop_gate 4gambe; shift ;;
    --only)       GATES="${2:-}"; shift 2 ;;
    --require-llm) REQUIRE_LLM=1; shift ;;
    --verbose)    VERBOSE=1; shift ;;
    --zig)        ZIG_ARG=(--zig "${2:-}"); shift 2 ;;
    --zig=*)      ZIG_ARG=(--zig "${1#--zig=}"); shift ;;
    -h|--help)    sed -n '2,32p' "$0" | sed 's/^# \{0,1\}//'; exit 0 ;;
    *) echo "opzione sconosciuta: $1" >&2; exit 2 ;;
  esac
done

want() {
  case ",$GATES," in *",$1,"*) return 0 ;; *) return 1 ;; esac
}

REPORT_DIR="$ROOT/tools/reports"
mkdir -p "$REPORT_DIR" || exit 2
REPORT="$REPORT_DIR/wasm_gate.tsv"
TMPD="$(mktemp -d "${TMPDIR:-/tmp}/wasmgate.XXXXXX")" || exit 2
trap 'rm -rf "$TMPD"' EXIT
: > "$REPORT"

OK=0; FAIL=0; SKIP=0
row() {  # $1 gate, $2 esito, $3 dettaglio
  printf '%s\t%s\t%s\n' "$1" "$2" "$3" >> "$REPORT"
  case "$2" in
    OK)   OK=$((OK+1));   printf '  OK   %-10s %s\n' "$1" "$3" ;;
    FAIL) FAIL=$((FAIL+1)); printf '  FAIL %-10s %s\n' "$1" "$3" ;;
    SKIP) SKIP=$((SKIP+1)); printf '  SKIP %-10s %s\n' "$1" "$3" ;;
  esac
}
dump() { [ "$VERBOSE" -eq 1 ] && [ -s "$1" ] && { echo "  --- $1 ---" >&2; tail -30 "$1" >&2; }; }

echo "== gate wasm32-wasi =="
echo "   gate: $GATES"

# ── prerequisiti comuni ─────────────────────────────────────────────────────────────────────
DRV=""
[ -x "$ROOT/bin/gmbnative" ] && DRV="$ROOT/bin/gmbnative"
[ -z "$DRV" ] && [ -x "$ROOT/GMBasic/native/gmb_compiler_c/build/gmbnative" ] && \
  DRV="$ROOT/GMBasic/native/gmb_compiler_c/build/gmbnative"
NEED_DRV=0
for _g in dim stub token 4gambe ab wasm; do want "$_g" && NEED_DRV=1; done
if [ "$NEED_DRV" -eq 1 ] && [ -z "$DRV" ]; then
  echo "gate: driver gmbnative assente (atteso bin/gmbnative)." >&2
  echo "      compila: cmake --build GMBasic/native/gmb_compiler_c/build --target gmbnative -j 6" >&2
  exit 2
fi

# ── dim ─────────────────────────────────────────────────────────────────────────────────────
if want dim; then
  if bash "$TOOLS/check_file_size.sh" --quiet >"$TMPD/dim.log" 2>&1; then
    row dim OK "dimensione file + gate escape BASIC"
  else
    row dim FAIL "vedi $TMPD/dim.log (tail: $(tail -1 "$TMPD/dim.log" 2>/dev/null))"
    dump "$TMPD/dim.log"
  fi
fi

# ── stub ────────────────────────────────────────────────────────────────────────────────────
if want stub; then
  if bash "$TOOLS/gmb_c99native_run.sh" ../tools/basic/no_stub.bas st "" -- --quiet \
      >"$TMPD/stub.out" 2>"$TMPD/stub.err"; then
    row stub OK "$(grep -m1 'colpa' "$TMPD/stub.out" 2>/dev/null || echo 'nessuno stub')"
  else
    row stub FAIL "no_stub.bas rosso"
    dump "$TMPD/stub.out"; dump "$TMPD/stub.err"
  fi
fi

# ── token ───────────────────────────────────────────────────────────────────────────────────
if want token; then
  if bash "$TOOLS/gmb_c99native_run.sh" ../tools/basic/check_enum_ids.bas chk "" -- --quiet \
      >"$TMPD/tok.out" 2>"$TMPD/tok.err"; then
    row token OK "TokenKind/ID enum allineati"
  else
    row token FAIL "check_enum_ids.bas rosso"
    dump "$TMPD/tok.out"; dump "$TMPD/tok.err"
  fi
fi

# ── 4gambe ──────────────────────────────────────────────────────────────────────────────────
if want 4gambe; then
  bad=0
  for f in "${G4[@]}"; do
    if bash "$TOOLS/parity4" "$f" >"$TMPD/p4.log" 2>&1 && grep -q '== PASS' "$TMPD/p4.log"; then
      :
    else
      bad=$((bad+1))
      row 4gambe FAIL "$f: $(grep -m1 -E 'DIFF|FAIL|non trovato' "$TMPD/p4.log" 2>/dev/null | cut -c1-100)"
      dump "$TMPD/p4.log"
    fi
  done
  [ "$bad" -eq 0 ] && row 4gambe OK "${#G4[@]}/${#G4[@]} sample PARI (IL/PCode/VM-C/C99Native)"
fi

# ── A/B (cc e zig cc) ───────────────────────────────────────────────────────────────────────
if want ab; then
  CC_HOST="cc"
  if ! command -v "$CC_HOST" >/dev/null 2>&1; then
    row ab SKIP "compilatore host 'cc' assente"
  elif [ ! -x "$TOOLS/zcc" ]; then
    row ab SKIP "tools/sh/zcc assente"
  else
    ab_ok=1
    bash "$TOOLS/gmb_c99native_run.sh" "$ABFILE" ab_cc --cc "$CC_HOST" \
      >"$TMPD/ab_cc.out" 2>"$TMPD/ab_cc.err" || ab_ok=0
    bash "$TOOLS/gmb_c99native_run.sh" "$ABFILE" ab_zcc --cc "$TOOLS/zcc" \
      >"$TMPD/ab_zcc.out" 2>"$TMPD/ab_zcc.err" || ab_ok=0
    if [ "$ab_ok" -eq 1 ] && cmp -s "$TMPD/ab_cc.out" "$TMPD/ab_zcc.out"; then
      row ab OK "$(basename "$ABFILE"): cc == zig cc (output identico)"
    else
      row ab FAIL "$(basename "$ABFILE"): cc e zig cc divergono o non compilano"
      dump "$TMPD/ab_cc.err"; dump "$TMPD/ab_zcc.err"
    fi
  fi
fi

# ── wasm ────────────────────────────────────────────────────────────────────────────────────
if want wasm; then
  if [ ! -r "$SAMPLES" ]; then
    row wasm FAIL "lista campione assente: $SAMPLES"
  elif ! command -v node >/dev/null 2>&1; then
    row wasm SKIP "node assente (serve node:wasi)"
  elif ! bash "$TOOLS/zigcc.sh" ${ZIG_ARG[@]+"${ZIG_ARG[@]}"} --print-zig >/dev/null 2>&1; then
    row wasm FAIL "zig non risolto (tools/sh/zigcc.sh) — gmbadmin first-use"
  else
    # F8: i campioni di COMPRESSION/MEMORY richiedono le terze parti cross-compilate per
    # `wasm32-wasi` (archivi + header in `~/.gmbasic/libs/wasm32-wasi`). Senza, il
    # `runtime-lib` non include i moduli che le usano e quei campioni non linkano.
    # `print` non compila: dice solo lo stato. Si costruisce UNA volta (cache), come il
    # `binaryen.sh fetch` di F7; l'esito vero resta quello dei campioni.
    TP_ST="$(bash "$TOOLS/libs_wasm_thirdparty.sh" print 2>/dev/null | sed -n 's/^TP_STATUS=//p')"
    if [ "$TP_ST" != ok ]; then
      echo "[gate] F8: costruisco le terze parti wasm (zlib/zstd/brotli/lz4/bzip2/xz/pcre2/sqlite3)"
      bash "$TOOLS/libs_wasm_thirdparty.sh" build >"$TMPD/tp.log" 2>&1 || true
      TP_ST="$(bash "$TOOLS/libs_wasm_thirdparty.sh" print 2>/dev/null | sed -n 's/^TP_STATUS=//p')"
      [ "$TP_ST" = ok ] || { echo "  terze parti wasm NON costruite:"; tail -5 "$TMPD/tp.log"; }
    fi
    # Conteggio atteso = campioni veri: righe vuote e COMMENTI esclusi, come fa `wasm_probe.sh`.
    NSAMP=$(grep -ve '^[[:space:]]*$' -e '^[[:space:]]*#' "$SAMPLES" | grep -c .)
    # Workdir NUOVO a ogni esecuzione: `runtime-lib` salta gli oggetti già presenti, quindi
    # riusare una cartella vecchia nasconderebbe una modifica al runtime (gate falso-verde).
    # `WASM_PROBE_WORK` è l'override dichiarato da wasm_probe.sh (non una variabile nuova).
    WASM_PROBE_WORK="$TMPD/wasm" bash "$TOOLS/wasm_probe.sh" ${ZIG_ARG[@]+"${ZIG_ARG[@]}"} \
      run "$SAMPLES" --verbose >"$TMPD/wasm.log" 2>&1
    rc=$?
    summary="$(grep -E '^PASS=' "$TMPD/wasm.log" | tail -1)"
    P=$(printf '%s\n' "$summary" | sed -n 's/^PASS=\([0-9]*\).*/\1/p'); P=${P:-0}
    F=$(printf '%s\n' "$summary" | sed -n 's/.*FAIL=\([0-9]*\).*/\1/p'); F=${F:-0}
    NL=$(printf '%s\n' "$summary" | sed -n 's/.*NOLINK=\([0-9]*\).*/\1/p'); NL=${NL:-0}
    U=$(printf '%s\n' "$summary" | sed -n 's/.*UNSUP=\([0-9]*\).*/\1/p'); U=${U:-0}
    LLM="$(cat "$TMPD/wasm/wt/rt/llm.status" 2>/dev/null || echo assente)"
    if [ "$rc" -eq 0 ] && [ "$P" -eq "$NSAMP" ] && [ "$F" -eq 0 ] && [ "$NL" -eq 0 ] && [ "$U" -eq 0 ]; then
      row wasm OK "$P/$NSAMP PASS; llm=$LLM"
    else
      row wasm FAIL "PASS=$P/$NSAMP FAIL=$F NOLINK=$NL UNSUP=$U (rc=$rc); llm=$LLM"
      dump "$TMPD/wasm.log"
    fi
    if [ "$REQUIRE_LLM" -eq 1 ] && [ "$LLM" != "ok" ]; then
      row wasm FAIL "closure LLM non archiviato: llm=$LLM (LLMEnv non configurato?)"
    elif [ "$LLM" != "ok" ]; then
      echo "  nota: closure LLM = $LLM (i campioni fissi non usano LLM; --require-llm lo rende un FAIL)"
    fi
  fi
fi

echo ""
echo "  gate: OK=$OK FAIL=$FAIL SKIP=$SKIP   report: $REPORT"
[ "$FAIL" -eq 0 ] && exit 0 || exit 1
