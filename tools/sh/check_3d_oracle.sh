#!/usr/bin/env bash
# check_3d_oracle.sh — gate del motore 3D (P1 e P2): oracolo headless.
#
# Pipeline: raster della suite -> TARGET 3D del runtime -> cattura DAL TARGET -> PNG
# -> golden per RID. Non usa gmb_gfx_present_capture (headless = -1).
#
# Uso: tools/sh/check_3d_oracle.sh [--bless] [--tol PCT] [--quiet]
#
# Build in una cartella FUORI dal repo (come tools/sh/test_c_selfchecks.sh): il working
# tree è condiviso e non si creano cartelle di build da ripulire.
set -u
REPO="$(cd "$(dirname "$0")/../.." && pwd)"
SRC="$REPO/GMBasic/native/gmb_runtime_c"
GOLDEN="$REPO/shared/minitests/3d/golden"
DEMO="$REPO/shared/minitests/3d/worlds/demo.gmbscene"
BUILD="${TMPDIR:-/tmp}/gmb-3d-oracle-build"

BLESS=0
TOL="0.0"
QUIET=0
while [ $# -gt 0 ]; do
  case "$1" in
    --bless) BLESS=1; shift ;;
    --tol)   TOL="${2:-0.0}"; shift 2 ;;
    --quiet) QUIET=1; shift ;;
    -h|--help) sed -n '2,10p' "$0"; exit 0 ;;
    *) echo "check_3d_oracle: argomento non riconosciuto: $1" >&2; exit 2 ;;
  esac
done
say() { [ "$QUIET" = "1" ] || echo "$@"; }

mkdir -p "$BUILD" || exit 1

# 1) Gate A/B sui file C toccati (regola di casa: stesso file, cc E tools/sh/zcc).
GFX="$REPO/shared/libs/graphics"
GFXINC="-I $GFX/include -I $REPO/shared/libs/math/include -I $REPO/shared/libs/compute/include"
gate() {   # $1 = sorgente: lo stesso file con cc e con tools/sh/zcc
  local f="$1" k log obj
  for k in cc zcc; do
    log="$BUILD/gate_$k.log"
    obj="$BUILD/${f%.c}_$k.o"
    if [ "$k" = cc ]; then
      cc -O2 -c -I "$SRC/include" $GFXINC "$SRC/src/$f" -o "$obj" 2>"$log"
    else
      bash "$REPO/tools/sh/zcc" -O2 -c -I "$SRC/include" $GFXINC "$SRC/src/$f" -o "$obj" 2>"$log"
    fi || { echo "check_3d_oracle: $f NON compila con $k" >&2; sed -n '1,20p' "$log" >&2; exit 1; }
  done
}
# gmb_3d_scene.c (P5): matrici e culling per oggetto, lo stesso file su tutte le gambe.
for f in gmb_3d_frame.c gmb_3d_io.c gmb_3d_mesh_io.c gmb_3d_sector.c gmb_3d_move.c gmb_3d_time.c gmb_3d_scene.c gmb_3d_scene_actor.c gmb_3d_scene_buf.c gmb_3d_scene_tex.c gmb_3d_ray.c gmb_3d_stats.c gmb_3d_key.c gmb_3d_lod.c gmb_3d_inst.c gmb_3d_skin.c; do gate "$f"; done
say "gate C: gmb_3d_{frame,io,sector,move,time,scene,scene_actor,scene_buf,scene_tex,ray,stats,key,lod,inst}.c compilano con cc e tools/sh/zcc"

# 2) Build dell'oracolo (target dedicato; il runtime statico è una sua dipendenza).
if [ ! -f "$BUILD/CMakeCache.txt" ]; then
  say "configuro $BUILD"
  if ! cmake -S "$SRC" -B "$BUILD" -DCMAKE_BUILD_TYPE=Release >"$BUILD/configure.log" 2>&1; then
    echo "check_3d_oracle: configurazione fallita (vedi $BUILD/configure.log)" >&2
    grep -E "Error|error:" "$BUILD/configure.log" | head -10 >&2
    exit 1
  fi
fi
if ! cmake --build "$BUILD" --target gmb_3d_oracle -j4 >"$BUILD/build.log" 2>&1; then
  echo "check_3d_oracle: build fallita (vedi $BUILD/build.log)" >&2
  grep -E "error:|Error [0-9]" "$BUILD/build.log" | head -20 >&2
  exit 1
fi
BIN="$BUILD/gmb_3d_oracle"
[ -x "$BIN" ] || { echo "check_3d_oracle: binario non trovato: $BIN" >&2; exit 1; }

