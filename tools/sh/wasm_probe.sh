#!/usr/bin/env bash
# tools/sh/wasm_probe.sh — misura riproducibile di C99Native verso wasm32-wasi.
#
# PERCHÉ ESISTE. Il piano `Piani/(open) - C99Native-Wasm32-Wasi-e-Gamba-GPM.md` (§1)
# riporta numeri misurati (emissione, compilazione wasm, archivio runtime, esecuzione
# reale). Questi numeri devono essere RIFATTI con un comando versionato, non con sonde
# in /tmp (AGENTS §0quinquies): senza, la prima regressione non si vede.
#
# SOTTOCAMANDI
#   measure <lista> [--sjlj]   .bas -> C (gmbnative --no-exe) -> compila wasm; TSV
#                              path, fase, esito, dettaglio (fase = emit | cc_wasm)
#   runtime-lib <outdir>       archivia il runtime core compilato per wasm
#                              (outdir/libgmb_runtime_wasm.a)
#   eval-lib <outdir>          archivio del VALUTATORE (compilatore C + VM/C) per wasm
#                              (outdir/libgmb_eval_wasm.a): su WASI non c'è dlopen, il
#                              valutatore si linka DENTRO il `.wasm`
#   src-stamp                  impronta dei sorgenti/header del runtime (una riga)
#   run <lista> [--verbose]    link + esegue con node:wasi + confronta con l'`EXPECT`
#                              del MiniTest (normalizzazione dell'oracolo ufficiale)
#
# NIENTE VARIABILI D'AMBIENTE per il comportamento (AGENTS, regola primaria):
# il compilatore si sceglie con `--zig <path>` o si risolve da `tools/sh/zigcc.sh`.
# L'output va SEMPRE in una directory passata dall'utente (mai la radice del repo).
set -u

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
G="$ROOT/GMBasic"
R="$G/native/gmb_runtime_c"
LLM="${LLMENV:-$ROOT/../LLMEnv}"

usage() { sed -n '2,23p' "$0" | sed 's/^# \{0,1\}//'; exit 2; }

# --- risoluzione zig: mai un percorso versionato cablato -------------------
ZIG_ARG=()
while [ "$#" -gt 0 ]; do
  case "$1" in
    --zig) ZIG_ARG=(--zig "${2:-}"); shift 2 ;;
    --zig=*) ZIG_ARG=(--zig "${1#--zig=}"); shift ;;
    *) break ;;
  esac
done
ZIG="$(bash "$ROOT/tools/sh/zigcc.sh" "${ZIG_ARG[@]+"${ZIG_ARG[@]}"}" --print-zig)" || {
  echo "wasm_probe: zig non risolto (vedi tools/sh/zigcc.sh)" >&2; exit 1; }

# --- F3: i flag del target wasm vivono SOLO nella tabella del RID ---------------------------
# Prima erano cablati in 5 punti di questo file (e in 2 di wasm_test_boot.sh): aggiungere un
# flag significava ricordarsi di tutti e sette. Ora la fonte è `gmb_link_set.sh`, la stessa che
# dichiara triple, dylib e terze parti. `LS_CFLAGS` è vuoto per i RID nativi (lì i cflags
# vengono dai settings del compilatore), quindi questo `eval` non tocca la gamba nativa.
eval "$(bash "$ROOT/tools/sh/gmb_link_set.sh" --rid wasm32-wasi)" || {
  echo "wasm_probe: gmb_link_set.sh non ha emesso il set del RID wasm32-wasi" >&2; exit 1; }
WASM_CC=(${LS_CFLAGS[@]+"${LS_CFLAGS[@]}"})

# --- F8: terze parti per wasm (zlib/zstd/brotli/lz4/bzip2/xz/pcre2/sqlite3) -----------------
# L'unica fonte e' `tools/sh/libs_wasm_thirdparty.sh`: con `build` materializza gli archivi
# nella cache del RID (`~/.gmbasic/libs/wasm32-wasi`, stesso schema del nativo) e `print`
# dice cosa c'e'. Se manca qualcosa il gruppo corrispondente resta FUORI dal profilo con la
# causa scritta (nessuno stub): i moduli che ne dipendono non entrano nell'archivio.
TP_INC=(); TP_LIB=(); TP_CFLAGS=()
TP_HAS_COMPRESSION=0; TP_HAS_PCRE2=0; TP_HAS_SQLITE=0; TP_STATUS=missing
eval "$(bash "$ROOT/tools/sh/libs_wasm_thirdparty.sh" print 2>/dev/null)"

# --- set di include (lo stesso della gamba nativa, + LLMEnv) --------------
# Riempe INC (array globale): bash 3.2 di macOS non ha `mapfile`.
# 2026-12-09: `shared/libs/geo/include` e' OBBLIGATORIO — `gmb_3d_terrain.c`
# include `gmbgeo_terrain.h` e senza il `-I` il file non compila: il runtime-lib lo
# salta (SKIP) e ogni programma 3D che usa `gmb_scene_terrain_tiles` finisce NOLINK.
# Non era un limite del wasm, era un buco di build-scope (misurato: aggiunto il -I,
# l'oggetto compila, 4,5 MB).
INC=()
inc_flags() {
  INC=(-I "$ROOT/shared/include" -I "$R/include" -I "$R/src"
    -I "$G/native/gmb_chart/include" -I "$G/native/gmb_compiler_c/include"
    -I "$G/native/gmb_agent_runtime" -I "$G/native/gmb_db_c/include"
    -I "$G/native/gmb_torch/include" -I "$G/native/gmb_doc_c/include"
    -I "$G/gmbllm/include"
    -I "$ROOT/shared/libs/graphics/include" -I "$ROOT/shared/libs/math/include"
    -I "$ROOT/shared/libs/compute/include" -I "$ROOT/shared/libs/geo/include"
    # `gmb_wasm_posix.c` definisce le FFI NATIVE assenti su wasm e ne usa le dichiarazioni
    # (`gmb_call.h`: `gmb_call_slot`, `gmb_closure_create`): stesso contratto, nessuna copia
    # di struct. Sta in fondo alla lista, così nessun header del runtime viene ombreggiato.
    -I "$G/native/gmb_vm_c")
  INC+=(${TP_INC[@]+"${TP_INC[@]}"})
  if [ -d "$LLM" ]; then
    INC+=(-I "$LLM/LLMCodec/include" -I "$LLM/LLMJinja" -I "$LLM/LLMEngine/moe/include"
      -I "$LLM/LLMEngine/asr/include" -I "$LLM/LLMEngine/mlx" -I "$LLM/LLMEngine/include"
      -I "$LLM/LLMEngine/Options" -I "$LLM/LLMEngine/plugin" -I "$LLM/LLMDesc"
      -I "$LLM/LLMToken/include" -I "$LLM/LLMToken")
  fi
}

# F2 nel repo: `gmb_c99gpm.h` NON include più <ucontext.h> sul ramo `__wasm32__`
# (il tipo e le due operazioni stanno in `gmb_ctx_wasm.h`), quindi la maschera di
# misura che c'era qui — e che esisteva solo per far compilare l'header — è stata
# ELIMINATA. Se un giorno ricomparisse un `<ucontext.h>` sul percorso wasm, la
# compilazione deve fallire, non essere mascherata.

