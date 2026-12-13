#!/usr/bin/env bash
# GMBASIC — Gate dimensioni file (task 6.0.1 della PROPOSAL-dispatch-refactor).
#
# Ogni file di dispatch/logica nei 4 backend deve stare sotto le 1200 righe,
# tranne i file tabellari puri (mappe/enum/dati) e i casi documentati dove
# spezzare danneggia la leggibilità.
#
# Uso:
#   tools/sh/check_file_size.sh            # check su tutti i file backend (fail se > 1200)
#   tools/sh/check_file_size.sh --list     # elenca solo i file sopra soglia (no fail)
#   tools/sh/check_file_size.sh --quiet    # output minimo, exit code per CI
#
# Exit code: 0 = ok, 1 = file sopra soglia OPPURE escape illegali nelle stringhe BASIC
# OPPURE un file cresciuto/nato oltre la soglia nelle due cartelle col baseline, o una baseline
# non valida (§gate 1bis).
#
# Dal 2026-10-28 questo script e' il gate SORGENTE unico: oltre alle dimensioni esegue
# anche tools/basic/find_illegal_escapes.bas (backslash dentro un letterale BASIC -> `div` fra
# stringhe -> "Invalid operand types in BinaryInst"). Il verdetto degli escape e' stampato
# su una riga sua, perche' l'exit code qui e' gia' rosso per i monolitici preesistenti e
# da solo non distinguerebbe le due cause. `--list` resta solo-dimensioni.

LIMIT=1200
ROOT="$(cd "$(dirname "$0")/../../GMBasic" && pwd)"
# I TOOL vivono nella radice del MONOREPO (`tools/`), non più in GMBasic/tools.
MONO="$(cd "$(dirname "$0")/../.." && pwd)"
LIST_ONLY=0
QUIET=0

for arg in "$@"; do
    case "$arg" in
        --list) LIST_ONLY=1 ;;
        --quiet) QUIET=1 ;;
    esac
done

# File che possono eccedere le 1200 righe (tabellari puri o split dannoso documentato).
# Ogni voce è un glob relativo alla root; quando il file scende sotto soglia la voce si rimuove.
#
# ECCEZIONI DOCUMENTATE (v. PROPOSAL §4 — direttiva 1200):
#  - *CodeEmitter.cs / *Processor.cs (core): il file PRINCIPALE che contiene il dispatcher
#    statement/builtin. La direttiva interna di questi file impone "core ~5000, nuovi domini
#    in file ≤1500" — il core dispatcher NON va forzato sotto 1200 (splittarlo danneggia la
#    leggibilità del dispatch centrale). I DOMINI (partial) devono invece stare ≤1200.
#  - *tokenkind* / enum: file tabellari puri (dati), esenti dalla soglia.
ALLOW_OVER_LIMIT=(
    "common/IlBackendRuntime/PCode/PCodeProcessor.cs"
    "common/IlBackendCodegen/IlProgramCompiler.cs"
    "native/gmb_vm_c/gmb_vm_core.c"
    "native/gmb_compiler_c/src/gmb_c99_emit.c"
    "native/gmb_compiler_c/src/gmb_c99_emit_builtin.c"
    "common/IlBackendRuntime/IlRuntime.cs"
    "common/IlBackendRuntime/IlGpmRuntime.cs"
    "native/gmb_compiler_c/src/gmb_tokenkind.c"
    "common/IlBackendRuntime/PCode/PCodeProcessor.Linalg.cs"
    "native/gmb_compiler_c/src/gmb_lexer.c"
    "common/IlBackendRuntime/PCode/PCodeProcessor.Syscalls.cs"
    "common/IlBackendRuntime/PCode/PCodeProcessor.Builtins.cs"
    "common/IlBackendCodegen/Partial/IlProgramCompiler.Builtins.cs"
    "native/gmb_compiler_c/src/compiler/gmb_compiler.c"
    "native/gmb_vm_c/gmb_gpm.c"
    # ── aggiunte 2026-10-29 (gate reso onesto dopo lo split di gmb_vm_tui.c) ──────────────
    # `gmb_builtin.c` è IL dispatcher dei builtin della VM/C (equivalente C di
    # PCodeProcessor.Builtins.cs, già in elenco): la sua lunghezza è la somma degli handler per
    # dominio, non un file monolitico da splittare alla cieca.
    "native/gmb_vm_c/gmb_builtin.c"
    # `gmb_syscall_db.c` è una TABELLA pura {codice, handler} (dati, zero logica): rientra
    # nell'eccezione "file tabellari puri" come *tokenkind*.
    "native/gmb_vm_c/gmb_syscall_db.c"
    # `gmb_cli.c` è l'ENTRY POINT del CLI C (`main` + parsing opzioni + dispatch dei comandi
    # + run_minitests): è il dispatcher del tool, non un dominio da splittare alla cieca.
    # 1217 righe (2026-11-09): appena sopra soglia; lo split dei sottocomandi è tracciato
    # separatamente, non nascosto da questo gate.
    "native/gmb_compiler_c/src/cli/gmb_cli.c"
)

