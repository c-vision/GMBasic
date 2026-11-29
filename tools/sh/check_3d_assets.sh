#!/usr/bin/env bash
# check_3d_assets.sh — gate degli ASSET 3D (Piano-Motore-3D, P8 tooling).
#
# PERCHÉ ESISTE. Gli asset del motore 3D sono documenti `.gmbscene` (schema `gmb-3d` v1) e le
# immagini che i programmi citano (`SCENE TEXTURE "file.png"`). Un asset rotto oggi si scopre
# tardi, quando il sample non disegna più niente e il load non dice perché. Questo gate li
# controlla PRIMA, e con il LOADER VERO: `gmb_3d_oracle --world FILE` chiama
# `gmb_3d_world_load`, la stessa funzione di `WORLD LOAD` (§0bis: una sola implementazione dello
# schema, nessuna seconda copia delle regole in shell).
#
# COSA CONTROLLA
#   1. LOAD    ogni `.gmbscene` con `kind:"sectors"` passa dal loader vero: accettato = OK,
#              rifiutato = FAIL con il messaggio del motore (che nomina l'elemento).
#   2. MESH    ogni `.gmbscene` con `kind:"mesh"` passa da `obj2gmbscene.bas --check` (stesso
#              parser del convertitore: un solo validatore della forma mesh). Il motore non
#              carica ancora i mesh — è il gap dichiarato `SCENE LOAD obj|glb` nel piano.
#   3. MUTAZIONE   5 documenti volutamente rotti (versione, kind, soffitto<=pavimento, `to`
#              fuori range, indice texture fuori range) DEVONO essere rifiutati. Se il loader ne
#              accettasse uno, il gate è vuoto e il gate FALLISCE: è la prova che non è finto.
#   4. RIFERIMENTI  ogni `WORLD LOAD "x"` e `TEXTURE "x.png"` nei programmi 3D (shared/samples/3d,
#              shared/minitests/3d, Samples3D) deve puntare a un file che esiste davvero
#              (relativo alla cartella del programma, come a runtime).
#   5. ORFANI  un `.gmbscene` sectors che nessun programma carica è un WARN (un asset può servire
#              a un sample futuro, ma si vede).
#
# NON DUPLICA: lo schema non è riscritto qui. Il gate chiama il loader per i sectors e il
# convertitore per i mesh; ogni regola vive in un posto solo.
#
# Uso: tools/sh/check_3d_assets.sh [--quiet] [--dir CARTELLA]... [--keep-work]
#   --quiet       stampa solo gli esiti FAIL e il riepilogo
#   --dir D       aggiunge una radice da scandire (default: shared/ e Samples3D/)
#   --keep-work   non cancella la cartella di lavoro (documenti di mutazione, log)
#
# Exit: 0 = tutti gli asset validi e il loader rifiuta i rotti · 1 = almeno un FAIL ·
#       2 = infrastruttura (build del loader o convertitore assente): non si giudica il nulla.
set -u
REPO="$(cd "$(dirname "$0")/../.." && pwd)"
SRC="$REPO/GMBasic/native/gmb_runtime_c"
BUILD="${TMPDIR:-/tmp}/gmb-3d-oracle-build"     # stessa cartella di check_3d_oracle.sh
WORK="${TMPDIR:-/tmp}/gmb-3d-assets-$$"

QUIET=0
KEEP=0
EXTRA_DIRS=()
while [ $# -gt 0 ]; do
  case "$1" in
    --quiet) QUIET=1; shift ;;
    --dir) EXTRA_DIRS+=("${2:-}"); shift 2 ;;
    --keep-work) KEEP=1; shift ;;
    -h|--help) sed -n '2,40p' "$0"; exit 0 ;;
    *) echo "check_3d_assets: argomento non riconosciuto: $1" >&2; exit 2 ;;
  esac
done
say() { [ "$QUIET" = "1" ] || echo "$@"; }
err() { echo "check_3d_assets: $*" >&2; }

