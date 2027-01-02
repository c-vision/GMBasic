#!/usr/bin/env bash
# tools/sh/binaryen.sh — risoluzione di binaryen (wasm-opt) per la gamba wasm32-wasi.
#
# PERCHÉ ESISTE. Asyncify (piano `Piani/(open) - C99Native-Wasm32-Wasi-e-Gamba-GPM.md`
# §5) è un PASS di binaryen: il `.wasm` linkato dai programmi con GPM viene
# instrumentato con `wasm-opt --asyncify`. Binaryen non è nel repo e non è nel PATH
# su tutte le macchine: si risolve UNA volta, con lo stesso schema di `zigcc.sh`
# (mai un percorso versionato cablato in un altro script).
#
# RISOLUZIONE, in ordine (AGENTS: nessuna variabile d'ambiente per il comportamento,
# solo argomenti):
#   1. `--binaryen <path>`   percorso esplicito del binario wasm-opt;
#   2. `--ver <v>`           versione da cercare nella cache (default: BINARYEN_VERSION);
#   3. cache: ~/.gmbasic/toolchains/binaryen/<versione>-<rid>/bin/wasm-opt
#                            (poi qualunque <versione>-*/bin/wasm-opt);
#   4. `wasm-opt` nel PATH   (ultima spiaggia: toolchain di sistema);
#   5. errore esplicito che dice COSA manca e COME installarlo (mai fallback silenzioso).
#
# COMANDI
#   tools/sh/binaryen.sh --print-wasm-opt     stampa il percorso risolto
#   tools/sh/binaryen.sh --version            stampa la versione del binario risolto
#   tools/sh/binaryen.sh fetch [--ver v]      scarica l'asset del host nella cache
#                                             e ne verifica lo SHA256 (asset `.sha256`)
#   tools/sh/binaryen.sh -- <argomenti…>      esegue wasm-opt con quegli argomenti
#
# RID coperti dal `fetch`: osx-arm64 / osx-x64 / linux-x64 / linux-arm64. Gli asset
# ufficiali di binaryen per macOS sono universali (arm64+x86_64): lo stesso tarball
# serve entrambi i RID, cambia solo la cartella di cache.
set -u

BINARYEN_VERSION="123"
CACHE_ROOT="${HOME}/.gmbasic/toolchains/binaryen"
BINARYEN_FETCH_TMP=""
cleanup_fetch_tmp() { [ -n "$BINARYEN_FETCH_TMP" ] && rm -rf "$BINARYEN_FETCH_TMP"; }
trap cleanup_fetch_tmp EXIT

usage() { sed -n '2,30p' "$0" | sed 's/^# \{0,1\}//'; exit 2; }

rid() {
  case "$(uname -s)" in
    Darwin)
      case "$(uname -m)" in
        arm64) echo "osx-arm64" ;;
        x86_64) echo "osx-x64" ;;
        *) echo "osx-$(uname -m)" ;;
      esac ;;
    Linux)
      case "$(uname -m)" in
        x86_64) echo "linux-x64" ;;
        aarch64|arm64) echo "linux-arm64" ;;
        *) echo "linux-$(uname -m)" ;;
      esac ;;
    *) echo "unknown-$(uname -s)-$(uname -m)" ;;
  esac
}

# Trova wasm-opt in una cartella <ver>-<rid>/bin. Stampa il primo esistente.
find_in_cache() {
  local ver="$1" exact rid_glob
  exact="${CACHE_ROOT}/${ver}-$(rid)/bin/wasm-opt"
  [ -x "$exact" ] && { printf '%s\n' "$exact"; return 0; }
  for rid_glob in "${CACHE_ROOT}/${ver}"-*/bin/wasm-opt; do
    [ -x "$rid_glob" ] && { printf '%s\n' "$rid_glob"; return 0; }
  done
  return 1
}

# Asset ufficiale di binaryen per il RID host e nome dello SHA256 pubblicato accanto.
asset_for_rid() {
  case "$1" in
    osx-arm64|osx-x64) echo "binaryen-version_${2}-arm64-macos.tar.gz" ;;
    linux-x64)         echo "binaryen-version_${2}-x86_64-linux.tar.gz" ;;
    linux-arm64)       echo "binaryen-version_${2}-aarch64-linux.tar.gz" ;;
    *) return 1 ;;
  esac
}

