#!/usr/bin/env bash
# check_3d_oracle.sh — gate del motore 3D (P1, P2 e P10): oracolo headless.
#
# Pipeline: raster della suite -> TARGET 3D del runtime -> cattura DAL TARGET -> PNG
# -> golden per RID. Non usa gmb_gfx_present_capture (headless = -1).
#
# Uso: tools/sh/check_3d_oracle.sh [--http] [--bless|--check] [--tol PCT] [--quiet] [--rid linux-x64|linux-arm64]
# `--check` è il modo esplicito per fare solo verifica (default quando non c'è `--bless`).
#
# Banchi a tempo (P2, P5): girano SEMPRE e stampano il numero misurato. La soglia è tarata
# su osx-arm64 (host di riferimento). Su un altro host (es. runner CI osx-x64) un valore
# sopra soglia è SKIP con il numero misurato, non FAIL. Errori funzionali del banco
# (crash, mediana assente, allocazioni per frame) restano FAIL su ogni host.
#
# Build in una cartella FUORI dal repo (come tools/sh/test_c_selfchecks.sh): il working
# tree è condiviso e non si creano cartelle di build da ripulire.
#
# `--http`: aggiunge il passo P10.7 (`3d/scene_terrain_http.bas`). È SPENTO di default perché costa
# ≈37 s (+ l'avvio del runner): il gate veloce resta a ≈3 s. Il test apre un server HTTP in-process
# sulla porta 8791, quindi il passo gira solo sull'host osx-arm64 e prende un lease su quella porta.
#
# `--rid linux-*`: gamba CROSS — l'oracolo si compila PER QUEL RID (zig) e gira nel container
# (tools/sh/cross_exec_lib.sh), così le golden per RID di linux-x64/linux-arm64 si generano e
# si verificano davvero. Banchi dei tempi esclusi: sotto emulazione il numero non è quello
# della RID. Il RID deve avere gli archivi: `tools/sh/libs_cross_build.sh <rid>`.
set -u
REPO="$(cd "$(dirname "$0")/../.." && pwd)"
SRC="$REPO/GMBasic/native/gmb_runtime_c"
GOLDEN="$REPO/shared/minitests/3d/golden"
DEMO="$REPO/shared/minitests/3d/worlds/demo.gmbscene"
BUILD="${TMPDIR:-/tmp}/gmb-3d-oracle-build"

BLESS=0
TOL="0.0"
QUIET=0
RID=""
HTTP_ON=0
while [ $# -gt 0 ]; do
  case "$1" in
    --http)  HTTP_ON=1; shift ;;
    --bless) BLESS=1; shift ;;
    --check) BLESS=0; shift ;;
    --tol)   TOL="${2:-0.0}"; shift 2 ;;
    --quiet) QUIET=1; shift ;;
    --rid)   RID="${2:-}"; shift 2 ;;
    --rid=*) RID="${1#--rid=}"; shift ;;
    -h|--help) sed -n '2,19p' "$0"; exit 0 ;;
    *) echo "check_3d_oracle: argomento non riconosciuto: $1" >&2; exit 2 ;;
  esac
done
say() { [ "$QUIET" = "1" ] || echo "$@"; }

# ── Gamba CROSS (`--rid linux-*`) ─────────────────────────────────────────────────────────────
# Le golden sono per RID (P1): su macOS si producono solo quelle del host. Le due RID Linux
# vogliono un binario ELF (zig) e un'esecuzione vera: il container è quello della stessa
# libreria dei MiniTest, quindi una sola implementazione dell'esecuzione cross.
HOST_RID="unknown"
case "$(uname -s)-$(uname -m)" in
  Darwin-arm64)  HOST_RID=osx-arm64 ;;
  Darwin-x86_64) HOST_RID=osx-x64 ;;
  Linux-x86_64)  HOST_RID=linux-x64 ;;
  Linux-aarch64) HOST_RID=linux-arm64 ;;
esac

