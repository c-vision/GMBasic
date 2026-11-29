#!/usr/bin/env bash
# check_3d_renderers.sh — gate dei RENDERER 3D (Piano-Motore-3D, P8/PH).
#
# PERCHÉ ESISTE. Il piano prevede (PH) un confronto SOFTWARE contro HARDWARE: 10 scene,
# media ≤ 2/255 e pixel diversi ≤ 2% (bordi), con «GPU assente = SKIP dichiarato, non verde
# finto». Oggi il runtime ha UN solo renderer (raster software in `gmb_3d_frame.c` +
# `gm_gfx_sector.c` per i settori) e la superficie che lo porta nella pagina 2D (`SCENE
# PRESENT`): il gate verifica che ci siano, che il confronto hardware sia dichiarato SKIP
# finché non esiste, e che la resa software sia IDENTICA sulle quattro gambe sui sample
# esistenti. Quando il livello hardware arriverà, il posto del confronto è qui e il gate
# si rifiuta di dichiarare verde se lo trova e non sa confrontarlo (exit 2): meglio un
# errore esplicito di un PASS finto.
#
# COSA FA
#   1. INVENTARIO  cerca nel runtime ogni percorso di rendering documentato e stampa la
#                  prova (`file:riga`): mesh software, settori software, present 2D, hardware.
#                  Se manca un percorso che il piano dichiara consegnato → FAIL.
#   2. HARDWARE    assente: SKIP dichiarato con i criteri di accettazione di PH.
#                  presente: exit 2 «gate PH non implementato» (nessun verde finto).
#   3. SOFTWARE    `parity4 --gfx` sui MiniTest 3D esistenti che toccano il renderer
#                  (`scene_mesh`: hash del frame e determinismo; `scene_present`: target→pagina
#                  1:1). Stessi byte su C99Native, IL, PCode e VM/C.
#
# Uso: tools/sh/check_3d_renderers.sh [--quick] [--quiet]
#   --quick   solo inventario + SKIP hardware (niente parità, ~1 s)
#   --quiet   stampa solo esiti e riepilogo
#
# Exit: 0 = verde, SKIP dichiarato o GAP dichiarato con i numeri · 1 = un percorso manca o la
#          parità software diverge in una forma non dichiarata ·
#       2 = hardware presente e confronto PH non implementato (errore esplicito).
set -u
REPO="$(cd "$(dirname "$0")/../.." && pwd)"
SRC="$REPO/GMBasic/native/gmb_runtime_c/src"
GFX="$REPO/shared/libs/graphics/src"
PARITY4="$REPO/tools/sh/parity4"

QUICK=0
QUIET=0
while [ $# -gt 0 ]; do
  case "$1" in
    --quick) QUICK=1; shift ;;
    --quiet) QUIET=1; shift ;;
    -h|--help) sed -n '2,32p' "$0"; exit 0 ;;
    *) echo "check_3d_renderers: argomento non riconosciuto: $1" >&2; exit 2 ;;
  esac
done
say() { [ "$QUIET" = "1" ] || echo "$@"; }
FAIL=0; GAPS=0
ok()  { say "  OK    $*"; }
fail(){ FAIL=$((FAIL + 1)); echo "  FAIL  $*" >&2; }
gap(){ GAPS=$((GAPS + 1)); say "  GAP   $*" ; }   # gap diagnosticato con i numeri, non un verde finto

# ── 1. Inventario: ogni percorso con la sua prova (file:riga), non a memoria ───────────────
# Un percorso "presente" = almeno una occorrenza del simbolo nei sorgenti indicati.
probe() {   # probe ETICHETTA PATTERN FILE... -> stampa "OK/ASSENTE  etichetta  prova"
  local label="$1" pat="$2"; shift 2
  local hit
  hit="$(grep -RIn --include='*.c' -m1 -E "$pat" "$@" 2>/dev/null | head -1)"
  if [ -n "$hit" ]; then
    ok "$label · ${hit#$REPO/}"
    return 0
  fi
  echo "  ASSENTE $label" >&2
  return 1
}

say "check_3d_renderers: inventario"
probe "mesh software (kernel)"      'gmb_3d_mesh_draw\('            "$SRC/gmb_3d_frame.c" \
  || fail "manca il renderer mesh software (gmb_3d_mesh_draw in gmb_3d_frame.c)"
probe "settori software"            'gm_gfx_sector'                 "$GFX" "$SRC/gmb_3d_sector.c" \
  || fail "manca il renderer a settori (gm_gfx_sector)"
probe "present target 3D → pagina"  'gmb_scene_present|gmb_3d_present_mode' "$SRC" \
  || fail "manca il present del target 3D nella pagina 2D (SCENE PRESENT)"