# --- measure --------------------------------------------------------------
cmd_measure() {
  local list="${1:-}" out="${2:-}" mode="${3:-eh}"
  [ -n "$list" ] && [ -n "$out" ] || usage
  [ -r "$list" ] || { echo "wasm_probe: lista non leggibile: $list" >&2; exit 2; }
  local -a cc
  cc=(${WASM_CC[@]+"${WASM_CC[@]}"} -c)
  if [ "$mode" = "sjlj" ]; then
    # Variante MISURATA e SCARTATA (23/925 rompono il lowering `catchret`): si sostituisce
    # `-fwasm-exceptions` con sjlj. È l'unico punto in cui si deroga alla tabella del RID, e
    # l'eccezione è dichiarata qui invece di essere un secondo elenco di flag.
    cc=()
    for _x in ${WASM_CC[@]+"${WASM_CC[@]}"}; do
      [ "$_x" = "-fwasm-exceptions" ] || cc+=("$_x")
    done
    cc+=(-c -mllvm -wasm-enable-sjlj)
  fi
  inc_flags
  mkdir -p "$out"
  local f base c err
  while IFS= read -r f; do
    # Righe vuote e COMMENTI (`#`) non sono campioni: l'elenco versionato è documentato con
    # note per data, e un `#` preso per percorso diventerebbe un MISSING (misurato il
    # 2026-12-10: il conteggio atteso del gate contava le righe di commento e stampava un
    # falso `PASS=148/151`).
    case "$f" in ''|'#'*) continue;; esac
    base="$(printf '%s' "$f" | tr '/' '_' | sed 's/\.bas$//')"
    c="$out/$base.c"
    if ! "$ROOT/bin/gmbnative" "$f" "$c" --no-exe --profile core >"$out/$base.emit.log" 2>&1; then
      printf '%s\temit\tFAIL\t%s\n' "$f" \
        "$(grep -m1 -i 'error' "$out/$base.emit.log" | tr '\t' ' ' | cut -c1-120)"
      continue
    fi
    printf '%s\temit\tOK\t%s\n' "$f" "$(wc -c < "$c" | tr -d ' ')"
    err="$("$ZIG" cc "${cc[@]}" "${INC[@]}" "$c" -o "$out/$base.o" 2>&1 |
          grep -m1 'error:\|fatal error:')"
    if [ -z "$err" ]; then
      printf '%s\tcc_wasm\tOK\t%s\n' "$f" "$(wc -c < "$out/$base.o" | tr -d ' ')"
    else
      printf '%s\tcc_wasm\tFAIL\t%s\n' "$f" \
        "$(printf '%s' "$err" | sed 's/.*error: //' | tr '\t' ' ' | cut -c1-140)"
    fi
  done < "$list"
}

# --- runtime-lib ----------------------------------------------------------
# PROFILO: "tutto cio' che compila", non piu' una lista di domini fuori perimetro.
# PERCHE' E' CAMBIATO (2026-12-10). Il profilo a esclusione di domini (ai/agent/network/
# tui/sdl/doc/ffi/tray/…) nasceva dal fatto che quei moduli non compilavano per wasm. Con le
# correzioni di portabilita' (guardie `__wasm32__`, `gmb_wasm_posix.c`, header di terze parti)
# compilano TUTTI: misurato con i 404 sorgenti del runtime, restano fuori solo i file qui sotto,
# ognuno con la sua causa vera. Il profilo stretto non era solo inutile: era la ragione per cui
# il valutatore a runtime non si poteva linkare (il dispatcher della VM referenzia OGNI dominio;
# escluderne uno lascia `undefined symbol` al link del `.wasm`).
# Le voci sono NOMI DI FILE ESATTI (`\.c`), mai prefissi: un prefisso come `gmb_form` combacia
# anche con `gmb_format.c` e un prefisso largo (`gmb_ui_`) scarta moduli core.
#   gmb_graphics_text          testo con font TrueType: include <SDL2/SDL_ttf.h>. Nessun cross di
#                              SDL_ttf per wasm; il testo su wasm passa dal font a celle
#                              (`gmb_ui_wasm_text.c` + `gmb_gfx_cellfont.c`).
#   gmb_graphics_textscreen    il MODELLO 80x25 arriva DENTRO `gmb_ui_wasm_text.c` (lo `#include`
#                              come sorgente). Compilarlo anche a parte da' `duplicate symbol:
#                              gmb_gfx_textscreen_*` nel link (misurato il 2026-12-10).
#   gmb_ui_null                facce UI "nulle" del NATIVO: definiscono gli stessi
#                              `gmb_gfx_text_*`/`render_cells` che sul wasm fornisce
#                              `gmb_ui_wasm_text.c` (a celle) → doppia definizione. Nel profilo
#                              wasm vince l'implementazione a celle; il resto delle facce
#                              (finestre, dialoghi) arriva dalla VM (`gmb_tui_*`, `gmb_vm_tui*`).
#   gmb_ui_null_core           facce UI no-op del vecchio profilo ridotto: oggi TUI/form/
#                              controlli/console sono compilati davvero anche per wasm, quindi
#                              le loro definizioni vere (gmb_form.c, gmb_tui*.c, gmb_tui.c)
#                              sostituiscono gli stub — tenerlo darebbe simboli duplicati e
#                              no-op che vincono nell'archivio (gmb_ui_frame, gmb_form_active).
#   gmb_gfx_vulkan             present Vulkan (MoltenVK): include <vulkan/vulkan.h>.
#   gmb_pkg_ecdsa              OpenSSL (`openssl/evp.h`), non cross-compilato per wasm.
#   gmb_pkg_ed25519            OpenSSL.
WASM_EXCLUDE='gmb_graphics_text\.c|gmb_graphics_textscreen\.c|gmb_ui_null\.c|gmb_ui_null_core\.c|gmb_gfx_vulkan\.c|gmb_pkg_ecdsa\.c|gmb_pkg_ed25519\.c'
# 3D + AUDIO nel profilo (F12 passo C, 2026-12-06). `gmb_3d*` e la catena audio NON sono piu'
# fuori perimetro: il motore 3D e' C portabile (`math`/`string` + la suite `gm_gfx_*`) e
# `SCENE PRESENT` copia gia' il target nella pagina 2D (`gmb_gfx_present_argb_at`), quindi
# sul canvas del browser il 3D arriva senza GPU. Il linker li tira dentro solo se il
# programma usa `SCENE`: nessun import nuovo, il `.wasm` testuale resta WASI.
# L'audio e' richiesto dal LINK, non dalla grafica: `gmb_3d_cmd.c` chiama
# `gmb_3d_sound_reset/update` a ogni RESET/RENDER (M-SND), quindi servono `gmb_3d_audio.c`,
# `gmb_audio.c` e `gmb_audio_dev.c` (dlopen: in wasi-libc esiste e restituisce NULL → nessun
# device, gain/pan calcolati, silenzio). `gmb_synth.c` era gia' nel profilo. Il silenzio
# vero e proprio (WebAudio/AudioWorklet) resta il passo D del piano.
# NIENTE PIU' "EXTRA DA RIAGGIUNGERE". Con il profilo "tutto cio' che compila" i moduli che
# il vecchio filtro per prefisso scartava (`gmb_ui_*`, `gmb_ffi*`, `gmb_brains`, `gmb_screen*`,
# `gmb_input*`, `gmb_torch`, `gmb_doc`, …) arrivano dal giro dei `src/*.c`: non serve piu'
# elencarli a mano (e un elenco a mano che invecchia e' peggio di nessun elenco).
WASM_EXTRA=''

