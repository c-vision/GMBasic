#!/usr/bin/env bash
# tools/sh/cross_exec_lib.sh — ESEGUE in un container un binario costruito per un RID ≠ host.
#
# Da macOS si PRODUCONO ELF per linux-x64/linux-arm64: fermarsi al link vorrebbe dire chiamare
# «PASS» un programma che nessuno ha eseguito. Il Docker dell'host esegue l'architettura della
# macchina e l'altra via emulazione (`--platform`), quindi il binario gira davvero.
#
# UNA implementazione, due chiamanti (`gmb_c99native_run.sh` e la gamba `--rid` di
# `test_minitests_c99native`): il verdetto deve essere lo stesso, duplicarla lo farebbe divergere.
#
#   cross_exec_check <rid>
#      → 0 se il RID è eseguibile qui (CROSS_EXEC_PLAT = linux/amd64|linux/arm64);
#        1 altrimenti, con il motivo in CROSS_EXEC_REASON. Costo ~0,3 s.
#   CROSS_EXEC_EXTRA_VOLS
#      → mount aggiuntivi che il chiamante riempie prima della chiamata (`-v host:container[:ro]`).
#   cross_exec_run <rid> <exe> <cwd> <cartella-.so> [argomenti del PROGRAMMA…]
#      → esegue <exe> con CWD <cwd>, ritorna l'exit status del PROGRAMMA.
#
# I path si montano agli STESSI path dell'host perché l'rpath delle .so e la cache del RID
# (`~/.gmbasic/libs/<rid>`) sono assoluti e compilati dentro il binario. L'immagine è
# `ubuntu:24.04` perché il link è `*-linux-gnu.2.39` (`gmb_link_set.sh`): serve glibc ≥ 2.39.
CROSS_EXEC_IMAGE=ubuntu:24.04
CROSS_EXEC_PLAT=""
CROSS_EXEC_REASON=""
CROSS_EXEC_EXTRA_VOLS=()

cross_exec_check() {   # $1 = RID
  CROSS_EXEC_PLAT=""; CROSS_EXEC_REASON=""
  case "$1" in
    linux-x64)   CROSS_EXEC_PLAT=linux/amd64 ;;
    linux-arm64) CROSS_EXEC_PLAT=linux/arm64 ;;
    *) CROSS_EXEC_REASON="il cross $1 non è un ELF Linux (un PE32+ richiede Windows/Wine)"; return 1 ;;
  esac
  if ! command -v docker >/dev/null 2>&1; then
    CROSS_EXEC_REASON="docker non installato"; return 1
  fi
  if ! docker info >/dev/null 2>&1; then
    CROSS_EXEC_REASON="docker non risponde (daemon fermo?)"; return 1
  fi
  if ! docker image inspect "$CROSS_EXEC_IMAGE" >/dev/null 2>&1; then
    CROSS_EXEC_REASON="immagine $CROSS_EXEC_IMAGE assente (docker pull $CROSS_EXEC_IMAGE)"; return 1
  fi
  # Probe MINIMA: senza binfmt/qemu un ELF dell'altra architettura fallisce QUI, non a metà caso.
  if ! docker run --rm --platform "$CROSS_EXEC_PLAT" "$CROSS_EXEC_IMAGE" /bin/true >/dev/null 2>&1; then
    CROSS_EXEC_REASON="l'immagine non esegue $CROSS_EXEC_PLAT (emulazione/binfmt assente)"; return 1
  fi
  return 0
}

cross_exec_run() {     # $1 = RID, $2 = exe, $3 = cwd, $4 = cartella .so, poi argomenti del programma
  local rid="$1" exe="$2" cwd="$3" dylibdir="$4" cache
  shift 4
  cache="$HOME/.gmbasic/libs/$rid"
  # exe e CWD sempre; cache e .so solo se esistono. HOME resta quello dell'host (è lì che il
  # runtime cerca la cache, montata sopra) e `--user` evita artefatti di root nella cartella del
  # sample o nello specchio del MiniTest.
  local vols=(-v "$exe:$exe" -v "$cwd:$cwd" -w "$cwd")
  [ -d "$cache" ] && vols+=(-v "$cache:$cache:ro")
  [ -d "$dylibdir" ] && vols+=(-v "$dylibdir:$dylibdir:ro")
  # `set -u` + bash 3.2: un array vuoto non si può espandere, si aggiunge solo se ha elementi.
  [ ${#CROSS_EXEC_EXTRA_VOLS[@]} -eq 0 ] || vols+=("${CROSS_EXEC_EXTRA_VOLS[@]}")
  docker run --rm --platform "$CROSS_EXEC_PLAT" \
    --user "$(id -u):$(id -g)" \
    -e "HOME=$HOME" -e "LD_LIBRARY_PATH=$cache:$dylibdir" \
    "${vols[@]}" "$CROSS_EXEC_IMAGE" "$exe" "$@"
}
