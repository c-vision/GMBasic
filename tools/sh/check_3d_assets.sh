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
#   2. MESH    ogni `.gmbscene` con `kind:"mesh"` passa dal LOADER VERO: `gmb_3d_oracle --mesh`
#              chiama `gmb_scene_load`, la funzione di `SCENE LOAD` (P8/M-MESH). Deve uscirne
#              geometria non vuota; i conteggi dichiarati sono stampati (`MESH-OK … verts= tris=`).
#              I `.glb`/`.gltf` del repository passano da `gltfdump --check` (mode 4/5/6,
#              POSITION, accessor dentro i bufferView/buffer: ciò che il runtime sa caricare)
#              e, per i materiali, due cose che si scoprivano solo eseguendo:
#              - le immagini ESTERNE citate dalle baseColorTexture devono esistere accanto
#                al modello (un PNG mancante è il difetto che il loader scopre a runtime);
#              - quanti slot del banco texture serve il modello: una riga `SLOTS n` lo dice,
#                e un modello che ne chiede più di GMB_3D_SCENE_TEXTURE_SLOTS (8) non entra
#                MAI nella scena, quindi il gate lo segnala prima del `SCENE LOAD`.
#   3. MUTAZIONE   7 documenti volutamente rotti (versione, kind, soffitto<=pavimento, `to`
#              fuori range, indice texture fuori range) più 2 glTF rotti (baseColorTexture con
#              file assente, modello che chiede 9 slot) DEVONO essere rifiutati. Se il loader
#              o l'ispettore ne accettassero uno, il gate è vuoto e il gate FALLISCE: è la
#              prova che non è finto.
#   4. RIFERIMENTI  ogni `WORLD LOAD "x"`, `TEXTURE "x.png"` e la forma a slot
#              `SCENE TEXTURE n, "x.png"` nei programmi 3D (shared/samples/3d,
#              shared/minitests/3d, Samples3D) deve puntare a un file che esiste davvero
#              (relativo alla cartella del programma, come a runtime).
#   4bis. SLOT   ogni programma 3D dichiara quanti slot del banco consuma: le immagini
#              DISTINTE dei suoi `SCENE LOAD` (il runtime le condivide: due LOAD dello stesso
#              modello o di modelli sullo stesso PNG occupano uno slot solo), le immagini
#              incorporate nel documento (una per caricamento) e gli slot nominati da
#              `SCENE TEXTURE n, …`. Il banco è UNO per la scena e `SCENE RESET` non lo
#              libera (azzera la geometria, non le immagini), quindi il conto di un programma
#              è la sua richiesta vera: oltre GMB_3D_SCENE_TEXTURE_SLOTS il modello non
#              entrerà MAI, e il gate lo dice ora.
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
    -h|--help) sed -n '2,54p' "$0"; exit 0 ;;
    *) echo "check_3d_assets: argomento non riconosciuto: $1" >&2; exit 2 ;;
  esac
done
say() { [ "$QUIET" = "1" ] || echo "$@"; }
err() { echo "check_3d_assets: $*" >&2; }

mkdir -p "$WORK" || exit 2
cleanup() { [ "$KEEP" = "1" ] || rm -rf "$WORK"; }
trap cleanup EXIT

OK=0; FAIL=0; WARN=0; REFS=0; MUT=0; SCENES=0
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
if ! cmake --build "$BUILD" --target gmb_3d_oracle gltfdump -j4 >"$WORK/build.log" 2>&1; then
  err "build di gmb_3d_oracle/gltfdump fallita (vedi $WORK/build.log)"
  grep -E "error:|Error [0-9]" "$WORK/build.log" | head -10 >&2
  exit 2