mkdir -p "$WORK" || exit 2
cleanup() { [ "$KEEP" = "1" ] || rm -rf "$WORK"; }
trap cleanup EXIT

OK=0; FAIL=0; WARN=0; REFS=0; MUT=0
FAILS=""

pass() { OK=$((OK + 1)); say "  OK   $*"; }
fail() { FAIL=$((FAIL + 1)); FAILS="$FAILS$*"$'\n'; echo "  FAIL $*"; }
warn() { WARN=$((WARN + 1)); say "  WARN $*"; }

# ── 0. Il loader vero, compilato fuori dal repo (stessa build di check_3d_oracle.sh) ─────────
if [ ! -f "$BUILD/CMakeCache.txt" ]; then
  say "configuro $BUILD"
  if ! cmake -S "$SRC" -B "$BUILD" -DCMAKE_BUILD_TYPE=Release >"$WORK/configure.log" 2>&1; then
    err "configurazione fallita (vedi $WORK/configure.log)"; exit 2
  fi
fi
if ! cmake --build "$BUILD" --target gmb_3d_oracle -j4 >"$WORK/build.log" 2>&1; then
  err "build di gmb_3d_oracle fallita (vedi $WORK/build.log)"
  grep -E "error:|Error [0-9]" "$WORK/build.log" | head -10 >&2
  exit 2
fi
ORACLE="$BUILD/gmb_3d_oracle"
[ -x "$ORACLE" ] || { err "oracolo non trovato: $ORACLE"; exit 2; }

# ── 1. Raccolta degli asset ────────────────────────────────────────────────────────────────
roots=("$REPO/shared" "$REPO/Samples3D")
for d in ${EXTRA_DIRS[@]+"${EXTRA_DIRS[@]}"}; do [ -n "$d" ] && roots+=("$d"); done
ASSETS=()
while IFS= read -r f; do [ -n "$f" ] && ASSETS+=("$f"); done < <(
  find "${roots[@]}" -type f -name '*.gmbscene' \
       -not -path '*/bin/*' -not -path '*/build/*' -not -path '*/.git/*' 2>/dev/null | sort)
if [ ${#ASSETS[@]} -eq 0 ]; then
  err "nessun .gmbscene trovato sotto: ${roots[*]}"
  exit 2
fi
say "check_3d_assets: ${#ASSETS[@]} documenti .gmbscene"

# Il convertitore serve solo per i mesh: si copia fuori dal repo (nessun output in tools/).
CONV="$REPO/tools/basic/obj2gmbscene.bas"
CONV_WORK="$WORK/obj2gmbscene.bas"
[ -f "$CONV" ] && cp "$CONV" "$CONV_WORK"

kind_of() {   # kind_of FILE -> sectors | mesh | "" (letto dal documento, non indovinato)
  sed -n 's/.*"kind"[[:space:]]*:[[:space:]]*"\([a-zA-Z0-9_-]*\)".*/\1/p' "$1" | head -1
}

# ── 2. LOAD / MESH ────────────────────────────────────────────────────────────────────────
for f in "${ASSETS[@]}"; do
  rel="${f#$REPO/}"
  kind="$(kind_of "$f")"
  case "$kind" in
    sectors)
      out="$("$ORACLE" --world "$f" 2>&1)"; rc=$?
      if [ $rc -eq 0 ]; then pass "load $rel"; else fail "load $rel: $out"; fi
      ;;
    mesh)
      if [ ! -f "$CONV_WORK" ]; then fail "mesh $rel: manca il convertitore $CONV"; continue; fi
      out="$(bash "$REPO/tools/sh/gmb_c99native_run.sh" "$CONV_WORK" assets -- --check "$f" 2>&1)"; rc=$?
      if [ $rc -eq 0 ]; then pass "mesh $rel"; else fail "mesh $rel: $(printf '%s' "$out" | grep -E '^\s*(ERR|FAIL|mesh)' | head -3 | tr '\n' ' ')"; fi
      ;;
    *)  fail "schema $rel: campo \"kind\" assente o non riconosciuto (\"$kind\")" ;;
  esac
