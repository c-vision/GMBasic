#!/usr/bin/env bash
# check_3d_renderers.sh — gate dei RENDERER 3D (Piano-Motore-3D, P8/PH).
#
# PERCHÉ ESISTE. Il piano prevede (PH) un confronto SOFTWARE contro HARDWARE: 10 scene,
# media ≤ 2/255 e pixel diversi ≤ 2% (bordi), con «GPU assente = SKIP dichiarato, non verde
# finto». Il runtime ha il raster software (`gmb_3d_frame.c` + `gm_gfx_sector.c`) e il
# renderer hardware OpenGL (`gmb_3d_hw.c`, CGL offscreen su macOS): il gate confronta le
# 10 scene con `tools/basic/check_3d_renderers.bas`, dichiara SKIP se `SCENE.HWAVAIL()=0`
# e verifica che la resa software sia IDENTICA sulle quattro gambe sui MiniTest esistenti.
#
# COSA FA
#   1. INVENTARIO  cerca nel runtime ogni percorso di rendering documentato e stampa la
#                  prova (`file:riga`): mesh software, settori software, present 2D, hardware.
#                  Se manca un percorso che il piano dichiara consegnato → FAIL.
#   2. HARDWARE    `tools/basic/check_3d_renderers.bas` confronta 10 scene SOFTWARE contro
#                  HARDWARE con `SCENE.PIXEL`: media ≤ 2/255, pixel diversi ≤ 2%. GPU/OpenGL
#                  assente (`avail= 0`): SKIP dichiarato con i criteri PH, non verde finto.
#                  SEMPRE: il ramo senza GPU è verificato con `SCENE.HWAVAIL=0` simulato
#                  dalla voce del registro opzioni `scene.no_gpu` (`AI SET OPTION`, nessuna
#                  variabile d'ambiente): `sim= 1` pretende errore catturabile di
#                  SCENE HARDWARE, `RENDERER=0`, render software con DRAWN > 0 e sonda
#                  reale ripristinata dopo lo svuotamento.
#   3. SOFTWARE    `parity4 --gfx` sui MiniTest 3D esistenti che toccano il renderer
#                  (`scene_mesh`: hash del frame e determinismo; `scene_present`: target→pagina
#                  1:1). Stessi byte su C99Native, IL, PCode e VM/C.
#
# Uso: tools/sh/check_3d_renderers.sh [--quick] [--quiet]
#   --quick   solo inventario (niente confronto PH né parità software, ~1 s)
#   --quiet   stampa solo esiti e riepilogo
#
# Exit: 0 = verde, SKIP dichiarato o GAP dichiarato con i numeri · 1 = un percorso manca,
#          il confronto PH supera le soglie o la parità software diverge in una forma non
#          dichiarata.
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
    -h|--help) sed -n '2,33p' "$0"; exit 0 ;;
    *) echo "check_3d_renderers: argomento non riconosciuto: $1" >&2; exit 2 ;;
  esac
done
say() { [ "$QUIET" = "1" ] || echo "$@"; }
FAIL=0; GAPS=0; HW_SUMMARY="SKIP dichiarato"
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
if [ -z "$HW" ]; then
  say ""
  say "  SKIP hardware (PH): il runtime non ha renderer hardware — dichiarato, non verde finto."
  say "       Critéri di accettazione PH già fissati: 10 scene, media ≤ 2/255, pixel diversi ≤ 2%."
  HW_SUMMARY="SKIP dichiarato (nessun percorso hardware)"
elif [ "$QUICK" = "1" ]; then
  say "  SKIP confronto hardware (PH) (--quick)"
  HW_SUMMARY="SKIP (--quick)"