cross_main() {   # $1 = RID Linux
  local rid="$1"
  local out="$REPO/build/libs/$rid" so="$REPO/GMBasic/build/libs/$rid"
  local build="${TMPDIR:-/tmp}/gmb-3d-oracle-cross/$rid"
  local bin="$build/gmb_3d_oracle" zig proc rc=0
  [ -f "$out/libgmb_runtime.a" ] || {
    echo "check_3d_oracle: manca $out/libgmb_runtime.a — si costruisce con tools/sh/libs_cross_build.sh $rid" >&2
    return 2
  }
  eval "$(bash "$REPO/tools/sh/gmb_link_set.sh" --rid "$rid" --cache "$HOME/.gmbasic/libs/$rid")" || return 2
  zig="$(bash "$REPO/tools/sh/zigcc.sh" --print-zig)" || return 2
  # `ar`/`ranlib` del target: wrapper su `zig ar` (l'ar di Apple non archivia oggetti ELF).
  mkdir -p "$out/bin"
  printf '#!/bin/sh\nexec "%s" ar "$@"\n' "$zig" > "$out/bin/zig-ar"
  printf '#!/bin/sh\nexec "%s" ranlib "$@"\n' "$zig" > "$out/bin/zig-ranlib"
  chmod +x "$out/bin/zig-ar" "$out/bin/zig-ranlib"
  proc=x86_64; [ "$LS_ARCH" = aarch64 ] && proc=aarch64
  mkdir -p "$build" || return 1
  if [ ! -f "$build/CMakeCache.txt" ]; then
    say "configuro $build ($rid, $LS_TRIPLE)"
    # `CMAKE_C_STANDARD_LIBRARIES`: l'oracolo tira dentro `gmb_libs_fetch` (curl) e zlib dal
    # runtime; la lista è quella del RID, la stessa del link dei MiniTest — niente liste a mano
    # e nessuna modifica al CMakeLists per il cross.
    cmake -S "$SRC" -B "$build" -DCMAKE_BUILD_TYPE=Release \
      -DCMAKE_SYSTEM_NAME=Linux -DCMAKE_SYSTEM_PROCESSOR="$proc" -DGMB_RID="$rid" \
      -DCMAKE_C_COMPILER="$zig" -DCMAKE_C_COMPILER_ARG1=cc \
      -DCMAKE_C_FLAGS="-target $LS_TRIPLE -I $out/inc" \
      -DCMAKE_AR="$out/bin/zig-ar" -DCMAKE_RANLIB="$out/bin/zig-ranlib" \
      -DCMAKE_C_COMPILER_AR="$out/bin/zig-ar" -DCMAKE_C_COMPILER_RANLIB="$out/bin/zig-ranlib" \
      -DCMAKE_C_STANDARD_LIBRARIES="${LS_SYS[*]} ${LS_THIRD[*]}" \
      > "$build/configure.log" 2>&1 || {
        echo "check_3d_oracle: configurazione cross fallita (vedi $build/configure.log)" >&2
        return 1
      }
  fi
  if ! cmake --build "$build" --target gmb_3d_oracle -j4 > "$build/build.log" 2>&1; then
    echo "check_3d_oracle: build cross fallita (vedi $build/build.log)" >&2
    grep -E 'error:|Error [0-9]' "$build/build.log" | head -10 >&2
    return 1
  fi
  [ -x "$bin" ] || { echo "check_3d_oracle: binario cross non trovato: $bin" >&2; return 1; }

  # Esecuzione: CWD = cartella delle golden (è lì che `--bless` scrive) e monorepo in sola
  # lettura agli stessi path (il demo `.gmbscene` ci sta dentro; docker monta il path più
  # specifico sopra quello del monorepo, quindi la cartella delle golden resta scrivibile).
  . "$REPO/tools/sh/cross_exec_lib.sh"
  cross_exec_check "$rid" || { echo "GOLDEN SKIP ($rid): $CROSS_EXEC_REASON" >&2; return 2; }
  CROSS_EXEC_EXTRA_VOLS=(-v "$REPO:$REPO:ro")
  mkdir -p "$GOLDEN" || return 1
  if [ "$BLESS" = "1" ]; then
    cross_exec_run "$rid" "$bin" "$GOLDEN" "$so" --bless "$GOLDEN" --demo "$DEMO" || return 1
    cross_exec_run "$rid" "$bin" "$GOLDEN" "$so" --scissorbless "$GOLDEN" || return 1
    return 0
  fi
  cross_exec_run "$rid" "$bin" "$build" "$so" --selftest "$build" --demo "$DEMO" \
    || { echo "FAIL  selftest ($rid)" >&2; rc=1; }
  cross_exec_run "$rid" "$bin" "$GOLDEN" "$so" --check "$GOLDEN" --tol "$TOL" --demo "$DEMO" \
    || { echo "FAIL  golden 3D ($rid, tol=$TOL)" >&2; rc=1; }
  cross_exec_run "$rid" "$bin" "$GOLDEN" "$so" --scissorcheck "$GOLDEN" --tol "$TOL" \
    || { echo "FAIL  scissor SCENE VIEW ($rid)" >&2; rc=1; }
  [ "$rc" = "0" ] && say "gamba cross $rid: PASS (selftest + golden + scissor; banchi dei tempi esclusi: sotto emulazione il numero non è quello della RID)"
  return "$rc"
}

