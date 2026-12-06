#!/usr/bin/env bash
# libs_wasm_thirdparty.sh — F8: cross-compilazione per `wasm32-wasi` delle terze parti che il
# runtime C gia' usa sul nativo (zlib, zstd, brotli, lz4, bzip2, xz, pcre2, sqlite3).
#
# PERCHE'. Le gambe native prendono queste librerie dalla cache del RID
# (`~/.gmbasic/libs/<rid>/{lib,include}`), popolata dai bundle di release. Per `wasm32-wasi`
# quella cache non esiste (WASI non ha ne' un pacchetto zlib ne' sqlite): i moduli del runtime
# che le usano (`gmb_compress`, `gmb_bzip2`, `gmb_sql`, `gmb_memory`, ...) restano fuori dal
# profilo e i programmi che li toccano non linkano. Questo tool produce quella cache per wasm,
# con lo SCHEMA IDENTICO al nativo: `<dest>/lib/lib<name>.a` + `<dest>/include/*.h`, dove
# `<name>` sono i nomi veri delle librerie (z, zstd, brotlienc, brotlidec, bzip2 -> bz2, ...),
# cosi' il modello mentale non cambia fra le gambe.
#
# SORGENTI. Non sono vendute nel repo (sono terze parti): si scaricano una volta da URL
# IMMUTABILI (tag/release) e si verificano con SHA-256 PINNATO qui sotto. Le sorgenti restano
# in `<src>` (default `~/.gmbasic/third_party/src`), gli archivi in `<dest>`
# (default `~/.gmbasic/libs/wasm32-wasi`). NIENTE variabili d'ambiente: tutto e' argomento.
#
# USO
#   tools/sh/libs_wasm_thirdparty.sh build [--src DIR] [--dest DIR] [--force] [nome...]
#   tools/sh/libs_wasm_thirdparty.sh fetch [--src DIR] [nome...]
#   tools/sh/libs_wasm_thirdparty.sh status [--dest DIR]
#   tools/sh/libs_wasm_thirdparty.sh print [--dest DIR]     # shell-eval: TP_INC/TP_LIB/...
#
# `build` senza nomi costruisce TUTTE le librerie. `print` non compila: dice solo cosa c'e'
# (TP_STATUS=missing|partial|ok, e i flag per gruppo) e gli array da usare nel link.
#
# Il compilatore e' quello del RID wasm (`tools/sh/zigcc.sh`, `zig cc -target wasm32-wasi`):
# e' la stessa toolchain di `wasm_test_boot.sh`, quindi oggetti e link sono ABI-compatibili.
set -uo pipefail

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
ZIG=""

SRC="${HOME}/.gmbasic/third_party/src"
DEST="${HOME}/.gmbasic/libs/wasm32-wasi"
MODE="build"
FORCE=0
NAMES=()

# ── tabella: nome | versione | tipo | sha256 | URL ────────────────────────────────────────────
# Gli SHA-256 sono quelli dei file scaricati al primo fetch (pin: un sorgente che cambia
# contenuto sotto lo stesso URL si rifiuta). Per aggiornare una versione si cambia la riga.
#   tar  = .tar.gz (si estrae con tar)
#   zip  = .zip    (si estrae con unzip)
TP_TABLE='
zlib    1.3.1  tar 17e88863f3600672ab49182f217281b6fc4d3c762bde361935e436a95214d05c https://github.com/madler/zlib/archive/refs/tags/v1.3.1.tar.gz
zstd    1.5.6  tar 8c29e06cf42aacc1eafc4077ae2ec6c6fcb96a626157e0593d5e82a34fd403c1 https://github.com/facebook/zstd/releases/download/v1.5.6/zstd-1.5.6.tar.gz
brotli  1.1.0  tar e720a6ca29428b803f4ad165371771f5398faba397edf6778837a18599ea13ff https://github.com/google/brotli/archive/refs/tags/v1.1.0.tar.gz
lz4     1.9.4  tar 0b0e3aa07c8c063ddf40b082bdf7e37a1562bda40a0ff5272957f3e987e0e54b https://github.com/lz4/lz4/archive/refs/tags/v1.9.4.tar.gz
bzip2   1.0.8  tar ab5a03176ee106d3f0fa90e381da478ddae405918153cca248e682cd0c4a2269 https://sourceware.org/pub/bzip2/bzip2-1.0.8.tar.gz
xz      5.4.6  tar aeba3e03bf8140ddedf62a0a367158340520f6b384f75ca6045ccc6c0d43fd5c https://github.com/tukaani-project/xz/releases/download/v5.4.6/xz-5.4.6.tar.gz
pcre2   10.44  tar 86b9cb0aa3bcb7994faa88018292bc704cdbb708e785f7c74352ff6ea7d3175b https://github.com/PCRE2Project/pcre2/releases/download/pcre2-10.44/pcre2-10.44.tar.gz
sqlite3 3.46.0 zip 712a7d09d2a22652fb06a49af516e051979a3984adb067da86760e60ed51a7f5 https://www.sqlite.org/2024/sqlite-amalgamation-3460000.zip
'

