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
#   wasm       117 campioni fissi (`wasm_gate_samples.txt`: 116 MiniTest + 1 sample GPM)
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
#
# I SET SONO FISSI E PICCOLI (5 file, 1 file, 117 file): è il perimetro autorizzato dal piano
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
    NSAMP=$(grep -cve '^[[:space:]]*$' "$SAMPLES")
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
