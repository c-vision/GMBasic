#!/usr/bin/env bash
# tools/sh/libs_exports_file.sh — i simboli che le NOSTRE dylib cercano a LOAD-TIME.
#
# Perché serve. Le dylib nostre (`libgmb_runtime_ai`, `libgmb_ai_llm`, `libgmb_3d`, …) non
# linkano il core: lo risolvono quando dyld le carica, e chi glielo fornisce è la TABELLA DEGLI
# EXPORT dell'ESEGUIBILE. Un simbolo assente non è un errore di link (la dylib ha uno stub a 0 e
# ci salta al primo uso): su Darwin ld64 esporta i globali dell'eseguibile, lld di `zig cc`
# dead-strippa quelli che nulla referenzia (misurato 2026-11-12: 32 assenti su 35 contro 0 di
# clang). Da qui UNA lista, due usi: `abi` la stampa (i runner la danno a `-Wl,-u,<simbolo>`),
# `verify` la confronta con gli export del binario appena linkato.
#
# Uso:
#   libs_exports_file.sh [abi] [<macho>…]            → ABI minima (4) + import flat-namespace
#   libs_exports_file.sh list <dir> [<dir>…]         → la lista completa delle dylib della cartella
#   libs_exports_file.sh verify <eseguibile> <lista> → exit 1 se la lista non è esportata
#
# `abi` accetta le dylib LINKATE che risolvono a load-time (`libgmb_3d`): i loro import
# flat-namespace sono requisiti del PROGRAMMA e nulla li referenzia, quindi senza `-u` lld li
# dead-strippa — misurato 2026-12-02: `zig cc` moriva prima di `main` con «symbol not found in
# flat namespace '_gmb_c99gpm_active'» (21 import, tutti definiti in `libgmb_runtime.a`).
# Gli import di TUTTE le dylib invece non si forzano: `-u` obbliga a TENERE l'oggetto che
# definisce il simbolo, e la lista piena portava `PRINT "ciao"` da 198 a 594 KB, con oggetti
# `gmb_ai_*` mai chiamati dal BASIC.
set -uo pipefail