# Elenco esteso dei file di dispatch/logica dei 4 backend. Quando un file viene
# splittato sotto soglia, lo si rimuove da qui (la riga resta nel piano 6.x).
FILES=()
while IFS= read -r f; do
    FILES+=("$f")
done < <(cd "$ROOT" && find \
    common/IlBackendCodegen \
    common/IlBackendRuntime \
    common/IlBackendRuntime/PCode \
    native/gmb_vm_c \
    native/gmb_compiler_c/src \
    native/gmb_compiler_c/src/parser \
    \( -name '*.cs' -o -name '*.c' -o -name '*.h' \) \
    -not -path '*/build/*' -not -path '*/_deps/*' 2>/dev/null \
    | sort -u)

over=()
for f in "${FILES[@]}"; do
    n=$(wc -l < "$ROOT/$f" 2>/dev/null || echo 0)
    if [ "$n" -gt "$LIMIT" ]; then
        allowed=0
        for pat in "${ALLOW_OVER_LIMIT[@]}"; do
            if [[ "$f" == $pat ]]; then allowed=1; break; fi
        done
        if [ "$allowed" -eq 0 ]; then
            over+=("$n $f")
        elif [ "$QUIET" -eq 0 ]; then
            echo "(escluso, documentato) $n $f"
        fi
    fi
done

# ------------------------------------------------- gate 1bis: baseline con blocco (2026-12-13)
# Le due cartelle del runtime nativo stanno FUORI da FILES (il gate e' nato per i file di dispatch
# dei 4 backend) e in quelle cartelle vive la maggior parte del runtime condiviso: senza soglia,
# un file nuovo puo' nascere a 3.000 righe e nessuno lo vede. Qui non si chiede di splittare 34
# file in un giorno: si registra la fotografia di OGGI (tools/sh/file_size_baseline.txt) e si
# fallisce SOLO se (a) un file elencato CRESCE oltre il proprio valore, (b) un file NUOVO nasce
# sopra soglia, (c) la baseline stessa e' rotta (voce non valida o doppia). Un file che scende o
# che sparisce non fa fallire il gate: il messaggio chiede di togliere/abbassare la voce.
BASELINE_DIRS=(
    "native/gmb_runtime_c/src"
    "native/gmb_c99native/src"
)
BASELINE_FILE="$MONO/tools/sh/file_size_baseline.txt"

# Lettura unica della baseline. Formato: "<percorso> <righe>". Il percorso puo' contenere spazi,
# quindi il numero si legge da DESTRA (ultimo campo) e il percorso e' tutto il resto; con $1/$2 si
# perderebbe ogni file con uno spazio nel nome.
base_paths=()
base_vals=()
base_bad=()
base_dup=()
while IFS=$'\t' read -r bkey bpath bval; do
    case "$bkey" in
        path) base_paths+=("$bpath"); base_vals+=("$bval") ;;
        bad)  base_bad+=("riga $bpath: '$bval'") ;;
        dup)  base_dup+=("$bpath (righe $bval)") ;;
    esac