# Riepilogo: ogni verifica registra PASS/FAIL e si PROSEGUE — un solo rosso non
# nasconde golden e scissorcheck. RC finale = 1 se almeno una voce è FAIL.
# (Gate C e build restano fatali: senza binario non c'è niente da verificare.)
ESITI=""
FALLITI=0
esito() {   # $1 = etichetta; il resto = comando da eseguire
  local nome="$1"; shift
  if "$@"; then
    ESITI="${ESITI}PASS  ${nome}
"
  else
    ESITI="${ESITI}FAIL  ${nome}
"
    FALLITI=1
  fi
}
esito_rc() {   # $1 = etichetta; $2 = RC (0 = PASS)
  if [ "$2" = "0" ]; then
    ESITI="${ESITI}PASS  ${1}
"
  else
    ESITI="${ESITI}FAIL  ${1}
"
    FALLITI=1
  fi
}

# 3) Guardie, null mode e load R11: prima di guardare i pixel. I documenti di
# prova del load si scrivono in $BUILD (mai nel repo).
esito "selftest scheduler/guardie/load R11 (P1)" \
  "$BIN" --selftest "$BUILD" --demo "$DEMO"

# 3bis) Frame time della mappa demo a 640x300: accettazione P2 (<= 4 ms).
esito "frame time mappa demo 640x300 (P2)" \
  "$BIN" --bench --demo "$DEMO" --frames 120

# 3ter) P5: culling per oggetto (M-CULL). Conteggi simmetrici e — soprattutto —
# hash IDENTICO fra una scena con gli oggetti fuori campo e la stessa senza: il
# culling salta lavoro, non cambia un pixel (le golden restano valide).
esito "culling per oggetto (P5)" "$BIN" --cullcheck

# 3ter-bis) P5: superficie interattiva (M-PLAYER/M-COLLIDE/M-FLOOR/M-ZONE).
# Corpo, MOVE con scivolamento/gradini, HIT, quote sovrapposte, zone e la
# PRIMA che vince: tutto headless, stessi numeri su tutte le gambe.
esito "superficie interattiva (P5)" "$BIN" --interactcheck

# 3ter-ter) P5: raggi (M-RAYS). SHOOT attraversa il flag 8 ma non il flag 4,
# USE ignora i flag, SEES e' 1/0/-1, e senza colpo le sentinelle sono 0/-1/
# -1000000: tutto headless, stessi numeri su tutte le gambe.
esito "raggi della scena (P5)" "$BIN" --raycheck

# 3ter-quater) P5: statistiche della scena (M-STATS). I contatori del frame
# sono la prova di R4 (allocs) e R6 (renders/renders_max); RESET azzera i
# contatori e NON la memoria riservata. Tutto headless.
esito "statistiche della scena (P5)" "$BIN" --statscheck

# 3quinquies) P5: keyframe TRS (M-KEY). Interpolazione e clamp letti dal buffer di
# PICK (il risultato nel frame), pitch/roll applicati, tetto di chiavi, errori,
# nessuna allocazione per frame e RESET che azzera piste e tempo. Tutto headless.
esito "keyframe TRS (P5)" "$BIN" --keycheck

# 3quinquies-bis) P5: livello di dettaglio (M-LOD). Soglia stretta, geometria
# sostitutiva disegnata con l'identità dell'oggetto, un livello solo, raggi che
# restano quelli dichiarati, nessuna allocazione e RESET che azzera il LOD.
esito "livello di dettaglio (P5)" "$BIN" --lodcheck

# 3quinquies-ter) P5: instancing per materiale (M-INST). Geometria e materiale
# condivisi dalla sorgente, trasformazione e tinta dell'oggetto, identità in
# PICK, un livello solo, raggi e quote sulla geometria dichiarata, zero alloc.
esito "instancing (P5)" "$BIN" --instcheck

# 3quinquies-quater) P5: skinning a 64 ossa (M-SKIN). Posa nello spazio
# dell'oggetto, fusione normalizzata su due influenze al massimo, peso 0 e posa
# identità che non cambiano un byte, raggi/AABB sulla geometria dichiarata,
# zero allocazioni e RESET che azzera ossa e pesi; piste di chiavi degli ossi
# (`SCENE ANIM`) campionate dal tempo di scena, con clamp e tetti.
esito "skinning (P5)" "$BIN" --skincheck

# 3quinquies-quinquies) P6: audio posizionale (M-SND). Gain e pan calcolati dalla
# camera (listener), attenuazione lineare con clamp, pan applicato al PCM che
# sintetizziamo (la tabella dlopen del mixer non cambia: nessun Mix_SetPanning),
# sentinelle degli slot vuoti, errori espliciti e RESET che svuota le sorgenti.
esito "audio posizionale (P6)" "$BIN" --audiocheck

# 3sexies) P8: SCENE LOAD (M-MESH). OBJ (un vertice per angolo, indici
# negativi, quad a ventaglio), documento gmb-3d kind:"mesh" e GLB (nodi con
# traslazione, primitive mode 4): conteggi e AABB nel buffer della scena, più
# gli errori espliciti. I file di prova li scrive l'oracolo in $BUILD.
# La fixture `kind:"mesh"` del convertitore si copia accanto ai file di prova:
# è il formato che scrive `obj2gmbscene.bas` e che il runtime deve rileggere.
if cp "$REPO/shared/samples/3d/models/cube.gmbscene" "$BUILD/p8_cube.gmbscene"; then
  esito "SCENE LOAD mesh/OBJ/GLB (P8)" "$BIN" --meshcheck "$BUILD"
