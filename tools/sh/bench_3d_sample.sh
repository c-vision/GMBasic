#!/usr/bin/env bash
# bench_3d_sample.sh — tempo per frame del CICLO COMPLETO di un sample 3D.
#
# `bench_3d.sh` misura il KERNEL su una scena che costruisce lui (oggetti in
# griglia); questo banco misura invece il sample VERO, alla risoluzione che il
# sample dichiara in `SCENE VIEW`, ciclo BASIC compreso: è il numero che serve
# all'accettazione di P3 («shared/samples/3d/MeshBasics.bas a 320x150, 60 fps»).
#
# Metodo (differenza, §0septies — nessuna stima, nessun cronometro nel BASIC):
#   * dal sample si generano due probe IDENTICI che differiscono per una sola
#     cosa: un ciclo di N `SCENE RENDER` inserito subito dopo il primo RENDER
#     (che è il punto in cui il sample ha già scena e camera pronte);
#   * si compilano entrambi sul leg NATIVO (`gmb_c99native_run.sh`, default) e si
#     esegue ciascun binario K volte: tutto ciò che è comune (avvio, build della
#     scena, SAVE, stampa) si CANCELLA nella sottrazione;
#   * t(frame) = (t_loopN - t_loop0) / N; si riportano minimo e mediana dei K
#     campioni, e gli fps dalla mediana. La macchina è condivisa: senza minimo
#     non si distingue il costo dal rumore.
#
# Uso: tools/sh/bench_3d_sample.sh shared/samples/3d/MeshBasics.bas
#      tools/sh/bench_3d_sample.sh ../shared/samples/3d/MeshBasics.bas 600 5
#      tools/sh/bench_3d_sample.sh <sample> <frame-del-ciclo> <ripetizioni> [--cc <compilatore>]
#
# Il sample deve contenere una riga `SCENE RENDER` (prima del ciclo di gioco);
# non serve nessuna convenzione nuova nel sample e nessun file toccato nel repo:
# i probe nascono in ${TMPDIR:-/tmp}/gmb-3d-sample-bench.
set -u
REPO="$(cd "$(dirname "$0")/../.." && pwd)"

SAMPLE="${1:-}"; shift || true
FRAMES="${1:-600}"; shift || true
RUNS="${1:-3}"; shift || true
CC_ARG=()
while [ $# -gt 0 ]; do
  case "$1" in
    --cc) CC_ARG=(--cc "${2:-}"); shift 2 ;;
    *) echo "bench_3d_sample: argomento non riconosciuto: $1" >&2; exit 2 ;;
  esac
done
case "$SAMPLE" in ''|-*) sed -n '2,27p' "$0"; exit 2 ;; esac
case "$FRAMES$RUNS" in *[!0-9]*) echo "bench_3d_sample: frame/ripetizioni non numerici" >&2; exit 2 ;; esac

[ -f "$SAMPLE" ] || SAMPLE="$REPO/$SAMPLE"
[ -f "$SAMPLE" ] || { echo "bench_3d_sample: sample non trovato: $SAMPLE" >&2; exit 2; }
grep -Eq '^[[:space:]]*SCENE RENDER[[:space:]]*$' "$SAMPLE" || {
  echo "bench_3d_sample: nessuna riga 'SCENE RENDER' in $SAMPLE" >&2; exit 2; }

WORK="${TMPDIR:-/tmp}/gmb-3d-sample-bench"
rm -rf "$WORK" && mkdir -p "$WORK" || exit 1

# Probe: il sample con un ciclo di N RENDER subito dopo il PRIMO RENDER.
gen() { # gen <n> <file>
  awk -v n="$1" 'BEGIN{done=0} {print}
    (!done && $0 ~ /^[[:space:]]*SCENE RENDER[[:space:]]*$/) {
      printf "  FOR bq = 1 TO %d\n    SCENE RENDER\n  NEXT bq\n", n; done=1 }' \
    "$SAMPLE" > "$2"
}
gen 0 "$WORK/probe0.bas"
gen "$FRAMES" "$WORK/probeN.bas"

for v in 0 N; do
  if ! bash "$REPO/tools/sh/gmb_c99native_run.sh" "$WORK/probe$v.bas" "b$v" ${CC_ARG[@]+"${CC_ARG[@]}"} \
       >"$WORK/probe$v.log" 2>&1; then
    echo "bench_3d_sample: compilazione/esecuzione del probe $v fallita (vedi $WORK/probe$v.log)" >&2
    tail -5 "$WORK/probe$v.log" >&2
    exit 1
  fi
done
BIN0="$WORK/bin/probe0_b0"; BINN="$WORK/bin/probeN_bN"
[ -x "$BIN0" ] && [ -x "$BINN" ] || { echo "bench_3d_sample: binari dei probe mancanti" >&2; exit 1; }

# Cronometro ad alta risoluzione senza Python (§0quinquies-bis): perl del sistema.
now() { perl -MTime::HiRes=time -e 'printf "%.6f\n", time'; }

# CWD INTERNO al repo: fuori dal monorepo le letture `SCENE.*` del C generato si
# risolvono con `gmb_ffi_dl_open("gmb_3d")` sulla copia in ~/.gmbasic, mentre i
# comandi linkano la copia del build: due immagini, due `g_scene`, letture a 0.
# Dentro il repo le due risolvono allo stesso file (un solo stato). La cartella è
# `GMBasic/` e non `shared/samples/3d/` per non riscrivere il PNG versionato del sample.
RUNDIR="$REPO/GMBasic"
[ -d "$RUNDIR" ] || { echo "bench_3d_sample: manca $RUNDIR" >&2; exit 1; }

: > "$WORK/samples.txt"
for i in $(seq 1 "$RUNS"); do
  t0=$(now); (cd "$RUNDIR" && "$BIN0") >/dev/null 2>&1; t1=$(now)
  tn0=$(now); (cd "$RUNDIR" && "$BINN") >/dev/null 2>&1; tn1=$(now)
  awk -v a="$t0" -v b="$t1" -v c="$tn0" -v d="$tn1" -v n="$FRAMES" \
      'BEGIN{ printf "%.6f\n", ((d-c)-(b-a))*1000.0/n }' >> "$WORK/samples.txt"
done

awk -v n="$FRAMES" -v r="$RUNS" -v s="$SAMPLE" '
  { v[NR]=$1; sum+=$1 }
  END {
    c=NR; for (i=1;i<=c;i++) for (j=i+1;j<=c;j++) if (v[j]<v[i]) { t=v[i]; v[i]=v[j]; v[j]=t }
    med=(c%2)? v[(c+1)/2] : (v[c/2]+v[c/2+1])/2
    printf "sample: %s\n", s
    printf "ciclo: %d frame per campione, %d campioni (differenza col probe senza ciclo)\n", n, r
    printf "ms/frame: min=%.3f med=%.3f mean=%.3f\n", v[1], med, sum/c
    printf "fps (dalla mediana): %.1f\n", (med>0)? 1000.0/med : 0
    printf "60 fps richiesti: %s (budget 16.667 ms)\n", (med<=16.667)? "OK" : "NO"
  }' "$WORK/samples.txt"

# Le misure del sample, per provare che è la stessa scena (vertici/triangoli):
# si esegue il binario, non si legge il log della compilazione (che contiene anche
# l'esecuzione automatica del runner, con CWD diversa).
(cd "$RUNDIR" && "$BIN0") 2>/dev/null | grep -E "vertici dichiarati|triangoli dichiarati|triangoli disegnati" | sed 's/^/  /'
rm -f "$RUNDIR/MeshBasics.png"   # artefatto del SAVE del sample, non del repo