ALL_NAMES=(zlib zstd brotli lz4 bzip2 xz pcre2 sqlite3)

usage() { sed -n '2,30p' "$0" | sed 's/^# \{0,1\}//'; exit 2; }

log() { printf '%s\n' "$*"; }

row_for() {   # $1 = nome ; stampa "ver tipo sha url"
  printf '%s\n' "$TP_TABLE" | awk -v n="$1" '$1==n { $1=""; sub(/^ +/,""); print; exit }'
}

versions_of() { "$ZIG" version 2>/dev/null; }

# ── fetch ────────────────────────────────────────────────────────────────────────────────────
fetch_one() {   # $1 = nome ; echo 0 se la sorgente e' pronta
  local n="$1" ver kind sha url dl dir got
  read -r ver kind sha url <<<"$(row_for "$n")"
  [ -n "${ver:-}" ] || { log "ERRORE: '$n' non e' nella tabella"; return 1; }
  case "$n" in
    sqlite3) dir="$SRC/sqlite-amalgamation-3460000"; dl="$SRC/dl/$n-$ver.zip" ;;
    *)       dir="$SRC/$n-$ver";                dl="$SRC/dl/$n-$ver.tar.gz" ;;
  esac
  if [ -d "$dir" ] && [ "$FORCE" -eq 0 ]; then log "  $n $ver: sorgente presente"; return 0; fi
  mkdir -p "$SRC/dl"
  if [ ! -f "$dl" ] || [ "$FORCE" -eq 1 ]; then
    log "  $n $ver: scarico $url"
    curl -fsSL --retry 2 --max-time 180 -o "$dl.part" "$url" || {
      log "ERRORE: download fallito per $n"; rm -f "$dl.part"; return 1; }
    mv "$dl.part" "$dl"
  fi
  got="$(shasum -a 256 "$dl" | awk '{print $1}')"
  if [ "$sha" != "$got" ]; then
    log "ERRORE: SHA-256 di $n non corrisponde (atteso $sha, ottenuto $got)"
    return 1
  fi
  rm -rf "$dir"
  case "$kind" in
    tar) tar xzf "$dl" -C "$SRC" 2>/dev/null || { log "ERRORE: estrazione $n"; return 1; } ;;
    zip) mkdir -p "$SRC/xtmp" && unzip -oq "$dl" -d "$SRC/xtmp" || { log "ERRORE: unzip $n"; return 1; }
         # l'amalgama si estrae in una cartella col nome dell'archivio: la si normalizza
         mv "$SRC"/xtmp/sqlite-amalgamation-* "$dir" 2>/dev/null || true
         rm -rf "$SRC/xtmp" ;;
  esac
  [ -d "$dir" ] || { log "ERRORE: $n estratto ma '$dir' non esiste"; return 1; }
  log "  $n $ver: pronto in $dir"
  return 0
}