fetch() {
  local ver="$BINARYEN_VERSION" r a url sha_url tmp dst want got
  while [ "$#" -gt 0 ]; do
    case "$1" in
      --ver) ver="${2:-}"; shift 2 ;;
      --ver=*) ver="${1#--ver=}"; shift ;;
      *) echo "binaryen.sh fetch: argomento sconosciuto: $1" >&2; exit 2 ;;
    esac
  done
  r="$(rid)"
  a="$(asset_for_rid "$r" "$ver")" || {
    echo "binaryen.sh: nessun asset noto per il RID '$r' (version $ver)" >&2; exit 3; }
  url="https://github.com/WebAssembly/binaryen/releases/download/version_${ver}/${a}"
  sha_url="${url}.sha256"
  dst="${CACHE_ROOT}/${ver}-${r}"
  if [ -x "${dst}/bin/wasm-opt" ]; then
    echo "binaryen ${ver} già presente: ${dst}/bin/wasm-opt"
    return 0
  fi
  tmp="$(mktemp -d "${TMPDIR:-/tmp}/gmb_binaryen.XXXXXX")" || exit 3
  BINARYEN_FETCH_TMP="$tmp"
  echo "scarico ${url}"
  curl -fsSL "$url" -o "${tmp}/${a}" || { echo "binaryen.sh: download fallito" >&2; exit 4; }
  # Lo SHA256 ufficiale è pubblicato dal release accanto all'asset. Se il file non
  # è raggiungibile si FERMA: un binario non verificato non entra nella cache.
  curl -fsSL "$sha_url" -o "${tmp}/${a}.sha256" || {
    echo "binaryen.sh: SHA256 non raggiungibile (${sha_url}); installazione RIFIUTATA" >&2; exit 5; }
  want="$(awk '{print $1}' "${tmp}/${a}.sha256")"
  got="$( { shasum -a 256 "${tmp}/${a}" 2>/dev/null || sha256sum "${tmp}/${a}" 2>/dev/null; } | awk '{print $1}')"
  if [ -z "$want" ] || [ "$want" != "$got" ]; then
    echo "binaryen.sh: SHA256 NON corrispondente (atteso $want, ottenuto $got)" >&2; exit 5
  fi
  mkdir -p "$dst" || exit 3
  tar -xzf "${tmp}/${a}" -C "$tmp" || { echo "binaryen.sh: estrazione fallita" >&2; exit 6; }
  # Il tarball ha una cartella radice `binaryen-version_<v>/` (a volte con suffisso).
  local root
  root="$(find "$tmp" -maxdepth 1 -type d -name 'binaryen-*' ! -path "$tmp" | head -1)"
  [ -n "$root" ] || { echo "binaryen.sh: tarball inatteso (nessuna cartella binaryen-*)" >&2; exit 6; }
  cp -R "$root"/. "$dst"/ || { echo "binaryen.sh: copia nella cache fallita" >&2; exit 6; }
  [ -x "${dst}/bin/wasm-opt" ] || { echo "binaryen.sh: wasm-opt assente dopo l'estrazione" >&2; exit 6; }
  echo "installato: ${dst}/bin/wasm-opt"
}

# --- dispatch -----------------------------------------------------------------
MODE="exec"; EXPLICIT=""; SHOW_VERSION=0
while [ "$#" -gt 0 ]; do
  case "$1" in
    --binaryen)  EXPLICIT="${2:-}"; shift 2 ;;
    --binaryen=*) EXPLICIT="${1#--binaryen=}"; shift ;;
    --ver) BINARYEN_VERSION="${2:-}"; shift 2 ;;
    --ver=*) BINARYEN_VERSION="${1#--ver=}"; shift ;;
    --version) SHOW_VERSION=1; shift ;;
    --print-wasm-opt) MODE="print"; shift ;;
    fetch) MODE="fetch"; shift ;;
    --) shift; break ;;
    -h|--help) usage ;;
    *) break ;;
  esac
done

if [ "$MODE" = "fetch" ]; then fetch "$@"; exit $?; fi

WASM_OPT=""
if [ -n "$EXPLICIT" ]; then
  [ -x "$EXPLICIT" ] || { echo "binaryen.sh: --binaryen '$EXPLICIT' non eseguibile" >&2; exit 1; }
  WASM_OPT="$EXPLICIT"
elif ! WASM_OPT="$(find_in_cache "$BINARYEN_VERSION")"; then
  if command -v wasm-opt >/dev/null 2>&1; then
    WASM_OPT="$(command -v wasm-opt)"
  else
    cat >&2 <<EOF
binaryen.sh: wasm-opt non trovato (versione cercata: ${BINARYEN_VERSION}, RID $(rid)).
Rimedio, uno dei due:
  tools/sh/binaryen.sh fetch            # scarica e verifica lo SHA256 nella cache
  tools/sh/binaryen.sh --binaryen <path> / --ver <v>   # binario già presente / versione
Cache attesa: ${CACHE_ROOT}/${BINARYEN_VERSION}-$(rid)/bin/wasm-opt
EOF
    exit 1
  fi
fi

if [ "$SHOW_VERSION" = "1" ]; then
  "$WASM_OPT" --version
  exit $?
fi
if [ "$MODE" = "print" ]; then printf '%s\n' "$WASM_OPT"; exit 0; fi

exec "$WASM_OPT" "$@"