done < <(awk '
    { line = $0; sub(/^[ \t]+/, "", line); sub(/[ \t]+$/, "", line) }
    line == "" || line ~ /^#/ { next }
    line !~ /[ \t][0-9]+$/ { printf "bad\t%d\t%s\n", NR, line; next }
    { n = line; sub(/^.*[ \t]/, "", n); p = line; sub(/[ \t][0-9]+$/, "", p) }
    seen[p] != "" { printf "dup\t%s\t%s\n", p, (seen[p] == n ? seen[p] " (ripetuta)" : seen[p] " poi " n); next }
    { seen[p] = n; printf "path\t%s\t%s\n", p, n }
' "$BASELINE_FILE" 2>/dev/null)

# Righe registrate per un percorso (vuoto = percorso non elencato). Se un doppione sfugge al
# controllo qui sopra, vale il valore piu' alto: un doppione non deve poter abbassare il limite.
baseline_of()
{
    local i best=""
    for i in "${!base_paths[@]}"; do
        [ "${base_paths[$i]}" = "$1" ] || continue
        if [ -z "$best" ] || [ "${base_vals[$i]}" -gt "$best" ]; then best="${base_vals[$i]}"; fi
    done
    printf '%s' "$best"
}

base_grown=()
base_new=()
base_low=()
base_gone=()
base_seen=()
base_known=0
base_rc=0

if [ ! -f "$BASELINE_FILE" ]; then
    echo "BASELINE FAIL: manca $BASELINE_FILE (senza la fotografia il gate non puo' dire verde)"
    base_rc=1
elif [ ${#base_bad[@]} -gt 0 ] || [ ${#base_dup[@]} -gt 0 ]; then
    echo "BASELINE FAIL: $BASELINE_FILE non e' valido (formato '<percorso> <righe>', una voce per file)"
    for o in "${base_bad[@]}"; do echo "  non valida  $o"; done
    for o in "${base_dup[@]}"; do echo "  duplicata   $o"; done
    base_rc=1
else
    # find senza -maxdepth: le sottocartelle (oggi solo src/amos, 40 file sotto soglia) devono
    # finire nel conteggio, altrimenti un monolite nuovo nasce la' dentro invisibile.
    for bdir in "${BASELINE_DIRS[@]}"; do
        while IFS= read -r bf; do
            [ -n "$bf" ] || continue
            bn=$(wc -l < "$ROOT/$bf" 2>/dev/null); bn=${bn// /}; bn=${bn:-0}
            bbase=$(baseline_of "$bf")
            if [ -n "$bbase" ]; then
                base_known=$((base_known + 1))
                base_seen+=("$bf")
                if [ "$bn" -gt "$bbase" ]; then
                    base_grown+=("$bf: $bn righe (registrate $bbase, soglia $LIMIT)")
                elif [ "$bn" -le "$LIMIT" ]; then
                    base_low+=("$bf: $bn righe (registrate $bbase, sotto soglia $LIMIT)")
                fi
            elif [ "$bn" -gt "$LIMIT" ]; then
                base_new+=("$bf: $bn righe (soglia $LIMIT)")
            fi
        done < <(cd "$ROOT" && find "$bdir" \( -name '*.c' -o -name '*.h' \) 2>/dev/null | sort)
    done

    # Voci registrate per file che il gate non misura piu': file cancellato, oppure percorso che
    # non sta nelle due cartelle. La voce resta in giro e mentirebbe su un file che ritorna.
    for i in "${!base_paths[@]}"; do
        bf="${base_paths[$i]}"
        bhit=0
        for s in "${base_seen[@]}"; do [ "$s" = "$bf" ] && { bhit=1; break; }; done
        [ "$bhit" -eq 1 ] || base_gone+=("$bf: file assente o non misurato, voce ${base_vals[$i]} righe")
    done

    if [ ${#base_grown[@]} -gt 0 ] || [ ${#base_new[@]} -gt 0 ]; then
        if [ "$LIST_ONLY" -eq 1 ] || [ "$QUIET" -eq 1 ]; then
            for o in "${base_grown[@]}"; do echo "cresciuto  $o"; done
            for o in "${base_new[@]}"; do echo "nuovo      $o"; done
        else
            echo "FALLITO (baseline): file oltre il valore registrato o nuovi sopra $LIMIT righe:"
            echo ""
            for o in "${base_grown[@]}"; do echo "  cresciuto  $o"; done
            for o in "${base_new[@]}"; do echo "  nuovo      $o"; done
            echo ""
            echo "Regola: le voci di $BASELINE_FILE si abbassano, non si alzano in silenzio."
            echo "Se la crescita e' voluta, il numero si aggiorna nel commit che la spiega."
        fi
        base_rc=1
    elif [ "$QUIET" -eq 0 ]; then
        echo "OK (baseline): $base_known file registrati, nessuno cresciuto."
    fi

    if [ "$QUIET" -eq 0 ] && [ "$LIST_ONLY" -eq 0 ]; then
        for o in "${base_low[@]}"; do
            echo "(baseline da abbassare) $o — togli la voce"
        done
        for o in "${base_gone[@]}"; do
            echo "(baseline da togliere) $o — la voce non misura piu' niente"
        done
    fi
fi

size_rc=0
if [ ${#over[@]} -eq 0 ]; then
    [ "$QUIET" -eq 0 ] && echo "OK: nessun file oltre $LIMIT righe."
else
    # ordina per numero decrescente
    IFS=$'\n' over=($(sort -rn <<<"${over[*]}")); unset IFS

    if [ "$LIST_ONLY" -eq 1 ] || [ "$QUIET" -eq 1 ]; then
        for o in "${over[@]}"; do
            echo "$o"
        done
        [ "$LIST_ONLY" -eq 1 ] && exit 0
        size_rc=1
    else
        echo "FALLITO: $(( ${#over[@]} )) file oltre $LIMIT righe:"
        echo ""
        printf '%-7s %s\n' "RIGHE" "FILE"
        printf '%-7s %s\n' "-----" "----"
        for o in "${over[@]}"; do
            echo "$o"
        done
        size_rc=1
    fi
fi

# --------------------------------------------------------------- gate 2: escape BASIC
# Nel layout del monorepo i sorgenti BASIC stanno in shared/ (samples, minitests) e non
# sotto il checkout: senza questo il gate coprirebbe 73 file su ~3.200. Se shared/ non
# c'e' (repo standalone) si scansiona il solo ROOT. Identico nelle due copie dello script.
scan_roots=("$ROOT")
[ -d "$ROOT/../shared/samples" ] && scan_roots+=("$ROOT/../shared")

# Il gate e' BASIC (tools/basic/find_illegal_escapes.bas), non piu' uno script Python: gira sulla
# gamba IL del runner. Se il runner non e' compilato il gate FALLISCE (non "pulisce" in
# silenzio): un gate che non puo' leggere i file non deve dire verde.
ILRUN="$MONO/tools/runners/test_ilrun/bin/Debug/net10.0/test_ilrun.dll"
[ -f "$ILRUN" ] || ILRUN="$ROOT/../tools/runners/test_ilrun/bin/Debug/net10.0/test_ilrun.dll"
esc_rc=0
if [ ! -f "$ILRUN" ]; then
    echo "ESCAPE GATE FAIL: runner IL assente ($ILRUN). Compila: dotnet build tools/runners/test_ilrun"
    esc_rc=1
elif [ "$QUIET" -eq 1 ]; then
    # exit code del GATE preso direttamente (niente pipeline: $? sarebbe quello di grep).
    out=$(dotnet "$ILRUN" --engine=il "$MONO/tools/basic/find_illegal_escapes.bas" "${scan_roots[@]}" 2>/dev/null) || esc_rc=$?
    # il runner IL accoda "[OK] terminato senza eccezioni": fuori dai piedi, il report resta
    # identico a quello dello script originale (TOTALE + verdetto).
    out=$(printf '%s\n' "$out" | grep -v '^\[OK\] terminato senza eccezioni$')
    if [ "$esc_rc" -ne 0 ]; then
        echo "$out" | tail -3
        # Dettaglio con le STESSE root scansionate (prima suggeriva "." = repo root,
        # che include tools/ e settings_bundle.bas: risultato diverso e fuorviante).
        _esc_roots=""
        for _r in "${scan_roots[@]}"; do _esc_roots="$_esc_roots $(printf '%q' "$_r")"; done
        echo "ESCAPE GATE FAIL (dettaglio: dotnet $ILRUN --engine=il tools/basic/find_illegal_escapes.bas$_esc_roots)"
    fi
else
    echo ""
    echo "== gate 2: escape illegali nelle stringhe BASIC =="
    dotnet "$ILRUN" --engine=il "$MONO/tools/basic/find_illegal_escapes.bas" "${scan_roots[@]}" 2>/dev/null | grep -v '^\[OK\] terminato senza eccezioni$' | tail -3
    esc_rc=${PIPESTATUS[0]}
fi

[ "$size_rc" -eq 0 ] && [ "$esc_rc" -eq 0 ] && [ "$base_rc" -eq 0 ] && exit 0
exit 1
