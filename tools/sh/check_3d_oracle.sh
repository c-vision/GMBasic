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

# 3) Guardie, null mode e load R11: prima di guardare i pixel. I documenti di
# prova del load si scrivono in $BUILD (mai nel repo).
if ! "$BIN" --selftest "$BUILD" --demo "$DEMO"; then
  echo "check_3d_oracle: selftest FALLITO" >&2
  exit 1
fi

# 3bis) Frame time della mappa demo a 640x300: accettazione P2 (<= 4 ms).
if ! "$BIN" --bench --demo "$DEMO" --frames 120; then
  echo "check_3d_oracle: la mappa demo supera il limite di frame time" >&2
  exit 1
fi

# 3ter) P5: culling per oggetto (M-CULL). Conteggi simmetrici e — soprattutto —
# hash IDENTICO fra una scena con gli oggetti fuori campo e la stessa senza: il
# culling salta lavoro, non cambia un pixel (le golden restano valide).
if ! "$BIN" --cullcheck; then
  echo "check_3d_oracle: culling per oggetto FALLITO" >&2
  exit 1
fi

# 3ter-bis) P5: superficie interattiva (M-PLAYER/M-COLLIDE/M-FLOOR/M-ZONE).
# Corpo, MOVE con scivolamento/gradini, HIT, quote sovrapposte, zone e la
# PRIMA che vince: tutto headless, stessi numeri su tutte le gambe.
if ! "$BIN" --interactcheck; then
  echo "check_3d_oracle: superficie interattiva FALLITA" >&2
  exit 1
fi

# 3ter-ter) P5: raggi (M-RAYS). SHOOT attraversa il flag 8 ma non il flag 4,
# USE ignora i flag, SEES e' 1/0/-1, e senza colpo le sentinelle sono 0/-1/
# -1000000: tutto headless, stessi numeri su tutte le gambe.
if ! "$BIN" --raycheck; then
  echo "check_3d_oracle: raggi della scena FALLITI" >&2
  exit 1
fi

# 3ter-quater) P5: statistiche della scena (M-STATS). I contatori del frame
# sono la prova di R4 (allocs) e R6 (renders/renders_max); RESET azzera i
# contatori e NON la memoria riservata. Tutto headless.
if ! "$BIN" --statscheck; then
  echo "check_3d_oracle: statistiche della scena FALLITE" >&2
  exit 1
fi

# 3quinquies) P5: keyframe TRS (M-KEY). Interpolazione e clamp letti dal buffer di
# PICK (il risultato nel frame), pitch/roll applicati, tetto di chiavi, errori,
# nessuna allocazione per frame e RESET che azzera piste e tempo. Tutto headless.
if ! "$BIN" --keycheck; then
  echo "check_3d_oracle: keyframe TRS FALLITI" >&2
  exit 1
fi

# 3quinquies-bis) P5: livello di dettaglio (M-LOD). Soglia stretta, geometria
# sostitutiva disegnata con l'identità dell'oggetto, un livello solo, raggi che
# restano quelli dichiarati, nessuna allocazione e RESET che azzera il LOD.
if ! "$BIN" --lodcheck; then
  echo "check_3d_oracle: livello di dettaglio FALLITO" >&2
  exit 1
fi

# 3quinquies-ter) P5: instancing per materiale (M-INST). Geometria e materiale
# condivisi dalla sorgente, trasformazione e tinta dell'oggetto, identità in
# PICK, un livello solo, raggi e quote sulla geometria dichiarata, zero alloc.
if ! "$BIN" --instcheck; then
  echo "check_3d_oracle: instancing FALLITO" >&2
  exit 1
fi

# 3quinquies-quater) P5: skinning a 64 ossa (M-SKIN). Posa nello spazio
# dell'oggetto, fusione normalizzata su due influenze al massimo, peso 0 e posa
# identità che non cambiano un byte, raggi/AABB sulla geometria dichiarata,
# zero allocazioni e RESET che azzera ossa e pesi; piste di chiavi degli ossi
# (`SCENE ANIM`) campionate dal tempo di scena, con clamp e tetti.
if ! "$BIN" --skincheck; then
  echo "check_3d_oracle: skinning FALLITO" >&2
  exit 1