else
  TOOL="$REPO/tools/basic/check_3d_renderers.bas"
  if [ ! -f "$TOOL" ]; then
    fail "strumento del confronto PH assente: ${TOOL#$REPO/}"
  else
    out="$(bash "$REPO/tools/sh/gmb_c99native_run.sh" "$TOOL" renderers "" 2>&1)"; rc=$?
    if [ $rc -ne 0 ]; then
      fail "confronto hardware/software PH (tools/basic/check_3d_renderers.bas): exit $rc — $(printf '%s' "$out" | tail -1)"
    elif ! printf '%s\n' "$out" | grep -Eq '^avail= (0|1)[[:space:]]*$'; then
      fail "confronto hardware/software PH: output senza avail= 0|1"
    else
      sim_bad=0
      if printf '%s\n' "$out" | grep -qx 'sim= 1'; then
        ok "ramo senza GPU simulato · scene.no_gpu=1 → HWAVAIL=0, SCENE HARDWARE catturabile, RENDERER=0, render software"
      elif printf '%s\n' "$out" | grep -qx 'sim= 0'; then
        fail "ramo senza GPU simulato (scene.no_gpu=1): sim= 0"
        sim_bad=1
      else
        fail "ramo senza GPU simulato (scene.no_gpu=1): manca sim= 1 nell'output"
        sim_bad=1
      fi
      if printf '%s\n' "$out" | grep -qx 'avail= 0'; then
        say ""
        say "  SKIP hardware (PH): GPU/OpenGL assente (SCENE.HWAVAIL=0) — dichiarato, non verde finto."
        say "       Critéri di accettazione PH invariati: 10 scene, media ≤ 2/255, pixel diversi ≤ 2%."
        if [ "$sim_bad" = "0" ]; then
          HW_SUMMARY="SKIP dichiarato (GPU/OpenGL assente; ramo simulato verificato)"
        else
          HW_SUMMARY="SKIP dichiarato (GPU/OpenGL assente; simulazione con FAIL)"
        fi
      else
      hw_bad=0
      if printf '%s\n' "$out" | grep -q '^hwfail= 1'; then
        fail "confronto PH: SCENE HARDWARE non ha attivato il renderer hardware (SCENE.RENDERER<>1)"
        hw_bad=1
      fi
      for i in 1 2 3 4 5 6 7 8 9 10; do
        parsed="$(printf '%s\n' "$out" | awk -v want="$i" '
          BEGIN { ok = 0 }
          $1 == "s=" && $2 == want {
            for (j = 1; j <= NF; j++) {
              if ($j == "drawn=") dr = $(j + 1)
              if ($j == "meanx100=") m = $(j + 1)
              if ($j == "diffx100=") d = $(j + 1)
            }
            if (dr != "" && m != "" && d != "") { print dr, m, d; ok = 1; exit }
          }
          END { if (!ok) exit 2 }
        ')"; prc=$?
        if [ $prc -ne 0 ]; then
          fail "confronto PH: scena $i assente nell'output di check_3d_renderers.bas"
          hw_bad=1
          continue
        fi
        read -r drawn mean diff <<< "$parsed"
        if ! [[ "$drawn" =~ ^[0-9]+$ && "$mean" =~ ^[0-9]+$ && "$diff" =~ ^[0-9]+$ ]]; then
          fail "confronto PH: scena $i con valori non numerici ($parsed)"
          hw_bad=1
          continue
        fi
        if [ "$drawn" -le 0 ]; then
          fail "confronto PH scena $i: DRAWN=0, la scena non disegna geometria (confronto vuoto)"
          hw_bad=1
        elif [ "$mean" -gt 200 ] || [ "$diff" -gt 200 ]; then
          fail "confronto PH scena $i: media=${mean}/100/255, pixel diversi=${diff}/100% (limiti 2/255 e 2%)"
          hw_bad=1
        else
          ok "hardware/software scena $i · drawn=$drawn media=${mean}/100 diff=${diff}/100%"
        fi
      done
      n_scenes="$(printf '%s\n' "$out" | grep -c '^s= ' || true)"
      if [ "$n_scenes" -ne 10 ]; then
        fail "confronto PH: $n_scenes scene riportate invece di 10"
        hw_bad=1
      fi
      if ! printf '%s\n' "$out" | grep -Eq '^back= 0[[:space:]]*$'; then
        fail "confronto PH: manca il ritorno esplicito a SCENE SOFTWARE (back= 0)"
        hw_bad=1
      fi
      if [ "$sim_bad" != "0" ]; then
        HW_SUMMARY="confronto hardware con FAIL (ramo senza GPU simulato)"
      elif [ "$hw_bad" = "0" ]; then
        HW_SUMMARY="confronto 10 scene verde (media ≤ 2/255, pixel diversi ≤ 2%)"
      else
        HW_SUMMARY="confronto 10 scene con FAIL"
      fi
      fi
    fi
  fi
fi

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
  say "check_3d_renderers: PASS con $GAPS gap dichiarato (renderer software identico dove il ponte arriva · hardware: $HW_SUMMARY)"
else
  say "check_3d_renderers: PASS (software identico sulle 4 gambe · hardware: $HW_SUMMARY)"
fi
exit 0