MODE="${1:-abi}"
[ $# -gt 0 ] && shift

# I tre simboli che il core cerca con `dlsym(RTLD_DEFAULT, …)` (native/gmb_runtime_c/src/gmb_abi.c):
# non passano da un import, quindi non compaiono in `dyld_info -imports` e vanno aggiunti a mano.
DLSYM_SYMS=(_llmdesc_abi_valid _llmdesc_abi_locate _llmdesc_set_abi_policy)

die() { echo "libs_exports_file: $*" >&2; exit 2; }

need_dyld_info() {
  command -v dyld_info >/dev/null 2>&1 || die "dyld_info assente (serve per leggere gli import/exports Mach-O)"
}

# Import `<flat-namespace>` di una dylib, una riga per simbolo.
# `|| true`: una dylib senza import flat-namespace fa uscire `grep` con 1 e con `pipefail` la
# pipeline fallirebbe — non è un errore, è una dylib che non partecipa.
imports_of() {
  dyld_info -imports "$1" 2>/dev/null | grep 'flat-namespace' \
    | tr -s ' ' | cut -d' ' -f2 | grep '^_[A-Za-z_]' || true
}

# Export dell'eseguibile, una riga per simbolo.
exports_of() {
  dyld_info -exports "$1" 2>/dev/null | awk '{print $NF}' | grep '^_[A-Za-z_]' | sort -u || true
}

# Dipendenze Mach-O del binario (una riga per file), saltando le lib di sistema: quei simboli
# non sono "nostri" e non servono al confronto.
deps_of() {
  otool -L "$1" 2>/dev/null | tail -n +2 | sed -e 's/^[[:space:]]*//' | cut -d' ' -f1 \
    | grep -v '^/usr/lib/\|^/System/' || true
}

# LC_RPATH del binario (una riga per path).
rpaths_of() {
  otool -l "$1" 2>/dev/null \
    | awk '$1=="cmd" && $2=="LC_RPATH"{want=1;next} want && $1=="path"{print $2; want=0}' || true
}

# Path reale di una dipendenza: assoluto, @loader_path/@executable_path, oppure @rpath
# risolto sulle LC_RPATH del binario.
resolve_dep() {
  local exe="$1" dep="$2" ed base p
  ed="$(cd "$(dirname "$exe")" && pwd)"
  case "$dep" in
    @rpath/*)
      base="${dep#@rpath/}"
      for p in $(rpaths_of "$exe"); do
        case "$p" in
          @loader_path*) p="$ed${p#@loader_path}" ;;
          @executable_path*) p="$ed${p#@executable_path}" ;;
        esac
        if [ -f "$p/$base" ]; then printf '%s\n' "$p/$base"; return 0; fi
      done
      ;;
    @loader_path/*|@executable_path/*)
      base="${dep#@*_path/}"
      if [ -f "$ed/$base" ]; then printf '%s\n' "$ed/$base"; return 0; fi
      ;;
    /*)
      if [ -f "$dep" ]; then printf '%s\n' "$dep"; return 0; fi
      ;;
  esac
  return 1
}

# Tutti i simboli risolvibili A LOAD-TIME: export dell'eseguibile + export delle sue dylib.
# Serve da quando la core è CONDIVISA (commit 6be729f3): `_gmb_abi_set_llmdesc` vive in
# `libgmb_runtime_core.dylib`, quindi l'eseguibile lo IMPORTA e non lo esporta. Le dylib nostre
# lo cercano per nome (flat namespace) e dyld lo trova nell'immagine caricata: il gate deve
# guardare lì, non solo nella tabella export dell'eseguibile.
load_time_exports() {
  local bin="$1" dep r
  {
    exports_of "$bin"
    deps_of "$bin" | while IFS= read -r dep; do
      [ -n "$dep" ] || continue
      r="$(resolve_dep "$bin" "$dep")" || continue
      exports_of "$r"
    done
  } | sort -u
}

case "$MODE" in
  abi)
    # ABI MINIMA che il core deve offrire alla dylib quando questa si carica:
    #  - `gmb_abi_set_llmdesc`: chiamato dal COSTRUTTORE di libgmb_runtime_ai (load-time);
    #  - i tre target del `dlsym(RTLD_DEFAULT, …)` che non passano da un import.
    # Più gli import delle dylib passate come argomento (argomento vuoto o assente: niente).
    printf '%s\n' _gmb_abi_set_llmdesc "${DLSYM_SYMS[@]}"
    for _m in "$@"; do
      if [ -n "$_m" ] && [ -f "$_m" ]; then imports_of "$_m"; fi
    done
    ;;

  list)
    [ $# -ge 1 ] || die "list: serve almeno una directory"
    need_dyld_info
    {
      for dir in "$@"; do
        [ -d "$dir" ] || continue
        for d in "$dir"/libgmb*.dylib; do
          [ -f "$d" ] || continue
          imports_of "$d"
        done
      done
      printf '%s\n' "${DLSYM_SYMS[@]}"
    } | sort -u
    ;;

  verify)
    bin="${1:-}"; list_file="${2:-}"
    [ -n "$bin" ] && [ -n "$list_file" ] || die "verify: servono <eseguibile> <lista>"
    [ -f "$bin" ] || die "verify: eseguibile inesistente: $bin"
    [ -f "$list_file" ] || die "verify: lista inesistente: $list_file"
    need_dyld_info
    # I requisiti sono la LISTA (la stessa passata a `-u`); gli export sono quelli caricabili
    # a load-time: eseguibile + dylib che l'eseguibile carica (core condivisa, vedi sopra).
    # NON si guardano le dylib della cartella che il binario non linka: quelle non lo
    # salverebbero, e il gate tornerebbe a lasciar passare un binario incompleto.
    missing="$(comm -23 <(sort -u "$list_file") <(load_time_exports "$bin"))"
    if [ -n "$missing" ]; then
      echo "libs_exports_file: $(printf '%s\n' "$missing" | grep -c '^_') simboli cercati a load-time non esportati da $(basename "$bin") né dalle dylib che carica:" >&2
      printf '%s\n' "$missing" | sed 's/^/    /' >&2
      exit 1
    fi
    exit 0
    ;;

  *)
    die "modo sconosciuto: $MODE (abi|list|verify)"
    ;;
esac