fi

# 3quinquies-quinquies) P6: audio posizionale (M-SND). Gain e pan calcolati dalla
# camera (listener), attenuazione lineare con clamp, pan applicato al PCM che
# sintetizziamo (la tabella dlopen del mixer non cambia: nessun Mix_SetPanning),
# sentinelle degli slot vuoti, errori espliciti e RESET che svuota le sorgenti.
if ! "$BIN" --audiocheck; then
  echo "check_3d_oracle: audio posizionale FALLITO" >&2
  exit 1
fi

# 3sexies) P8: SCENE LOAD (M-MESH). OBJ (un vertice per angolo, indici
# negativi, quad a ventaglio), documento gmb-3d kind:"mesh" e GLB (nodi con
# traslazione, primitive mode 4): conteggi e AABB nel buffer della scena, più
# gli errori espliciti. I file di prova li scrive l'oracolo in $BUILD.
# La fixture `kind:"mesh"` del convertitore si copia accanto ai file di prova:
# è il formato che scrive `obj2gmbscene.bas` e che il runtime deve rileggere.
cp "$REPO/shared/samples/3d/models/cube.gmbscene" "$BUILD/p8_cube.gmbscene" || {
  echo "check_3d_oracle: fixture cube.gmbscene assente" >&2
  exit 1
}
if ! "$BIN" --meshcheck "$BUILD"; then
  echo "check_3d_oracle: SCENE LOAD FALLITO" >&2
  exit 1
fi

# 3quater) P5: banco della scena. 500 oggetti a 640x360, accettazione >= 30 fps
# (mediana <= 33,3 ms). Il numero stampato e' quello misurato, non una stima.
if ! P5_OUT="$("$BIN" --bench-scene --objects 500 --size 640x360 --frames 60)"; then
  echo "check_3d_oracle: banco della scena fallito" >&2
  exit 1
fi
say "$P5_OUT"
P5_MED="$(printf '%s\n' "$P5_OUT" | sed -n 's/.* med=\([0-9.][0-9.]*\).*/\1/p')"
if [ -z "$P5_MED" ]; then
  echo "check_3d_oracle: banco della scena senza mediana" >&2
  exit 1
fi
if awk "BEGIN{exit !($P5_MED > 33.34)}"; then
  echo "check_3d_oracle: 500 oggetti a 640x360 sotto 30 fps (med=${P5_MED} ms)" >&2
  exit 1
fi

# 3quater-bis) P5: accettazione dei 200k triangoli (capacità dinamica dei buffer).
# 200.000 triangoli dichiarati (16.667 box da 12) a 640x360, >= 30 fps. Il banco
# FALLISCE da solo se un frame alloca (allocs != 0), quindi il check copre anche
# «nessuna allocazione per frame».
if ! P5T_OUT="$("$BIN" --bench-scene --tris 200000 --size 640x360 --frames 20)"; then
  echo "check_3d_oracle: banco dei 200k triangoli fallito (o frame con allocazioni)" >&2
  exit 1
fi
say "$P5T_OUT"
P5T_MED="$(printf '%s\n' "$P5T_OUT" | sed -n 's/.* med=\([0-9.][0-9.]*\).*/\1/p')"
if [ -z "$P5T_MED" ]; then
  echo "check_3d_oracle: banco dei 200k senza mediana" >&2
  exit 1
fi
if awk "BEGIN{exit !($P5T_MED > 33.34)}"; then
  echo "check_3d_oracle: 200k triangoli a 640x360 sotto 30 fps (med=${P5T_MED} ms)" >&2
  exit 1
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
  exit 0
fi
"$BIN" --check "$GOLDEN" --tol "$TOL" --demo "$DEMO"

# 5) P3 scissor: SCENE VIEW x, y, w, h, fov — il frame 3D dentro un sotto-rettangolo
# della pagina 2D, con taglio ai bordi. Golden della pagina (64x48), non del target.
if ! "$BIN" --scissorcheck "$GOLDEN" --tol "$TOL"; then
  echo "check_3d_oracle: scissor di SCENE VIEW FALLITO" >&2
  exit 1
fi