# MOTORE CHART (F12 residui): `gmb_graphics_chart.c` e' solo l'ADAPTER sopra il motore
# portabile `native/gmb_chart/` (`gmb_chart_free`/`gmb_chart_draw_cmd`). Quel motore non
# sta in `gmb_runtime_c/src`, quindi il giro di `WASM_EXTRA` (che pesca da $R/src) non lo
# vede: senza i suoi oggetti il link di `CHART DRAW` fallisce con l'undefined vero. Sono
# due sole sorgenti, pura libc/math + function table, nessuna dipendenza di piattaforma.
WASM_EXTRA_SRC=("$G/native/gmb_chart/src/gmb_chart_core.c" "$G/native/gmb_chart/src/gmb_chart_draw.c")

# SUITE 3D (F12 passo C): `gmb_3d_frame.c`/`gmb_3d_raster.c` chiamano `gm_gfx_raster` e
# `gmb_3d_sector.c` chiama `gm_gfx_sector`; il motore sta in `shared/libs/graphics/`, fuori
# da $R/src, quindi entra con lo stesso giro di `WASM_EXTRA_SRC`. Sono C puro (`<math.h>`,
# `<string.h>`, `<stdlib.h>` e gli header `gm_*`), nessuna dipendenza di piattaforma. Le
# `ofx_*` NON si aggiungono: sono un altro dominio e il 3D non le chiama. Un archivio
# statico tira solo i membri che il link risolve, quindi i file in piu' non pesano.
for _gm_src in "$ROOT/shared/libs/graphics/src/gm_"*.c; do WASM_EXTRA_SRC+=("$_gm_src"); done
unset _gm_src

# SUITE GEO (`shared/libs/geo`): `gmb_3d_terrain.c`/`gmb_3d_terrain_src.c` chiamano `geo_*`
# (ellissoide, ECEF/ENU, tile web-mercator, terreno). È C puro (`math`/`string`), nessuna
# dipendenza di piattaforma, e vive fuori da $R/src: entra con lo stesso giro.
for _geo_src in "$ROOT/shared/libs/geo/src/"*.c; do
  [ -f "$_geo_src" ] && WASM_EXTRA_SRC+=("$_geo_src")
done
unset _geo_src

# IMPRONTA DEL CONTENUTO del kernel wasm (sorgenti+header del runtime e sorgenti extra).
# PERCHE' ESISTE. Gli oggetti si riusavano per sola esistenza (la staleness per mtime copriva
# i `.c`, non gli header) e il chiamante (`wasm_test_boot.sh`) saltava del tutto `runtime-lib`
# quando `.ui.status`/`.tp.status` combaciavano: correggere `gmb_runtime_c/src` e rilanciare
# riusava l'archivio VECCHIO (misurato con `gmb_audio_mix.c`, il WAV restava muto). Qui si
# calcola un'impronta del CONTENUTO (non dell'mtime: un file ripristinato con mtime vecchia non
# deve ingannare) su TUTTI i `.c`/`.h` del runtime + i sorgenti extra fuori da `src/`. La stampa
# finisce in `.src.status` accanto all'archivio: il chiamante richiama `runtime-lib` quando e'
# diversa, e `runtime-lib` scarta gli oggetti (un header toccato rende stantio ogni oggetto).
# 0,07 s su ~580 file: si paga una volta per esecuzione, non per oggetto.
wasm_src_stamp() {
  local src excl
  src="$(
    cd "$ROOT" || exit 1
    { find "$R/src" "$R/include" -type f \( -name '*.c' -o -name '*.h' \) -print
      printf '%s\n' ${WASM_EXTRA_SRC[@]+"${WASM_EXTRA_SRC[@]}"}
    } | LC_ALL=C sort | xargs shasum -a 1 2>/dev/null | shasum | cut -c1-16
  )"
  # L'ELENCO delle esclusioni fa parte dell'impronta: cambiare QUALI file entrano nel
  # profilo lascia in `obj/` gli oggetti di prima, e l'archivio si riusa così com'è
  # (misurato il 2026-12-10: aggiunto `gmb_graphics_textscreen\.c` a WASM_EXCLUDE, il giro
  # ha riscritto `compilati: 0` e l'archivio conteneva ANCORA quel membro → `duplicate
  # symbol` al link). Con l'elenco nell'impronta un cambio di profilo ricompila da zero,
  # come un header modificato. NB: non entra nella pipe dei file — `xargs shasum` tratta
  # ogni argomento come un NOME DI FILE, e una stringa di regex verrebbe scartata.
  excl="$(printf '%s' "$WASM_EXCLUDE" | shasum | cut -c1-16)"
  # Anche il CLOSURE LLM (archivio SUO, ma costruito DENTRO `runtime-lib`) fa parte
  # dell'impronta. Senza, l'aggiunta di una sorgente al closure era INVISIBILE: il
  # chiamante vedeva `.src.status` invariato, non invocava `runtime-lib`, e il link usava
  # un `libgmb_llm_wasm.a` vecchio → `undefined symbol: llmengine_moe_*` (misurato il
  # 2026-12-10 aggiungendo il supporto MoE al gateway AI).
  printf '%s-%s-%s\n' "$src" "$excl" "$(llm_src_stamp)"
}