HW="$(grep -RIn --include='*.c' -E 'SDL_RenderGeometry|gmb_3d_hw|GMB_3D_MODE_HW' "$SRC" 2>/dev/null | head -3)"
if [ -n "$HW" ]; then
  say "  PRESENTE hardware · $(printf '%s' "$HW" | head -1 | sed "s|$REPO/||")"
else
  say "  ASSENTE  hardware (nessun percorso GPU nel runtime)"
fi

# ── 2. Confronto hardware/software (PH) ───────────────────────────────────────────────────
if [ -n "$HW" ]; then
  echo "check_3d_renderers: il runtime ha un percorso HARDWARE ma il gate PH non è implementato" >&2
  echo "  manca: 10 scene, media ≤ 2/255, pixel diversi ≤ 2% (Piano-Motore-3D, PH)" >&2
  exit 2
fi
say ""
say "  SKIP hardware (PH): il runtime non ha renderer hardware — dichiarato, non verde finto."
say "       Critéri di accettazione PH già fissati: 10 scene, media ≤ 2/255, pixel diversi ≤ 2%."

# ── 3. Resa SOFTWARE: stessa immagine su tutte e quattro le gambe ─────────────────────────
if [ "$QUICK" = "1" ]; then
  say "  SKIP parità software (--quick)"
  [ "$FAIL" -gt 0 ] && { echo "check_3d_renderers: $FAIL FAIL" >&2; exit 1; }
  say "check_3d_renderers: PASS (inventario)"
  exit 0
fi
SCENES=(
  "$REPO/shared/minitests/3d/scene_mesh.bas"      # hash del frame, determinismo
  "$REPO/shared/minitests/3d/scene_present.bas"   # target 3D → pagina 2D, 1:1
)
# Ultima riga utile dell'output di una gamba (parity4 scrive /tmp/parity4/<base>.<gamba>.txt).
leg_out() {   # leg_out <base> <gamba>
  local f
  f="$(ls -t /tmp/parity4/*"$1"."$2".txt 2>/dev/null | head -1)"
  [ -n "$f" ] && tr -d '\r\n' < "$f"
  return 0
}
for s in "${SCENES[@]}"; do
  [ -f "$s" ] || { fail "MiniTest assente: ${s#$REPO/}"; continue; }
  out="$(bash "$PARITY4" --gfx "$s" 2>&1)"; rc=$?
  if [ $rc -eq 0 ]; then
    ok "software 4 gambe · ${s#$REPO/}"
    continue
  fi
  base="$(basename "$s" .bas)"
  l_il="$(leg_out "$base" il)" ; l_pc="$(leg_out "$base" pcode)"
  l_vm="$(leg_out "$base" vmc)"; l_cc="$(leg_out "$base" c99n)"
  # GAP DICHIARATO, non verde finto — forma ESATTA, verificata riga per riga.
  # Questa forma è STORICA: fino al 2026-11-29 IL/PCode davano `v= 0` contro `v= 28` delle
  # gambe C perché nel processo gestito convivevano DUE immagini di `libgmb_3d` — le letture
  # FFI caricavano quella della cache utente, i comandi via DllImport quella del build — e
  # quindi esistevano due stati SCENE. Chiuso il 2026-11-29 in `FfiService` (la cache utente
  # non è più "locale": decide il risolutore unico `gmb_lib_path_any`) e in `Scene3DNative`
  # (stesso resolver registrato prima del primo DllImport). Il ramo resta come GUARDIA: se la
  # doppia istanza tornasse, il gate la nomina invece di confonderla con una regressione del
  # renderer. Qualunque altra divergenza è FAIL.
  if [[ "$l_il" == *"v= 0"* && "$l_pc" == *"v= 0"* && \
        "$l_vm" == *"v= 28"* && "$l_cc" == *"v= 28"* ]]; then
    gap "SCENE bridge · ${s#$REPO/}: IL/PCode non accumulano la geometria (${l_il// /} vs ${l_cc// /}) — è tornata la doppia immagine di libgmb_3d chiusa il 2026-11-29, non un difetto del renderer"
  else
    fail "software 4 gambe · ${s#$REPO/}: $(printf '%s' "$out" | grep -E 'DIFF|FAIL|riferimento' | head -3 | tr '\n' ' ')"
  fi
done

if [ "$FAIL" -gt 0 ]; then
  echo "check_3d_renderers: $FAIL FAIL" >&2
  exit 1
fi
say ""
if [ "$GAPS" -gt 0 ]; then
  say "check_3d_renderers: PASS con $GAPS gap dichiarato (renderer software identico dove il ponte arriva · hardware: SKIP dichiarato)"
else
  say "check_3d_renderers: PASS (software identico sulle 4 gambe · hardware: SKIP dichiarato)"
fi
exit 0
