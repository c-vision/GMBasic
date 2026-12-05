#!/usr/bin/env bash
# bench_db_vs_duckdb.sh [righe] [lookup]
#
# Confronta ISAM e SPEED (gamba C99Native, motore C) con DuckDB sullo stesso carico:
#   k = printf("%012d", i), v = i, cat = i % 100       (i = 1..N)
#   - load:   N righe (ISAM APPEND / SPEED PUT / INSERT ... range(N))
#   - scan:   SUM(v) su tutte le righe
#   - lookup: K sonde su k
#   - group:  GROUP BY cat
#
# Tempi: BASIC con TI() (ms dalla mezzanotte), DuckDB con `.timer on` ("Run Time (s):
# real"). Un solo processo e un solo file per lato. Il carico ISAM/SPEED è riga-per-riga
# (API del motore), DuckDB è set-based: la differenza di modello è parte del risultato.
# Macchina condivisa: ripetere il run e guardare la mediana (vedi tools/reports/).
set -u
export LC_ALL=C   # decimali con il punto in awk/printf

ROOT=$(cd "$(dirname "$0")/../.." && pwd)
N=${1:-20000}
K=${2:-1000}
# Il runner ricrea tools/basic/bin: i file di lavoro stanno in una cartella temporanea,
# il REPORT resta in tools/reports.
WORK="${TMPDIR:-/tmp}/gmb_bench_db"
REPORT="$ROOT/tools/reports/bench_db_vs_duckdb.txt"
mkdir -p "$WORK" "$ROOT/tools/reports"

echo "== bench DB: N=$N lookup=$K =="

# ── 1. BASIC (ISAM + SPEED) sulla gamba C99Native ──────────────────────────────
if ! bash "$ROOT/tools/sh/gmb_c99native_run.sh" ../tools/basic/bench_db.bas bench "" -- "$N" "$K" >"$WORK/basic.out" 2>"$WORK/basic.err"; then
  echo "ERRORE: il benchmark BASIC non è terminato (vedi $WORK/basic.err)" >&2
  tail -5 "$WORK/basic.err" >&2
  exit 1
fi
grep '^BENCH ' "$WORK/basic.out" >"$WORK/basic.bench" || { echo "ERRORE: nessun output BENCH" >&2; exit 1; }

# ms del blocco <op> (colonna 2), stringa vuota se assente
bench() { awk -v k="$1" '$2==k {print $3}' "$WORK/basic.bench" | head -1; }
extra() { awk -v k="$1" '$2==k {print $4}' "$WORK/basic.bench" | head -1; }

# ── 2. DuckDB (stesso carico) ─────────────────────────────────────────────────
HAVE_DUCK=0
command -v duckdb >/dev/null 2>&1 && HAVE_DUCK=1

if [ "$HAVE_DUCK" = "1" ]; then
  rm -f "$WORK/duck.db"
  {
    echo ".timer on"
    echo "CREATE TABLE t(k VARCHAR PRIMARY KEY, v BIGINT, cat BIGINT);"
    echo "INSERT INTO t SELECT printf('%012d', i), i, i % 100 FROM range($N) tbl(i);"
    echo "SELECT SUM(v) FROM t;"
    echo "SELECT SUM(v) FROM t JOIN (SELECT printf('%012d', ((i * 7919) % $N) + 1) AS k FROM range($K) tbl(i)) q ON t.k = q.k;"
    echo "SELECT cat, SUM(v) FROM t GROUP BY cat ORDER BY cat;"
  } >"$WORK/duck.sql"
  duckdb "$WORK/duck.db" <"$WORK/duck.sql" >"$WORK/duck.out" 2>&1
  # Millisecondi delle 5 istruzioni (CREATE, INSERT, SUM, LOOKUP, GROUP).
  awk '/Run Time \(s\)/ { split($0, a, "real "); split(a[2], b, " "); printf "%.3f\n", b[1] * 1000 }' \
    "$WORK/duck.out" >"$WORK/duck.ms"
  dk() { sed -n "${1}p" "$WORK/duck.ms"; }
fi

# ── 3. tabella ───────────────────────────────────────────────────────────────
rate()  { awk -v m="$1" -v n="$2" 'BEGIN { if (m > 0) printf "%.0f", n * 1000 / m; else printf "-" }'; }
ratio() { awk -v a="$1" -v b="$2" 'BEGIN { if (a > 0 && b > 0) printf "%.1fx", b / a; else printf "-" }'; }
fmt()   { awk -v m="$1" 'BEGIN { if (m == "") printf "-"; else printf "%.1f", m }'; }

row() { # nome basic_ms duck_ms operazioni
  local name="$1" bm="$2" dm="$3" ops="$4"
  if [ "$HAVE_DUCK" = "1" ] && [ -n "$dm" ]; then
    printf "%-18s %10s %10s %9s %10s\n" "$name" "$(fmt "$bm")" "$(fmt "$dm")" "$(ratio "$bm" "$dm")" "$(rate "$bm" "$ops")"
  else
    printf "%-18s %10s %10s %9s %10s\n" "$name" "$(fmt "$bm")" "-" "-" "$(rate "$bm" "$ops")"
  fi
}

{
  echo "== bench DB  $(date '+%Y-%m-%d %H:%M:%S')  $(uname -m)  N=$N lookup=$K =="
  printf "%-18s %10s %10s %9s %10s\n" "operazione" "ISAM/SPEED" "DuckDB" "Duck/ns" "op/s"
  row "isam load"        "$(bench isam_insert_ms)"     "$([ "$HAVE_DUCK" = 1 ] && dk 2)" "$N"
  row "isam bulk load"   "$(bench isam_bulkload_ms)"   "$([ "$HAVE_DUCK" = 1 ] && dk 2)" "$N"
  row "isam scan"        "$(bench isam_scan_ms)"       "$([ "$HAVE_DUCK" = 1 ] && dk 3)" "$N"
  row "isam lookup"      "$(bench isam_lookup_ms)"     "$([ "$HAVE_DUCK" = 1 ] && dk 4)" "$K"
  row "speed load (Full)" "$(bench speed_insert_ms)"    "$([ "$HAVE_DUCK" = 1 ] && dk 2)" "$N"
  row "speed load (Buff)" "$(bench speed_insert_buf_ms)" "$([ "$HAVE_DUCK" = 1 ] && dk 2)" "$N"
  row "speed sum"        "$(bench speed_sum_ms)"       "$([ "$HAVE_DUCK" = 1 ] && dk 3)" "$N"
  row "speed group"      "$(bench speed_group_ms)"     "$([ "$HAVE_DUCK" = 1 ] && dk 5)" "100"
  row "speed lookup"     "$(bench speed_lookup_ms)"    "$([ "$HAVE_DUCK" = 1 ] && dk 4)" "$K"
  echo "  speed select (WHERE T.V > 0, tutte le righe): $(fmt "$(bench speed_select_ms)") ms"
  echo "  tempi in ms; op/s = righe (o lookup/gruppi) al secondo. ISAM/SPEED riga-per-riga, DuckDB set-based."
  echo
} | tee -a "$REPORT"

[ "$HAVE_DUCK" = "1" ] || echo "DuckDB non trovato nel PATH: solo colonne ISAM/SPEED."