else
  echo "check_3d_oracle: fixture cube.gmbscene assente" >&2
  ESITI="${ESITI}FAIL  SCENE LOAD mesh/OBJ/GLB (P8)  (fixture assente)
"
  FALLITI=1
fi

# 3quater) P5: banco della scena. 500 oggetti a 640x360, accettazione >= 30 fps
# (mediana <= 33,3 ms). Il numero stampato e' quello misurato, non una stima.
if P5_OUT="$("$BIN" --bench-scene --objects 500 --size 640x360 --frames 60)" && say "$P5_OUT"; then
  P5_MED="$(printf '%s\n' "$P5_OUT" | sed -n 's/.* med=\([0-9.][0-9.]*\).*/\1/p')"
  P5_RC=0
  if [ -z "$P5_MED" ]; then
    echo "check_3d_oracle: banco della scena senza mediana" >&2
    P5_RC=1
  elif awk "BEGIN{exit !($P5_MED > 33.34)}"; then
    echo "check_3d_oracle: 500 oggetti a 640x360 sotto 30 fps (med=${P5_MED} ms)" >&2
    P5_RC=1
  fi
  esito_rc "banco scena 500 oggetti (P5)" "$P5_RC"
else
  echo "check_3d_oracle: banco della scena fallito" >&2
  esito_rc "banco scena 500 oggetti (P5)" 1
fi

# 3quater-bis) P5: accettazione dei 200k triangoli (capacità dinamica dei buffer).
# 200.000 triangoli dichiarati (16.667 box da 12) a 640x360, >= 30 fps. Il banco
# FALLISCE da solo se un frame alloca (allocs != 0), quindi il check copre anche
# «nessuna allocazione per frame».
if P5T_OUT="$("$BIN" --bench-scene --tris 200000 --size 640x360 --frames 20)" && say "$P5T_OUT"; then
  P5T_MED="$(printf '%s\n' "$P5T_OUT" | sed -n 's/.* med=\([0-9.][0-9.]*\).*/\1/p')"
  P5T_RC=0
  if [ -z "$P5T_MED" ]; then
    echo "check_3d_oracle: banco dei 200k senza mediana" >&2
    P5T_RC=1
  elif awk "BEGIN{exit !($P5T_MED > 33.34)}"; then
    echo "check_3d_oracle: 200k triangoli a 640x360 sotto 30 fps (med=${P5T_MED} ms)" >&2
    P5T_RC=1
  fi
  esito_rc "banco 200k triangoli (P5)" "$P5T_RC"
else
  echo "check_3d_oracle: banco dei 200k triangoli fallito (o frame con allocazioni)" >&2
  esito_rc "banco 200k triangoli (P5)" 1
fi

# 4) Golden. Il RID lo decide il binario (GMB_ORACLE_RID, compilato all'origine):
# nessuna seconda derivazione con uname da tenere allineata a mano.
if [ "$BLESS" = "1" ]; then
  mkdir -p "$GOLDEN" || exit 1
  "$BIN" --bless "$GOLDEN" --demo "$DEMO"
  SC_RC=$?
  # P3 scissor: la golden è della PAGINA (la copia vive nel modulo grafico).
  "$BIN" --scissorbless "$GOLDEN" || exit 1
  exit $SC_RC
fi
if [ ! -d "$GOLDEN" ]; then
  echo "GOLDEN SKIP: manca la cartella $GOLDEN (generala con --bless)" >&2
  ESITI="${ESITI}SKIP  golden 3D (manca $GOLDEN)
"
else
  esito "golden 3D (20 scene, tol=$TOL)" \
    "$BIN" --check "$GOLDEN" --tol "$TOL" --demo "$DEMO"
fi

# 5) P3 scissor: SCENE VIEW x, y, w, h, fov — il frame 3D dentro un sotto-rettangolo
# della pagina 2D, con taglio ai bordi. Golden della pagina (64x48), non del target.
if [ -d "$GOLDEN" ]; then
  esito "scissor SCENE VIEW (P3)" \
    "$BIN" --scissorcheck "$GOLDEN" --tol "$TOL"
fi

# 6) Riepilogo finale: un singolo rosso non nasconde il resto.
say "=== RIEPILOGO check_3d_oracle ==="
[ "$QUIET" = "1" ] || printf '%s' "$ESITI"
if [ "$FALLITI" = "0" ]; then
  say "RIEPILOGO: tutte le verifiche PASS"
else
  echo "RIEPILOGO: almeno una verifica FAIL" >&2
fi
exit "$FALLITI"