if [ -n "$RID" ] && [ "$RID" != "$HOST_RID" ]; then
  case "$RID" in
    linux-x64|linux-arm64) ;;
    *) echo "check_3d_oracle: --rid $RID non è eseguibile qui — la gamba cross esegue solo ELF Linux (linux-x64, linux-arm64)" >&2; exit 2 ;;
  esac
  cross_main "$RID"; exit $?
fi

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
for f in gmb_3d_frame.c gmb_3d_line.c gmb_3d_io.c gmb_3d_mesh_io.c gmb_3d_sector.c gmb_3d_move.c gmb_3d_time.c gmb_3d_scene.c gmb_3d_scene_actor.c gmb_3d_scene_buf.c gmb_3d_scene_tex.c gmb_3d_ray.c gmb_3d_stats.c gmb_3d_key.c gmb_3d_lod.c gmb_3d_inst.c gmb_3d_skin.c; do gate "$f"; done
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

# ── Banchi a tempo: soglia solo sull'host di riferimento ─────────────────────────────────────
# Le soglie (P2 <= 4 ms, P5 >= 30 fps) sono tarate su osx-arm64. Il banco gira e il
# numero misurato è sempre stampato; se supera la soglia:
#   - su osx-arm64 → FAIL;
#   - su un altro host → SKIP con il valore misurato (il tempo è dell'hardware, non del motore).
BENCH_REF_RID="osx-arm64"
banco_oltre_soglia() {   # $1 etichetta; $2 dettaglio misurato; $3 limite
  if [ "$HOST_RID" = "$BENCH_REF_RID" ]; then
    esito_rc "$1" 1
  else
    local riga="SKIP  ${1}  (sopra soglia su ${HOST_RID}: ${2}, ${3}; soglia tarata su ${BENCH_REF_RID})"
    ESITI="${ESITI}${riga}
"
    echo "$riga"
  fi
}

# 3) Guardie, null mode e load R11: prima di guardare i pixel. I documenti di
# prova del load si scrivono in $BUILD (mai nel repo).
esito "selftest scheduler/guardie/load R11 (P1)" \
  "$BIN" --selftest "$BUILD" --demo "$DEMO"

# 3bis) Frame time della mappa demo a 640x300: accettazione P2 (<= 4 ms).
# Il numero è sempre stampato; la soglia si applica su BENCH_REF_RID (vedi banco_oltre_soglia).
if BENCH_OUT="$("$BIN" --bench --demo "$DEMO" --frames 120 2>&1)"; then
  BENCH_RC=0
else
  BENCH_RC=$?
