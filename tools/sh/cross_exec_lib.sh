#!/usr/bin/env bash
# tools/sh/cross_exec_lib.sh — ESEGUE in un container un binario costruito per un RID ≠ host.
#
# Perché esiste: da macOS si PRODUCONO ELF per linux-x64/linux-arm64, e finché il caso si
# fermava al link il verdetto «PASS» diceva solo che il linker aveva accettato gli oggetti —
# non che il programma girasse. Il Docker dell'host esegue nativamente l'architettura della
# macchina e l'altra via emulazione (`--platform`), quindi il binario si può eseguire davvero.
#
# UNA implementazione, due chiamanti: `gmb_c99native_run.sh` (runner diretto) e
# `test_minitests_c99native` (gamba `--rid`). La logica è la stessa perché il verdetto deve
# essere lo stesso; duplicarla la farebbe divergere al primo fix.
#
# Contratto:
#   cross_exec_check <rid>
#       → 0 se il RID è eseguibile qui. Imposta CROSS_EXEC_PLAT (linux/amd64|linux/arm64);
#         se torna 1, CROSS_EXEC_REASON dice PERCHÉ (docker assente, immagine assente, …).
#         Il probe costa ~0,3 s e si fa UNA volta per processo (un RID per invocazione).
#   CROSS_EXEC_EXTRA_VOLS
#       → array di mount aggiuntivi che il CHIAMANTE riempie (`-v host:container[:ro]`) prima
#         della chiamata: serve al MiniTest (monorepo in sola lettura + specchio scrivibile).
#   cross_exec_run <rid> <exe> <cwd> <cartella-.so> [argomenti del PROGRAMMA...]
#       → esegue <exe> con CWD <cwd> e ritorna l'exit status del PROGRAMMA.
#
# Cosa si monta, e perché agli STESSI path dell'host:
#   • la cache del RID (`~/.gmbasic/libs/<rid>`) in sola lettura: il runtime la cerca lì
#     (gmb_paths.c) e il link ci mette l'rpath;
#   • la cartella delle .so del RID (`build/libs/<rid>`, dove sta `libgmb_3d.so`) in sola
#     lettura: l'rpath è ASSOLUTO e compilato con quel path, cambiarlo romperebbe il caricamento;
#   • la CWD del caso, in scrittura: è lì che il programma crea i suoi file, come sull'host.
# L'immagine `ubuntu:24.04` non è una preferenza: il link è `*-linux-gnu.2.39`
# (`gmb_link_set.sh`), quindi serve una glibc ≥ 2.39 e la 24.04 è la prima Ubuntu che ce l'ha.
CROSS_EXEC_IMAGE=ubuntu:24.04
CROSS_EXEC_PLAT=""
CROSS_EXEC_REASON=""
CROSS_EXEC_EXTRA_VOLS=()
_CROSS_EXEC_PROBED_PLAT=""
_CROSS_EXEC_PROBE_OK=0
_CROSS_EXEC_PROBE_REASON=""

cross_exec_check() {   # $1 = RID
  CROSS_EXEC_PLAT=""
  CROSS_EXEC_REASON=""
  case "$1" in
    linux-x64)   CROSS_EXEC_PLAT=linux/amd64 ;;
    linux-arm64) CROSS_EXEC_PLAT=linux/arm64 ;;
    *) CROSS_EXEC_REASON="il cross $1 non è un ELF Linux (un PE32+ richiede Windows/Wine)"; return 1 ;;
  esac
  # Un RID per invocazione: il probe (docker + immagine + emulazione) vale fino alla fine.
  if [ "$_CROSS_EXEC_PROBED_PLAT" = "$CROSS_EXEC_PLAT" ]; then
    CROSS_EXEC_REASON="$_CROSS_EXEC_PROBE_REASON"
    [ "$_CROSS_EXEC_PROBE_OK" = 1 ]
    return
  fi
  _CROSS_EXEC_PROBED_PLAT="$CROSS_EXEC_PLAT"
  _CROSS_EXEC_PROBE_OK=0
  if ! command -v docker >/dev/null 2>&1; then
    _CROSS_EXEC_PROBE_REASON="docker non installato"; CROSS_EXEC_REASON="$_CROSS_EXEC_PROBE_REASON"; return 1
  fi
  if ! docker info >/dev/null 2>&1; then
    _CROSS_EXEC_PROBE_REASON="docker non risponde (daemon fermo?)"; CROSS_EXEC_REASON="$_CROSS_EXEC_PROBE_REASON"; return 1
  fi
  if ! docker image inspect "$CROSS_EXEC_IMAGE" >/dev/null 2>&1; then
    _CROSS_EXEC_PROBE_REASON="immagine $CROSS_EXEC_IMAGE assente (docker pull $CROSS_EXEC_IMAGE)"
    CROSS_EXEC_REASON="$_CROSS_EXEC_PROBE_REASON"; return 1
  fi
  # Prova MINIMA dell'emulazione: senza binfmt/qemu un ELF dell'altra architettura fallisce
  # QUI con «exec format error», non a metà di un caso.
  if ! docker run --rm --platform "$CROSS_EXEC_PLAT" "$CROSS_EXEC_IMAGE" /bin/true >/dev/null 2>&1; then
    _CROSS_EXEC_PROBE_REASON="l'immagine non esegue $CROSS_EXEC_PLAT (emulazione/binfmt assente)"
    CROSS_EXEC_REASON="$_CROSS_EXEC_PROBE_REASON"; return 1
  fi
  _CROSS_EXEC_PROBE_REASON=""
  _CROSS_EXEC_PROBE_OK=1
  return 0
}

cross_exec_run() {     # $1 = RID, $2 = exe, $3 = cwd, $4 = cartella .so, poi argomenti del programma
  local rid="$1" exe="$2" cwd="$3" dylibdir="$4"
  shift 4
  local cache="$HOME/.gmbasic/libs/$rid"
  local vols=(-v "$exe:$exe" -v "$cwd:$cwd" -w "$cwd")
  if [ -d "$cache" ]; then vols+=(-v "$cache:$cache:ro"); fi
  if [ -d "$dylibdir" ]; then vols+=(-v "$dylibdir:$dylibdir:ro"); fi
  # HOME resta quello dell'host perché il runtime cerca la cache delle lib in `$HOME/.gmbasic`
  # (montata sopra, in sola lettura): inventare una HOME diversa farebbe cercare le FFI altrove.
  # `--user` tiene i file creati dal programma dello stesso proprietario dell'host: niente
  # artefatti root nella cartella del sample o nello specchio del MiniTest.
  docker run --rm --platform "$CROSS_EXEC_PLAT" \
    --user "$(id -u):$(id -g)" \
    -e "HOME=$HOME" -e "LD_LIBRARY_PATH=$cache:$dylibdir" \
    "${vols[@]}" ${CROSS_EXEC_EXTRA_VOLS[@]+"${CROSS_EXEC_EXTRA_VOLS[@]}"} \
    "$CROSS_EXEC_IMAGE" "$exe" "$@"
}