fi
ORACLE="$BUILD/gmb_3d_oracle"
GLTFDUMP="$BUILD/gltfdump"
[ -x "$ORACLE" ] || { err "oracolo non trovato: $ORACLE"; exit 2; }
[ -x "$GLTFDUMP" ] || { err "ispettore glTF non trovato: $GLTFDUMP"; exit 2; }
# L'ispettore glTF si prova su un GLB minimo che scrive lui stesso in $WORK (mai nel repo):
# senza questa prova il tool potrebbe essere rotto e il gate non se ne accorgerebbe.
if "$GLTFDUMP" --selftest "$WORK" >"$WORK/gltfdump.log" 2>&1; then
  pass "gltfdump --selftest ($(sed -n 's/^GLT-OK //p' "$WORK/gltfdump.log" | head -1))"
else
  fail "gltfdump --selftest: $(tail -2 "$WORK/gltfdump.log" | tr '\n' ' ')"
fi

# ── 1. Raccolta degli asset ────────────────────────────────────────────────────────────────
roots=("$REPO/shared" "$REPO/Samples3D")
for d in ${EXTRA_DIRS[@]+"${EXTRA_DIRS[@]}"}; do [ -n "$d" ] && roots+=("$d"); done
# Il banco texture della scena: il numero UNICO sta nell'header (gmb_3d.h), non si riscrive qui.
BANK="$(sed -n 's/^#define GMB_3D_SCENE_TEXTURE_SLOTS \([0-9][0-9]*\).*/\1/p' "$SRC/include/gmb_3d.h" | head -1)"
[ -n "$BANK" ] || { err "GMB_3D_SCENE_TEXTURE_SLOTS non trovata in $SRC/include/gmb_3d.h"; exit 2; }
# Modello ispezionato (path assoluto) → slot che chiede, dalla riga `SLOTS … totale=N su M` di
# gltfdump. La riempie 2bis, la legge 4bis: i numeri vengono dall'ispettore, non da una stima.
SLOTMAP="$WORK/model-slots.tsv"; : > "$SLOTMAP"
# Palette per modello e immagini baseColor (chiavi di condivisione): il conto per
# scena deduplica le immagini, come fa il runtime da P8/TEX-SHARE.
PALMAP="$WORK/model-palette.tsv"; : > "$PALMAP"
IMGMAP="$WORK/model-images.tsv"; : > "$IMGMAP"
ASSETS=()
while IFS= read -r f; do [ -n "$f" ] && ASSETS+=("$f"); done < <(
  find "${roots[@]}" -type f -name '*.gmbscene' \
       -not -path '*/bin/*' -not -path '*/build/*' -not -path '*/.git/*' 2>/dev/null | sort)