fi
printf '%s\n' "$BENCH_OUT"
if [ "$BENCH_RC" = "0" ]; then
  esito_rc "frame time mappa demo 640x300 (P2)" 0
elif printf '%s\n' "$BENCH_OUT" | grep -q '^BENCH .* LENTO$'; then
  BENCH_MED="$(printf '%s\n' "$BENCH_OUT" | sed -n 's/.* med=\([0-9.][0-9.]*\)ms.*/\1/p' | head -1)"
  BENCH_LIM="$(printf '%s\n' "$BENCH_OUT" | sed -n 's/.* limite=\([0-9.][0-9.]*\)ms.*/\1/p' | head -1)"
  banco_oltre_soglia "frame time mappa demo 640x300 (P2)" "med=${BENCH_MED}ms" "limite=${BENCH_LIM}ms"
else
  echo "check_3d_oracle: banco della demo fallito (vedi output sopra)" >&2
  esito_rc "frame time mappa demo 640x300 (P2)" 1
fi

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
if P5_OUT="$("$BIN" --bench-scene --objects 500 --size 640x360 --frames 60 2>&1)"; then
  P5_RC=0
else
  P5_RC=$?
fi
printf '%s\n' "$P5_OUT"
P5_MED="$(printf '%s\n' "$P5_OUT" | sed -n 's/.* med=\([0-9.][0-9.]*\).*/\1/p')"
if [ "$P5_RC" != "0" ] || [ -z "$P5_MED" ]; then
  echo "check_3d_oracle: banco della scena fallito" >&2
  esito_rc "banco scena 500 oggetti (P5)" 1
elif awk "BEGIN{exit !($P5_MED > 33.34)}"; then
  banco_oltre_soglia "banco scena 500 oggetti (P5)" "med=${P5_MED}ms" "limite=33.34ms"
else
  esito_rc "banco scena 500 oggetti (P5)" 0
fi

# 3quater-bis) P5: accettazione dei 200k triangoli (capacità dinamica dei buffer).
# 200.000 triangoli dichiarati (16.667 box da 12) a 640x360, >= 30 fps. Il banco
# FALLISCE da solo se un frame alloca (allocs != 0), quindi il check copre anche
# «nessuna allocazione per frame».
if P5T_OUT="$("$BIN" --bench-scene --tris 200000 --size 640x360 --frames 20 2>&1)"; then
  P5T_RC=0
else
  P5T_RC=$?
fi
printf '%s\n' "$P5T_OUT"
P5T_MED="$(printf '%s\n' "$P5T_OUT" | sed -n 's/.* med=\([0-9.][0-9.]*\).*/\1/p')"
if [ "$P5T_RC" != "0" ] || [ -z "$P5T_MED" ]; then
  echo "check_3d_oracle: banco dei 200k triangoli fallito (o frame con allocazioni)" >&2
  esito_rc "banco 200k triangoli (P5)" 1
elif awk "BEGIN{exit !($P5T_MED > 33.34)}"; then
  banco_oltre_soglia "banco 200k triangoli (P5)" "med=${P5T_MED}ms" "limite=33.34ms"
else
  esito_rc "banco 200k triangoli (P5)" 0
fi

# 4) Golden (23 scene, terreno compreso: tile, skirt, morph). Il RID lo decide il
# binario (GMB_ORACLE_RID, compilato all'origine):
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
  esito "golden 3D (23 scene, tol=$TOL)" \
    "$BIN" --check "$GOLDEN" --tol "$TOL" --demo "$DEMO"
fi

# 5) P3 scissor: SCENE VIEW x, y, w, h, fov — il frame 3D dentro un sotto-rettangolo
# della pagina 2D, con taglio ai bordi. Golden della pagina (64x48), non del target.
if [ -d "$GOLDEN" ]; then
  esito "scissor SCENE VIEW (P3)" \
    "$BIN" --scissorcheck "$GOLDEN" --tol "$TOL"
fi