# Elenco dei sorgenti del CLOSURE LLM (un percorso per riga, ordine stabile).
# Fonte UNICA: lo consumano `llm_closure` (cosa compila) e `llm_src_stamp` (cosa lo invalida).
# Prima l'elenco viveva SOLO dentro `llm_closure`, e un'impronta costruita sulle CARTELLE non
# poteva vedere un cambio di SELEZIONE: aggiunti `LLMEngine/moe/src/*.c` il hash restava
# identico, `runtime-lib` non veniva invocato e il link usava il vecchio archivio →
# `undefined symbol: llmengine_moe_quant_alloc_bits_min` (misurato il 2026-12-10).
llm_srcs() {
  local f
  for f in "$LLM"/LLMEngine/moe/src/*.c; do printf '%s\n' "$f"; done
  for f in "$LLM"/LLMCodec/src/*.c; do
    case "$(basename "$f")" in llmcodec_make_qp.c) continue;; esac
    printf '%s\n' "$f"
  done
  printf '%s\n' \
    "$LLM/LLMToken/llmtoken.c" "$LLM/LLMToken/llmtoken_sp.c" "$LLM/LLMToken/llmtoken_wordpiece.c" \
    "$LLM/LLMDesc/llmdesc.c" \
    "$LLM/LLMJinja/llmjinja.c" "$LLM/LLMJinja/llmjinja_builtins.c" \
    "$LLM/LLMEngine/plugin/llmengine_plugin.c" \
    "$G/gmbllm/src/llmmodelio_model.c" "$G/gmbllm/src/llmmodelio_imatrix.c" \
    "$G/gmbllm/src/llmmodelio_infer.c" "$G/gmbllm/src/llmmodelio_tokenizer.c" \
    "$G/gmbllm/src/llmmodelio_compare.c" "$G/gmbllm/src/llmmodelio_patch.c" \
    "$G/gmbllm/src/llmmodelio_mlx_merge.c" "$G/gmbllm/src/llmmodelio_registry.c" \
    "$G/gmbllm/src/llmmodelio_recover.c" "$G/gmbllm/src/llmmodelio_derive.c" \
    "$G/gmbllm/src/llmmodelio_quanterror.c" \
    "$G/gmbllm/src/llmcodec_gguf_mlx.c" \
    "$G/gmbllm/src/quant/llmcodec_iq2_xxs.c" "$G/gmbllm/src/quant/llmcodec_iq4_xs.c" \
    "$G/gmbllm/src/quant/llmcodec_moe_quant.c"
}

# Impronta delle sorgenti del closure LLM: ELENCO (percorsi) + CONTENUTO di ognuno. Usata
# DUE volte — dentro `wasm_src_stamp` (così il chiamante invalida `runtime-lib`) e dentro
# `llm_closure` (così gli oggetti si ricompilano quando cambia una sorgente o la selezione,
# non solo quando manca il `.o`).
llm_src_stamp() {
  (
    cd "$ROOT" || exit 1
    llm_srcs | LC_ALL=C sort | xargs shasum -a 1 2>/dev/null | shasum | cut -c1-16
  )
}

# --- closure LLM (MODEL COMPILER) per wasm ---------------------------------
# PERCHÉ SERVE. `LLM MODEL CONVERT` è un builtin INLINE: il C emesso chiama
# `llmmodelio_model_convert` direttamente, quindi il profilo `core` deve contenerne il
# closure o i due MiniTest ON ERROR non LINKANO (era il limite dichiarato nel piano §523).
# Il set è quello del target nativo `gmb_ai_llm` (model/imatrix/infer/tokenizer + quant PUL)
# PIÙ codec/tokenizer/desc di LLMEnv e le loro terze parti: pcre2 (regex del tokenizer),
# sds (stringhe), cJSON (tokenizer.json). Niente stub: se una sorgente manca si salta il
# closure e lo si DICE (il link del programma che usa LLM fallisce con l'undefined vero).
#
# Le terze parti sono le FetchContent di LLMEnv (`build*/_deps/<nome>-src`): si risolvono
# per glob, mai un percorso versionato cablato. Se mancano, il rimedio è configurare LLMEnv
# una volta (`cmake -S ../LLMEnv -B ../LLMEnv/build`), che le materializza.
_llm_glob_dep() {   # $1 = nome cartella sotto build*/_deps ; stampa la prima trovata
  local d
  for d in "$LLM"/build*/_deps/"$1"; do
    [ -d "$d" ] && { printf '%s\n' "$d"; return 0; }
  done
  return 1
}

# Compila il closure in <out>/*.o; 0 = fatto, 1 = saltato (motivo in <out>/skip.txt).
llm_closure() {
  local out="$1"
  mkdir -p "$out"
  rm -f "$out/skip.txt"
  # Staleness: il riuso per sola esistenza del `.o` non vede una sorgente MODIFICATA (era
  # lo stesso difetto del runtime, qui sul closure LLM). L'impronta è la stessa usata da
  # `wasm_src_stamp`, così il chiamante e il closure non possono divergere.
  local lsrc; lsrc="$(llm_src_stamp)"
  if [ ! -f "$out/.src.status" ] || [ "$(cat "$out/.src.status")" != "$lsrc" ]; then
    rm -f "$out"/*.o
  fi
  if [ ! -d "$LLM/LLMCodec/include" ]; then
    echo "LLMEnv non trovato in $LLM" >"$out/skip.txt"; return 1
  fi
  local PCRE_S="" PCRE_B="" SDS="" CJSON=""
  if ! PCRE_S="$(_llm_glob_dep pcre2-src)" || ! PCRE_B="$(_llm_glob_dep pcre2-build)" \
     || ! SDS="$(_llm_glob_dep sds-src)" || ! CJSON="$(_llm_glob_dep cjson-src)"; then
    # Clone pulito di LLMEnv: pcre2/sds/cJSON sono FetchContent, non versionati.
    # Li materializza il configure di LLMToken (come fa il workflow wasm), una volta
    # sola; poi il closure LLM resta riproducibile come gli altri oggetti.
    if [ -d "$LLM/LLMToken" ] && command -v cmake >/dev/null 2>&1; then
      echo "LLM closure: preparo le dipendenze FetchContent di LLMEnv (pcre2/sds/cJSON)..." >&2
      cmake -S "$LLM/LLMToken" -B "$LLM/build-llmtoken" -DCMAKE_BUILD_TYPE=Release >/dev/null 2>&1 || true
    fi
    PCRE_S="$(_llm_glob_dep pcre2-src)" || { echo "pcre2 non materializzato (FetchContent di LLMEnv)" >"$out/skip.txt"; return 1; }
    PCRE_B="$(_llm_glob_dep pcre2-build)" || { echo "pcre2-build assente accanto a pcre2-src" >"$out/skip.txt"; return 1; }
    SDS="$(_llm_glob_dep sds-src)"     || { echo "sds non materializzato (FetchContent di LLMEnv)" >"$out/skip.txt"; return 1; }
    CJSON="$(_llm_glob_dep cjson-src)" || { echo "cJSON non materializzato (FetchContent di LLMEnv)" >"$out/skip.txt"; return 1; }
  fi

  local inc=(-I "$R/include" -I "$R/src"
    -I "$G/gmbllm/include" -I "$G/gmbllm/include/quant" -I "$G/gmbllm/src"
    -I "$LLM/LLMCodec/include" -I "$LLM/LLMEngine/include" -I "$LLM/LLMEngine/moe/include"
    -I "$LLM/LLMEngine/asr/include" -I "$LLM/LLMEngine/plugin" -I "$LLM/LLMEngine/Options"
    -I "$LLM/LLMToken" -I "$LLM/LLMDesc" -I "$LLM/LLMJinja" -I "$LLM/LLMCPU"
    -I "$PCRE_B/interface" -I "$SDS" -I "$CJSON")

  # Sorgenti: elenco UNICO in `llm_srcs` (lo stesso che alimenta l'impronta). Le terze
  # parti (pcre2/sds/cJSON) si aggiungono qui perché non sono nostre sorgenti: la loro
  # impronta è già coperta dall'archivio di terze parti (`libs_wasm_thirdparty.sh`).
  local srcs=()
  local f
  while IFS= read -r f; do srcs+=("$f"); done < <(llm_srcs)
  for f in "$SDS/sds.c" "$CJSON/cJSON.c"; do
    [ -f "$f" ] || { echo "sorgente LLM mancante: $f" >"$out/skip.txt"; return 1; }
    srcs+=("$f")
  done

  local n=0 fail=0 bn o err
  # pcre2: 8-bit statico. `pcre2_chartables.c` NON è nel sorgente (si genera): il `.dist`
  # ufficiale è già la tabella compilata, si compila con lo stesso set di define.
  cp "$PCRE_S/src/pcre2_chartables.c.dist" "$out/pcre2_chartables.c"
  for f in "$PCRE_S"/src/pcre2_*.c "$out/pcre2_chartables.c"; do
    bn="$(basename "$f")"
    case "$bn" in pcre2test*|pcre2grep*|pcre2demo*|pcre2_fuzzsupport*|pcre2_dftables*|pcre2posix*|pcre2_jit_test*) continue;; esac
    o="$out/${bn%.c}.o"; [ -f "$o" ] && continue
    err="$("$ZIG" cc ${WASM_CC[@]+"${WASM_CC[@]}"} -c -DPCRE2_CODE_UNIT_WIDTH=8 -DPCRE2_STATIC \
             -DHAVE_CONFIG_H -I"$PCRE_B/src" -I"$PCRE_B/interface" -I"$PCRE_S/src" \
             "$f" -o "$o" 2>&1 | grep -m1 'error:')"
    if [ -n "$err" ]; then fail=$((fail+1)); echo "SKIP pcre2/$(basename "$f"): $err" >&2
    else n=$((n+1)); fi
  done
  for f in "${srcs[@]}"; do
    bn="$(basename "$f")"; o="$out/${bn%.c}.o"; [ -f "$o" ] && continue
    err="$("$ZIG" cc ${WASM_CC[@]+"${WASM_CC[@]}"} -c -DPCRE2_CODE_UNIT_WIDTH=8 -DPCRE2_STATIC \
             "${inc[@]}" "$f" -o "$o" 2>&1 | grep -m1 'error:')"
    if [ -n "$err" ]; then fail=$((fail+1)); echo "SKIP $bn: $(printf '%s' "$err" | sed 's/.*error: //' | cut -c1-110)" >&2
    else n=$((n+1)); fi
  done
  echo "LLM wasm: compilati $n, falliti $fail"
  # Impronta scritta SOLO a closure completa (stessa regola di `.src.status` del runtime):
  # un giro fallito non deve lasciare uno stato "buono" sopra oggetti incompleti.
  [ "$fail" -eq 0 ] && printf '%s\n' "$lsrc" > "$out/.src.status"
  [ "$fail" -eq 0 ]
}

cmd_runtime_lib() {
  local out="${1:-}" ; [ -n "$out" ] || usage
  shift
  # --- UI del profilo (F12 passo B): headless (default) o canvas ---------------------------
  # `--ui canvas` aggiunge `gmb_ui_wasm_canvas.c` e definisce `GMB_UI_WASM_CANVAS`: le tre
  # facce del present (`present_tick`, `ui_frame`, `present_should_quit`) passano da
  # `gmb_ui_null*` (no-op headless) a quella vera, che chiama gli import `gmbui.*` risolti dal
  # glue JS. Il profilo headless resta senza import: un `.wasm` testo gira col solo WASI.
  local ui="headless"
  while [ $# -gt 0 ]; do
    case "$1" in
      --ui)    ui="${2:-}"; shift 2 ;;
      --ui=*)  ui="${1#--ui=}"; shift ;;
      *) echo "wasm_probe: runtime-lib: argomento sconosciuto: $1" >&2; exit 2 ;;
    esac
  done
  case "$ui" in
    headless|canvas) ;;
    *) echo "wasm_probe: --ui vuole 'headless' o 'canvas', ricevuto '$ui'" >&2; exit 2 ;;
  esac
  inc_flags
  mkdir -p "$out/obj"

  # Impronta del CONTENUTO del kernel: se cambia rispetto a quella con cui l'archivio e' stato
  # costruito, OGNI oggetto e' stantio (un header toccato invalida anche i `.c` non modificati,
  # che il riuso per sola esistenza/mtime non copre). Si cancella tutto e si ricompila da zero.
  # Stessa impronta anche alla prima esecuzione dopo l'introduzione (`.src.status` assente):
  # non ci si fida di oggetti eventualmente rimasti da una versione precedente.
  local src_stamp; src_stamp="$(wasm_src_stamp)"
  if [ ! -f "$out/obj/.src.status" ] || [ "$(cat "$out/obj/.src.status")" != "$src_stamp" ]; then
    rm -f "$out"/obj/*.o
    echo "kernel wasm: sorgenti/header cambiati (o primo giro), oggetti ricompilati da zero"
  fi

  local EXTRA="$WASM_EXTRA" UI_FLAGS=() UI_FILES=""
  if [ "$ui" = canvas ]; then
    EXTRA="$EXTRA gmb_ui_wasm_canvas.c"; UI_FLAGS=(-DGMB_UI_WASM_CANVAS)
    UI_FILES="gmb_ui_null gmb_ui_null_core gmb_ui_wasm_canvas"
  fi
  # Cambiare modalita' nella stessa cartella lascerebbe oggetti STANTII (l'archivio riusa
  # ogni `.o` gia' presente): si cancellano quelli che dipendono dalla modalita'.
  # Non sono solo i tre `gmb_ui_*`: anche `gmb_gfx_input.c` e `gmb_gfx_present_sdl.c`
  # compilano sotto `GMB_UI_WASM_CANVAS` (la pompa dell'input e la guardia su
  # `video_is_real`), e un oggetto headless dentro l'archivio canvas da' al link
  # `duplicate symbol: gmb_gfx_present_video_is_real` (misurato il 2026-12-06).
  # `gmb_audio_wasm.c` (F12 passo D) e' l'altro caso: in canvas DEFINISCE l'import
  # `gmbau.push`, in headless e' un no-op — un oggetto della modalita' sbagliata
  # aggiungerebbe (o toglierebbe) l'import al `.wasm`.
  if [ -f "$out/obj/.ui.status" ] && [ "$(cat "$out/obj/.ui.status")" != "$ui" ]; then
    for _u in gmb_ui_null gmb_ui_null_core gmb_ui_wasm_canvas gmb_gfx_input gmb_gfx_present_sdl gmb_audio_wasm; do
      rm -f "$out/obj/$_u.o"
    done
  fi
  # `.ui.status` si scrive SOLO dopo l'archivio costruito (vedi sotto): scritto qui,
  # un giro FALLITO lascerebbe lo stato "canvas" con l'archivio headless, e il
  # chiamante (`wasm_test_boot.sh`) non richiamerebbe piu' `runtime-lib` (stato
  # uguale) tenendo per sempre l'archivio sbagliato.

  # F8: i moduli che dipendono da terze parti entrano nel profilo SOLO se gli archivi wasm
  # esistono (`libs_wasm_thirdparty.sh build`). Se mancano restano esclusi: e' l'esito onesto
  # (il link fallirebbe con l'undefined vero), non uno stub.
  local EXCL="$WASM_EXCLUDE" TP_EXTRA=()
  if [ "$TP_HAS_COMPRESSION" = 1 ]; then
    EXCL="$(printf '%s' "$EXCL" | sed -E 's/\|?gmb_compress//g; s/\|?gmb_bzip2//g')"
    TP_EXTRA+=(${TP_CFLAGS[@]+"${TP_CFLAGS[@]}"})
  fi
  if [ "$TP_HAS_PCRE2" = 1 ]; then
    EXCL="$(printf '%s' "$EXCL" | sed -E 's/\|?gmb_regex_extra//g')"
  fi
  if [ "$TP_HAS_SQLITE" = 1 ]; then
    # `gmb_rdd` entra con sqlite3: e' il cell-store che il C emesso usa come fallback di
    # RECNO/LASTREC (DBF su wasm). Il suo unico bisogno esterno e' `sqlite3.h`.
    EXCL="$(printf '%s' "$EXCL" | sed -E 's/\|?gmb_sql//g; s/\|?gmb_rdd//g; s/\|gmb_memory\\.c//g; s/\|gmb_orchestration\\.c//g; s/\|gmb_vectordb\\.c//g')"
  fi
  # Le rimozioni lasciano un `|` di testa: `^(|a|b)` e' un'alternativa VUOTA e il grep la
  # rifiuta ("empty (sub)expression"), quindi il filtro non escluderebbe piu' nulla.
  EXCL="${EXCL#|}"; EXCL="${EXCL%|}"
  printf '%s\n' "$EXCL" > "$out/exclude.txt"
  echo "F8 terze parti wasm: compressione=$TP_HAS_COMPRESSION pcre2=$TP_HAS_PCRE2 sqlite3=$TP_HAS_SQLITE"

  # STANTIEZZA PER mtime (2026-12-06). Gli oggetti si riusavano per sola ESISTENZA
  # (`[ -f "$o" ] && continue`): correggere un `.c` del runtime e rilanciare lasciava
  # l'oggetto VECCHIO, e `ar` non rimpiazza una voce gia' inserita → il fix sembra non
  # avere effetto (misurato: `gmb_tui_present_gfx` corretto ma `[ui] build testuale ...
  # no-op` ancora stampato). Ora un oggetto si riusa solo se e' piu' NUOVO della sorgente.
  local changed=0 _f _o
  for _f in "$R"/src/*.c ${WASM_EXTRA_SRC[@]+"${WASM_EXTRA_SRC[@]}"}; do
    _o="$out/obj/$(basename "${_f%.c}").o"
    if [ -f "$_o" ] && [ ! "$_o" -nt "$_f" ]; then rm -f "$_o"; changed=$((changed+1)); fi
  done
  for _f in $EXTRA; do
    _o="$out/obj/${_f%.c}.o"
    if [ -f "$_o" ] && [ ! "$_o" -nt "$R/src/$_f" ]; then rm -f "$_o"; changed=$((changed+1)); fi
  done
  [ "$changed" -gt 0 ] && echo "sorgenti cambiate: $changed oggetti eliminati"

  # Se lo stato delle terze parti cambia (archivi comparsi/spariti) gli oggetti dei moduli
  # interessati sono STANTII: gli archivi si riusano (`[ -f "$o" ] && continue`), quindi un
  # semplice rerun nasconderebbe il cambio. Si eliminano qui, prima del giro.
  local tp_now="c=$TP_HAS_COMPRESSION p=$TP_HAS_PCRE2 s=$TP_HAS_SQLITE"
  if [ -f "$out/obj/.tp.status" ] && [ "$(cat "$out/obj/.tp.status")" != "$tp_now" ]; then
    rm -f "$out/obj/gmb_compress.o" "$out/obj/gmb_bzip2.o" "$out/obj/gmb_regex_extra.o" \
          "$out/obj/gmb_sql.o" "$out/obj/gmb_sql_iface.o" "$out/obj/gmb_memory.o" \
          "$out/obj/gmb_orchestration.o" "$out/obj/gmb_vectordb.o"
  fi
  printf '%s\n' "$tp_now" > "$out/obj/.tp.status"

  local n=0 fail=0 f bn o err
  for f in "$R"/src/*.c; do
    bn="$(basename "$f")"
    [ -n "$EXCL" ] && printf '%s' "$bn" | grep -qE "^($EXCL)" && continue
    o="$out/obj/${bn%.c}.o"
    [ -f "$o" ] && continue
    err="$("$ZIG" cc ${WASM_CC[@]+"${WASM_CC[@]}"} ${TP_EXTRA[@]+"${TP_EXTRA[@]}"} ${UI_FLAGS[@]+"${UI_FLAGS[@]}"} -c "${INC[@]}" "$f" -o "$o" 2>&1 |
          grep -m1 'error:')"
    if [ -n "$err" ]; then
      fail=$((fail+1)); echo "SKIP $bn: $(printf '%s' "$err" | sed 's/.*error: //' | cut -c1-90)"
    else n=$((n+1)); fi
  done
  for bn in $EXTRA; do
    o="$out/obj/${bn%.c}.o"; [ -f "$o" ] && continue
    "$ZIG" cc ${WASM_CC[@]+"${WASM_CC[@]}"} ${TP_EXTRA[@]+"${TP_EXTRA[@]}"} ${UI_FLAGS[@]+"${UI_FLAGS[@]}"} -c "${INC[@]}" "$R/src/$bn" -o "$o" \
      2>&1 | grep -m1 'error:' && fail=$((fail+1)) || n=$((n+1))
  done
  for f in ${WASM_EXTRA_SRC[@]+"${WASM_EXTRA_SRC[@]}"}; do
    bn="$(basename "$f")"
    o="$out/obj/${bn%.c}.o"; [ -f "$o" ] && continue
    "$ZIG" cc ${WASM_CC[@]+"${WASM_CC[@]}"} ${TP_EXTRA[@]+"${TP_EXTRA[@]}"} ${UI_FLAGS[@]+"${UI_FLAGS[@]}"} -c "${INC[@]}" "$f" -o "$o" \
      2>&1 | grep -m1 'error:' && fail=$((fail+1)) || n=$((n+1))
  done
  echo "compilati: $n   falliti: $fail"
  # `ar r` AGGIORNA/AGGIUNGE i membri ma NON rimuove quelli spariti: ricreare l'archivio
  # sopra uno vecchio lascia dentro gli oggetti di un profilo precedente (misurato il
  # 2026-12-10: `gmb_graphics_textscreen.o` restava nell'archivio dopo l'esclusione →
  # `duplicate symbol` al link). Si parte sempre da un archivio VUOTO.
  rm -f "$out/libgmb_runtime_wasm.a"
  "$ZIG" ar rcs "$out/libgmb_runtime_wasm.a" "$out"/obj/*.o && ls -l "$out/libgmb_runtime_wasm.a"
  [ "$fail" -eq 0 ] && printf '%s\n' "$ui" > "$out/obj/.ui.status"
  # Stessa regola dell'ui.status: si scrive SOLO dopo l'archivio costruito, cosi' un giro
  # FALLITO non lascia un'impronta "buona" sopra oggetti/archivio incompleti.
  [ "$fail" -eq 0 ] && printf '%s\n' "$src_stamp" > "$out/obj/.src.status"
  # Closure LLM in un archivio SUO: il suo stato non deve essere nascosto da un
  # `libgmb_runtime_wasm.a` già presente (riuso) né viceversa.
  if llm_closure "$out/llm"; then
    rm -f "$out/libgmb_llm_wasm.a"
    "$ZIG" ar rcs "$out/libgmb_llm_wasm.a" "$out/llm"/*.o && ls -l "$out/libgmb_llm_wasm.a"
    echo "ok" > "$out/llm.status"
  else
    echo "skip: $(cat "$out/llm/skip.txt" 2>/dev/null)" > "$out/llm.status"
    echo "LLM escluso dal profilo wasm: $(cat "$out/llm.status")" >&2
  fi
}

# --- eval-lib -------------------------------------------------------------
# Valutatore a RUNTIME come archivio statico per wasm: compilatore C (frontend+bytecode) +
# VM/C (`gmb_vm_c`) + i moduli che il dispatcher della VM referenzia e che non stanno nel
# runtime (documenti, torch, modello).
# PERCHÉ UN ARCHIVIO SUO. Il valutatore è usato solo dai programmi che valutano espressioni a
# runtime (SPEED SELECT/WHERE, SET FILTER, relazioni DBF, REQUIRE, replay): ~100 oggetti che
# chi non ne ha bisogno non deve pagare. Sul nativo è una dylib caricata con dlopen; su wasm
# `dlopen` non esiste, quindi si linka DENTRO il `.wasm` e `gmb_eval_hook.c` la chiama
# direttamente (ramo `__wasm32__`, riferimento FORTE a `gmb_eval_run_env`).
# L'ordine degli include NON è libero: ci sono DUE `gmb_semver.h` (frontend e runtime) con
# contenuti diversi; il frontend deve vedere il suo, quindi la sua `include/` viene PRIMA.
cmd_eval_lib() {
  local out="${1:-}" ; [ -n "$out" ] || usage
  shift
  inc_flags
  local EINC=(-I "$G/native/gmb_compiler_c/frontend/include"
              -I "$G/native/gmb_compiler_c/frontend/src"
              -I "$G/native/gmb_compiler_c/include"
              -I "$G/native/gmb_compiler_c/src/model"
              -I "$G/native/gmb_bytecode/include"
              -I "$G/native/gmb_vm_c"
              -I "$G/native/gmb_doc_c/include" -I "$G/native/gmb_doc_c/src"
              -I "$G/native/gmb_torch/include")
  EINC+=(${INC[@]+"${INC[@]}"})
  mkdir -p "$out/obj"

  # Sorgenti del closure. Esclusi SOLO i tre che non possono stare in un modulo statico:
  #   gmb_vm_host.c      ha il `main()` del processo ospite
  #   gmb_bsp_pinvoke.c  superficie P/Invoke del client C# (registra callback verso il managed)
  #   gmb_call.c         libffi: su wasm le definizioni le dà `gmb_wasm_posix.c`
  local SRC=()
  SRC+=("$G"/native/gmb_compiler_c/frontend/src/*.c)
  SRC+=("$G"/native/gmb_compiler_c/frontend/src/parser/*.c)
  SRC+=("$G"/native/gmb_compiler_c/src/model/*.c)
  SRC+=("$G"/native/gmb_bytecode/src/*.c)
  SRC+=("$G"/native/gmb_doc_c/src/*.c)
  SRC+=("$G"/native/gmb_torch/src/gmb_torch.c "$G"/native/gmb_torch/src/gmb_torch_str.c)
  local _f
  for _f in "$G"/native/gmb_vm_c/*.c; do
    case "$(basename "$_f")" in
      gmb_vm_host.c|gmb_bsp_pinvoke.c|gmb_call.c) continue ;;
    esac
    SRC+=("$_f")
  done
  unset _f

  # Impronta del CONTENUTO (sorgenti+header): un header toccato invalida anche i `.c` non
  # modificati, che il riuso per sola esistenza non copre (lezione di `runtime-lib`).
  # Il suffisso è la VERSIONE DEL PROFILO DI FLAGS: cambiare le opzioni con cui si compila un
  # oggetto non tocca sorgenti né header, quindi senza suffisso gli oggetti vecchi restano e
  # l'archivio si riusa com'è (giro con `compilati: 0` e archivio SBAGLIATO). `-vmcore-oz` =
  # `gmb_vm_core.c` compilato `-Oz` (vedi il perché nel loop di compilazione).
  local src_stamp
  src_stamp="$(
    { for _f in "${SRC[@]}"; do printf '%s\n' "$_f"; done
      find "$G/native/gmb_compiler_c/frontend/include" "$G/native/gmb_bytecode/include" \
           "$G/native/gmb_vm_c" -maxdepth 2 -type f -name '*.h' -print 2>/dev/null
    } | LC_ALL=C sort | xargs shasum -a 1 2>/dev/null | shasum | cut -c1-16
  )-vmcore-oz1"
  if [ ! -f "$out/obj/.src.status" ] || [ "$(cat "$out/obj/.src.status")" != "$src_stamp" ]; then
    rm -f "$out/obj"/*.o
    echo "eval wasm: sorgenti/header cambiati (o primo giro), oggetti ricompilati da zero"
  fi

  local n=0 fail=0 bn o err extra
  for _f in "${SRC[@]}"; do
    bn="$(basename "${_f%.c}")"
    # PREFISSO `ev_` sul nome dell'oggetto (quindi sul membro d'archivio): il runtime ha un
    # `gmb_semver.c` SUO, diverso da quello del frontend, e un archivio unico con due membri
    # `gmb_semver.o` rende ambigua la risoluzione. Il nome del file non cambia i simboli.
    o="$out/obj/ev_$bn.o"
    [ -f "$o" ] && continue
    extra=()
    # I sorgenti di `gmb_vm_c` si compilano con `GMB_NATIVE_DB`, ESATTAMENTE come il target
    # nativo (`target_compile_definitions(gmb_vm PRIVATE GMB_NATIVE_DB)`): è la macro che
    # include `gmb_db.h` e dichiara i forward-decl di REGEX. Senza, clang recente promuove
    # ogni uso a ERRORE (`call to undeclared function 'gmb_db_current_dbf'` /
    # `'gmb_regex_is_match'`): non sono errori del codice, è il define che mancava.
    case "$_f" in
      "$G"/native/gmb_vm_c/*) extra=(-DGMB_NATIVE_DB) ;;
    esac
    # `gmb_vm_core.c` a `-Oz`, non `-O1`. `vm_run` è UNA funzione di 9.300 righe e Asyncify,
    # quando la strumenta, assegna un locale NUOVO per ogni (call site × locale vivo): sul
    # modulo linkato diventano 50.482 locali, sopra il tetto di 50.000 per funzione di V8/Node
    # → `WebAssembly.compile(): local count too large`. NON è un errore del wasm: lo STESSO
    # modulo non strumentato ha 131 locali in quella funzione e compila. A `-Oz` LLVM tiene
    # molti meno valori vivi e il modulo asyncificato resta valido (misurato il 2026-12-10:
    # 0 avvisi «large number of locals», Node compila, `speed/select` stampa `rows= 2`).
    # Solo questo file: il resto del valutatore resta a `-O1`, così l'interprete paga il
    # `-Oz` solo dove serve e i frammenti valutati a runtime restano veloci.
    [ "$bn" = gmb_vm_core ] && extra+=(-Oz)
    err="$("$ZIG" cc ${WASM_CC[@]+"${WASM_CC[@]}"} ${extra[@]+"${extra[@]}"} -c "${EINC[@]}" "$_f" -o "$o" 2>&1 | grep -m1 'error:')"
    if [ -n "$err" ]; then
      fail=$((fail+1)); echo "SKIP $bn.c: $(printf '%s' "$err" | sed 's/.*error: //' | cut -c1-90)"
    else n=$((n+1)); fi
  done
  echo "eval compilati: $n   falliti: $fail"
  rm -f "$out/libgmb_eval_wasm.a"
  "$ZIG" ar rcs "$out/libgmb_eval_wasm.a" "$out"/obj/*.o && ls -l "$out/libgmb_eval_wasm.a"
  [ "$fail" -eq 0 ] && printf '%s\n' "$src_stamp" > "$out/obj/.src.status"
  [ "$fail" -eq 0 ]
}

# --- run ------------------------------------------------------------------
# Delega alla pipeline canonica (`tools/sh/wasm_test_boot.sh`), UNA per file.
# PERCHÉ. Fino a F6bis questo sottocomando aveva un link suo, con stub che restituivano NULL
# (`gmb_ffi_dl_sym` → 0): da quando esiste la tabella FFI statica quel link è FALSO — ogni
# programma che usa le nostre lib finiva in DIFF con «libreria 'gmbbits' non trovata», che è
# l'assenza degli stub, non un difetto del programma. `BITS/bitfield` ne era la prova: DIFF qui e
# PARI con `wasm_test_boot.sh`. La copia è stata quindi eliminata, non corretta.
# Il workdir è UNO (`<work>/wt`): la runtime per wasm e l'archivio runtime+lib (nome con
# l'impronta della lista di famiglie) si costruiscono una volta sola e le esecuzioni successive
# riusano entrambi.
cmd_run() {
  local list="${1:-}" verbose="${2:-}"
  [ -n "$list" ] || usage
  [ -r "$list" ] || { echo "wasm_probe: lista non leggibile: $list" >&2; exit 2; }
  local work="${WASM_PROBE_WORK:-${TMPDIR:-/tmp}/gmb_wasm_probe}"
  local pass=0 fail=0 nolink=0 unsup=0 slow=0 missing=0 f out
  while IFS= read -r f; do
    # Righe vuote e COMMENTI (`#`) non sono campioni: l'elenco versionato è documentato con
    # note per data, e un `#` preso per percorso diventerebbe un MISSING (misurato il
    # 2026-12-10: il conteggio atteso del gate contava le righe di commento e stampava un
    # falso `PASS=148/151`).
    case "$f" in ''|'#'*) continue;; esac
    out="$(bash "$ROOT/tools/sh/wasm_test_boot.sh" --repo-fs "$work/wt" "$f" 2>&1)"
    # NEGATIVO DI COMPILAZIONE (`' EXPECT: COMPILE ERROR:`): il sorgente DEVE essere
    # RIFIUTATO dall'emitter, e il rifiuto E' il PASS. Stessa regola della gamba nativa
    # (`tools/sh/test_minitests_c99native`): conta che l'errore ci sia, non il testo esatto
    # (il messaggio dell'emitter C e quello del parser C# possono divergere). Prima questi
    # file finivano in NOLINK ("EMISSIONE FALLITA") e l'oracolo negativo era invisibile.
    if grep -m1 -q "^' EXPECT: COMPILE ERROR:" "$f" 2>/dev/null; then
      case "$out" in
        *"EMISSIONE FALLITA"*)
          pass=$((pass+1))
          [ "$verbose" = "--verbose" ] && echo "PASS ${f#shared/minitests/} :: (errore di compilazione atteso)"
          ;;
        *)
          fail=$((fail+1))
          echo "DIFF ${f#shared/minitests/}: EXPECT: COMPILE ERROR non rispettato (l'emitter ha ACCETTATO il sorgente)"
          ;;
      esac
      continue
    fi
    case "$out" in
      *"=> PARI"*)
        pass=$((pass+1))
        [ "$verbose" = "--verbose" ] && echo "PASS ${f#shared/minitests/}"
        ;;
      *"ERRORE BASIC NON GESTITO"*)
        # Il programma si è FERMATO con un errore (nessun handler attivo nel profilo).
        # Non è "feature assente": sul nativo lo stesso errore farebbe fallire il test,
        # quindi è una divergenza da contare. Il messaggio del runtime si riporta accanto.
        fail=$((fail+1))
        echo "DIFF ${f#shared/minitests/}: $(printf '%s\n' "$out" | grep -m1 '\[GMBASIC\] ERROR' | sed 's/^[^[]*//' | cut -c1-120)"
        ;;
      *"SORGENTE MANCANTE"*)
        # Percorso inesistente (rinominato upstream, lista stantia): NON e' un verde.
        # Prima `wasm_test_boot.sh` produceva EXPECT e OTTENUTO entrambi vuoti e usciva
        # `=> PARI`; ora esce con questo marcatore e il probe lo conta a parte.
        missing=$((missing+1))
        echo "MISSING ${f}"
        ;;
      *"[TIME LIMIT"*)
        # 2026-12-09: il watchdog di `wasm_run.mjs` (default 120 s) ha fermato un programma
        # che non termina. Prima lo sweep si bloccava sul primo: esito dichiarato, non un
        # blocco e non un verde.
        slow=$((slow+1))
        echo "SLOW ${f#shared/minitests/}: $(printf '%s\n' "$out" | grep -m1 'TIME LIMIT' | tr -d '[]')"
        ;;
      *"NON SUPPORTATO"*)
        # F7: la GPM gira; restano fail-loud (exit 69) i generatori (task→task) e l'OOM
        # del buffer Asyncify. Esito dichiarato, non un fallimento.
        unsup=$((unsup+1))
        [ "$verbose" = "--verbose" ] && echo "UNSUP ${f#shared/minitests/}"
        ;;
      *"LIB NON COMPILABILE"*)
        # Una LIB chiesta dal programma (dalle `DECLARE ... LIB`) che non compila per wasm:
        # caso MISURATO `packages/crypto` -> OpenSSL 3 non e' fra le terze parti
        # cross-compilate per wasm32-wasi. E' un BUCO DI BUILD-SCOPE dichiarato, non un
        # difetto del programma: prima la lib spariva in silenzio e il programma finiva in
        # `undefined symbol` (una parete di 5-40 righe) senza dire la causa.
        nolink=$((nolink+1))
        _lib="$(printf '%s\n' "$out" | sed -n 's/^LIB NON COMPILABILE: \([A-Za-z0-9_.-]*\).*/\1/p' | head -1)"
        _miss="$(printf '%s\n' "$out" | sed -n "s/.*fatal error: '\([^']*\)' file not found.*/\1/p" | head -1)"
        [ -n "$_lib" ] || _lib="?"
        echo "NOLINK ${f#shared/minitests/}: LIB $_lib non compilabile per wasm32-wasi (build-scope${_miss:+: manca '$_miss'})"
        ;;
      *"EMISSIONE FALLITA"*|*"LINK FALLITO"*)
        nolink=$((nolink+1))
        # Il simbolo assente si ricava da DUE forme, non una: il link vero
        # (`undefined symbol: X`) oppure la compilazione del C emesso
        # (`call to undeclared function 'X'`), che capita quando l'header del modulo non
        # e' stato emesso. Prima si leggeva solo la prima: ~300 NOLINK uscivano con
        # l'etichetta vuota e non erano classificabili.
        sym="$(printf '%s\n' "$out" | sed -n 's/.*undefined symbol: \([A-Za-z0-9_]*\).*/\1/p' | head -1)"
        if [ -z "$sym" ]; then
          sym="$(printf '%s\n' "$out" | sed -n "s/.*call to undeclared function '\([A-Za-z0-9_]*\)'.*/\1/p" | head -1)"
        fi
        # Causa DICHIARATA, non un limite: i moduli UI/console/TUI/connector/CUA non sono
        # emessi dal profilo `core` (gmb_c99_emit.c, blocco INC_CORE/INC_DOM): l'header non
        # c'e', il C non compila. Non e' un difetto del programma e non e' "insuperabile" —
        # e' un buco di build-scope dichiarato, con il nome del modulo accanto.
        case "$sym" in
          gmb_control_*|gmb_form_*|gmb_input_field_*|gmb_tui_*|gmb_connector_*|gmb_cua_*|\
          gmb_moestream_*|gmb_iconsole_*|gmb_console_extra_*|gmb_keyboard_extra_*|gmb_tray_*)
            echo "NOLINK ${f#shared/minitests/}: $sym (modulo non emesso dal profilo core)"
            ;;
          *)
            echo "NOLINK ${f#shared/minitests/}: $sym"
            ;;
        esac
        ;;
      *)
        fail=$((fail+1))
        # Le ultime due righe di wasm_test_boot.sh sono `OTTENUTO: [...]` e `=> DIVERSO`.
        echo "DIFF ${f#shared/minitests/}: $(printf '%s\n' "$out" | grep 'OTTENUTO' | head -1 | sed 's/^[[:space:]]*//')"
        ;;
    esac
  done < "$list"
  echo "PASS=$pass FAIL=$fail NOLINK=$nolink UNSUP=$unsup SLOW=$slow MISSING=$missing"
}

case "${1:-}" in
  measure)     shift; cmd_measure "$@" ;;
  runtime-lib) shift; cmd_runtime_lib "$@" ;;
  eval-lib)    shift; cmd_eval_lib "$@" ;;
  src-stamp)   wasm_src_stamp ;;
  run)         shift; cmd_run "$@" ;;
  -h|--help|"") usage ;;
  *) echo "wasm_probe: sottocomando sconosciuto: $1" >&2; usage ;;
esac