done

# ── 3. MUTAZIONE: il loader deve RIFIUTARE i documenti rotti ───────────────────────────────
# Base VALIDA minima: 1 texture, 1 settore chiuso da 3 pareti (il loader esige ≥3 pareti prima
# di guardare qualunque altra invariante, quindi ogni caso rompe UN campo solo della base).
mkdir -p "$WORK/mut"
TEX='"textures": [ { "w": 8, "h": 8, "a": "#202020", "b": "#404040", "checker": 4 } ]'
WALLS='"walls": [ { "x0": 0, "y0": 0, "x1": 32, "y1": 0, "to": -1, "tex": 0 },
                   { "x0": 32, "y0": 0, "x1": 0, "y1": 32, "to": -1, "tex": 0 },
                   { "x0": 0, "y0": 32, "x1": 0, "y1": 0, "to": -1, "tex": 0 } ]'
sec() { printf '  "sectors": [ { "floor": %s, "ceil": %s, "floorTex": 0, "ceilTex": 0, %s } ] }\n' "$1" "$2" "$3"; }
{ printf '{ "format": "gmb-3d", "version": 2, "kind": "sectors",\n  %s,\n' "$TEX"; sec 0 32 "$WALLS"; } > "$WORK/mut/version2.gmbscene"
{ printf '{ "format": "gmb-3d", "version": 1, "kind": "mesh", "objects": [] }\n'; } > "$WORK/mut/kind_mesh.gmbscene"
{ printf '{ "format": "other", "version": 1, "kind": "sectors",\n  %s,\n' "$TEX"; sec 0 32 "$WALLS"; } > "$WORK/mut/format_other.gmbscene"
{ printf '{ "format": "gmb-3d", "version": 1, "kind": "sectors",\n  %s,\n' "$TEX"; sec 64 32 "$WALLS"; } > "$WORK/mut/ceil_below_floor.gmbscene"
BADW='"walls": [ { "x0": 0, "y0": 0, "x1": 32, "y1": 0, "to": -1, "tex": 0 },
                   { "x0": 32, "y0": 0, "x1": 0, "y1": 32, "to": -1, "tex": 0 },
                   { "x0": 0, "y0": 32, "x1": 0, "y1": 0, "to": 9, "tex": 0 } ]'
{ printf '{ "format": "gmb-3d", "version": 1, "kind": "sectors",\n  %s,\n' "$TEX"; sec 0 32 "$BADW"; } > "$WORK/mut/wall_to_range.gmbscene"
for m in "$WORK"/mut/*.gmbscene; do
  MUT=$((MUT + 1))
  out="$("$ORACLE" --world "$m" 2>&1)"; rc=$?
  name="$(basename "$m" .gmbscene)"
  if [ $rc -eq 0 ]; then
    fail "mutazione $name: il loader ACCETTA un documento rotto (gate vuoto)"
  elif ! printf '%s' "$out" | grep -qiE "sectors|wall|tex|kind|version|format|ceil|floor|to"; then
    fail "mutazione $name: rifiutato senza un messaggio utile: $out"
  else
    pass "mutazione $name → $(printf '%s' "$out" | sed 's/^WORLD-ERR [^:]*: //' | head -1)"
  fi
done

# ── 4. RIFERIMENTI degli asset citati dai programmi ────────────────────────────────────────
# Due forme sole, entrambe relative alla cartella del programma (come a runtime):
#   WORLD LOAD "worlds/demo.gmbscene"     TEXTURE "FoliageAlpha.png" / SCENE TEXTURE "…"
PROGRAMS=()
while IFS= read -r f; do [ -n "$f" ] && PROGRAMS+=("$f"); done < <(
  find "$REPO/shared/samples/3d" "$REPO/shared/minitests/3d" "$REPO/Samples3D" \
       -type f -name '*.bas' -not -path '*/bin/*' 2>/dev/null | sort)
mkdir -p "$WORK/strip"
for p in "${PROGRAMS[@]}"; do
  pdir="$(dirname "$p")"
  relp="${p#$REPO/}"
  # Solo CODICE: le citazioni nelle intestazioni (`' … "file.png" …`) sono prosa, non
  # riferimenti. Il commento BASIC inizia con `'` (nessuna stringa dei sample 3D lo contiene).
  code="$WORK/strip/$(printf '%s' "$relp" | tr '/' '_')"
  sed "s/'.*$//" "$p" > "$code"
  # Un caso NEGATIVO può citare di proposito un file che non esiste: la riga
  # `' ASSET-REFS: allow-missing <nome>…` lo dichiara e il gate lo salta (non lo indovina).
  ALLOW="$(sed -n 's/.*ASSET-REFS:[[:space:]]*allow-missing[[:space:]]*//p' "$p" | tr ' ' '\n' | sed '/^$/d')"
  allowed() { printf '%s\n' "$ALLOW" | grep -qxF "$1"; }
  # WORLD LOAD "<file>"
  while IFS= read -r ref; do
    [ -n "$ref" ] || continue
    REFS=$((REFS + 1))
    case "$ref" in
      # le MiniTest caricano la mappa della loro cartella `worlds/`
      *) if [ -f "$pdir/$ref" ]; then
           pass "ref $relp → $ref"
         else
           fail "ref $relp → $ref: file assente (atteso in $pdir)"
         fi ;;
    esac
  done < <(sed -n 's/.*WORLD[[:space:]][[:space:]]*LOAD[[:space:]][[:space:]]*"\([^"]*\)".*/\1/p' "$code" | sort -u)
  # TEXTURE "<file>" (solo immagini: le texture procedurali sono numeri)
  while IFS= read -r ref; do
    [ -n "$ref" ] || continue
    if allowed "$(basename "$ref")"; then
      say "  SKIP tex $relp → $ref (caso negativo dichiarato: ASSET-REFS allow-missing)"
      continue
    fi
    REFS=$((REFS + 1))
    if [ -f "$pdir/$ref" ]; then
      pass "tex $relp → $ref"
    else
      fail "tex $relp → $ref: immagine assente (attesa in $pdir)"
    fi
  done < <(sed -n 's/.*TEXTURE[[:space:]][[:space:]]*"\([^"]*\)".*/\1/p' "$code" | grep -E '\.(png|PNG|jpg|JPG|bmp|BMP)$' | sort -u)
done

# ── 5. ORFANI (WARN): un .gmbscene sectors che nessun programma carica ────────────────────
CORPUS="$WORK/programs.txt"
: > "$CORPUS"
for p in ${PROGRAMS[@]+"${PROGRAMS[@]}"}; do cat "$p" >> "$CORPUS"; done
for f in "${ASSETS[@]}"; do
  [ "$(kind_of "$f")" = "sectors" ] || continue
  base="$(basename "$f")"
  if ! grep -q "$base" "$CORPUS" 2>/dev/null; then
    warn "orfano ${f#$REPO/}: nessun programma lo carica"
  fi
done

# ── Riepilogo ─────────────────────────────────────────────────────────────────────────────
say ""
say "asset: ${#ASSETS[@]} documenti · $OK ok · $WARN warn · $REFS riferimenti · $MUT mutazioni"
if [ "$FAIL" -gt 0 ]; then
  echo "check_3d_assets: $FAIL FAIL" >&2
  printf '%s' "$FAILS" | sed 's/^/  /' >&2
  [ "$KEEP" = "1" ] && say "cartella di lavoro: $WORK"
  exit 1
fi
say "check_3d_assets: PASS (asset validi, loader che rifiuta i rotti)"
exit 0