if [ ${#ASSETS[@]} -eq 0 ]; then
  err "nessun .gmbscene trovato sotto: ${roots[*]}"
  exit 2
fi
say "check_3d_assets: ${#ASSETS[@]} documenti .gmbscene"

# I mesh non passano più dal convertitore BASIC (`obj2gmbscene.bas` resta lo strumento che
# PRODUCE i documenti): la validazione è del runtime, la stessa di `SCENE LOAD`.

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
      # LOADER VERO (SCENE LOAD): nessuna seconda copia delle regole in shell o nel convertitore.
      out="$("$ORACLE" --mesh "$f" 2>&1)"; rc=$?
      if [ $rc -eq 0 ]; then pass "mesh $rel ($(printf '%s' "$out" | sed 's/^MESH-OK [^ ]* //'))"
      else fail "mesh $rel: $out"; fi
      ;;
    *)  fail "schema $rel: campo \"kind\" assente o non riconosciuto (\"$kind\")" ;;
  esac
done

# ── 2bis. GLB/glTF: ispezione con gltfdump ───────────────────────────────────────────────
# Il runtime carica GLB e `.gltf` con `SCENE LOAD`, quindi un file che viola le sue regole
# (mode fuori 4/5/6, accessor fuori dal buffer) è un asset rotto che il gate deve vedere adesso.
GLBS=()
while IFS= read -r f; do [ -n "$f" ] && GLBS+=("$f"); done < <(
  find "${roots[@]}" -type f \( -name '*.glb' -o -name '*.gltf' \) \
       -not -path '*/bin/*' -not -path '*/build/*' -not -path '*/.git/*' 2>/dev/null | sort)
for f in ${GLBS[@]+"${GLBS[@]}"}; do
  out="$("$GLTFDUMP" "$f" --check 2>&1)"; rc=$?
  rel="${f#$REPO/}"
  # `SLOTS … totale=N su M`: gli slot texture che il modello chiede (immagini baseColor
  # distinte + palette) contro quelli del banco. Il numero arriva dall'ispettore, non da
  # una costante riscritta qui.
  slotinfo="$(printf '%s' "$out" | sed -n 's/^SLOTS [0-9]* palette=[0-9]* totale=\([0-9]*\) su \([0-9]*\) .*/\1\/\2/p' | head -1)"
  [ -n "$slotinfo" ] && printf '%s\t%s\n' "$f" "${slotinfo%%/*}" >> "$SLOTMAP"
  pal="$(printf '%s' "$out" | sed -n 's/^SLOTS [0-9]* palette=\([0-9]*\) totale=.*/\1/p' | head -1)"
  [ -n "$pal" ] && printf '%s\t%s\n' "$f" "$pal" >> "$PALMAP"
  while IFS= read -r uri; do
    [ -n "$uri" ] && printf '%s\t%s\n' "$f" "$uri" >> "$IMGMAP"
  done < <(printf '%s\n' "$out" | sed -n 's/^IMG //p')
  # Immagini non-baseColor mancanti: il runtime non le legge, quindi WARN (non bloccano).
  while IFS= read -r w; do [ -n "$w" ] && warn "gltf $rel: ${w#WARN }"; done \
    < <(printf '%s' "$out" | grep '^WARN' || true)
  if [ $rc -eq 0 ]; then
    pass "gltf $rel ($(printf '%s' "$out" | grep -c 'primitives\[') primitive, slot ${slotinfo:-?} texture)"
  else
    fail "gltf $rel: $(printf '%s' "$out" | grep '^FAIL' | head -2 | tr '\n' ' ')"
  fi
done
[ ${#GLBS[@]} -eq 0 ] && say "  (nessun .glb/.gltf nel repository: il runtime li carica, la selftest prova l'ispettore)"

# ── 2ter. MUTAZIONE glTF: l'ispettore deve RIFIUTARE i modelli rotti ───────────────────────
# Le due cose nuove (immagine baseColor assente, modello più grande del banco) si provano
# come le mutazioni dei documenti: se l'ispettore le ACCETTASSE, il controllo sarebbe finto.
# I file si scrivono in $WORK (mai nel repo).
mkdir -p "$WORK/mutgltf"
GLTF_BASE='"asset": { "version": "2.0" },
 "scene": 0, "scenes": [ { "nodes": [0] } ], "nodes": [ { "mesh": 0 } ],
 "bufferViews": [ { "buffer": 0, "byteOffset": 0, "byteLength": 36 } ],
 "buffers": [ { "uri": "qualunque.bin", "byteLength": 36 } ],
 "accessors": [ { "bufferView": 0, "componentType": 5126, "count": 3, "type": "VEC3" },
                { "bufferView": 0, "componentType": 5123, "count": 3, "type": "SCALAR" } ],
 "samplers": [ {} ]'
PRIM='"meshes": [ { "primitives": [ { "attributes": { "POSITION": 0 }, "indices": 1, "mode": 4, "material": 0 } ] } ]'
# (a) baseColorTexture che punta a un PNG che non c'è: il loader fallirebbe al LOAD.
{ printf '{ %s,\n %s,\n "images": [ { "uri": "manca.png" } ],\n "textures": [ { "source": 0, "sampler": 0 } ],\n "materials": [ { "pbrMetallicRoughness": { "baseColorTexture": { "index": 0 } } } ]\n}\n' \
    "$GLTF_BASE" "$PRIM"; } > "$WORK/mutgltf/immagine_assente.gltf"
# (b) 9 immagini distinte con 9 materiali: 9 slot su 8, il modello non entra MAI.
IMGS=""; TXS=""; MTS=""
for i in $(seq 1 9); do
  [ -n "$IMGS" ] && IMGS="$IMGS, "
  IMGS="$IMGS""{ \"uri\": \"data:image/png;base64,AAAA$i\" }"
  [ -n "$TXS" ] && TXS="$TXS, "
  TXS="$TXS""{ \"source\": $((i - 1)), \"sampler\": 0 }"
  [ -n "$MTS" ] && MTS="$MTS, "
  MTS="$MTS""{ \"pbrMetallicRoughness\": { \"baseColorTexture\": { \"index\": $((i - 1)) } } }"
done
{ printf '{ %s,\n %s,\n "images": [ %s ],\n "textures": [ %s ],\n "materials": [ %s ]\n}\n' \
    "$GLTF_BASE" "$PRIM" "$IMGS" "$TXS" "$MTS"; } > "$WORK/mutgltf/nove_slot.gltf"
for g in "$WORK"/mutgltf/*.gltf; do
  MUT=$((MUT + 1))
  name="$(basename "$g" .gltf)"
  out="$("$GLTFDUMP" "$g" --check 2>&1)"; rc=$?
  if [ $rc -eq 0 ]; then
    fail "mutazione gltf $name: gltfdump ACCETTA un modello rotto (gate vuoto)"
  elif ! printf '%s' "$out" | grep -qE '^FAIL .*(file assente|slot texture|immagine valida)'; then
    fail "mutazione gltf $name: rifiutato senza un messaggio utile: $(printf '%s' "$out" | head -2 | tr '\n' ' ')"
  else
    pass "mutazione gltf $name → $(printf '%s' "$out" | grep '^FAIL' | head -1 | sed 's/^FAIL //')"
  fi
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
# Mesh rotte: indice fuori range e geometria vuota DEVONO essere rifiutate da `--mesh`.
{ printf '{ "format": "gmb-3d", "version": 1, "kind": "mesh", "vertices": [0,0,0,0,0, 1,0,0,0,0, 0,1,0,0,0], "tris": [0,1,7] }\n'; } > "$WORK/mut/mesh_badindex.gmbscene"
{ printf '{ "format": "gmb-3d", "version": 1, "kind": "mesh", "vertices": [], "tris": [] }\n'; } > "$WORK/mut/mesh_empty.gmbscene"
{ printf '{ "format": "other", "version": 1, "kind": "sectors",\n  %s,\n' "$TEX"; sec 0 32 "$WALLS"; } > "$WORK/mut/format_other.gmbscene"
{ printf '{ "format": "gmb-3d", "version": 1, "kind": "sectors",\n  %s,\n' "$TEX"; sec 64 32 "$WALLS"; } > "$WORK/mut/ceil_below_floor.gmbscene"
BADW='"walls": [ { "x0": 0, "y0": 0, "x1": 32, "y1": 0, "to": -1, "tex": 0 },
                   { "x0": 32, "y0": 0, "x1": 0, "y1": 32, "to": -1, "tex": 0 },
                   { "x0": 0, "y0": 32, "x1": 0, "y1": 0, "to": 9, "tex": 0 } ]'
{ printf '{ "format": "gmb-3d", "version": 1, "kind": "sectors",\n  %s,\n' "$TEX"; sec 0 32 "$BADW"; } > "$WORK/mut/wall_to_range.gmbscene"
for m in "$WORK"/mut/*.gmbscene; do
  MUT=$((MUT + 1))
  # Un caso mesh si prova con `--mesh` (la stessa strada degli asset mesh): gli altri con --world.
  if [ "$(kind_of "$m")" = "mesh" ]; then out="$("$ORACLE" --mesh "$m" 2>&1)"; else out="$("$ORACLE" --world "$m" 2>&1)"; fi
  rc=$?
  name="$(basename "$m" .gmbscene)"
  if [ $rc -eq 0 ]; then
    fail "mutazione $name: il loader ACCETTA un documento rotto (gate vuoto)"
  elif ! printf '%s' "$out" | grep -qiE "sectors|wall|tex|kind|version|format|ceil|floor|to|mesh|vert|tri|indice|geomet"; then
    fail "mutazione $name: rifiutato senza un messaggio utile: $out"
  else
    pass "mutazione $name → $(printf '%s' "$out" | sed -E 's/^(WORLD|MESH)-ERR [^:]*: //' | head -1)"
  fi
done

# ── 4. RIFERIMENTI degli asset citati dai programmi ────────────────────────────────────────
# Tre forme, tutte relative alla cartella del programma (come a runtime):
#   WORLD LOAD "worlds/demo.gmbscene"     TEXTURE "FoliageAlpha.png"
#   SCENE TEXTURE 2, "sky.png"            slot 1..8; la variante numerica `SCENE TEXTURE 1, 4`
#                                         è una scacchiera procedurale e non cita file
PROGRAMS=()
while IFS= read -r f; do [ -n "$f" ] && PROGRAMS+=("$f"); done < <(
  find "$REPO/shared/samples/3d" "$REPO/shared/minitests/3d" "$REPO/Samples3D" \
       ${EXTRA_DIRS[@]+"${EXTRA_DIRS[@]}"} \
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
  # L'elenco accetta sia gli spazi sia le virgole (`sky-sunset.png, terrain-grass.png`) e i
  # nomi si confrontano interi con `grep -qxF`: senza togliere la virgola il nome che la
  # precede (`sky-sunset.png,`) non combacerebbe e diventerebbe un ref obbligatorio.
  ALLOW="$(sed -n 's/.*ASSET-REFS:[[:space:]]*allow-missing[[:space:]]*//p' "$p" | tr ' ,' '\n' | sed '/^$/d')"
  allowed() { printf '%s\n' "$ALLOW" | grep -qxF "$1"; }
  # WORLD LOAD "<file>"
  while IFS= read -r ref; do
    [ -n "$ref" ] || continue
    REFS=$((REFS + 1))
    if [ -f "$pdir/$ref" ]; then
      pass "ref $relp → $ref"
    else
      fail "ref $relp → $ref: file assente (atteso in $pdir)"
    fi
  done < <(sed -n 's/.*WORLD[[:space:]][[:space:]]*LOAD[[:space:]][[:space:]]*"\([^"]*\)".*/\1/p' "$code" | sort -u)
  # TEXTURE "<file>" e SCENE TEXTURE n, "<file>" (solo immagini: la forma a slot con un
  # numero al posto della stringa, `SCENE TEXTURE 1, 4`, è una texture procedurale).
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
  done < <(sed -nE 's/.*TEXTURE[[:space:]]+([0-9]+[[:space:]]*,[[:space:]]*)?"([^"]*)".*/\2/p' "$code" \
           | grep -E '\.(png|PNG|jpg|JPG|bmp|BMP)$' | sort -u)
  # SCENE LOAD "<file>" [, o] (P8/M-MESH: OBJ, gmbscene mesh, GLB)
  while IFS= read -r ref; do
    [ -n "$ref" ] || continue
    if allowed "$(basename "$ref")"; then
      say "  SKIP mesh $relp → $ref (caso negativo dichiarato: ASSET-REFS allow-missing)"
      continue
    fi
    REFS=$((REFS + 1))
    if [ -f "$pdir/$ref" ]; then
      pass "mesh $relp → $ref"
    else
      fail "mesh $relp → $ref: modello assente (atteso in $pdir)"
    fi
  done < <(sed -n 's/.*SCENE[[:space:]][[:space:]]*LOAD[[:space:]][[:space:]]*"\([^"]*\)".*/\1/p' "$code" | sort -u)
  # ── 4bis. SLOT del banco: la richiesta di QUESTA scena ─────────────────────────────
  # Il banco è uno e non si libera (`SCENE RESET` azzera la geometria, non le immagini),
  # quindi la richiesta è la SOMMA: ogni `SCENE LOAD` costa i suoi slot a ogni occorrenza,
  # ogni `SCENE TEXTURE n, …` occupa lo slot n (la forma senza numero scrive nello slot
  # CORRENTE e non ne aggiunge uno, quindi conta solo se nessuno slot è nominato).
  named="$(sed -nE 's/.*SCENE[[:space:]]+TEXTURE[[:space:]]+([0-9]+)[[:space:]]*,.*/\1/p' "$code" | sort -un)"
  n_named=0
  [ -n "$named" ] && n_named="$(printf '%s\n' "$named" | wc -l | tr -d ' ')"
  if [ "$n_named" -eq 0 ] && grep -qE 'SCENE[[:space:]]+TEXTURE[[:space:]]+[^0-9[:space:]]' "$code"; then
    n_named=1   # forma a un argomento: slot corrente, che nasce sullo slot 1
  fi
  # Il runtime CONDIVIDE le immagini: due LOAD dello stesso modello (o di modelli che
  # puntano allo stesso PNG) occupano lo slot una volta sola. Quindi si contano le
  # immagini DISTINTE del programma (chiave = file canonico, relativo alla cartella del
  # MODELLO) più le immagini incorporate nel documento (una per caricamento: non hanno
  # un file da condividere) e la palette di ogni caricamento.
  kset="$WORK/kset-$(printf '%s' "$relp" | tr '/' '_')"; : > "$kset"
  n_embedded=0; n_pal=0; model_list=""
  while IFS= read -r ref; do
    [ -n "$ref" ] || continue
    model="$pdir/$ref"
    mdir="$(dirname "$ref")"
    while IFS= read -r uri; do
      case "$uri" in
        embedded:*) n_embedded=$((n_embedded + 1)) ;;   # dentro il modello: mai condivisa
        *) printf '%s\n' "$(realpath "$pdir/$mdir/$uri" 2>/dev/null || printf '%s' "$pdir/$mdir/$uri")" >> "$kset" ;;
      esac
    done < <(awk -F'\t' -v p="$model" '$1==p{print $2}' "$IMGMAP" 2>/dev/null)
    pal="$(awk -F'\t' -v p="$model" '$1==p{print $2; exit}' "$PALMAP" 2>/dev/null)"
    case "$pal" in ''|*[!0-9]*) pal=0 ;; esac
    n_pal=$((n_pal + pal))
    [ "$pal" -gt 0 ] && model_list="$model_list $ref(+palette)"
  done < <(sed -n 's/.*SCENE[[:space:]][[:space:]]*LOAD[[:space:]][[:space:]]*"\([^"]*\)".*/\1/p' "$code")
  n_shared="$(sort -u "$kset" | sed '/^$/d' | wc -l | tr -d ' ')"
  n_models=$((n_shared + n_embedded + n_pal))
  if [ "$n_named" -gt 0 ] || [ "$n_models" -gt 0 ]; then
    SCENES=$((SCENES + 1))
    need=$((n_named + n_models))
    detail="$n_named da SCENE TEXTURE + $n_shared immagini + $n_embedded incorporate + $n_pal palette"
    if [ "$need" -gt "$BANK" ]; then
      fail "scena $relp: $need slot texture su $BANK ($detail): un modello non entra nel banco"
    else
      pass "scena $relp: $need/$BANK slot texture ($detail)"
    fi
  fi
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
say "asset: ${#ASSETS[@]} documenti · ${#GLBS[@]} gltf · $SCENES scene · $OK ok · $WARN warn · $REFS riferimenti · $MUT mutazioni"
if [ "$FAIL" -gt 0 ]; then
  echo "check_3d_assets: $FAIL FAIL" >&2
  printf '%s' "$FAILS" | sed 's/^/  /' >&2
  [ "$KEEP" = "1" ] && say "cartella di lavoro: $WORK"
  exit 1
fi
say "check_3d_assets: PASS (asset validi, loader che rifiuta i rotti)"
exit 0