# 5bis) P10.7: tile XYZ su HTTP da un server LOCALE (nessuna rete esterna). È dietro `--http`
# (spento di default: costa ≈37 s e il gate veloce serve tutti i giorni). Due regole proprie:
#  - GUARDIA SULL'HOST: la gamba nativa eseguibile qui è solo osx-arm64 (unica RID con archivi e
#    cache locali). Altrove è SKIP dichiarato, mai un verde finto.
#  - LEASE DELLA PORTA 8791: il MiniTest apre un server HTTP IN-PROCESS su quella porta, quindi due
#    gate in parallelo se la contendono. Il lease serializza l'uso della porta (mkdir atomica + pid,
#    lo stesso schema di tools/sh/msg_broker.sh). `--bless` esce prima di qui: rigenera le golden,
#    non esegue test BASIC.
HTTP_PORT=8791
HTTP_TEST="3d/scene_terrain_http.bas"
HTTP_LEASE="${TMPDIR:-/tmp}/gmb_3d_http_$HTTP_PORT.lease"
lease_try() {   # 0 = lease preso da questa run; 1 = ancora occupato dopo 180 s
  local t=0 pid waited=0
  while ! mkdir "$HTTP_LEASE" 2>/dev/null; do
    pid="$(cat "$HTTP_LEASE/pid" 2>/dev/null)"
    # Lease orfano: pid morto (run morta), oppure pid mai scritto (morta fra mkdir e scrittura) e
    # cartella vecchia da oltre un minuto. Il secondo caso non si puo' aspettare per sempre:
    # nessun titolare vivo lo completerebbe.
    if [ -n "$pid" ] && ! kill -0 "$pid" 2>/dev/null; then rm -rf "$HTTP_LEASE"; continue; fi
    if [ -z "$pid" ] && [ -n "$(find "$HTTP_LEASE" -maxdepth 0 -mmin +0 2>/dev/null)" ]; then
      rm -rf "$HTTP_LEASE"; continue
    fi
    [ "$waited" = 1 ] || { say "attendo il lease della porta $HTTP_PORT (un altro gate la usa)"; waited=1; }
    [ "$t" -ge 1800 ] && return 1      # 1800 × 0.1 s = 180 s
    sleep 0.1; t=$((t + 1))
  done
  printf '%s' "$$" > "$HTTP_LEASE/pid"
}
lease_drop() { [ "$(cat "$HTTP_LEASE/pid" 2>/dev/null)" = "$$" ] && rm -rf "$HTTP_LEASE"; return 0; }
if [ "$HTTP_ON" = "0" ]; then
  say "SKIP  http tile locale (P10.7): spento di default (--http lo abilita)"
  ESITI="${ESITI}SKIP  http tile locale (P10.7)  (spento: manca --http)
"
elif [ "$HOST_RID" != "osx-arm64" ]; then
  say "SKIP  http tile locale (P10.7): gamba nativa qui solo su osx-arm64 (host $HOST_RID)"
  ESITI="${ESITI}SKIP  http tile locale (P10.7)
"
elif ! lease_try; then
  echo "check_3d_oracle: porta $HTTP_PORT occupata da un'altra run (lease $HTTP_LEASE): il test HTTP non è verificabile ora" >&2
  ESITI="${ESITI}FAIL  http tile locale (P10.7)  (porta $HTTP_PORT occupata)
"
  FALLITI=1
else
  HTTP_LOG="$BUILD/http_terrain.log"
  GMB_MINI_ONLY="$HTTP_TEST" bash "$REPO/tools/sh/test_minitests_c99native" --cc cc > "$HTTP_LOG" 2>&1
  HTTP_RC=$?
  lease_drop
  [ "$QUIET" = "1" ] || grep -E '^(PASS|FAIL|SKIP) ' "$HTTP_LOG" | sed 's/^/  /'
  [ "$HTTP_RC" = "0" ] || { echo "check_3d_oracle: $HTTP_TEST FAIL (log: $HTTP_LOG)" >&2; tail -5 "$HTTP_LOG" >&2; }
  esito_rc "http tile locale (P10.7)" "$HTTP_RC"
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