cmd_fetch() {
  local n rc=0; local names=(); [ ${#NAMES[@]} -gt 0 ] && names=("${NAMES[@]}"); [ ${#names[@]} -eq 0 ] && names=("${ALL_NAMES[@]}")
  for n in "${names[@]}"; do fetch_one "$n" || rc=1; done
  return "$rc"
}

# ── build ────────────────────────────────────────────────────────────────────────────────────
objdir() { printf '%s/%s' "$W" "$1"; }

# compila una lista di sorgenti in <out>/*.o; filtra per nome con la funzione `skip` del chiamante
compile_list() {   # $1=lib $2=outdir $3.. flags  ; sorgenti da stdin
  local lib="$1" out="$2"; shift 2
  local f b o msg ok=0 ko=0
  mkdir -p "$out"
  while IFS= read -r f; do
    [ -f "$f" ] || continue
    b="$(basename "$f" .c)"
    o="$out/$b.o"
    if [ -f "$o" ] && [ "$FORCE" -eq 0 ]; then ok=$((ok+1)); continue; fi
    if msg="$("$ZIG" cc "${TP_CC[@]}" "$@" -c "$f" -o "$o" 2>&1)"; then
      ok=$((ok+1))
    else
      ko=$((ko+1))
      log "    KO $lib/$b: $(printf '%s' "$msg" | grep -m1 'error:' | sed 's/.*error: //' | cut -c1-130)"
    fi
  done
  log "  $lib: $ok oggetti, $ko errori"
  [ "$ko" -eq 0 ]
}

ar_out() {   # $1 = archivio ; $2 = outdir
  local a="$1" d="$2"
  rm -f "$a"
  # shellcheck disable=SC2046
  "$ZIG" ar rcs "$a" "$d"/*.o || return 1
  log "    -> $(basename "$a") ($(wc -c <"$a" | tr -d ' ') byte)"
}

copy_headers() {   # $1 = dir sorgente header, si copia ricorsivamente nel DEST/include
  local d="$1"
  [ -d "$d" ] || return 0
  mkdir -p "$DEST/include"
  ( cd "$d" && find . -name '*.h' -print0 | while IFS= read -r -d '' h; do
      mkdir -p "$DEST/include/$(dirname "$h")"; cp "$h" "$DEST/include/$h"
    done )
}

built_ok() { [ -f "$DEST/.stamp/$1.ok" ] && [ "$FORCE" -eq 0 ]; }
stamp() { mkdir -p "$DEST/.stamp"; printf 'recipe-1 zig=%s\n' "$(versions_of)" > "$DEST/.stamp/$1.ok"; }

build_zlib() {
  local s="$SRC/zlib-1.3.1" out; out="$(objdir zlib)"; mkdir -p "$out"
  compile_list zlib "$out" -DHAVE_UNISTD_H -I "$s" < <(find "$s" -maxdepth 1 -name '*.c' | sort) || return 1
  ar_out "$DEST/lib/libz.a" "$out" || return 1
  mkdir -p "$DEST/include"; cp "$s/zlib.h" "$s/zconf.h" "$DEST/include/"
}

build_zstd() {
  local s="$SRC/zstd-1.5.6" out; out="$(objdir zstd)"; mkdir -p "$out"
  compile_list zstd "$out" -DZSTD_LEGACY_SUPPORT=0 -I "$s/lib" -I "$s/lib/common" \
    < <(find "$s/lib/common" "$s/lib/compress" "$s/lib/decompress" -maxdepth 1 -name '*.c' | sort) || return 1
  ar_out "$DEST/lib/libzstd.a" "$out" || return 1
  mkdir -p "$DEST/include"; cp "$s/lib/zstd.h" "$s/lib/zstd_errors.h" "$s/lib/zdict.h" "$DEST/include/"
}

build_brotli() {
  local s="$SRC/brotli-1.1.0" out; out="$(objdir brotli)"; mkdir -p "$out"
  local inc=(-DBROTLI_BUILD_PORTABLE -I "$s/c/include")
  compile_list brotli "$out" "${inc[@]}" < <(find "$s/c/common" -maxdepth 1 -name '*.c' | sort) || return 1
  ar_out "$DEST/lib/libbrotlicommon.a" "$out" || return 1
  local e="$out/enc" d="$out/dec"
  compile_list brotlienc "$e" "${inc[@]}" < <(find "$s/c/enc" -maxdepth 1 -name '*.c' | sort) || return 1
  ar_out "$DEST/lib/libbrotlienc.a" "$e" || return 1
  compile_list brotlidec "$d" "${inc[@]}" < <(find "$s/c/dec" -maxdepth 1 -name '*.c' | sort) || return 1
  ar_out "$DEST/lib/libbrotlidec.a" "$d" || return 1
  copy_headers "$s/c/include"
}

build_lz4() {
  local s="$SRC/lz4-1.9.4" out; out="$(objdir lz4)"; mkdir -p "$out"
  compile_list lz4 "$out" -DLZ4F_HEAPMODE=1 -I "$s/lib" < <(find "$s/lib" -maxdepth 1 -name '*.c' | sort) || return 1
  ar_out "$DEST/lib/liblz4.a" "$out" || return 1
  mkdir -p "$DEST/include"
  cp "$s/lib/lz4.h" "$s/lib/lz4hc.h" "$s/lib/lz4frame.h" "$s/lib/lz4file.h" "$DEST/include/"
}

build_bzip2() {
  local s="$SRC/bzip2-1.0.8" out; out="$(objdir bzip2)"; mkdir -p "$out"
  local f
  # SOLO la libreria (blocksort..randtable): il tarball contiene anche i programmi (main.c,
  # bzip2recover, dlltest/spewG/unzcrash) che non c'entrano e usano <signal.h>.
  ( for f in blocksort bzlib compress crctable decompress huffman randtable; do printf '%s/%s.c\n' "$s" "$f"; done ) |
    compile_list bzip2 "$out" -I "$s" || return 1
  ar_out "$DEST/lib/libbz2.a" "$out" || return 1
  mkdir -p "$DEST/include"; cp "$s/bzlib.h" "$DEST/include/"
}

build_xz() {
  local s="$SRC/xz-5.4.6" out cfg; out="$(objdir xz)"; cfg="$W/xz/cfg"
  mkdir -p "$out" "$cfg"
  # config.h per WASI: liblzma si compila senza `configure` se le feature sono dichiarate.
  # Solo LZMA1/LZMA2/DELTA (+ filtro x86) e i check CRC32/CRC64/SHA-256: e' cio' che serve a
  # `gmb_compress` (easy_buffer_encode/decode) e a uno stream .xz standard.
  cat > "$cfg/config.h" <<'EOF'
#define PACKAGE "xz-utils"
#define PACKAGE_NAME "XZ Utils"
#define PACKAGE_VERSION "5.4.6"
#define VERSION "5.4.6"
#define HAVE_STDBOOL_H 1
#define HAVE_STDINT_H 1
#define HAVE_INTTYPES_H 1
#define HAVE_LIMITS_H 1
#define HAVE_STDIO_H 1
#define HAVE_STDLIB_H 1
#define HAVE_STRING_H 1
#define HAVE_STRINGS_H 1
#define HAVE_SYS_STAT_H 1
#define HAVE_SYS_TYPES_H 1
#define HAVE_SYS_TIME_H 1
#define HAVE_UNISTD_H 1
#define HAVE_FCNTL_H 1
#define HAVE_ERRNO_H 1
#define HAVE_WCHAR_H 1
#define SIZEOF_SIZE_T 4
#define HAVE_DECODERS 1
#define HAVE_ENCODERS 1
#define HAVE_DECODER_LZMA1 1
#define HAVE_DECODER_LZMA2 1
#define HAVE_DECODER_DELTA 1
#define HAVE_DECODER_X86 1
#define HAVE_ENCODER_LZMA1 1
#define HAVE_ENCODER_LZMA2 1
#define HAVE_ENCODER_DELTA 1
#define HAVE_ENCODER_X86 1
#define HAVE_CHECK_CRC32 1
#define HAVE_CHECK_CRC64 1
#define HAVE_CHECK_SHA256 1
#define HAVE_MF_HC3 1
#define HAVE_MF_HC4 1
#define HAVE_MF_BT2 1
#define HAVE_MF_BT3 1
#define HAVE_MF_BT4 1
#define TUKLIB_FAST_UNALIGNED_ACCESS 1
#define TUKLIB_USE_UNSAFE_TYPE_PUNNING 1
EOF
  local inc=(-D_WASI_EMULATED_SIGNAL -DHAVE_CONFIG_H -DNDEBUG
             -I "$cfg" -I "$s/src/liblzma/api" -I "$s/src/liblzma/common" -I "$s/src/liblzma"
             -I "$s/src/liblzma/lz" -I "$s/src/liblzma/lzma" -I "$s/src/liblzma/check"
             -I "$s/src/liblzma/delta" -I "$s/src/liblzma/rangecoder" -I "$s/src/liblzma/simple"
             -I "$s/src/common")
  local f b
  ( for f in "$s"/src/liblzma/{common,check,lz,delta,lzma,rangecoder,simple}/*.c; do
      b="$(basename "$f" .c)"
      case "$b" in
        # generatori (hanno un main proprio), varianti MT (thread non disponibili su WASI),
        # `crc32_small` (ridondante: la tabella la definisce `crc32_fast` via crc32_table.c)
        *_tablegen|*_mt|outqueue|microlzma_*|crc32_small) continue ;;
      esac
      printf '%s\n' "$f"
    done ) | compile_list xz "$out" "${inc[@]}" || return 1
  ar_out "$DEST/lib/liblzma.a" "$out" || return 1
  copy_headers "$s/src/liblzma/api"
}

build_pcre2() {
  local s="$SRC/pcre2-10.44" out cfg; out="$(objdir pcre2)"; cfg="$W/pcre2/cfg"
  mkdir -p "$out" "$cfg"
  # pcre2.h e config.h sono GENERATI da `configure`: i `.generic` sono la loro versione
  # pronta. Le chartables sono il `.dist` ufficiale (gia' compilate).
  cp "$s/src/config.h.generic" "$cfg/config.h"
  cp "$s/src/pcre2.h.generic" "$cfg/pcre2.h"
  cp "$s/src/pcre2_chartables.c.dist" "$cfg/pcre2_chartables.c"
  local inc=(-D_WASI_EMULATED_SIGNAL -DHAVE_CONFIG_H -DPCRE2_CODE_UNIT_WIDTH=8 -DPCRE2_STATIC
             -I "$cfg" -I "$s/src")
  local f b
  ( for f in "$s"/src/pcre2_*.c "$cfg/pcre2_chartables.c"; do
      b="$(basename "$f" .c)"
      case "$b" in
        pcre2test*|pcre2grep*|pcre2demo*|pcre2_fuzzsupport*|pcre2_dftables*|pcre2posix*|\
        pcre2_jit_*|pcre2_printint) continue ;;
      esac
      printf '%s\n' "$f"
    done ) | compile_list pcre2 "$out" "${inc[@]}" || return 1
  ar_out "$DEST/lib/libpcre2-8.a" "$out" || return 1
  mkdir -p "$DEST/include"; cp "$cfg/pcre2.h" "$DEST/include/"
}

build_sqlite3() {
  local s="$SRC/sqlite-amalgamation-3460000" out; out="$(objdir sqlite3)"; mkdir -p "$out"
  # Un solo oggetto: l'amalgama. Thread-safe non serve (WASI single-thread nel profilo),
  # load_extension non esiste, le API deprecate non le usa nessuno del runtime.
  compile_list sqlite3 "$out" -DSQLITE_THREADSAFE=0 -DSQLITE_OMIT_LOAD_EXTENSION \
    -DSQLITE_DQS=0 -DSQLITE_OMIT_DEPRECATED -DSQLITE_OS_UNIX=1 -I "$s" \
    < <(printf '%s/sqlite3.c\n' "$s") || return 1
  ar_out "$DEST/lib/libsqlite3.a" "$out" || return 1
  mkdir -p "$DEST/include"; cp "$s/sqlite3.h" "$s/sqlite3ext.h" "$DEST/include/"
}

build_one() {
  local n="$1"
  if built_ok "$n"; then log "  $n: gia' costruito ($DEST/.stamp/$n.ok)"; return 0; fi
  mkdir -p "$DEST/lib" "$DEST/include"
  log "  $n: compilo per wasm32-wasi"
  "build_$n" || return 1
  stamp "$n"
}

cmd_build() {
  local n rc=0; local names=(); [ ${#NAMES[@]} -gt 0 ] && names=("${NAMES[@]}"); [ ${#names[@]} -eq 0 ] && names=("${ALL_NAMES[@]}")
  for n in "${names[@]}"; do
    fetch_one "$n" || { rc=1; continue; }
    build_one "$n" || rc=1
  done
  return "$rc"
}

# ── status / print ───────────────────────────────────────────────────────────────────────────
have() { [ -f "$DEST/lib/$1" ]; }
group_compression() { have libz.a && have libzstd.a && have libbrotlicommon.a && have libbrotlienc.a \
                      && have libbrotlidec.a && have liblz4.a && have libbz2.a && have liblzma.a; }

cmd_status() {
  local n
  printf 'dest: %s\n' "$DEST"
  for n in "${ALL_NAMES[@]}"; do
    printf '  %-8s %s\n' "$n" "$( [ -f "$DEST/.stamp/$n.ok" ] && echo costruito || echo MANCANTE )"
  done
  group_compression && printf '  compressione: disponibile\n' || printf '  compressione: incompleta\n'
  have libpcre2-8.a && printf '  pcre2: disponibile\n' || printf '  pcre2: mancante\n'
  have libsqlite3.a && printf '  sqlite3: disponibile\n' || printf '  sqlite3: mancante\n'
}

cmd_print() {
  local libs=() incs=(-I "$DEST/include") cflags=() status="missing" n_all=0 n_have=0
  local n
  for n in "${ALL_NAMES[@]}"; do n_all=$((n_all+1)); [ -f "$DEST/.stamp/$n.ok" ] && n_have=$((n_have+1)); done
  [ "$n_have" -eq "$n_all" ] && status="ok"
  [ "$n_have" -gt 0 ] && [ "$n_have" -lt "$n_all" ] && status="partial"
  printf 'TP_STATUS=%s\n' "$status"
  printf 'TP_DEST=%q\n' "$DEST"
  if group_compression; then
    printf 'TP_HAS_COMPRESSION=1\n'
    # ordine = dipendenze: enc/dec prima di common, poi il resto (nessuna dipendenza incrociata)
    libs+=("$DEST/lib/libbrotlienc.a" "$DEST/lib/libbrotlidec.a" "$DEST/lib/libbrotlicommon.a"
           "$DEST/lib/libzstd.a" "$DEST/lib/liblz4.a" "$DEST/lib/liblzma.a"
           "$DEST/lib/libbz2.a" "$DEST/lib/libz.a")
    cflags+=(-DGMB_HAVE_ZSTD=1 -DGMB_HAVE_LZ4=1 -DGMB_HAVE_LZMA=1)
  else
    printf 'TP_HAS_COMPRESSION=0\n'
  fi
  if have libpcre2-8.a; then printf 'TP_HAS_PCRE2=1\n'; libs+=("$DEST/lib/libpcre2-8.a"); else printf 'TP_HAS_PCRE2=0\n'; fi
  if have libsqlite3.a; then printf 'TP_HAS_SQLITE=1\n'; libs+=("$DEST/lib/libsqlite3.a"); else printf 'TP_HAS_SQLITE=0\n'; fi
  printf 'TP_INC=(%s)\n' "$(printf '%q ' "${incs[@]}")"
  if [ ${#libs[@]} -gt 0 ]; then printf 'TP_LIB=(%s)\n' "$(printf '%q ' "${libs[@]}")"; else printf 'TP_LIB=()\n'; fi
  if [ ${#cflags[@]} -gt 0 ]; then printf 'TP_CFLAGS=(%s)\n' "$(printf '%q ' "${cflags[@]}")"; else printf 'TP_CFLAGS=()\n'; fi
}

# ── argomenti ────────────────────────────────────────────────────────────────────────────────
while [ "$#" -gt 0 ]; do
  case "$1" in
    --src)  SRC="$2"; shift 2 ;;
    --dest) DEST="$2"; shift 2 ;;
    --force) FORCE=1; shift ;;
    -h|--help) usage ;;
    build|fetch|status|print) MODE="$1"; shift ;;
    -*) echo "opzione sconosciuta: $1" >&2; usage ;;
    *) NAMES+=("$1"); shift ;;
  esac
done
SRC="${SRC/#\~/$HOME}"; DEST="${DEST/#\~/$HOME}"

need_zig() {
  [ -n "$ZIG" ] && return 0
  ZIG="$(bash "$ROOT/tools/sh/zigcc.sh" --print-zig 2>/dev/null)" || {
    echo "libs_wasm_thirdparty: zig non trovato (rimedio: gmbadmin first-use)" >&2; return 1; }
  TP_CC=(-target wasm32-wasi -O1 -w)
  W="$(mktemp -d "${TMPDIR:-/tmp}/gmb_wasm3p.XXXXXX")"
  trap 'rm -rf "$W"' EXIT
}
TP_CC=()
W=""

case "$MODE" in
  # `fetch` scarica soltanto: non serve una toolchain.
  fetch)  cmd_fetch ;;
  build)  need_zig && cmd_build ;;
  status) cmd_status ;;
  print)  cmd_print ;;
esac
