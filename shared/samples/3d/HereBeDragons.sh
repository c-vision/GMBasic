#!/usr/bin/env bash
# HereBeDragons.sh — rigenera hero PNG e video dal sample con un solo comando:
#
#   bash shared/samples/3d/HereBeDragons.sh
#
# 1. compila ed esegue HereBeDragons.bas sul leg C99Native: scrive NF frame (360,
#    15 s a 24 fps) in shared/samples/3d/bin/here_be_dragons_f<nn>.png e il frame hero
#    (HERO nel .bas) in shared/samples/3d/bin/here_be_dragons_hero.png;
# 2. ffmpeg monta i frame in shared/samples/3d/HereBeDragons.mp4.
#
# I frame finiscono in `bin/`, l'uscita del runner già ignorata da `.gitignore` (`**/bin/`),
# non in /tmp e non in work/. Il runner esegue il programma con CWD = cartella del sample,
# quindi il percorso relativo `bin/...` del .bas cade accanto al sample. La copertina
# `HereBeDragons.png` (gitignored, usata come poster dall'HTML) NON viene riscritta:
# il frame hero del sample è un file separato dentro `bin/`.
#
# I modelli sono versionati in models/ (licenze in models/README.md) — drago e scimmia in
# GLB, la macchina fotografica con texture multiple in models/antique-camera/; le texture-foto
# sky-sunset.png/terrain-grass.png non lo sono: se mancano, il sample usa i fallback
# versionati sky-fallback.png/grass-fallback.png (gradiente e rumore generati qui),
# quindi lo stesso comando funziona su un clone pulito senza asset esterni.
set -euo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"   # shared/samples/3d
ROOT="$(cd "$HERE/.." && pwd)"                          # radice del monorepo
FRAMES="$HERE/bin"
HERO="$FRAMES/here_be_dragons_hero.png"
MP4="$HERE/HereBeDragons.mp4"
FPS=24

command -v ffmpeg >/dev/null 2>&1 || {
  echo "HereBeDragons.sh: ffmpeg non trovato nel PATH" >&2
  exit 2
}

mkdir -p "$FRAMES"
rm -f "$FRAMES"/here_be_dragons_f*.png

# 1. compila + esegue: 360 frame (NF nel .bas) + hero
bash "$ROOT/tools/sh/gmb_c99native_run.sh" "$HERE/HereBeDragons.bas"

# 2. montaggio dei frame nel video
ffmpeg -y -framerate "$FPS" -i "$FRAMES/here_be_dragons_f%d.png" -c:v libx264 -pix_fmt yuv420p "$MP4"

echo "hero:  $HERO"
echo "video: $MP4"
