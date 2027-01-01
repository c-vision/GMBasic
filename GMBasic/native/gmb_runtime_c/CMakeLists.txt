cmake_minimum_required(VERSION 3.10)
project(gmb_runtime_c C)

# RID della macchina di build (GMB_RID, GMB_RPATH_ORIGIN) — unico posto in cui si decide.
# Prima "osx-arm64" era hardcoded qui sotto e nell'output delle dylib: su Linux/Windows gli
# artefatti finivano nella cartella sbagliata.
include(${CMAKE_CURRENT_SOURCE_DIR}/../cmake/GmbRid.cmake)

# PIC ovunque: su Linux/arm64 una STATIC lib non-PIC NON può essere linkata dentro una SHARED
# ("relocation R_AARCH64_ADR_PREL_PG_HI21 ... recompile with -fPIC"). Su macOS è il default,
# quindi il problema emerge solo qui. Le nostre statiche (gmb_runtime, gmb_chart, …) finiscono
# dentro gmb_gfx/gmb_pkg/…: tutte devono essere -fPIC.
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# Portabilità (nessuna dipendenza dall'ambiente del builder): l'output usa INSTALL_RPATH (@loader_path), così
# le dep linkate dal bundle Resources/libs/<rid> (install_name @rpath/<nome>) si risolvono
# nella stessa cartella. Gli eseguibili (gmb_vm_host) risolvono via DYLD_LIBRARY_PATH (runner).
set(CMAKE_BUILD_WITH_INSTALL_RPATH TRUE)
# ld64 tiene nella dylib SOLO le librerie di cui usa davvero i simboli. Senza, ogni `-l`
# elencato (crypto, ssl, zstd, brotli, lz4, ...) finiva in LC_LOAD_DYLIB anche se inutilizzato:
# `libgmb_gfx` si portava dietro OpenSSL e 4 compressori per niente.
if(APPLE)
    # ld64 tiene nella dylib SOLO le librerie di cui usa davvero i simboli.
    add_link_options(-Wl,-dead_strip_dylibs)
elseif(UNIX)
    # GNU ld / lld: stesso intento (non registrare le lib linkate e inutilizzate).
    add_link_options(-Wl,--as-needed)
endif()
# Le librerie native NON stanno più in Resources/libs (che nel checkout era un SYMLINK alla
# cache: il build ci scriveva dentro e rimetteva le copie vecchie). Rpath:
#   1. accanto alla dylib/eseguibile                      (@loader_path)
#   2. output del build                                   (build/libs/<rid>)
#   3. CACHE ON-DEMAND dell'utente                        (~/.gmbasic/libs/<rid>)
# La cache è l'ultima: in sviluppo vince il build appena fatto, nel client esiste solo lei.
if(WIN32)
    set(CMAKE_INSTALL_RPATH "")   # Windows non ha rpath: risolve accanto all'eseguibile
else()
    set(CMAKE_INSTALL_RPATH "${GMB_RPATH_ORIGIN};${GMB_LIBS_OUT};$ENV{HOME}/.gmbasic/libs/${GMB_RID}")
endif()

# Motore AI UNICO = LLMEnv (sorgente unica; GMBasic non tiene piu' copie native/gmb_*).
set(LLMENV "$ENV{LLMENV}")
if(NOT LLMENV)
    if(EXISTS "$ENV{HOME}/Documents/Projects/LLMEnv/LLMEngine/mlx")
        set(LLMENV "$ENV{HOME}/Documents/Projects/LLMEnv")
    else()
        set(LLMENV "${CMAKE_CURRENT_SOURCE_DIR}/../../../../LLMEnv")
    endif()
endif()

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)

# K6: parità bit-exact tra backend/golden — niente contrazione FMA in C (i default dei
# compilatori non sono uniformi: Clang `on`, GCC `fast`). Vedi
# Knowledge/FP-Contraction-Parita-Bit-Exact.md.
if(CMAKE_C_COMPILER_ID MATCHES "Clang|GNU")
    add_compile_options(-ffp-contract=off)
    # Ottimizzazioni e codegen a sezioni SEMPRE: ogni funzione/dato in una sezione propria,
    # cosi' il linker finale puo' scartare il codice morto (anche una singola funzione dentro
    # un .o altrimenti tutto-o-niente dell'archivio). Lo scarto e' attivato al link.
    add_compile_options(-O2 -ffunction-sections -fdata-sections)
endif()
if(APPLE)
    add_link_options(-Wl,-dead_strip)
elseif(UNIX)
    add_link_options(-Wl,--gc-sections)
endif()

# macOS/Mach-O: `__attribute__((weak))` NON rende debole una REFERENZA esterna (a differenza di
# ELF) → i target che linkano gmb_runtime senza gmb_agent_runtime (che definisce gmb_brain_ask_sync,
# referenza debole opzionale in gmb_agent.c) fallivano con "Undefined symbols: _gmb_brain_ask_sync".
# `-U` consente il simbolo non definito (→ indirizzo 0 a runtime, come su Linux).
if(APPLE)
    add_link_options("-Wl,-U,_gmb_brain_ask_sync")
    # Stessa ragione per il system prompt opzionale del brain MLX (gmb_brain_mlx_set_system,
    # referenza debole in gmb_agent.c): i target che non linkano gmb_agent_runtime lo lasciano a 0.
    add_link_options("-Wl,-U,_gmb_brain_mlx_set_system")
    # Idem per il limite di token nuovi (gmb_brain_mlx_set_max_new).
    add_link_options("-Wl,-U,_gmb_brain_mlx_set_max_new")
    # Idem per il tool-loop di AI AGENT ASK (gmb_agent_ask_with_tools, in gmb_agent_runtime).
    add_link_options("-Wl,-U,_gmb_agent_ask_with_tools")
endif()

include(CTest)

include_directories(include)
include_directories(src)
include_directories(${LLMENV}/LLMEngine/moe/include)
include_directories(${LLMENV}/LLMEngine/asr/include)
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/../gmb_compiler_c/include)
# Suite grafica condivisa: la usano SOLO i moduli 3D del runtime (gmb_3d_io.c /
# gmb_3d_sector.c / gmb_3d_move.c, via gmb_3d_internal.h -> gm_gfx_sector.h). Prima erano
# include_directories() GLOBALI: entravano in OGNI unità di compilazione del
# progetto (e nelle sottocartelle aggiunte dopo). Le applica, per-target, il
# blocco sugli OBJECT lib core/min più sotto; l'oracolo ha già le sue.
set(GMB_GFX_SUITE "${CMAKE_CURRENT_SOURCE_DIR}/../../../shared/libs/graphics")
set(GMB_GFX_SUITE_INCLUDES
    "${GMB_GFX_SUITE}/include"
    "${CMAKE_CURRENT_SOURCE_DIR}/../../../shared/libs/math/include"
    "${CMAKE_CURRENT_SOURCE_DIR}/../../../shared/libs/compute/include")
# Suite geospaziale (P10): quota bilineare ed ellissoide WGS84 del terreno. Le
# sorgenti sono quelle di `shared/libs/geo` (nessuna copia), compilate nella dylib
# `gmb_3d` dal target più sotto.
set(GMB_GEO_SUITE "${CMAKE_CURRENT_SOURCE_DIR}/../../../shared/libs/geo")

# AMOS: sorgenti Bessel (f2c) in src/amos/ — vedi gmb_bessely/gmb_besselk in gmb_math.c.
file(GLOB AMOS_SRCS CONFIGURE_DEPENDS src/amos/*.c)

# Progetto C autonomo: codec GGML (+ future conversioni GGUF<->MLX). Nessuna dipendenza dal runtime.
add_subdirectory(${LLMENV}/LLMCodec llmcodec_build)

# Progetto C autonomo: tokenizer (UNICA sorgente di tokenizer.json/tiktoken/wordpiece).
# Guard: se il target esiste gia' nel tree, riusalo (evita target duplicato).
if(NOT TARGET llmtoken)
    add_subdirectory(${LLMENV}/LLMToken llmtoken_build)
endif()

# Progetti C autonomi (scomposizione del motore di inferenza): ABI plugin + descrizione .gmbarch.
if(NOT TARGET llmengine_plugin)
    add_subdirectory(${LLMENV}/LLMEngine/plugin llmengine_plugin_build)
endif()
if(NOT TARGET llmdesc)
    add_subdirectory(${LLMENV}/LLMDesc llmdesc_build)
endif()
# Engine ASR Qwen3-ASR (inference-only, Apache): vive in LLMEnv e viene CONSUMATO (no copie).
if(NOT TARGET llm_asr)
    add_subdirectory(${LLMENV}/LLMEngine/asr llmasr_build)
endif()
# GMBLLM (PUL): model compiler/surgery/planning + quant-encode + training. Dentro GMBasic, licenza PUL.
# Linka le librerie Apache di LLMEnv (mai l'inverso). Vedi ADR-Confine-Licenza-Engine-Apache-Training-Quant-PUL.
if(NOT TARGET gmbllm)
    add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../../gmbllm gmbllm_build)
endif()

# ── DYLIB AI del runtime (2026-11-02): le SOLE parti che dipendono da LLMEnv ──────────────────
# `gmb_asr_cmd.c`, `gmb_llm_tok.c`, `gmb_model_io.c` usano ASR/llmmodelio/llmdesc di LLMEnv.
# Vivono in una dylib separata, caricata su richiesta dal core (`gmb_ai_gateway.c`): così il
# runtime — e quindi REPL/gmbadmin/vm_host — si compila e linka SENZA LLMEnv.
# Non linka il runtime: risolve i simboli del core a load-time (evita una seconda copia degli
# stati globali del core). Su macOS `-undefined dynamic_lookup`; su ELF servono i simboli
# esportati dal consumer (`-Wl,--export-dynamic`, sotto).
# Windows NON ha il "dynamic_lookup": là lo split non c'è, le sorgenti AI restano nel CORE
# (vedi il blocco condizionale su GMB_CORE_SRCS) e questa dylib non si costruisce.
if(NOT WIN32)
    set(GMB_RUNTIME_AI_SRCS
        src/gmb_ai_register.c
        src/gmb_asr_cmd.c
        src/gmb_llm_tok.c
        src/gmb_model_io.c
        src/gmb_distill.c
        # Finetune (wrapper PUL: dlopen della dylib gmb_ai_finetune, nessun subprocess).
        # Incluso nella dylib per l'ISTANZA UNICA dell'LLM runtime (2026-11-29): lo stato
        # gmb_ft_* deve essere UNO anche sulle gambe C, altrimenti LLM.FINETUNESTATUS via FFI
        # leggerebbe la copia statica dell'eseguibile.
        src/gmb_finetune.c
        src/gmb_ai_decide_local.c
        ../gmb_compiler_c/src/model/gmb_model_quantize.c
        ${LLMENV}/LLMEngine/moe/src/llmengine_moe_quant_alloc.c
        ${LLMENV}/LLMEngine/moe/src/llmengine_moe_gguf.c
        ${LLMENV}/LLMEngine/moe/src/llmengine_moe_gguf_expert.c
        ${LLMENV}/LLMEngine/moe/src/llmengine_moe_ggml.c
        ${LLMENV}/LLMEngine/moe/src/llmengine_moe_discover.c)
    add_library(gmb_runtime_ai SHARED ${GMB_RUNTIME_AI_SRCS})
    target_include_directories(gmb_runtime_ai PRIVATE include src
        ${LLMENV}/LLMEngine/include
        ${LLMENV}/LLMCodec/include
        ${LLMENV}/LLMToken/include
        ${LLMENV}/LLMEngine/moe/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../gmbllm/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../gmbllm/include/quant)
    target_link_libraries(gmb_runtime_ai PRIVATE
        llm_asr llmcodec llmtoken llmdesc llmengine_plugin gmbllm_core ${CMAKE_DL_LIBS} m)
    if(APPLE)
        target_link_options(gmb_runtime_ai PRIVATE "-Wl,-undefined,dynamic_lookup")
    endif()
    set_target_properties(gmb_runtime_ai PROPERTIES
        PREFIX "lib" OUTPUT_NAME "gmb_runtime_ai"
        LIBRARY_OUTPUT_DIRECTORY "${GMB_LIBS_OUT}")
endif()

# Motore chart autonomo e riusabile (native/gmb_chart): pura libc/math + function table
# di disegno fornita dall'host. Linkato dal runtime via l'adapter gmb_graphics_chart.c;
# linkabile anche da app C esterne. Nessuna dipendenza da GMBasic/SDL/g_gfx.
if(NOT TARGET gmb_chart)
    add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../gmb_chart gmb_chart_build)
endif()

set(GMB_ALL_SRCS
    src/gmb_libs_fetch.c   # download on-demand di UNA libreria (asset per-file)
    src/gmb_pkg_manifest.c # parser manifest (gmb-package.json / brains-manifest.json): runtime E gmb_pkg
    src/gmb_fetch.c        # motore download: streaming + resume + lock + sha (brains/pacchetti/libs)
    src/gmb_fetch_curl.c   # trasporto HTTP del motore (libcurl); senza curl = NULL, non stub
    src/gmb_brains.c       # cervelli come dati: risoluzione (vendor/exe/cache) + install da manifest
    src/gmb_ai_gateway.c   # entry point AI (ASR/LLM/modelio) → dylib gmb_runtime_ai, deboli nel core
    src/gmb_brain_registry.c   # Second Brain: registry brains.json + manifest brain.manifest.json
    src/gmb_brain_tools.c      # Second Brain: stats/verify/create/register/buildvault/optimize/rename/export/sign
    src/gmb_brain_tools2.c     # Second Brain: dedupe/extract/merge/convert/verify-golden/diff/doctor
    src/gmb_brain_graph.c      # Second Brain: modello grafo + export (json/stats/mermaid/graphml/html/obsidian)
    src/gmb_fixtures.c     # fixture di mercato on demand (manifest pubblico + gmbfetch)
    src/gmb_fsutil.c       # mkdir -p / rmtree / isdir / spazio: una sola implementazione
    src/gmb_ui_stub.c   # debole, PRIMO membro: risolve i riferimenti UI del core in headless
    src/gmb_px_renderer.c   # registry renderer pixel (core); i renderer si registrano dal target UI
    src/gmb_ui_gfx.c   # interfaccia verso la pagina grafica (core; tabella installata dal target UI)
    src/gmb_gfx_input.c   # code FIFO input (core: NIENTE SDL; gmb_graphics_chart la referenzia)
    src/gmb_tui_controls_core.c   # factory testuali dei controlli (core)
    src/gmb_tui_surface_model.c   # primitivo rounded-rect a celle (core)
    src/gmb_graphics_controls_px.c   # renderer PIXEL dei controlli (target UI)
    src/gmb_read.c
    src/gmb_events.c
    src/gmb_ide.c
    src/gmb_ide_cmd.c   # registro comandi IDE ("tutto è un comando"): GUI/TUI/LSP
    src/gmb_ide_search.c   # ricerca/sostituzione nel testo: logica UNA, host vari
    src/gmb_ide_indent.c   # rientro BASIC (auto-indent, Tab): logica UNA, host vari
    src/gmb_ide_file.c     # encoding/BOM/fine riga/righe vuote finali: logica UNA, host vari
    src/gmb_ide_syntax.c   # evidenziazione sintattica BASIC: logica UNA, host vari
    src/gmb_ide_events.c   # catalogo eventi VB6 + stub dei gestori: logica UNA, host vari
    src/gmb_ide_complete.c # IntelliSense minimale (parole, controlli, gestori): logica UNA, host vari
    src/gmb_ide_tasks.c    # task list dai commenti (TODO/FIXME/HACK): logica UNA, host vari
    src/gmb_form.c
    src/gmb_form_decl.c   # P7 blocco 7: UI dichiarativa (descrizione YAML -> controlli del form)
    src/gmb_widget_model.c
    src/gmb_form_read.c
    src/gmb_msg.c
    # Bus dei segnali (namespace SIGNAL): filtro strutturato + consegna agli handler.
    src/gmb_signal.c
    src/gmb_core.c
    src/gmb_memstats.c   # diagnostica memoria viva per tipo (opzione debug.memory)
    src/gmb_trace.c      # stack trace BASIC (catena di frame + testo)
    src/gmb_module.c
    src/gmb_eval_scope.c
    # Scope dinamico BASIC (DYNAMIC): catena di frame per-task, condivisa VM/C/C99Native
    src/gmb_dscope.c
    src/gmb_bsp.c
    src/gmb_bsp_compile.c
    src/gmb_bsp_page.c
    src/gmb_bsp_gateway.c
    src/gmb_state_hook.c   # hook opzionale di stato (agenti/team/workflow/memoria) per la VM/C ospitata
    src/gmb_list.c
    src/gmb_dict.c
    src/gmb_console.c
    src/gmb_observation.c
    src/gmb_opts.c
    src/gmb_dbg_time.c
    src/gmb_bits.c
    src/gmb_file.c
    src/gmb_writebytes.c
    src/gmb_file_extra.c
    src/gmb_fonts.c        # namespace FONTS: metriche/render TrueType (stb_truetype, una sola sorgente)
    src/gmb_finetune.c
    # MODEL COMPILER LLM (save/quantize/convert) + imatrix/forward: progetto gmb_model_io (linkato sotto)
    # registry plugin + .gmbarch: progetti autonomi (LLMEngine/plugin / LLMDesc), linkati sotto
    # MODEL I/O in-process (LLM MODEL CONVERT/QUANTIZE/INSPECT): la logica di discover/convert/
    # quantize sta nel runtime condiviso così i 3 backend C la chiamano DIRETTAMENTE (niente
    # subprocess da gmb_moestream.c). Le stesse sorgenti sono usate dalla dylib gmb_ai_modelio.
    # LLM MODEL LOAD/UNLOAD/CACHE/PREFETCH/DEVICE/PROMOTE/DEMOTE + LLM.STREAMSTATS: provider
    # MoE out-of-core (dlopen libgmb_ai_moestream). Ripristinato 2026-09-25.
    src/gmb_moestream.c
    ${LLMENV}/LLMEngine/moe/src/llmengine_moe_arch.c
    ${LLMENV}/LLMEngine/moe/src/llmengine_moe_json.c
    ../gmb_compiler_c/src/model/gmb_st.c
    src/gmb_ipc_client.c
    src/gmb_job_registry.c
    src/gmb_shell.c
    src/gmb_event.c
    src/gmb_timeseries.c
    src/gmb_array.c
    # CommonLib AudioUtils (5 func math, no SDL dep)
    src/gmb_audio.c
    # Fase 1 ADR audio: motore a 8 voci (puro) + device (mixer via Mix_HookMusic).
    src/gmb_synth.c
    src/gmb_audio_dev.c
    # Fase 2 D-2/D-3: decoder WAV PCM + mixer software dei chunk (device-less: wasm,
    # harness headless). gmb_audio_dev.c lo referenzia in entrambi i percorsi.
    src/gmb_audio_mix.c
    # ASR: entry-point P/Invoke `gmb_asr_cmd` (engine in LLMEnv/LLMEngine/asr, target llm_asr).
    src/gmb_workflow.c
    src/gmb_strings.c
    src/gmb_string_abi.c
    src/gmb_record.c
    src/gmb_unicode_case.c  # case folding UTF-8 (UCASE/LCASE) canone .NET ToUpperInvariant
    src/gmb_layout.c   # LAYOUT MANAGER (EXPAND/ANCHOR/ALIGN) condiviso FORM/TUI
    src/gmb_theme_roles.c  # ruoli semantici del tema (role=…/tone=…) + contrasto WCAG, FORM+TUI
    src/gmb_a11y.c     # flag globali di accessibilità (ui.high_contrast/text_scale/…), FORM+TUI
    src/gmb_anim.c     # motore di animazione tick-driven (anim= di CONTROL SET), FORM+TUI
    src/gmb_color_filter.c  # filtro daltonia (ui.color_filter): celle, sink pixel, tema
    src/gmb_ui_inspector.c  # inspector della UI (ui.inspector): albero, rect, costo frame
    src/gmb_ui_palette.c    # command palette: registro azioni, filtro, overlay (esecuzione via GPM)
    src/gmb_textview.c  # vista testuale virtuale (LISTBOX mode=markdown|diff / virtual=1)
    src/gmb_md.c        # Markdown AST: fonte unica del parsing per la vista e per MD()
    src/gmb_stringbuilder.c
    # Accumulatore growable per il pattern s$=s$+expr riconosciuto dal codegen C99 (§11)
    src/gmb_strbuf.c
    src/gmb_datetime.c
    src/gmb_format.c
    src/gmb_datetime_abi.c
    src/gmb_ini_abi.c
    src/gmb_conv_abi.c
    src/gmb_udt_abi.c
    src/gmb_crypto_abi.c
    src/gmb_envfile_abi.c
    src/gmb_fs_abi.c
    src/gmb_settings_abi.c
    src/gmb_arrayutils_abi.c
    src/gmb_libs_abi.c
    src/gmb_bsp_cache_abi.c
    src/gmb_primitives_abi.c
    src/gmb_print_using.c
    src/gmb_peek.c
    # SemVer 2.0 + range matching — riferimento C del Package Manager (§"backend di riferimento è C")
    src/gmb_semver.c
    src/gmb_math.c
    src/gmb_iowatch.c
    src/gmb_opt_pso.c
    src/gmb_regex_extra.c
    src/gmb_grep.c
    src/gmb_matcher.c
    src/gmb_timer_extra.c
    src/gmb_collections_extra.c
    src/gmb_bitserializers.c
    src/gmb_memory.c
    src/gmb_bsp_session.c
    src/gmb_joy.c
    src/gmb_screens_extra.c
    src/gmb_screen_config.c
    src/gmb_color_palette.c
    src/gmb_sdl_console.c
    src/gmb_iconsole.c
    src/gmb_sdl_manager.c
    src/gmb_sdl_renderer.c
    src/gmb_sdl_context.c
    src/gmb_console_extra.c
    src/gmb_keyboard_extra.c
    src/gmb_mouse_input.c
    src/gmb_filters.c
    src/gmb_stats.c
    src/gmb_ode.c
    src/gmb_integrate.c
    src/gmb_analysis_extra.c
    src/gmb_interp.c
    src/gmb_network.c
    src/gmb_http_parse.c
    src/gmb_http_jar_abi.c
    src/gmb_line_edit_abi.c
    src/gmb_http_session.c
    src/gmb_archive.c
    src/gmb_ws_client.c
    src/gmb_hpack.c
    src/gmb_http2.c
    src/gmb_validation.c
    src/gmb_matrix.c
    src/gmb_matrix_extra.c
    src/gmb_vector_metrics.c
    src/gmb_matrix_value.c
    src/gmb_matrix_bridge.c
    src/gmb_finance.c
    src/gmb_finance_qlnet.c
    src/gmb_agent.c
    src/gmb_context.c
    src/gmb_worker.c
    src/gmb_agent_queue.c
    src/gmb_blackboard.c
    src/gmb_category.c
    src/gmb_taskgraph.c
    src/gmb_plan.c
    src/gmb_hook.c
    src/gmb_verify.c
    src/gmb_observe_test.c
    src/gmb_observe_sources.c
    src/gmb_verify_require.c
    src/gmb_eval_hook.c
    src/gmb_artifact.c
    src/gmb_resource.c
    src/gmb_handoff.c
    src/gmb_rules.c
    src/gmb_goal.c
    src/gmb_replay.c
    src/gmb_metrics.c
    src/gmb_hashline.c
    src/gmb_checkpoint.c
    src/gmb_orchestration.c
    src/gmb_agent_http.c
    src/gmb_message_bus.c
    src/gmb_agent_fabric.c
    src/gmb_kg.c
    src/gmb_team.c
    src/gmb_ai.c
    src/gmb_ai_decide.c
    src/gmb_decision_head.c
    src/gmb_decision_clm.c
    src/gmb_mcp_server.c
    src/gmb_ai_server.c
    src/gmb_brain.c
    src/gmb_secondbrain.c
    src/gmb_eval.c
    src/gmb_connector.c
    # Risoluzione percorsi dati GMBASIC nel MONDO C (config/, rag/, graphs/, build/libs/)
    src/gmb_paths.c
    src/gmb_paths_host_abi.c
    src/gmb_abi.c
    src/gmb_rdd.c
    src/gmb_rdd_rowbuf.c
    src/gmb_sql.c
    src/gmb_vectordb.c
    # RAG paritario col C# (SqlVectorSchema+hybrid RRF+FTS5, condiviso VM/C e C99)
    src/gmb_rag.c
    src/gmb_rag_search.c
    # HNSW in memoria (parità VectorHnswIndex C#): usato sopra 1000 candidati
    src/gmb_rag_hnsw.c
    # Provider embedding HTTP (ollama/openai), parità dei provider managed
    src/gmb_rag_embed_http.c
    # Provider embedding ONNX (dlopen di libgmbonnx: ORT + WordPiece LLMToken)
    src/gmb_rag_onnx.c
    # Quantizzazione SQ8 + scoring int8 (unica implementazione §0bis, parità C#/VM/C/C99)
    src/gmb_vecquant.c
    # Virtual table `csv` (scan diretto CSV; sorgente unico §0bis, registrazione statica qui e
    # come estensione caricabile per gli host C#)
    src/gmb_csv_vtab.c
    src/gmb_parquet_vtab.c
    # RAG eval: quartetto retrieval (P@K/R@K/MRR/NDCG) + giudizi generazione tier-1 (todo Rag-Eval-Gap-Analysis Fase A)
    src/gmb_rag_eval.c
    # Stream D: self-distillation lm_head-only — dataset/report condiviso (AI DISTILL, fase D1)
    # RAG eval avanzato R4-R8: diagnosi, Cohen kappa, Wilson CI, calibrazione, gate, PSI, z-test, Welch t, compare
    src/gmb_rageval_advanced.c
    # Self-Consistency / Semantic Entropy (Spanda R_sc) — todo AI-SelfConsistency-Uncertainty-Spanda-Gap-Analysis
    src/gmb_uncertainty.c
    src/gmb_graph.c
    src/gmb_graph_alg.c
    # Motore del grafo dei cervelli (BRAINS): separato da gmb_secondbrain.c (SQLite) per il
    # profilo wasm32-wasi — due TU per la soglia delle 1200 righe (§0quater).
    src/gmb_graph_engine.c
    src/gmb_graph_export.c
    src/gmb_dag.c
    src/gmb_collections.c
    src/gmb_heap.c         # heap binario generico (BinaryHeap<T> managed)
    src/gmb_hll.c          # HyperLogLog (stima cardinalità) — runtime condiviso (§0bis)
    # FFI moduli nativi (gmb_ffi.h/.c — marshalling copy-in/copy-out per pacchetti)
    src/gmb_ffi.c
    # FFI dl condiviso (dlopen/dlsym + preload pacchetti): usato da C99, VM/C e host IL
    src/gmb_ffi_dl.c
    # SYSTEM.SYS (OS/ARCH/CPU/MACHINE/USER/CWD) + memoria di sistema (API native)
    src/gmb_sysinfo.c
    # CommonGraphics (porting software rendering: pagine/palette/primitive/testo/PNG) — split per evitare monolite
    src/gmb_graphics.c
    src/gmb_graphics_text.c
    src/stb_truetype_impl.c
    src/gmb_gfx_cellfont.c
    src/gmb_graphics_textscreen.c
    src/gmb_graphics_design.c
    src/gmb_graphics_texture.c
    src/gmb_graphics_sprite.c
    src/gmb_graphics_sprite_group.c
    src/gmb_graphics_sprite_motion.c
    src/gmb_graphics_tilemap.c
    src/gmb_graphics_chart.c
    src/gmb_graphics_primitive.c
    src/gmb_graphics_image.c
    src/gmb_graphics_screenshot.c
    src/gmb_graphics_palette.c
    # P7 del piano 3D: layer 2D con palette PROPRIA, priorita' e composizione (puro stato).
    src/gmb_graphics_layers.c
    # 3D (WORLD/SCENE): vive SOLO nella dylib `gmb_3d` (sotto). Tenerlo anche qui
    # creerebbe DUE stati: i comandi scriverebbero la copia statica e le letture FFI
    # leggerebbero la dylib (stato vuoto). I target che usano gmb_scene_*/gmb_world_*
    # devono linkare `gmb_3d`.
    # Base di tempo a passo fisso (include/gmb_clock.h): clock del ciclo grafico
    # (DOEVENTS) e, insieme, punto unico dove si decide quanto tempo e' passato.
    src/gmb_clock.c
    # F3 multimodale (2026-09-11): dominio immagini (decode/resize/crop/encode PNG condivisi).
    src/gmb_image.c
    # F2 multimodale (2026-09-11): estrazione strutturata documenti (euristiche + LLM).
    src/gmb_docfields.c
    # F4 multimodale (2026-09-11): TTS via motore di sistema.
    src/gmb_tts.c
    # F7 multimodale (2026-09-11): VIDEO (Y4M nativo + ffmpeg).
    src/gmb_video.c
    # F6 multimodale (2026-09-11): agent ask multimodale (separato: dipende da gmb_doc_c).
    src/gmb_agent_file.c
    # Crypto/blockchain/encoding/compress (ex gmb_commonlib_c — unificato nel runtime)
    src/gmb_crypto.c
    src/gmb_encoding.c
    src/gmb_difficulty.c
    src/gmb_screen_buffer.c
    src/gmb_compress.c
    src/gmb_bzip2.c
    src/gmb_aes.c
    src/gmb_keys.c
    # TUI (porting ClipperLib: CellColor, ScreenBuffer, Layout, Mask, controlli,
    # stringhe, numeri, Quantize) — vedi include/gmb_tui.h
    src/gmb_settings.c
    src/gmb_tui.c
    src/gmb_c99gpm.c
    src/gmb_ctx_wasm.c   # F2 del piano wasm: quarto ramo gmb_ctx_t (fail-loud)
    src/gmb_ui_null_core.c   # F5: facce UI che il core referenzia, solo profilo wasm
    src/gmb_ffi_dl_wasm.c    # F6: loader FFI statico del profilo wasm (fuori: TU vuota)
    # AMOS (Bessel special functions): traduzione f2c 1:1 della libreria AMOS di
    # D. E. Amos (scipy/netlib) — bit-esatta con MathNet 5.0.0 (canone C# SPECIAL).
    ${AMOS_SRCS}
)

# ── Eseguibili-C-Minimali: split core/ui su OBJECT libs (una sola compilazione) ──
# UI = sorgenti che dipendono da SDL/gfx/tui; il core resta linkabile da solo.
set(GMB_UI_SRCS "")
set(GMB_CORE_SRCS "")
foreach(_s IN LISTS GMB_ALL_SRCS)
  get_filename_component(_bn "${_s}" NAME)
  if(NOT (_bn STREQUAL "gmb_tui.c" OR _bn STREQUAL "gmb_console_extra.c" OR _bn STREQUAL "gmb_tui_alertbox.c") AND (_bn MATCHES "^gmb_(gfx|tui|sdl|iconsole|graphics)" OR _bn STREQUAL "gmb_screen_config.c"
     OR _bn STREQUAL "gmb_screens_extra.c" OR _bn STREQUAL "gmb_keyboard_extra.c"
     OR _bn STREQUAL "gmb_joy.c"))
    list(APPEND GMB_UI_SRCS "${_s}")
  else()
    list(APPEND GMB_CORE_SRCS "${_s}")
  endif()
endforeach()
list(REMOVE_ITEM GMB_CORE_SRCS src/gmb_sql.c src/gmb_csv_vtab.c src/gmb_parquet_vtab.c)
# gmb_widget_model.c = renderer a CELLE del modello unico: usa i gmb_*_render_line di
# dominio (gmb_tui_slider/listbox/combobox/grid) e le primitive grafiche → è UI, non
# core. Nel runtime MINIMO non si compila (un programma testuale non ha controlli).
list(REMOVE_ITEM GMB_CORE_SRCS src/gmb_widget_model.c)
list(APPEND GMB_UI_SRCS src/gmb_widget_model.c)
# File aggiunti al CORE via target_sources (FORM/cell primitives): vanno tolti da
# GMB_UI_SRCS, altrimenti sono compilati in ENTRAMBI gli object e una dylib che unisce
# core+UI ha simboli duplicati (l'archivio statico lo mascherava).
list(REMOVE_ITEM GMB_UI_SRCS
    src/gmb_tui_datatypes.c src/gmb_tui_controls_core.c src/gmb_tui_surface_model.c
    src/gmb_tui_control_registry.c src/gmb_tui_numericupdown.c src/gmb_tui_scrollbar.c
    src/gmb_tui_starrating.c src/gmb_tui_clipper.c src/gmb_tui_style.c src/gmb_tui_mouse.c)
# SPLIT core/AI — Windows: niente risoluzione dinamica dei simboli del core, quindi le
# sorgenti AI restano nel core (link statico, come prima dello split) e il gateway (che
# parla solo dlopen/LoadLibrary) non si compila: i simboli forti sono già qui.
if(WIN32)
  list(REMOVE_ITEM GMB_CORE_SRCS src/gmb_ai_gateway.c)
  list(APPEND GMB_CORE_SRCS
      src/gmb_asr_cmd.c
      src/gmb_llm_tok.c
      src/gmb_model_io.c
      src/gmb_distill.c
      src/gmb_ai_decide_local.c
      ${CMAKE_CURRENT_SOURCE_DIR}/../gmb_compiler_c/src/model/gmb_model_quantize.c
      ${LLMENV}/LLMEngine/moe/src/llmengine_moe_quant_alloc.c
      ${LLMENV}/LLMEngine/moe/src/llmengine_moe_gguf.c
      ${LLMENV}/LLMEngine/moe/src/llmengine_moe_gguf_expert.c
      ${LLMENV}/LLMEngine/moe/src/llmengine_moe_ggml.c
      ${LLMENV}/LLMEngine/moe/src/llmengine_moe_discover.c)
endif()
set(GMB_SQL_SRCS src/gmb_sql.c src/gmb_csv_vtab.c src/gmb_parquet_vtab.c src/gmb_sql_iface.c)
add_library(gmb_runtime_deps INTERFACE)
if(WIN32)
  # Windows (split assente): il core contiene le sorgenti AI → serve LLMEnv al link.
  target_link_libraries(gmb_runtime_deps INTERFACE
      llmcodec llmcodec_ggml llmcodec_fp8 llmcodec_mlx_affine llmtoken llmengine_plugin
      llmdesc llm_asr gmbllm_core)
endif()
if(APPLE)
  # Le referenze OPZIONALI al brain/agent (`gmb_brain_ask_sync`, `gmb_brain_mlx_set_system`,
  # `gmb_brain_mlx_set_max_new`, `gmb_agent_ask_with_tools`, deboli in gmb_agent.c) devono
  # restare a 0 nei target che non linkano `gmb_agent_runtime`. Su Mach-O `__attribute__((weak))`
  # NON rende debole una REFERENZA esterna: senza `-U` il link fallisce con "undefined symbol".
  # Qui sull'INTERFACE di gmb_runtime (non con add_link_options nel direttorio) perché il
  # destinatario è il LINK FINALE, che avviene in altre cartelle: i selfcheck di gmb_db_c
  # linkano gmb_runtime senza gmb_agent_runtime e senza queste righe non compilavano.
  target_link_options(gmb_runtime_deps INTERFACE
      "-Wl,-U,_gmb_brain_ask_sync"
      "-Wl,-U,_gmb_brain_mlx_set_system"
      "-Wl,-U,_gmb_brain_mlx_set_max_new"
      "-Wl,-U,_gmb_agent_ask_with_tools")
endif()
add_library(gmb_runtime_sql_obj OBJECT ${GMB_SQL_SRCS})
set_target_properties(gmb_runtime_sql_obj PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_link_libraries(gmb_runtime_sql_obj PRIVATE gmb_runtime_deps)
add_library(gmb_runtime_sql STATIC $<TARGET_OBJECTS:gmb_runtime_sql_obj>)
target_link_libraries(gmb_runtime_sql PUBLIC gmb_runtime_deps)
add_library(gmb_runtime_core_obj OBJECT ${GMB_CORE_SRCS})
set_target_properties(gmb_runtime_core_obj PROPERTIES POSITION_INDEPENDENT_CODE ON)
add_library(gmb_runtime_ui_obj OBJECT ${GMB_UI_SRCS})
# Header della suite grafica solo dove servono davvero: SOLO gmb_3d_io.c,
# gmb_3d_sector.c e gmb_3d_move.c li usano (via gmb_3d_internal.h -> gm_gfx_sector.h) e finiscono
# entrambi in GMB_CORE_SRCS, quindi bastano core e min. Nessun sorgente UI include
# un header gm_*: là le include non avrebbero acquirenti.
target_include_directories(gmb_runtime_core_obj PRIVATE ${GMB_GFX_SUITE_INCLUDES})
target_link_libraries(gmb_runtime_core_obj PRIVATE gmb_runtime_deps)
# Il runtime COMPLETO include l'UI (FORM/READ con listbox/combobox/ombra/input).
target_compile_definitions(gmb_runtime_core_obj PRIVATE GMB_WITH_UI=1)
# Windows: `llmdesc` e' linkato nel core (blocco if(WIN32) sopra), quindi la cartella ABI dei
# modelli resti AGGANCIATA: `gmb_abi.c` fa il bind diretto dei tre llmdesc_abi_* solo quando
# questo macro e' definito (senza, il ramo e' no-op per i link runtime-only che llmdesc non lo
# hanno). La call sta qui e non dentro il blocco perche' il target esiste solo da poche righe;
# l'if(WIN32) la tiene comunque esclusiva di Windows.
if(WIN32)
  target_compile_definitions(gmb_runtime_core_obj PRIVATE GMB_WITH_LLMDESC)
endif()
# Path di BUILD della dylib AI: il gateway la trova anche senza install (dev/REPL build dir).
target_compile_definitions(gmb_runtime_core_obj PRIVATE
    GMB_RUNTIME_AI_PATH="${GMB_LIBS_OUT}/${CMAKE_SHARED_LIBRARY_PREFIX}gmb_runtime_ai${CMAKE_SHARED_LIBRARY_SUFFIX}")
target_link_libraries(gmb_runtime_ui_obj PRIVATE gmb_runtime_deps)
# La copia UI (TUI + present SDL/Vulkan) dichiara GMB_WITH_UI: è lei che fornisce
# listbox/combobox/input/ombra a FORM e READ. Il CORE resta senza riferimenti all'UI,
# così un eseguibile testuale linka solo core (niente SDL/MoltenVK).
target_compile_definitions(gmb_runtime_ui_obj PRIVATE GMB_WITH_UI=1)
add_library(gmb_runtime STATIC $<TARGET_OBJECTS:gmb_runtime_core_obj> $<TARGET_OBJECTS:gmb_runtime_ui_obj> $<TARGET_OBJECTS:gmb_runtime_sql_obj>)
add_library(gmb_runtime_core STATIC $<TARGET_OBJECTS:gmb_runtime_core_obj>)
# Variante CONDIVISA del core (stesse fonti): UNA sola istanza degli stati globali
# (registry provider/embedding, RAG, cache HNSW) per processo, condivisa da eseguibile e
# dylib FFI. Fase 1 della rifondazione "C unico motore" (nessun mirroring di stato).
add_library(gmb_runtime_core_shared SHARED
    $<TARGET_OBJECTS:gmb_runtime_core_obj>
    $<TARGET_OBJECTS:gmb_runtime_ui_obj>
    $<TARGET_OBJECTS:gmb_runtime_sql_obj>)
# PUBLIC: la dylib deve esporre agli consumer le stesse proprieta' dell'archivio
# statico `gmb_runtime` (include dir di src/, GMB_GFX_SDL_PRESENT, ...). Con PRIVATE i
# consumer che passano alla dylib perdevano `GMB_GFX_SDL_PRESENT` (gmb_vm_host.c:
# unistd/tool_registry non inclusi → errori di compilazione).
target_link_libraries(gmb_runtime_core_shared PUBLIC gmb_runtime_deps)
target_include_directories(gmb_runtime_core_shared PUBLIC include)
set_target_properties(gmb_runtime_core_shared PROPERTIES
    OUTPUT_NAME gmb_runtime_core
    LIBRARY_OUTPUT_DIRECTORY "${GMB_LIBS_OUT}")
# UI/compiler (gmb_form/verify) restano nel consumer o non vengono mai chiamati dal
# percorso storage: la dylib si carica anche senza quei simboli (risolti se presenti).
if(APPLE)
    target_link_options(gmb_runtime_core_shared PRIVATE "-Wl,-undefined,dynamic_lookup")
endif()
# ── Variante MINIMA (senza UI) ──────────────────────────────────────────────────────────────
# Stesse fonti del core ma SENZA GMB_WITH_UI: FORM/READ non referenziano listbox/combobox/
# input/ombra → un eseguibile testuale linka questa e porta con sé ZERO librerie esterne
# (niente SDL2/SDL2_ttf/MoltenVK). Il runtime completo (gmb_runtime) resta quello con l'UI.
add_library(gmb_runtime_min_obj OBJECT ${GMB_CORE_SRCS})
target_include_directories(gmb_runtime_min_obj PRIVATE ${GMB_GFX_SUITE_INCLUDES})
target_link_libraries(gmb_runtime_min_obj PRIVATE gmb_runtime_deps)
# IMBUTO INPUT: il lettore del terminale (termios, ZERO SDL) e la coda eventi condivisa
# sono core, non UI. Senza queste due la variante minima ripiegava sugli stub di
# gmb_ui_null.c: INKEY leggeva sempre "" e i tasti non entravano mai nel gestore eventi
# (nessun TUI/GUI/ON KEY li vedeva). Cfr. gmb_input_feeder.c.
target_sources(gmb_runtime_min_obj PRIVATE src/gmb_tui_io.c src/gmb_gfx_input.c src/gmb_input_feeder.c)
# gmb_tui_io.c DECODIFICA i tasti/mouse con queste due unità (mapping Clipper + sequenze
# SGR/X10); senza di esse la variante minima resta con simboli non risolti e OGNI
# eseguibile testuale fallisce al link (`gmb build`/`gmb run` su qualunque cartella).
# Entrambe sono TTY-free (zero SDL/Vulkan): non riportano dentro la variante minima
# le dipendenze grafiche che essa esiste per evitare.
target_sources(gmb_runtime_min_obj PRIVATE src/gmb_tui_mouse.c src/gmb_tui_clipper.c)
# Chiusura della stessa catena: il mapping Clipper usa i tipi/date/stringhe di
# gmb_tui_datatypes.c (per nome finisce in GMB_UI_SRCS, ma è puro C senza OS/SDL:
# "Tutto puro (no OS)" — header in include/gmb_tui_datatypes.h).
target_sources(gmb_runtime_min_obj PRIVATE src/gmb_tui_datatypes.c)
# GMB_ALL_SRCS è una lista esplicita: il feeder input va aggiunto anche al core completo.
target_sources(gmb_runtime_core_obj PRIVATE src/gmb_input_feeder.c)
# Stesso path di build della dylib AI del core completo: anche i programmi generati da
# `gmb run` (linkati contro libgmb_runtime_min.a) devono trovare gmb_runtime_ai.
target_compile_definitions(gmb_runtime_min_obj PRIVATE
    GMB_RUNTIME_AI_PATH="${GMB_LIBS_OUT}/${CMAKE_SHARED_LIBRARY_PREFIX}gmb_runtime_ai${CMAKE_SHARED_LIBRARY_SUFFIX}")
# Stub NO-OP dell'API UI: permettono alla variante minima di linkare senza SDL/Vulkan.
add_library(gmb_ui_null_obj OBJECT src/gmb_ui_null.c)
target_link_libraries(gmb_ui_null_obj PRIVATE gmb_runtime_deps)
add_library(gmb_runtime_min STATIC $<TARGET_OBJECTS:gmb_runtime_min_obj> $<TARGET_OBJECTS:gmb_ui_null_obj>)

# SPLIT core/AI (2026-11-02) — ELF: la dylib AI è caricata con dlopen e risolve a load-time i
# simboli del core. Su Linux l'eseguibile deve esportarli (`-rdynamic`), altrimenti il
# caricamento fallisce con "undefined symbol". macOS non ne ha bisogno (dynamic_lookup).
if(UNIX AND NOT APPLE)
    target_link_options(gmb_runtime INTERFACE "-Wl,--export-dynamic")
    target_link_options(gmb_runtime_min INTERFACE "-Wl,--export-dynamic")
    target_link_options(gmb_runtime_core INTERFACE "-Wl,--export-dynamic")
elseif(APPLE)
    # Gemello Mach-O dello `--export-dynamic` ELF: ld64 non conosce quella grafia e vuole
    # `-export_dynamic`, che mette nel dynamic symbol table dell'eseguibile host i simboli
    # globali del runtime linkato staticamente. Serve a libgmb_3d.dylib: non linka più
    # l'archivio (istanza unica del motore 3D) e risolve `gmb_c99gpm_*`, `gmb_cur`,
    # `gmb_gfx_present_argb_at`, ecc. dall'host con `-undefined dynamic_lookup`. Senza
    # l'export il primo `bl` verso lo stub lazy va in SIGSEGV (misurato: `gmb_scene_present
    # + 16`, `cbz w0` subito dopo la call).
    target_link_options(gmb_runtime INTERFACE "-Wl,-export_dynamic")
    target_link_options(gmb_runtime_min INTERFACE "-Wl,-export_dynamic")
    target_link_options(gmb_runtime_core INTERFACE "-Wl,-export_dynamic")
endif()

# ── libgmb_screen: SOLO il buffer di schermo a celle (zero terze parti) ────────────────────────
# La console testuale (C# ScreenBuffer/CClipperBuffer) usa solo queste funzioni: tenerle in
# gmb_gfx costringeva ogni processo a caricare SDL/Vulkan (~8 MB) per un buffer di testo.
add_library(gmb_screen SHARED src/gmb_screen_buffer.c)
target_include_directories(gmb_screen PRIVATE include src)
target_link_libraries(gmb_screen PRIVATE gmb_runtime_deps)
set_target_properties(gmb_screen PROPERTIES
    LIBRARY_OUTPUT_DIRECTORY "${GMB_LIBS_OUT}")

# ── libgmb_peek: PEEK/POKE della memoria VIRTUALE del programma ────────────────────────────────
# Stessa sorgente della static (src/gmb_peek.c), esposta come libreria CONDIVISA per il P/Invoke
# delle gambe managed (IL/PCodeVM): il C# CONSUMA gmb_peek/gmb_poke, non ne tiene una copia
# (§0bis: una sola sede della semantica, 64 KB, byte 0..255, fuori area = -1).
add_library(gmb_peek SHARED src/gmb_peek.c)
target_include_directories(gmb_peek PRIVATE include)
set_target_properties(gmb_peek PROPERTIES
    C_VISIBILITY_PRESET default
    LIBRARY_OUTPUT_DIRECTORY "${GMB_LIBS_OUT}")

# ── libgmb_print_using: formattatore a campi di PRINT USING ───────────────────────────────────
# Stessa sorgente della static (src/gmb_print_using.c) in versione PURA: le gambe managed
# (IL/PCodeVM) chiamano gmb_print_using_format/gmb_print_using_error via P/Invoke, così le
# regole dei campi restano UNA sola sede (§0bis) e il C# non ne tiene una copia. L'innesto
# gmb_print_using_stmt (gmb_string_t/gmb_val_t) resta nella static, dietro
# GMB_PRINT_USING_NO_STMT.
add_library(gmb_print_using SHARED src/gmb_print_using.c)
target_include_directories(gmb_print_using PRIVATE include)
target_compile_definitions(gmb_print_using PRIVATE GMB_PRINT_USING_NO_STMT)
set_target_properties(gmb_print_using PROPERTIES
    C_VISIBILITY_PRESET default
    LIBRARY_OUTPUT_DIRECTORY "${GMB_LIBS_OUT}")
target_link_libraries(gmb_runtime_min PUBLIC gmb_runtime_deps)
add_library(gmb_runtime_ui STATIC $<TARGET_OBJECTS:gmb_runtime_ui_obj>)
target_link_libraries(gmb_runtime PUBLIC gmb_runtime_deps)
target_link_libraries(gmb_runtime_core PUBLIC gmb_runtime_deps)

# GPM C99 (piano C99Native FASE 2.6a): porting 1:1 del prologo goroutine di
# C99CodeEmitter.cs. Il file è stato generato UNA TANTUM con lo script
# `tools/gmb_c99gpm_gen.py`, RIMOSSO il 2026-10-28: il suo input (C99CodeEmitter.cs) è
# ritirato (sorgenti in GMBasic-Deprecated) e gmb_c99gpm.c è ora sorgente stabile e
# tracciato — non c'è più nulla da rigenerare (regola Python-free, AGENTS).
# Definizioni WEAK per i simboli condivisi con gmb_gpm.c del VM (il VM host linka
# entrambi i GPM: il suo per il bytecode + questo per il park del runtime form/TUI).
# __thread (GNU): C_EXTENSIONS ON.
set_source_files_properties(src/gmb_c99gpm.c PROPERTIES C_EXTENSIONS ON)

# Moduli TUI per-file (controlli/console/input/eventi/widget) — un file per dominio.
# CONFIGURE_DEPENDS: un nuovo gmb_tui_*.c entra nel build senza riconfigure manuali.
file(GLOB GMB_TUI_MODULES CONFIGURE_DEPENDS src/gmb_tui_*.c)
list(REMOVE_ITEM GMB_TUI_MODULES ${CMAKE_CURRENT_SOURCE_DIR}/src/gmb_tui.c)
# Porting Clipper TUI 1:1 con common/ClipperLib — inclusi ESPLICITAMENTE (motore
# layout FlexLayout.cs + controllo interattivo Controls/Repl.cs): il porting C# è 1:1,
# restano nel progetto anche se il VM non li dispatcia ancora a runtime.
list(REMOVE_ITEM GMB_TUI_MODULES ${CMAKE_CURRENT_SOURCE_DIR}/src/gmb_tui_flex.c ${CMAKE_CURRENT_SOURCE_DIR}/src/gmb_tui_repl.c)
list(REMOVE_ITEM GMB_TUI_MODULES ${CMAKE_CURRENT_SOURCE_DIR}/src/gmb_tui_alertbox.c)
list(REMOVE_ITEM GMB_TUI_MODULES ${CMAKE_CURRENT_SOURCE_DIR}/src/gmb_tui_tbrowse.c ${CMAKE_CURRENT_SOURCE_DIR}/src/gmb_tui_spinner.c ${CMAKE_CURRENT_SOURCE_DIR}/src/gmb_tui_windowmanager.c ${CMAKE_CURRENT_SOURCE_DIR}/src/gmb_tui_theme.c ${CMAKE_CURRENT_SOURCE_DIR}/src/gmb_tui_io.c ${CMAKE_CURRENT_SOURCE_DIR}/src/gmb_tui_control.c)
list(REMOVE_ITEM GMB_TUI_MODULES ${CMAKE_CURRENT_SOURCE_DIR}/src/gmb_tui_clipper.c ${CMAKE_CURRENT_SOURCE_DIR}/src/gmb_tui_style.c ${CMAKE_CURRENT_SOURCE_DIR}/src/gmb_tui_mouse.c)
list(REMOVE_ITEM GMB_TUI_MODULES ${CMAKE_CURRENT_SOURCE_DIR}/src/gmb_tui_numericupdown.c ${CMAKE_CURRENT_SOURCE_DIR}/src/gmb_tui_scrollbar.c ${CMAKE_CURRENT_SOURCE_DIR}/src/gmb_tui_starrating.c)
list(REMOVE_ITEM GMB_TUI_MODULES ${CMAKE_CURRENT_SOURCE_DIR}/src/gmb_tui_surface_model.c ${CMAKE_CURRENT_SOURCE_DIR}/src/gmb_tui_control_registry.c)
list(REMOVE_ITEM GMB_TUI_MODULES ${CMAKE_CURRENT_SOURCE_DIR}/src/gmb_tui_controls_core.c)
list(REMOVE_ITEM GMB_TUI_MODULES ${CMAKE_CURRENT_SOURCE_DIR}/src/gmb_tui_datatypes.c)
target_sources(gmb_runtime_core_obj PRIVATE src/gmb_tui_datatypes.c)
target_sources(gmb_runtime_core_obj PRIVATE src/gmb_tui_controls_core.c)
target_sources(gmb_runtime_core_obj PRIVATE src/gmb_tui_surface_model.c)
target_sources(gmb_runtime_core_obj PRIVATE src/gmb_tui_control_registry.c)
target_sources(gmb_runtime_core_obj PRIVATE src/gmb_tui_numericupdown.c src/gmb_tui_scrollbar.c src/gmb_tui_starrating.c)
target_sources(gmb_runtime_core_obj PRIVATE src/gmb_tui_clipper.c src/gmb_tui_style.c src/gmb_tui_mouse.c)
target_sources(gmb_runtime_core_obj PRIVATE src/gmb_tui_tbrowse.c src/gmb_tui_spinner.c src/gmb_tui_windowmanager.c src/gmb_tui_theme.c src/gmb_tui_io.c src/gmb_tui_control.c)
target_sources(gmb_runtime_core_obj PRIVATE src/gmb_tui_alertbox.c)   # renderer celle (core); px nel target UI
target_sources(gmb_runtime_ui_obj PRIVATE ${GMB_TUI_MODULES} src/gmb_tui_flex.c src/gmb_tui_repl.c)

target_include_directories(gmb_runtime_deps INTERFACE include ${CMAKE_CURRENT_SOURCE_DIR}/../gmb_chart/include)
target_link_libraries(gmb_runtime_deps INTERFACE gmb_chart)

# ── Package Manager — riferimento C, come SHARED lib per il P/Invoke del C# ──
# ("il PM di riferimento vive in C": il C# CONSUMA queste funzioni, non le ricopia;
#  direzione unica C#→C, mai C→C#.)
add_library(gmb_pkg SHARED
    src/gmb_semver.c
    src/gmb_pkg_lock.c
    src/gmb_pkg_trust.c
    src/gmb_pkg_glob.c
    src/gmb_pkg_contentaddr.c
    src/gmb_pkg_resolver.c
    src/gmb_pkg_registry.c
    src/gmb_pkg_artifact.c
    src/gmb_pkg_install.c
    src/gmb_pkg_pack.c
    src/gmb_pkg_advisories.c
    src/gmb_pkg_ed25519.c
    src/gmb_pkg_ecdsa.c
    src/gmb_pkg_util.c
    src/gmb_pkg_graph.c
    src/gmb_pkg_brains.c   # ponte P/Invoke dei cervelli (logica in gmb_brains.c, runtime)
)
target_include_directories(gmb_pkg PUBLIC include)
target_link_libraries(gmb_pkg PRIVATE gmb_runtime)
set_target_properties(gmb_pkg PROPERTIES
    OUTPUT_NAME gmb_pkg
    C_VISIBILITY_PRESET default)

# FONTS (TrueType/OpenType) come libreria CONDIVISA per P/Invoke (IL/PCodeVM): stesse
# sorgenti della static (gmb_fonts.c + l'unico TU di stb_truetype), nessuna duplicazione
# dell'algoritmo nei backend. Espone gmb_fonts_tt_* (gmb_fonts.h).
add_library(gmb_fonts SHARED
    src/gmb_fonts.c
    src/stb_truetype_impl.c
)
target_include_directories(gmb_fonts PUBLIC include)
target_link_libraries(gmb_fonts PRIVATE gmb_runtime)
set_target_properties(gmb_fonts PROPERTIES
    OUTPUT_NAME gmb_fonts
    C_VISIBILITY_PRESET default)
# Stessa ricetta di gmb_grep: la static gmb_runtime trascina oggetti UI/TUI con simboli
# forniti dall'host (form/widget/window manager). Le funzioni FONTS non li usano: vengono
# risolti a runtime, non imposti a link-time.
if(APPLE)
    target_link_options(gmb_fonts PRIVATE -Wl,-undefined,dynamic_lookup)
else()
    target_link_options(gmb_fonts PRIVATE -Wl,--allow-shlib-undefined)
endif()

# GREP engine come libreria CONDIVISA per P/Invoke (REPL C#). Stessa sorgente
# (gmb_grep.c + gmb_matcher.c) della static; linka gmb_runtime per le dipendenze.
add_library(gmb_grep SHARED
    src/gmb_grep.c
    src/gmb_matcher.c
)
target_include_directories(gmb_grep PUBLIC include)
target_link_libraries(gmb_grep PRIVATE gmb_runtime)
set_target_properties(gmb_grep PROPERTIES
    OUTPUT_NAME gmb_grep
    C_VISIBILITY_PRESET default)
# Il grep usa i simboli gmb_doc_pdf_* (progetto gmb_doc_c, caricato dai consumer come VM/C e
# REPL): sono dichiarati weak_import → risolti a runtime, non imposti a link-time.
if(APPLE)
    target_link_options(gmb_grep PRIVATE -Wl,-undefined,dynamic_lookup)
else()
    target_link_options(gmb_grep PRIVATE -Wl,--allow-shlib-undefined)
endif()

# Provider `clm` (JEV/SystemOne) come libreria CONDIVISA per P/Invoke (IL/PCode): stessa sorgente
# del runtime (gmb_decision_clm.c + gmb_ai_decide.c); esporta gmb_ai_decide_clm_run_json.
add_library(gmbclm SHARED
    src/gmb_decision_clm.c
    src/gmb_ai_decide.c
)
target_include_directories(gmbclm PUBLIC include)
target_link_libraries(gmbclm PRIVATE gmb_runtime)
set_target_properties(gmbclm PROPERTIES
    OUTPUT_NAME gmbclm
    C_VISIBILITY_PRESET default)
if(APPLE)
    target_link_options(gmbclm PRIVATE -Wl,-undefined,dynamic_lookup)
else()
    target_link_options(gmbclm PRIVATE -Wl,--allow-shlib-undefined)
endif()

# ── MATRIX FLAT: kernel matriciali per i backend MANAGED (P/Invoke C#→C) ──────────────────────
# IL/PCodeVM implementavano SINM/TANM/ORTH con MathNet, mentre VM/C e C99Native usano i kernel
# del runtime C: due implementazioni indipendenti → differenze di pochi ulp visibili quando un
# sample stampa 15 cifre (parity4 testo-esatto). Questa lib espone `gmb_matrix_flat_op` con
# buffer piatti: il managed chiama la STESSA funzione delle gambe C (sorgente unica) e ricade
# sul managed se la lib non è disponibile.
add_library(gmb_matrix_flat SHARED
    src/gmb_matrix_flat.c
)
target_include_directories(gmb_matrix_flat PUBLIC include)
target_link_libraries(gmb_matrix_flat PRIVATE gmb_runtime)
set_target_properties(gmb_matrix_flat PROPERTIES
    OUTPUT_NAME gmb_matrix_flat
    C_VISIBILITY_PRESET default
    LIBRARY_OUTPUT_DIRECTORY "${GMB_LIBS_OUT}")
# Stessa ricetta di gmb_fonts/gmb_grep: la static gmb_runtime trascina oggetti UI/TUI con
# simboli forniti dall'host; i kernel matriciali non li usano → risolti a runtime.
if(APPLE)
    target_link_options(gmb_matrix_flat PRIVATE -Wl,-undefined,dynamic_lookup)
else()
    target_link_options(gmb_matrix_flat PRIVATE -Wl,--allow-shlib-undefined)
endif()

# ── TIMESERIES FLAT: funzioni del runtime per i backend MANAGED (P/Invoke C#→C) ──────────────
# Le gambe managed calcolavano MOVINGAVERAGE/EMA/DIFFERENCE/RETURNS/VOLATILITY/AUTOCORRELATION
# in C# (CommonLib/Numerics/TimeSeries.cs), mentre VM/C e C99Native usano gmb_timeseries.c: due
# implementazioni indipendenti. Questa lib espone le STESSE funzioni (inoltro puro, nessuna
# logica) così il managed chiama la sorgente unica.
add_library(gmb_ts_flat SHARED
    src/gmb_ts_flat.c
)
target_include_directories(gmb_ts_flat PUBLIC include)
target_link_libraries(gmb_ts_flat PRIVATE gmb_runtime)
set_target_properties(gmb_ts_flat PROPERTIES
    OUTPUT_NAME gmb_ts_flat
    C_VISIBILITY_PRESET default
    LIBRARY_OUTPUT_DIRECTORY "${GMB_LIBS_OUT}")
if(APPLE)
    target_link_options(gmb_ts_flat PRIVATE -Wl,-undefined,dynamic_lookup)
else()
    target_link_options(gmb_ts_flat PRIVATE -Wl,--allow-shlib-undefined)
endif()

# ── SPECIAL FLAT: funzioni speciali del runtime per i backend MANAGED (P/Invoke C#→C) ────────
# `CommonLib/Numerics/Special.cs` implementava in C# (MathNet + serie) le stesse funzioni che
# `gmb_math.c` implementa per VM/C e C99Native. Questa lib espone le STESSE funzioni (inoltro
# puro, nessuna logica) così il managed chiama la sorgente unica.
add_library(gmb_special_flat SHARED
    src/gmb_special_flat.c
)
target_include_directories(gmb_special_flat PUBLIC include)
target_link_libraries(gmb_special_flat PRIVATE gmb_runtime)
set_target_properties(gmb_special_flat PROPERTIES
    OUTPUT_NAME gmb_special_flat
    C_VISIBILITY_PRESET default
    LIBRARY_OUTPUT_DIRECTORY "${GMB_LIBS_OUT}")
if(APPLE)
    target_link_options(gmb_special_flat PRIVATE -Wl,-undefined,dynamic_lookup)
else()
    target_link_options(gmb_special_flat PRIVATE -Wl,--allow-shlib-undefined)
endif()

# ── STATS FLAT: test di ipotesi del runtime per i backend MANAGED (P/Invoke C#→C) ─────────────
# `CommonLib/Numerics/HypothesisTests.cs` calcolava in C# (MathNet) gli stessi test che
# `gmb_stats.c` implementa per VM/C e C99Native. I kernel parlano `gmb_val_t`: questa lib fa solo
# il marshalling lista↔buffer e l'estrazione delle chiavi del dict, così la formula resta una.
add_library(gmb_stats_flat SHARED
    src/gmb_stats_flat.c
)
target_include_directories(gmb_stats_flat PUBLIC include)
target_link_libraries(gmb_stats_flat PRIVATE gmb_runtime)
set_target_properties(gmb_stats_flat PROPERTIES
    OUTPUT_NAME gmb_stats_flat
    C_VISIBILITY_PRESET default
    LIBRARY_OUTPUT_DIRECTORY "${GMB_LIBS_OUT}")
if(APPLE)
    target_link_options(gmb_stats_flat PRIVATE -Wl,-undefined,dynamic_lookup)
else()
    target_link_options(gmb_stats_flat PRIVATE -Wl,--allow-shlib-undefined)
endif()

# ── INTERP FLAT: interpolazioni del runtime per i backend MANAGED (P/Invoke C#→C) ─────────────
# `CommonLib/Numerics/Interpolation.cs` calcolava in C# (MathNet + sistema not-a-knot) le stesse
# interpolazioni che `gmb_math.c` implementa per VM/C e C99Native. Qui il managed chiama gli
# stessi kernel (inoltro puro): una sola sorgente numerica.
add_library(gmb_interp_flat SHARED
    src/gmb_interp_flat.c
)
target_include_directories(gmb_interp_flat PUBLIC include)
target_link_libraries(gmb_interp_flat PRIVATE gmb_runtime)
set_target_properties(gmb_interp_flat PROPERTIES
    OUTPUT_NAME gmb_interp_flat
    C_VISIBILITY_PRESET default
    LIBRARY_OUTPUT_DIRECTORY "${GMB_LIBS_OUT}")
if(APPLE)
    target_link_options(gmb_interp_flat PRIVATE -Wl,-undefined,dynamic_lookup)
else()
    target_link_options(gmb_interp_flat PRIVATE -Wl,--allow-shlib-undefined)
endif()

# ── ANALYSIS FLAT: analisi/regressione per i backend MANAGED (P/Invoke C#→C) ──────────────────
# `CommonLib/Numerics/Advanced.cs` calcolava in C# le stesse grandezze dei kernel
# (`gmb_analysis_linear_regression`, `gmb_yule_walker`, `gmb_ma_coefficients`, …).
add_library(gmb_analysis_flat SHARED
    src/gmb_analysis_flat.c
)
target_include_directories(gmb_analysis_flat PUBLIC include)
target_link_libraries(gmb_analysis_flat PRIVATE gmb_runtime)
set_target_properties(gmb_analysis_flat PROPERTIES
    OUTPUT_NAME gmb_analysis_flat
    C_VISIBILITY_PRESET default
    LIBRARY_OUTPUT_DIRECTORY "${GMB_LIBS_OUT}")
if(APPLE)
    target_link_options(gmb_analysis_flat PRIVATE -Wl,-undefined,dynamic_lookup)
else()
    target_link_options(gmb_analysis_flat PRIVATE -Wl,--allow-shlib-undefined)
endif()

# ── FILTER FLAT: filtri IIR del runtime per i backend MANAGED (P/Invoke C#→C) ─────────────────
# `CommonLib/Numerics/SignalFilters.cs` implementava in C# design e applicazione degli stessi
# filtri che `gmb_filters.c` implementa per VM/C e C99Native (handle della tabella del runtime).
add_library(gmb_filter_flat SHARED
    src/gmb_filter_flat.c
)
target_include_directories(gmb_filter_flat PUBLIC include)
target_link_libraries(gmb_filter_flat PRIVATE gmb_runtime)
set_target_properties(gmb_filter_flat PROPERTIES
    OUTPUT_NAME gmb_filter_flat
    C_VISIBILITY_PRESET default
    LIBRARY_OUTPUT_DIRECTORY "${GMB_LIBS_OUT}")
if(APPLE)
    target_link_options(gmb_filter_flat PRIVATE -Wl,-undefined,dynamic_lookup)
else()
    target_link_options(gmb_filter_flat PRIVATE -Wl,--allow-shlib-undefined)
endif()

# ── DIST FLAT: distribuzioni di probabilità per i backend MANAGED (P/Invoke C#→C) ────────────
# `CommonLib/Numerics/Stats.cs` calcolava pdf/cdf/pmf in C# (MathNet) mentre VM/C e C99Native
# usano `gmb_dist_*` di `gmb_math.c`. Questa lib espone gli stessi kernel (inoltro puro).
add_library(gmb_dist_flat SHARED
    src/gmb_dist_flat.c
)
target_include_directories(gmb_dist_flat PUBLIC include)
target_link_libraries(gmb_dist_flat PRIVATE gmb_runtime)
set_target_properties(gmb_dist_flat PROPERTIES
    OUTPUT_NAME gmb_dist_flat
    C_VISIBILITY_PRESET default
    LIBRARY_OUTPUT_DIRECTORY "${GMB_LIBS_OUT}")
if(APPLE)
    target_link_options(gmb_dist_flat PRIVATE -Wl,-undefined,dynamic_lookup)
else()
    target_link_options(gmb_dist_flat PRIVATE -Wl,--allow-shlib-undefined)
endif()

# ── NETWORK FLAT: client HTTP del runtime C per i backend MANAGED (P/Invoke C#→C) ───────────
# `CommonLib/Http/HttpClientHelper.cs` usava System.Net.Http mentre VM/C e C99Native usano
# gmb_net_http_request (stesse HttpOptions/cookie/TLS/redirect). Questa lib espone l'ABI
# piatta; una sola sorgente condivisa.
add_library(gmb_network_flat SHARED
    src/gmb_network_flat.c
)
target_include_directories(gmb_network_flat PUBLIC include)
target_link_libraries(gmb_network_flat PRIVATE gmb_runtime gmb_runtime_deps)
set_target_properties(gmb_network_flat PROPERTIES
    OUTPUT_NAME gmb_network_flat
    C_VISIBILITY_PRESET default
    LIBRARY_OUTPUT_DIRECTORY "${GMB_LIBS_OUT}")
if(APPLE)
    target_link_options(gmb_network_flat PRIVATE -Wl,-undefined,dynamic_lookup)
else()
    target_link_options(gmb_network_flat PRIVATE -Wl,--allow-shlib-undefined)
endif()

# ── COLLECTIONS FLAT: collezioni CommonLib non generiche (HLL/Trie/SparseSet) ─────────────────
# `CommonLib/Collections/HyperLogLog.cs`, `Trie.cs`, `SparseSet.cs` erano specchi managed dei
# kernel del runtime C (`gmb_hll_*`, `gmb_coll_trie_*`, `gmb_sparseset_*`). Questa lib espone
# l'ABI piatta per il P/Invoke C#→C: una sola sorgente condivisa con VM/C e C99Native (§0bis).
add_library(gmb_collections_flat SHARED
    src/gmb_collections_flat.c
)
target_include_directories(gmb_collections_flat PUBLIC include)
target_link_libraries(gmb_collections_flat PRIVATE gmb_runtime)
set_target_properties(gmb_collections_flat PROPERTIES
    OUTPUT_NAME gmb_collections_flat
    C_VISIBILITY_PRESET default
    LIBRARY_OUTPUT_DIRECTORY "${GMB_LIBS_OUT}")
if(APPLE)
    target_link_options(gmb_collections_flat PRIVATE -Wl,-undefined,dynamic_lookup)
else()
    target_link_options(gmb_collections_flat PRIVATE -Wl,--allow-shlib-undefined)
endif()

# ── 3D WORLD: facciata `gmb_world_*` per i backend MANAGED (P/Invoke C#→C) ────────────────────
# Il mondo 3D vive SOLO nel runtime C (gmb_3d_*, §0bis): IL/PCodeVM/VM-C non ne hanno una
# copia e non devono averla. Questa lib espone la facciata di gmb_3d_cmd.c agli host C# (dotnet)
# che non linkano l'archivio statico; il file è lo STESSO delle gambe C — nessuna seconda
# implementazione, nessun doppio stato.
add_library(gmb_3d SHARED
    src/gmb_3d_cmd.c
    src/gmb_3d_world_cmd.c   # P11.4: facciata WORLD estratta da gmb_3d_cmd.c (gate dimensioni)
    src/gmb_3d_scene.c
    src/gmb_3d_scene_actor.c
    src/gmb_3d_scene_buf.c
    src/gmb_3d_scene_tex.c
    src/gmb_3d_line.c      # P8/M-LINE: segmenti di SCENE LINE (wireframe vero)
    src/gmb_3d_hw.c       # PH: renderer hardware OpenGL offscreen (dlopen/dlsym, nessun link nuovo)
    src/gmb_3d_scene_obj.c   # SCENE v2: verbi per-thing, forme a oggetto esplicito, letture OBJ*
    src/gmb_3d_ray.c
    src/gmb_3d_stats.c
    src/gmb_3d_key.c
    src/gmb_3d_lod.c
    src/gmb_3d_inst.c
    src/gmb_3d_skin.c
    src/gmb_3d_audio.c
    # Sonda di identità dell'immagine del runtime (host ↔ dylib): usata
    # dall'oracolo per accorgersi di una SECONDA copia di gmb_c99gpm.c.
    src/gmb_3d_rt.c
    # 2026-11-29 — ISTANZA UNICA del motore 3D: la dylib compila TUTTE le sorgenti 3D
    # (prima frame/io/sector/move/time/pick venivano dall'archivio statico di gmb_runtime,
    # che ora non le contiene più). Comandi e FFI devono condividere lo stesso stato.
    src/gmb_3d_frame.c
    src/gmb_3d_light.c
    src/gmb_3d_shadow.c    # M-SHADOWS: mappa d'ombra della direzionale (64×64, PCF 2×2)
    src/gmb_3d_fx.c        # M-FX: post-effect sul frame (vignette, FXAA-lite)
    src/gmb_3d_particle.c  # M-PARTICLE: particelle billboard della scena (64 slot)
    src/gmb_3d_raster.c
    src/gmb_3d_io.c
    src/gmb_3d_mesh_io.c   # SCENE LOAD: carrier OBJ / gmbscene kind:mesh / GLB (P8)
    src/gmb_3d_sector.c
    src/gmb_3d_move.c
    src/gmb_3d_time.c
    src/gmb_3d_pick.c
    # P10: terreno georeferenziato. La QUOTA e le conversioni geodetiche sono le
    # sorgenti di gmbgeo (stessa implementazione di GEO.TERRAIN*, §0bis): la dylib
    # le compila dentro invece di linkare libgmbgeo — le funzioni sono pure, senza
    # stato, quindi non nasce una seconda istanza di niente.
    src/gmb_3d_terrain.c
    # P10.3: selezione SSE, residenza e isteresi. Estratta dal dispatcher del
    # terreno per stare sotto le 1200 righe di §0quater: stesso stato (`g_terrain`,
    # in gmb_3d_terrain_internal.h), nessuna copia.
    src/gmb_3d_terrain_select.c
    # P10.4: il blocco di COSTRUZIONE (griglia, normali, skirts, tile costruito o
    # ricopiato, riscrittura in place, ricostruzione della coda). Stesso stato
    # `g_terrain` e stesso snapshot del terreno: nessuna copia.
    src/gmb_3d_terrain_build.c
    # P10.4: lo spazio MESH del terreno (morph `dz`/passo, anello delle skirts):
    # formule pure, nessuna geografia, nessuno stato — una copia sola.
    src/gmb_3d_terrain_mesh.c
    # P11.4 — ombra del rilievo: raggi sul campo lungo la luce, un byte per nodo.
    src/gmb_3d_terrain_shade.c
    # P11.5 — acqua: piano in coda, colore per profondità, onda deterministica.
    src/gmb_3d_terrain_water.c
    # P10.5/P10.6: lettori MBTiles/TMS/XYZ e cache su disco (blob, CRC, negativa,
    # LRU): dominio con stato proprio, separato dal dispatcher del terreno.
    src/gmb_3d_terrain_src.c
    # P10.7: lettura dei tile via HTTP. Si compila SOLO il trasporto di
    # `gmb_fetch` (gmb_fetch_curl.c, autocontenuto): il motore di download
    # (resume/lock/sha) resta del runtime, la dylib prende il confine di rete.
    src/gmb_fetch_curl.c
    "${GMB_GEO_SUITE}/src/gmbgeo_ellipsoid.c"
    "${GMB_GEO_SUITE}/src/gmbgeo_terrain.c"
    # P10 resti: extent dei tile e profili della piramide (`PROFILE`) sono gli
    # stessi di GEO.TILE*: la formula dell'extent non si duplica nella dylib.
    "${GMB_GEO_SUITE}/src/gmbgeo_tile.c"
    # gmb_3d_io.o (dentro gmb_runtime) usa gm_tex_* e il raster della suite: le stesse
    # sorgenti che compila l'oracolo, così la dylib non resta con simboli irrisolti e
    # un dlopen dal C# non muore al primo WORLD LOAD.
    "${GMB_GFX_SUITE}/src/gm_gfx_raster.c"
    "${GMB_GFX_SUITE}/src/gm_gfx_sector.c"
)
target_include_directories(gmb_3d PUBLIC include
    PRIVATE "${GMB_GFX_SUITE}/include" "${GMB_GFX_SUITE}/../math/include" "${GMB_GFX_SUITE}/../compute/include"
            "${GMB_GEO_SUITE}/include")
# NIENTE archivio statico qui: `gmb_3d` compila già tutte le sorgenti 3D, quindi linkare
# `gmb_runtime` trascinava dentro la dylib una SECONDA copia di gmb_c99gpm.c (e di gmb_io,
# rendering, ecc.). Lo stato GPM (`gmb_cur`, `g_parks`) viveva due volte: l'host vedeva
# `active=1, cur=<task>`, la dylib `active=0, cur=NULL`, e claim/park dell'oracolo
# fallivano (E_BUSY al secondo task, claim vivo dopo END del non-proprietario, park 0 su
# WORLD LOAD). I simboli del runtime che la dylib usa arrivano dall'host via
# `-undefined dynamic_lookup` (Mach-O) / `--allow-shlib-undefined` (ELF): per questo
# l'INTERFACE di gmb_runtime esporta i simboli dell'eseguibile.
set_target_properties(gmb_3d PROPERTIES
    OUTPUT_NAME gmb_3d
    C_VISIBILITY_PRESET default
    LIBRARY_OUTPUT_DIRECTORY "${GMB_LIBS_OUT}")
# La dylib 3D non porta con sé il runtime: i simboli `gmb_*` che usa sono forniti
# dall'eseguibile host e risolti a load-time. Su Mach-O servono `-undefined dynamic_lookup`
# qui e `-export_dynamic` sull'host (INTERFACE di gmb_runtime).
if(APPLE)
    target_link_options(gmb_3d PRIVATE -Wl,-undefined,dynamic_lookup)
else()
    target_link_options(gmb_3d PRIVATE -Wl,--allow-shlib-undefined)
endif()

# COMPRESSION come libreria CONDIVISA per P/Invoke (REPL/backends C#): esporta
# gmb_compress_b64/decompress_b64/free (zstd/lz4/xz + zlib/bz2/brotli).
add_library(gmb_compress SHARED
    src/gmb_compress.c
)
target_include_directories(gmb_compress PUBLIC include)
target_link_libraries(gmb_compress PRIVATE gmb_runtime)
set_target_properties(gmb_compress PROPERTIES
    OUTPUT_NAME gmb_compress
    C_VISIBILITY_PRESET default)

# CLOCK come libreria CONDIVISA per P/Invoke (gambe gestite IL/PCodeVM): esporta la
# facciata gmb_clock_frame_* (include/gmb_clock.h). Compila LO STESSO sorgente del runtime
# statico — nessuna logica duplicata — e non dipende da altro: l'orologio e' un accumulatore
# di tempo, non un servizio del runtime.
add_library(gmb_clock SHARED
    src/gmb_clock.c
)
target_include_directories(gmb_clock PUBLIC include)
set_target_properties(gmb_clock PROPERTIES
    OUTPUT_NAME gmb_clock
    C_VISIBILITY_PRESET default
    LIBRARY_OUTPUT_DIRECTORY "${GMB_LIBS_OUT}")
# Tray (icona barra SO): libreria CONDIVISA unica. Prima era compilata DENTRO gmb_runtime
# (statica) → la classe objc GmbTrayTarget finiva in OGNI lib che linkava gmb_runtime
# (gmb_gfx, gmb_pkg) + nel dylib caricato dal C# → "Class implemented in both" + copie
# ridondanti. Ora è UNA sola lib: la carica il C# (TrayUtils) e la linkano i backend C.
add_library(gmb_tray SHARED src/gmb_tray.c src/gmb_tray_icon.c)
target_include_directories(gmb_tray PUBLIC include)
if(APPLE)
    enable_language(OBJC)
    target_sources(gmb_tray PRIVATE src/gmb_tray_macos.m)
    target_compile_definitions(gmb_tray PRIVATE GMB_TRAY_COCOA)
    target_link_libraries(gmb_tray PUBLIC "-framework Cocoa")
endif()
if(WIN32)
    target_sources(gmb_tray PRIVATE src/gmb_tray_win.c)
    target_link_libraries(gmb_tray PUBLIC shell32)
endif()
set_target_properties(gmb_tray PROPERTIES
    OUTPUT_NAME gmb_tray
    LIBRARY_OUTPUT_DIRECTORY "${GMB_LIBS_OUT}")
if(APPLE)
    set_target_properties(gmb_tray PROPERTIES INSTALL_NAME_DIR "@rpath")
endif()
# gmb_runtime (statica) ha ancora riferimenti a gmb_tray_* (es. gmb_c99gpm.c): propagali.
target_link_libraries(gmb_runtime_deps INTERFACE gmb_tray)

target_link_libraries(gmb_runtime_deps INTERFACE)   # SPLIT 2026-11-02: nessuna dipendenza LLMEnv nel core (AI = dylib gmb_runtime_ai)   # codec GGML = plugin; tokenizer/plugin/model_desc/model_io/ASR = progetti autonomi
# F2 multimodale (2026-09-11): gmb_docfields.c usa gmb_doc_extract (header gmb_doc_c).
target_include_directories(gmb_runtime_deps INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/../gmb_doc_c/include)
target_link_libraries(gmb_runtime_deps INTERFACE ${CMAKE_DL_LIBS})
# TUI: funzioni math (ClipperNumbers: ceil/pow/sqrt/exp/log/...).
target_link_libraries(gmb_runtime_deps INTERFACE m)
# gmb_moe_compress.c (via gmb_model_io -> convert): Apple libcompression (LZ4/LZFSE).
if(APPLE)
    target_link_libraries(gmb_runtime_deps INTERFACE compression)
endif()
# libcurl per HTTP client (se disponibile nel sistema)
find_library(GMB_CURL_LIB curl)
if(GMB_CURL_LIB)
    target_link_libraries(gmb_runtime_deps INTERFACE ${GMB_CURL_LIB})
    # P10.7: la dylib 3D legge i tile via HTTP con il trasporto di `gmb_fetch`,
    # quindi porta il trasporto e la sua libcurl (senza curl: `SOURCE` HTTP
    # risponde con un errore esplicito, non con un tile vuoto).
    if(TARGET gmb_3d)
        target_link_libraries(gmb_3d PRIVATE ${GMB_CURL_LIB})
    endif()
endif()
# Crypto/compress (ex gmb_commonlib_c): CommonCrypto (macOS), OpenSSL, zlib, bz2, brotli.
if(APPLE)
    find_library(GMB_COMMONCRYPTO_LIB CommonCrypto)
    if(GMB_COMMONCRYPTO_LIB)
        target_link_libraries(gmb_runtime_deps INTERFACE ${GMB_COMMONCRYPTO_LIB})
    endif()
endif()
# Directory delle librerie ESTERNE per RID. Le librerie non stanno più in Resources/libs
# (era un symlink alla cache: il build ci scriveva dentro rimettendo copie vecchie). Ordine:
#   1. CACHE ON-DEMAND ~/.gmbasic/libs/<rid>  (fonte canonica: bundle pubblicati, sha verificati)
#   2. build/libs/<rid>                   (artefatti nostri appena compilati / senza cache)
set(_rid "${GMB_RID}")   # vedi native/cmake/GmbRid.cmake (una sola derivazione)
if(EXISTS "$ENV{HOME}/.gmbasic/libs/${_rid}")
    set(GMB_RID_RES "$ENV{HOME}/.gmbasic/libs/${_rid}")
elseif(EXISTS "${GMB_LIBS_OUT}")
    set(GMB_RID_RES "${GMB_LIBS_OUT}")
else()
    set(GMB_RID_RES "${GMB_LIBS_OUT}")   # né cache né build: si compila, il link lo dirà
endif()
message(STATUS "gmb_runtime_c: librerie esterne da ${GMB_RID_RES}")
# ── Terze parti: SOLO dalla cache (o dagli artefatti di build) ────────────────────────────────
# NIENTE fallback su directory del builder: un `find_library` che ripiega fuori dalla cache
# produce binari con un path ASSOLUTO cucito dentro, che su un'altra macchina non carica — e
# maschera una libreria mancante dal bundle. Se manca qualcosa ci si ferma e si dice come
# rimediare (`gmb install`).
set(GMB_DEPS_HINT "esegui `gmb install --runtime-only` (librerie) e `gmb install --dev` (header)")

function(gmb_need_lib _var)
    find_library(${_var} NAMES ${ARGN} PATHS "${GMB_RID_RES}" NO_DEFAULT_PATH)
    if(NOT ${_var})
        message(FATAL_ERROR "${_var} non trovata in ${GMB_RID_RES}: ${GMB_DEPS_HINT}")
    endif()
    set(${_var} "${${_var}}" PARENT_SCOPE)
endfunction()

# Header delle terze parti: il gruppo `dev` li deposita in `<cache>/<rid>/include/`.
if(EXISTS "${GMB_RID_RES}/include")
    target_include_directories(gmb_runtime_deps INTERFACE "${GMB_RID_RES}/include")
endif()

gmb_need_lib(GMB_CRYPTO_LIB crypto libcrypto.3.dylib libcrypto)
target_link_libraries(gmb_runtime_deps INTERFACE ${GMB_CRYPTO_LIB})
# NIENTE `-rpath,<directory della libcrypto>` qui. Quella directory è `~/.gmbasic/libs/<rid>`
# (o `build/libs/<rid>`): un path ASSOLUTO per-utente che questo INTERFACE propagava a OGNI
# consumer (gmb_vm_host, gmbrepl, gmbnotebook, driver C99) — ed era l'ultima voce assoluta nei
# tre eseguibili della release, che così non caricavano su un'altra macchina. La libcrypto ha
# install_name `@rpath/libcrypto.3.dylib` e i consumer la risolvono con l'rpath RILOCABILE di
# `gmb_exe_relocatable()` (`@loader_path/libs/<rid>`: symlink alla cache in sviluppo, dylib
# vere nel bundle). Gli eseguibili di solo sviluppo continuano a trovarla perché CMake aggiunge
# da sé la directory della libreria linkata all'rpath del build tree.
target_compile_definitions(gmb_runtime_deps INTERFACE HAVE_OPENSSL=1)

gmb_need_lib(GMB_SSL_LIB ssl libssl.3.dylib libssl)
target_link_libraries(gmb_runtime_deps INTERFACE ${GMB_SSL_LIB})

# zlib e bz2 sono librerie di SISTEMA su macOS/Linux: si legano dal sistema.
find_library(GMB_ZLIB_LIB z)
if(GMB_ZLIB_LIB)
    target_link_libraries(gmb_runtime_deps INTERFACE ${GMB_ZLIB_LIB})
endif()
find_library(GMB_BZ2_LIB bz2)
if(GMB_BZ2_LIB)
    target_link_libraries(gmb_runtime_deps INTERFACE ${GMB_BZ2_LIB})
endif()

# zstd (Parquet ZSTD)
gmb_need_lib(GMB_ZSTD_LIB zstd)
target_link_libraries(gmb_runtime_deps INTERFACE ${GMB_ZSTD_LIB})
target_compile_definitions(gmb_runtime_deps INTERFACE GMB_PARQUET_HAVE_ZSTD GMB_HAVE_ZSTD=1)

# brotli, lzma, lz4: algoritmi di compressione
gmb_need_lib(GMB_BROTLIENC_LIB brotlienc libbrotlienc.1.dylib)
gmb_need_lib(GMB_BROTLIDEC_LIB brotlidec libbrotlidec.1.dylib)
target_link_libraries(gmb_runtime_deps INTERFACE ${GMB_BROTLIENC_LIB} ${GMB_BROTLIDEC_LIB})
target_compile_definitions(gmb_runtime_deps INTERFACE GMB_HAVE_BROTLI=1)

gmb_need_lib(GMB_LZMA_LIB lzma)
target_link_libraries(gmb_runtime_deps INTERFACE ${GMB_LZMA_LIB})
target_compile_definitions(gmb_runtime_deps INTERFACE GMB_HAVE_LZMA=1)

gmb_need_lib(GMB_LZ4_LIB lz4)
target_link_libraries(gmb_runtime_deps INTERFACE ${GMB_LZ4_LIB})
target_compile_definitions(gmb_runtime_deps INTERFACE GMB_HAVE_LZ4=1)

if(GMB_BZ2_LIB)
    target_compile_definitions(gmb_runtime_deps INTERFACE GMB_HAVE_BZ2=1)
endif()

# PCRE2 (regex) — richiesta anche da C# (RegexWrapper.cs)
gmb_need_lib(GMB_PCRE2_LIB pcre2-8 pcre2-8.0)
target_link_libraries(gmb_runtime_deps INTERFACE ${GMB_PCRE2_LIB})
message(STATUS "gmb_runtime_c: PCRE2 da ${GMB_RID_RES}")

# Audio SDL_mixer — CARICATA A RUNTIME (dlopen), NON LINKATA: linkarla faceva ereditare a ogni
# dylib la catena del mixer (FLAC/ogg/opus/vorbis/sndfile/fluidsynth… ~18 lib e ~15 MB).
target_link_libraries(gmb_runtime_deps INTERFACE ${CMAKE_DL_LIBS})
target_compile_definitions(gmb_runtime_deps INTERFACE GMB_GFX_SDL_MIXER=1)

# SDL2_ttf (opzionale): se manca, TTF_Init diventa no-op.
find_library(GMB_SDL2_TTF_LIB SDL2_ttf PATHS "${GMB_RID_RES}" NO_DEFAULT_PATH)
if(GMB_SDL2_TTF_LIB)
    target_link_libraries(gmb_runtime_deps INTERFACE ${GMB_SDL2_TTF_LIB})
    message(STATUS "gmb_runtime_c: SDL2_ttf trovata -> FontAtlas/TTF console attivo")
else()
    message(STATUS "gmb_runtime_c: SDL2_ttf assente -> TTF_Init no-op (gmb install --runtime-only)")
endif()

# SQLite: libreria di SISTEMA (macOS la include; Linux la fornisce il pacchetto libsqlite3).
# L'header viene dal SDK/dal sistema.
find_package(SQLite3)
if(SQLite3_FOUND)
    target_link_libraries(gmb_runtime_deps INTERFACE SQLite::SQLite3)
    # P10.5: MBTiles è SQLite in sola lettura. La dylib 3D linka la libreria di
    # sistema (la stessa del runtime: nessun dlopen, nessuna copia del motore SQL).
    target_link_libraries(gmb_3d PRIVATE SQLite::SQLite3)
else()
    find_library(GMB_SQLITE3_LIB sqlite3)
    if(GMB_SQLITE3_LIB)
        target_link_libraries(gmb_runtime_deps INTERFACE ${GMB_SQLITE3_LIB})
        target_link_libraries(gmb_3d PRIVATE ${GMB_SQLITE3_LIB})
    endif()
endif()

# Presentazione SDL opzionale (gmb_gfx_present_sdl.c): gmb_graphics.c disegna in
# un framebuffer software ma non lo mostrava mai a una vera finestra — questo e'
# il pezzo mancante. Compilato SOLO se SDL2 e' disponibile: build headless (CI,
# server) restano prive della dipendenza, come documentato in gmb_graphics.h/.c.
find_package(SDL2 QUIET PATHS ${GMB_RID_RES} NO_DEFAULT_PATH)
if(NOT SDL2_FOUND)
    find_library(GMB_SDL2_LIB SDL2 PATHS ${GMB_RID_RES} NO_DEFAULT_PATH)
    # Header SOLO dalla cache (`<cache>/<rid>/include/SDL2/SDL.h`, gruppo `dev`).
    find_path(GMB_SDL2_INCLUDE_DIR SDL.h PATHS "${GMB_RID_RES}/include" PATH_SUFFIXES SDL2 NO_DEFAULT_PATH)
    # L'header si include come <SDL2/SDL.h>: se `find_path` ha restituito la cartella SDL2
    # stessa (`<cache>/<rid>/include/SDL2`) serve anche il GENITORE, altrimenti il compilatore
    # cerca .../SDL2/SDL2/SDL.h e fallisce ("'SDL2/SDL.h' file not found" — era il caso di
    # gmb_gfx_present_input_selfcheck, che non compilava da tempo).
    if(GMB_SDL2_INCLUDE_DIR)
        get_filename_component(_gmb_sdl2_parent "${GMB_SDL2_INCLUDE_DIR}" DIRECTORY)
        list(APPEND GMB_SDL2_INCLUDE_DIR "${_gmb_sdl2_parent}")
    endif()
    # Nessun fallback: se SDL2 non è in cache si compila headless (e lo dice).
    if(NOT GMB_SDL2_LIB)
        message(STATUS "gmb_runtime_c: SDL2 assente in cache -> build headless (gmb install --runtime-only)")
    endif()
endif()
if(SDL2_FOUND OR (GMB_SDL2_LIB AND GMB_SDL2_INCLUDE_DIR))
    message(STATUS "gmb_runtime_c: SDL2 trovata -> presentazione finestra grafica abilitata (GMB_GFX_SDL_PRESENT)")
    target_sources(gmb_runtime_ui_obj PRIVATE src/gmb_gfx_present_sdl.c)
    target_compile_definitions(gmb_runtime_deps INTERFACE GMB_GFX_SDL_PRESENT=1)
    if(SDL2_FOUND)
        if(TARGET SDL2::SDL2)
            target_link_libraries(gmb_runtime_deps INTERFACE SDL2::SDL2)
        else()
            target_include_directories(gmb_runtime_deps INTERFACE ${SDL2_INCLUDE_DIRS})
            target_link_libraries(gmb_runtime_deps INTERFACE ${SDL2_LIBRARIES})
        endif()
    else()
        target_include_directories(gmb_runtime_deps INTERFACE ${GMB_SDL2_INCLUDE_DIR})
        target_link_libraries(gmb_runtime_deps INTERFACE ${GMB_SDL2_LIB})
    endif()
else()
    message(STATUS "gmb_runtime_c: SDL2 non trovata -> VM/C resta headless (nessuna finestra grafica reale)")
endif()

# ── Vulkan opzionale (present accelerato): MoltenVK su macOS, loader altrove ──
if(APPLE)
    # MoltenVK e' una libreria ESTERNA: vive SOLO nella cache/BUILD del RID (`GMB_RID_RES`), mai un
    # fallback fuori dal bundle: nasconderebbe una libreria mancante e farebbe linkare copie diverse da
    # quelle del progetto. Se non c'e', la configurazione fallisce.
    # SOLO se Vulkan e' RICHIESTO: era un FATAL_ERROR incondizionato, quindi un RID il cui bundle
    # non contiene MoltenVK (es. osx-x64) non si configurava NEMMENO con Vulkan spento (default).
    if(GMB_PRESENT_VULKAN)
        find_library(GMB_MOLTENVK_LIB NAMES MoltenVK PATHS ${GMB_RID_RES} NO_DEFAULT_PATH)
        if(NOT GMB_MOLTENVK_LIB)
            message(FATAL_ERROR "gmb_runtime_c: libMoltenVK.dylib non trovata in ${GMB_RID_RES} — le librerie esterne vanno nella cache (nessun fallback esterno)")
        endif()
    endif()
    # header Vulkan: dal gruppo `dev` della cache
    find_path(GMB_VULKAN_INCLUDE_DIR vulkan/vulkan.h PATHS "${GMB_RID_RES}/include" NO_DEFAULT_PATH)
    if(GMB_MOLTENVK_LIB AND GMB_VULKAN_INCLUDE_DIR)
        set(GMB_GFX_VULKAN_FOUND TRUE)
    endif()
else()
    find_package(Vulkan QUIET)
    if(Vulkan_FOUND)
        set(GMB_GFX_VULKAN_FOUND TRUE)
    endif()
endif()

if(GMB_GFX_VULKAN_FOUND)
    set(GMB_SPIRV_HEADER "${CMAKE_CURRENT_BINARY_DIR}/gmb_gfx_spirv.h")
    add_custom_command(
        OUTPUT "${GMB_SPIRV_HEADER}"
        COMMAND "${CMAKE_COMMAND}" -DOUT="${GMB_SPIRV_HEADER}"
                -DIN1="${CMAKE_CURRENT_SOURCE_DIR}/shaders/prebuilt/sprite.vert.spv" -DNAME1=sprite_vert_spv
                -DIN2="${CMAKE_CURRENT_SOURCE_DIR}/shaders/prebuilt/sprite.frag.spv" -DNAME2=sprite_frag_spv
                -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/embed_spirv.cmake"
        DEPENDS
            "${CMAKE_CURRENT_SOURCE_DIR}/shaders/prebuilt/sprite.vert.spv"
            "${CMAKE_CURRENT_SOURCE_DIR}/shaders/prebuilt/sprite.frag.spv"
            "${CMAKE_CURRENT_SOURCE_DIR}/cmake/embed_spirv.cmake"
        COMMENT "Embed SPIR-V shaders (gmb_gfx_spirv.h)")
endif()

# ── Dylib grafica (motore UNICO C) — P/Invoke dal mondo gestito (C#→C; mai C→C#) ──
# Compila DIRETTAMENTE le sorgenti gfx/SDL nella dylib (come gmb_ai_llm): così ogni
# simbolo gmb_gfx_*/gmb_sdl_* è incluso ed esportato per il bridge C#.
add_library(gmb_gfx SHARED
    src/gmb_graphics.c
    src/gmb_graphics_primitive.c
    src/gmb_graphics_text.c
    src/gmb_gfx_cellfont.c
    src/gmb_graphics_textscreen.c
    src/gmb_graphics_design.c
    src/gmb_graphics_image.c
    src/gmb_graphics_sprite.c
    src/gmb_graphics_sprite_group.c
    src/gmb_graphics_sprite_motion.c
    src/gmb_graphics_texture.c
    src/gmb_graphics_tilemap.c
    src/gmb_graphics_chart.c
    src/gmb_graphics_screenshot.c
    src/gmb_graphics_palette.c
    src/gmb_graphics_layers.c
    # P7 blocco 7 — UI dichiarativa: IL/PCode la raggiungono via P/Invoke su gmb_gfx
    # (gmb_form_decl_live_*). Va elencata ESPLICITAMENTE: nessun altro oggetto la
    # referenzia, quindi la static non la trascinerebbe (gmb_form.c ci finisce perché
    # gmb_tui_* lo chiama).
    src/gmb_form_decl.c
    src/gmb_gfx_present_sdl.c
    src/gmb_sdl_manager.c
    src/gmb_sdl_context.c
    src/gmb_sdl_renderer.c
    src/gmb_sdl_console.c
    src/gmb_screen_config.c
    src/gmb_screens_extra.c
    src/gmb_audio.c
    src/gmb_synth.c
    src/gmb_audio_dev.c
    src/gmb_audio_mix.c
    src/gmb_joy.c)
# Moduli TUI aggiunti al dylib gmb_gfx: il managed (CGfx) li chiama (pixel E tui, stessa pipeline).
target_sources(gmb_gfx PRIVATE ${GMB_TUI_MODULES} src/gmb_tui.c src/gmb_tui_flex.c src/gmb_tui_repl.c src/gmb_ide.c src/gmb_ide_cmd.c src/gmb_ide_search.c src/gmb_ide_indent.c src/gmb_ide_file.c src/gmb_ide_syntax.c src/gmb_ide_events.c src/gmb_ide_complete.c src/gmb_ide_tasks.c)
# READ unificato esportato nel dylib per il P/Invoke dei backend gestiti (C#→C):
# senza questo il linker statico non estrae gmb_read_* e il P/Invoke fallisce silenziosamente.
target_sources(gmb_gfx PRIVATE src/gmb_read.c)

target_include_directories(gmb_gfx PRIVATE include src ${CMAKE_CURRENT_SOURCE_DIR}/../gmb_chart/include)
target_link_libraries(gmb_gfx PRIVATE gmb_runtime gmb_chart)
# La dylib compila gmb_audio.c direttamente: il define del mixer (PRIVATE su
# gmb_runtime) non si propaga, va ripetuto qui o il playback C è un no-op muto.
# Con il dlopen il define è SEMPRE attivo (non dipende dalla lib presente al configure).
target_compile_definitions(gmb_gfx PRIVATE GMB_GFX_SDL_MIXER=1 GMB_WITH_UI=1)
# Backend Vulkan (present): la dylib gmb_gfx E il runtime STATICO (C99Native/VM
# standalone) usano lo stesso present accelerato. Compila il backend + shader embedded.
# Present VULKAN (MoltenVK, 5,1 MB) è OPT-IN: il backend di default è SDL (gmb_gfx_present_sdl).
# Tenerlo spento toglie una dipendenza pesante da `libgmb_gfx` e da ogni processo che carica il
# motore grafico; per riattivarlo: cmake -DGMB_PRESENT_VULKAN=ON.
option(GMB_PRESENT_VULKAN "Backend present Vulkan/MoltenVK (opt-in: costa 5,1 MB di dipendenza)" OFF)
if(GMB_GFX_VULKAN_FOUND AND NOT GMB_PRESENT_VULKAN)
    message(STATUS "gmb_runtime_c: present Vulkan DISATTIVATO (default) -> si usa SDL (nessuna dipendenza MoltenVK)")
    set(GMB_GFX_VULKAN_FOUND FALSE)
endif()
if(GMB_GFX_VULKAN_FOUND)
    target_sources(gmb_runtime_ui_obj PRIVATE src/gmb_gfx_vulkan.c "${GMB_SPIRV_HEADER}")
    target_compile_definitions(gmb_runtime_deps INTERFACE GMB_GFX_VULKAN=1)
    target_include_directories(gmb_runtime_deps INTERFACE "${CMAKE_CURRENT_BINARY_DIR}")
    if(APPLE)
        target_include_directories(gmb_runtime_deps INTERFACE "${GMB_VULKAN_INCLUDE_DIR}")
        target_link_libraries(gmb_runtime_deps INTERFACE "${GMB_MOLTENVK_LIB}")
    else()
        target_link_libraries(gmb_runtime_deps INTERFACE Vulkan::Vulkan)
    endif()
    target_sources(gmb_gfx PRIVATE src/gmb_gfx_vulkan.c "${GMB_SPIRV_HEADER}")
    target_compile_definitions(gmb_gfx PRIVATE GMB_GFX_VULKAN=1)
    if(APPLE)
        target_include_directories(gmb_gfx PRIVATE "${GMB_VULKAN_INCLUDE_DIR}" "${CMAKE_CURRENT_BINARY_DIR}")
        target_link_libraries(gmb_gfx PRIVATE "${GMB_MOLTENVK_LIB}")
    else()
        target_include_directories(gmb_gfx PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
        target_link_libraries(gmb_gfx PRIVATE Vulkan::Vulkan)
    endif()
    message(STATUS "gmb_runtime_c: Vulkan trovato -> backend present Vulkan (gmb_gfx)")
    if(SDL2_FOUND OR (GMB_SDL2_LIB AND GMB_SDL2_INCLUDE_DIR))
        add_executable(gmb_gfx_vulkan_selfcheck tests/gmb_gfx_vulkan_selfcheck.c)
        target_link_libraries(gmb_gfx_vulkan_selfcheck PRIVATE gmb_gfx)
        target_include_directories(gmb_gfx_vulkan_selfcheck PRIVATE include)
        if(SDL2_FOUND)
            target_link_libraries(gmb_gfx_vulkan_selfcheck PRIVATE SDL2::SDL2)
        else()
            target_link_libraries(gmb_gfx_vulkan_selfcheck PRIVATE ${GMB_SDL2_LIB})
            target_include_directories(gmb_gfx_vulkan_selfcheck PRIVATE ${GMB_SDL2_INCLUDE_DIR})
        endif()
        target_compile_options(gmb_gfx_vulkan_selfcheck PRIVATE -O2)
        add_test(NAME gmb_gfx_vulkan_selfcheck COMMAND gmb_gfx_vulkan_selfcheck)
    endif()
else()
    message(STATUS "gmb_runtime_c: Vulkan non trovato -> solo backend SDL")
endif()
set_target_properties(gmb_gfx PROPERTIES
    PREFIX "lib" OUTPUT_NAME "gmb_gfx"
    POSITION_INDEPENDENT_CODE ON
    LIBRARY_OUTPUT_DIRECTORY "${GMB_LIBS_OUT}")

# ── libgmb_boot: PUNTO UNICO di ricerca/download/caricamento delle librerie ──────────────────
# Deve poter essere caricata SEMPRE (anche dal C# prima di ogni altra lib): dipendenze minime
# (libSystem + libcurl). Non include gfx/AI/SDL.
# gmb_paths.c porta il parser delle impostazioni (self-contained) e richiede l'anchor dell'ABI
# (gmb_abi.c, 347 righe): entrambi nel target per restare sullo stesso comportamento del runtime.
# gmb_first_use.c: PRIMO USO (librerie di tutti i gruppi + toolchain zig), esposto come
# `gmbadmin first-use`. Vive qui perché usa SOLO le API di questo target (indice, download,
# settings, cache) e perché gmbadmin lo linka già: nessuna dipendenza nuova.
add_library(gmb_boot SHARED src/gmb_boot.c src/gmb_libs_fetch.c src/gmb_paths.c src/gmb_paths_host_abi.c src/gmb_boot_abi_stub.c src/gmb_first_use.c)
target_include_directories(gmb_boot PRIVATE include src)
target_link_libraries(gmb_boot PRIVATE ${CMAKE_DL_LIBS})
if(GMB_CURL_LIB)
    target_link_libraries(gmb_boot PRIVATE ${GMB_CURL_LIB})
endif()
if(UNIX AND NOT APPLE)
    target_link_libraries(gmb_boot PRIVATE m)
endif()
set_target_properties(gmb_boot PROPERTIES
    PREFIX "lib" OUTPUT_NAME "gmb_boot"
    LIBRARY_OUTPUT_DIRECTORY "${GMB_LIBS_OUT}")

# CLI del downloader on-demand (`gmblibs <libs.txt> <file>...`): la usa il runner C99
# prima del link (il compilatore C scarica le librerie mancanti). Non va nella libreria: `main`.
add_executable(gmblibs tools/gmb_libs_fetch_cli.c)
target_link_libraries(gmblibs PRIVATE gmb_runtime)
target_include_directories(gmblibs PRIVATE include)
gmb_exe_relocatable(gmblibs)   # nessun path del builder nell'rpath (release: 0 voci assolute)

# Motore di download da riga di comando (`gmbfetch <url> <file>`): utile per provare la
# ripresa a mano su un asset grosso (Ctrl-C + rilancio) e per gli script di distribuzione.
add_executable(gmbfetch tools/gmb_fetch_cli.c)
target_link_libraries(gmbfetch PRIVATE gmb_runtime)
target_include_directories(gmbfetch PRIVATE include)
gmb_exe_relocatable(gmbfetch)

# Cervelli di un programma DISTRIBUITO: legge `<exe>.brains.txt` (+ lo snapshot di
# brains-manifest.json accanto all'eseguibile) e li installa in `<exe>/brains`, che la
# risoluzione consulta prima della cache. Così l'app parte senza rete.
add_executable(gmbbrains tools/gmb_brain_fetch_cli.c)
target_link_libraries(gmbbrains PRIVATE gmb_runtime)
target_include_directories(gmbbrains PRIVATE include)
gmb_exe_relocatable(gmbbrains)

# Fixture di mercato on demand (`gmbfixtures list|pull`): prima erano ~182 MB nel repo.
add_executable(gmbfixtures tools/gmb_fixtures_cli.c)
target_link_libraries(gmbfixtures PRIVATE gmb_runtime)
target_include_directories(gmbfixtures PRIVATE include)
gmb_exe_relocatable(gmbfixtures)

add_executable(gmb_rdd_db_selfcheck tests/rdd_db_selfcheck.c)
target_link_libraries(gmb_rdd_db_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_rdd_db_selfcheck PRIVATE include)

# Controlli TUI in headless, dentro una WINDOW, su SDLConsole (dummy) e StandardConsole:
# iniezione tasti/mouse, verifica dello stato e parità del buffer fra le due console.
add_executable(gmb_tui_controls_headless_check tests/gmb_tui_controls_headless_check.c)
target_link_libraries(gmb_tui_controls_headless_check PRIVATE gmb_runtime)
target_include_directories(gmb_tui_controls_headless_check PRIVATE include)
add_test(NAME gmb_tui_controls_headless_check COMMAND gmb_tui_controls_headless_check)

# Sweep di RENDERING dei controlli (headless, buffer a celle): caratteri ammessi e
# testo non invisibile (fg==bg) per ognuno dei 33 controlli del registry.
add_executable(gmb_tui_controls_render_check tests/gmb_tui_controls_render_check.c)
target_link_libraries(gmb_tui_controls_render_check PRIVATE gmb_runtime)
target_include_directories(gmb_tui_controls_render_check PRIVATE include)
add_test(NAME gmb_tui_controls_render_check COMMAND gmb_tui_controls_render_check)

# Contratto dell'API di disegno usata dai client C# (P/Invoke): ogni kind deve
# avere un render reale nel runtime C (nessun controllo fantasma, nessun fallback).
add_executable(gmb_tui_drawapi_check tests/gmb_tui_drawapi_check.c)
target_link_libraries(gmb_tui_drawapi_check PRIVATE gmb_runtime)
target_include_directories(gmb_tui_drawapi_check PRIVATE include)
add_test(NAME gmb_tui_drawapi_check COMMAND gmb_tui_drawapi_check)

add_executable(gmb_grep_selfcheck tests/gmb_grep_selfcheck.c)
target_link_libraries(gmb_grep_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_grep_selfcheck PRIVATE include)
if(APPLE)
    target_link_options(gmb_grep_selfcheck PRIVATE -Wl,-undefined,dynamic_lookup)
endif()
add_test(NAME gmb_grep_selfcheck COMMAND gmb_grep_selfcheck)

# Decision layer (JEV/SystemOne): contratto + Mock/Rules + 24 slot canonici (model-free).
add_executable(gmb_decision_selfcheck tests/decision_selfcheck.c)
target_link_libraries(gmb_decision_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_decision_selfcheck PRIVATE include)
add_test(NAME gmb_decision_selfcheck COMMAND gmb_decision_selfcheck)

# Testa di scoring condivisa (T3): formula z=(lp+bias)/(head_T*T_kind), confidence, artifact JSON.
add_executable(gmb_decision_head_selfcheck tests/decision_head_selfcheck.c)
target_link_libraries(gmb_decision_head_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_decision_head_selfcheck PRIVATE include)
add_test(NAME gmb_decision_head_selfcheck COMMAND gmb_decision_head_selfcheck)

# Provider `clm` (JEV/SystemOne): prosa, wire /v1/systemone, head di proiezione, punteggio.
add_executable(gmb_decision_clm_selfcheck tests/decision_clm_selfcheck.c)
target_link_libraries(gmb_decision_clm_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_decision_clm_selfcheck PRIVATE include)
add_test(NAME gmb_decision_clm_selfcheck COMMAND gmb_decision_clm_selfcheck)

# Registro opzioni: lettore `moe_swap_dir` (vuoto -> impostato -> svuotato, troncamento,
# argomenti non validi, indipendenza dall'ambiente). Model-free: nessun motore/modello.
add_executable(gmb_opt_moe_swap_selfcheck tests/gmb_opt_moe_swap_selfcheck.c)
target_link_libraries(gmb_opt_moe_swap_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_opt_moe_swap_selfcheck PRIVATE include)
add_test(NAME gmb_opt_moe_swap_selfcheck COMMAND gmb_opt_moe_swap_selfcheck)

# ── Second Brain (registry/manifest/toolchain) e pack firmato: selfcheck dedicati ──────────
# Isolati con gmb_paths_test_override (nessuna scrittura nella config dell'utente).
add_executable(gmb_brain_registry_selfcheck tests/brain_registry_selfcheck.c)
target_link_libraries(gmb_brain_registry_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_brain_registry_selfcheck PRIVATE include)
add_test(NAME gmb_brain_registry_selfcheck COMMAND gmb_brain_registry_selfcheck)

add_executable(gmb_brain_tools_selfcheck tests/brain_tools_selfcheck.c)
target_link_libraries(gmb_brain_tools_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_brain_tools_selfcheck PRIVATE include)
add_test(NAME gmb_brain_tools_selfcheck COMMAND gmb_brain_tools_selfcheck)

# gmb_pkg_pack/ed25519 vivono nella lib condivisa gmb_pkg: qui si compilano nel test
# (gmb_compress/gmb_zip_* sono già in gmb_runtime, non vanno duplicati).
add_executable(gmb_pkg_pack_signed_selfcheck tests/gmb_pkg_pack_signed_selfcheck.c
    src/gmb_pkg_pack.c src/gmb_pkg_glob.c src/gmb_pkg_ed25519.c)
target_link_libraries(gmb_pkg_pack_signed_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_pkg_pack_signed_selfcheck PRIVATE include)
add_test(NAME gmb_pkg_pack_signed_selfcheck COMMAND gmb_pkg_pack_signed_selfcheck)

add_executable(gmb_compress_selfcheck tests/gmb_compress_selfcheck.c)
target_link_libraries(gmb_compress_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_compress_selfcheck PRIVATE include)
add_test(NAME gmb_compress_selfcheck COMMAND gmb_compress_selfcheck)

# Motore di download (streaming/resume/lock/sha): provato OFFLINE con un trasporto finto.
# Nessuna rete: quello che con la rete sarebbe casuale (ripresa, Range ignorato, lock, sha)
# qui è deterministico.
add_executable(gmb_fetch_selfcheck tests/gmb_fetch_selfcheck.c)
target_link_libraries(gmb_fetch_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_fetch_selfcheck PRIVATE include)
add_test(NAME gmb_fetch_selfcheck COMMAND gmb_fetch_selfcheck)

# END-TO-END del trasporto libcurl VERO, contro un server HTTP LOCALE (Range, Range ignorato,
# Bearer, 404). Nessuna rete esterna: si prova il pezzo che il trasporto finto non copre.
add_executable(gmb_fetch_http_selfcheck tests/gmb_fetch_http_selfcheck.c)
target_link_libraries(gmb_fetch_http_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_fetch_http_selfcheck PRIVATE include)
add_test(NAME gmb_fetch_http_selfcheck COMMAND gmb_fetch_http_selfcheck)

# Cervelli come dati: risoluzione (vendor/exe/cache), manifest, installazione e fail-closed.
# Offline: HOME sandboxata + trasporto finto (nessuna rete, nessun cervello vero toccato).
add_executable(gmb_brains_selfcheck tests/gmb_brains_selfcheck.c)
target_link_libraries(gmb_brains_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_brains_selfcheck PRIVATE include)
add_test(NAME gmb_brains_selfcheck COMMAND gmb_brains_selfcheck)

# Fixture on demand: risoluzione, download+estrazione, idempotenza, sha sbagliato (offline).
add_executable(gmb_fixtures_selfcheck tests/gmb_fixtures_selfcheck.c)
target_link_libraries(gmb_fixtures_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_fixtures_selfcheck PRIVATE include)
add_test(NAME gmb_fixtures_selfcheck COMMAND gmb_fixtures_selfcheck)


add_executable(gmb_dscope_selfcheck tests/dscope_selfcheck.c)
target_link_libraries(gmb_dscope_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_dscope_selfcheck PRIVATE include)

add_executable(gmb_bsp_selfcheck tests/bsp_selfcheck.c)
target_link_libraries(gmb_bsp_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_bsp_selfcheck PRIVATE include)

add_executable(gmb_semver_selfcheck tests/gmb_semver_selfcheck.c)
target_link_libraries(gmb_semver_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_semver_selfcheck PRIVATE include)
add_test(NAME gmb_semver_selfcheck COMMAND gmb_semver_selfcheck)

add_executable(gmb_json_selfcheck tests/gmb_json_selfcheck.c)
target_link_libraries(gmb_json_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_json_selfcheck PRIVATE include)
add_test(NAME gmb_json_selfcheck COMMAND gmb_json_selfcheck)
# SPLIT 2026-11-02: il modulo ASR host non vive piu' nel runtime (sta in LLMEnv). Se l'header non
# c'e', il selfcheck non ha nulla da compilare: target CONDIZIONALE, cosi' la build non si blocca
# su un file rimasto senza il suo modulo (nessun file cancellato: torna attivo appena l'header c'e').
# Il gate segue il rename 2026-10-31 di LLMEnv (`gmb_asr.h` -> `llm_asr.h`): prima cercava il nome
# vecchio, che non esiste piu', e i due harness restavano spenti.
if(EXISTS "${LLMENV}/LLMEngine/asr/include/llm_asr.h" OR EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/include/llm_asr.h")
    add_executable(gmb_asr_selfcheck tests/gmb_asr_selfcheck.c)
    target_link_libraries(gmb_asr_selfcheck PRIVATE gmb_runtime llm_asr)
    target_include_directories(gmb_asr_selfcheck PRIVATE include)
    add_test(NAME gmb_asr_selfcheck COMMAND gmb_asr_selfcheck)
    add_executable(gmb_asr_run tests/gmb_asr_run.c)
    target_link_libraries(gmb_asr_run PRIVATE gmb_runtime llm_asr)
    target_include_directories(gmb_asr_run PRIVATE include)
endif()
add_executable(gmb_pkg_manifest_selfcheck tests/gmb_pkg_manifest_selfcheck.c)
target_link_libraries(gmb_pkg_manifest_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_pkg_manifest_selfcheck PRIVATE include)
add_test(NAME gmb_pkg_manifest_selfcheck COMMAND gmb_pkg_manifest_selfcheck)

add_executable(gmb_pkg_lock_selfcheck tests/gmb_pkg_lock_selfcheck.c src/gmb_pkg_lock.c)
target_link_libraries(gmb_pkg_lock_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_pkg_lock_selfcheck PRIVATE include)
add_test(NAME gmb_pkg_lock_selfcheck COMMAND gmb_pkg_lock_selfcheck)

add_executable(gmb_pkg_trust_selfcheck tests/gmb_pkg_trust_selfcheck.c src/gmb_pkg_trust.c)
target_link_libraries(gmb_pkg_trust_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_pkg_trust_selfcheck PRIVATE include)
add_test(NAME gmb_pkg_trust_selfcheck COMMAND gmb_pkg_trust_selfcheck)

add_executable(gmb_pkg_glob_selfcheck tests/gmb_pkg_glob_selfcheck.c src/gmb_pkg_glob.c)
target_include_directories(gmb_pkg_glob_selfcheck PRIVATE include)
add_test(NAME gmb_pkg_glob_selfcheck COMMAND gmb_pkg_glob_selfcheck)

add_executable(gmb_pkg_contentaddr_selfcheck tests/gmb_pkg_contentaddr_selfcheck.c src/gmb_pkg_contentaddr.c src/gmb_pkg_lock.c)
target_link_libraries(gmb_pkg_contentaddr_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_pkg_contentaddr_selfcheck PRIVATE include)
add_test(NAME gmb_pkg_contentaddr_selfcheck COMMAND gmb_pkg_contentaddr_selfcheck)

add_executable(gmb_pkg_resolver_selfcheck tests/gmb_pkg_resolver_selfcheck.c
    src/gmb_pkg_resolver.c src/gmb_pkg_lock.c src/gmb_semver.c src/gmb_pkg_registry.c src/gmb_pkg_util.c)
target_link_libraries(gmb_pkg_resolver_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_pkg_resolver_selfcheck PRIVATE include)
add_test(NAME gmb_pkg_resolver_selfcheck COMMAND gmb_pkg_resolver_selfcheck)

add_executable(gmb_pkg_registry_selfcheck tests/gmb_pkg_registry_selfcheck.c src/gmb_pkg_registry.c)
target_link_libraries(gmb_pkg_registry_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_pkg_registry_selfcheck PRIVATE include)
add_test(NAME gmb_pkg_registry_selfcheck COMMAND gmb_pkg_registry_selfcheck)

add_executable(gmb_net_http_selfcheck tests/gmb_net_http_selfcheck.c)
target_link_libraries(gmb_net_http_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_net_http_selfcheck PRIVATE include)
add_test(NAME gmb_net_http_selfcheck COMMAND gmb_net_http_selfcheck)

add_executable(gmb_pkg_artifact_selfcheck tests/gmb_pkg_artifact_selfcheck.c src/gmb_pkg_artifact.c)
target_link_libraries(gmb_pkg_artifact_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_pkg_artifact_selfcheck PRIVATE include)
add_test(NAME gmb_pkg_artifact_selfcheck COMMAND gmb_pkg_artifact_selfcheck)

add_executable(gmb_pkg_install_selfcheck tests/gmb_pkg_install_selfcheck.c
    src/gmb_pkg_install.c src/gmb_pkg_lock.c)
target_link_libraries(gmb_pkg_install_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_pkg_install_selfcheck PRIVATE include)
add_test(NAME gmb_pkg_install_selfcheck COMMAND gmb_pkg_install_selfcheck)

add_executable(gmb_pkg_pack_selfcheck tests/gmb_pkg_pack_selfcheck.c
    src/gmb_pkg_pack.c src/gmb_pkg_glob.c src/gmb_pkg_ed25519.c)
target_link_libraries(gmb_pkg_pack_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_pkg_pack_selfcheck PRIVATE include)
add_test(NAME gmb_pkg_pack_selfcheck COMMAND gmb_pkg_pack_selfcheck)

add_executable(gmb_pkg_advisories_selfcheck tests/gmb_pkg_advisories_selfcheck.c
    src/gmb_pkg_advisories.c src/gmb_semver.c src/gmb_pkg_lock.c)
target_link_libraries(gmb_pkg_advisories_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_pkg_advisories_selfcheck PRIVATE include)
add_test(NAME gmb_pkg_advisories_selfcheck COMMAND gmb_pkg_advisories_selfcheck)

add_executable(gmb_pkg_ed25519_selfcheck tests/gmb_pkg_ed25519_selfcheck.c src/gmb_pkg_ed25519.c)
target_link_libraries(gmb_pkg_ed25519_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_pkg_ed25519_selfcheck PRIVATE include)
add_test(NAME gmb_pkg_ed25519_selfcheck COMMAND gmb_pkg_ed25519_selfcheck)

add_executable(gmb_pkg_ecdsa_selfcheck tests/gmb_pkg_ecdsa_selfcheck.c src/gmb_pkg_ecdsa.c src/gmb_pkg_ed25519.c)
target_link_libraries(gmb_pkg_ecdsa_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_pkg_ecdsa_selfcheck PRIVATE include)
add_test(NAME gmb_pkg_ecdsa_selfcheck COMMAND gmb_pkg_ecdsa_selfcheck)

add_executable(gmb_pkg_util_selfcheck tests/gmb_pkg_util_selfcheck.c src/gmb_pkg_util.c src/gmb_semver.c)
target_link_libraries(gmb_pkg_util_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_pkg_util_selfcheck PRIVATE include)
add_test(NAME gmb_pkg_util_selfcheck COMMAND gmb_pkg_util_selfcheck)

add_executable(gmb_pkg_graph_selfcheck tests/gmb_pkg_graph_selfcheck.c src/gmb_pkg_graph.c)
target_link_libraries(gmb_pkg_graph_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_pkg_graph_selfcheck PRIVATE include)
add_test(NAME gmb_pkg_graph_selfcheck COMMAND gmb_pkg_graph_selfcheck)

add_executable(gmb_graph_selfcheck tests/gmb_graph_selfcheck.c)
target_link_libraries(gmb_graph_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_graph_selfcheck PRIVATE include)
add_test(NAME gmb_graph_selfcheck COMMAND gmb_graph_selfcheck)

add_executable(gmb_gfx_input_selfcheck tests/gmb_gfx_input_selfcheck.c src/gmb_gfx_input.c)
target_include_directories(gmb_gfx_input_selfcheck PRIVATE include)
add_test(NAME gmb_gfx_input_selfcheck COMMAND gmb_gfx_input_selfcheck)

add_executable(gmb_form_selfcheck tests/gmb_form_selfcheck.c)
target_link_libraries(gmb_form_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_form_selfcheck PRIVATE include)
add_test(NAME gmb_form_selfcheck COMMAND gmb_form_selfcheck)

# Registro comandi IDE: catalogo, when, fuzzy, dispatch e comandi di testo puri.
add_executable(gmb_ide_cmd_selfcheck tests/gmb_ide_cmd_selfcheck.c)
target_link_libraries(gmb_ide_cmd_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_ide_cmd_selfcheck PRIVATE include)
add_test(NAME gmb_ide_cmd_selfcheck COMMAND gmb_ide_cmd_selfcheck)

# Ricerca/sostituzione nel testo: righe, find avanti/indietro, replace, faccia FFI.
add_executable(gmb_ide_search_selfcheck tests/gmb_ide_search_selfcheck.c)
target_link_libraries(gmb_ide_search_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_ide_search_selfcheck PRIVATE include)
add_test(NAME gmb_ide_search_selfcheck COMMAND gmb_ide_search_selfcheck)

# Rientro BASIC: blocchi, auto-indent della riga successiva, shift di un intervallo.
add_executable(gmb_ide_indent_selfcheck tests/gmb_ide_indent_selfcheck.c)
target_link_libraries(gmb_ide_indent_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_ide_indent_selfcheck PRIVATE include)
add_test(NAME gmb_ide_indent_selfcheck COMMAND gmb_ide_indent_selfcheck)

# File dei sorgenti: encoding/BOM, fine riga (CRLF/LF/CR), righe vuote finali.
add_executable(gmb_ide_file_selfcheck tests/gmb_ide_file_selfcheck.c)
target_link_libraries(gmb_ide_file_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_ide_file_selfcheck PRIVATE include)
add_test(NAME gmb_ide_file_selfcheck COMMAND gmb_ide_file_selfcheck)

# Evidenziazione sintattica BASIC: keyword/tipi/funzioni/costanti/commenti/stringhe/numeri.
add_executable(gmb_ide_syntax_selfcheck tests/gmb_ide_syntax_selfcheck.c)
target_link_libraries(gmb_ide_syntax_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_ide_syntax_selfcheck PRIVATE include)
add_test(NAME gmb_ide_syntax_selfcheck COMMAND gmb_ide_syntax_selfcheck)

# Il CodeArea della TUI disegna con le classi del nucleo condiviso (colori delle celle).
add_executable(gmb_ide_syntax_tui_selfcheck tests/gmb_ide_syntax_tui_selfcheck.c)
target_link_libraries(gmb_ide_syntax_tui_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_ide_syntax_tui_selfcheck PRIVATE include)
add_test(NAME gmb_ide_syntax_tui_selfcheck COMMAND gmb_ide_syntax_tui_selfcheck)

# Catalogo eventi VB6 + stub dei gestori (finestra di codice: combo e inserimento).
add_executable(gmb_ide_events_selfcheck tests/gmb_ide_events_selfcheck.c)
target_link_libraries(gmb_ide_events_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_ide_events_selfcheck PRIVATE include)
add_test(NAME gmb_ide_events_selfcheck COMMAND gmb_ide_events_selfcheck)

add_executable(gmb_ide_complete_selfcheck tests/gmb_ide_complete_selfcheck.c)
target_link_libraries(gmb_ide_complete_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_ide_complete_selfcheck PRIVATE include)
add_test(NAME gmb_ide_complete_selfcheck COMMAND gmb_ide_complete_selfcheck)

# Rename e snippet del nucleo IDE: sostituzione a confine di parola + parola al cursore.
add_executable(gmb_ide_rename_selfcheck tests/gmb_ide_rename_selfcheck.c)
target_link_libraries(gmb_ide_rename_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_ide_rename_selfcheck PRIVATE include)
add_test(NAME gmb_ide_rename_selfcheck COMMAND gmb_ide_rename_selfcheck)

add_executable(gmb_ide_tasks_selfcheck tests/gmb_ide_tasks_selfcheck.c)
target_link_libraries(gmb_ide_tasks_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_ide_tasks_selfcheck PRIVATE include)
add_test(NAME gmb_ide_tasks_selfcheck COMMAND gmb_ide_tasks_selfcheck)

# Caret + completamento della TUI (riga/colonna nella status bar, parola al cursore).
add_executable(gmb_tui_code_complete_selfcheck tests/gmb_tui_code_complete_selfcheck.c)
target_link_libraries(gmb_tui_code_complete_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_tui_code_complete_selfcheck PRIVATE include)
add_test(NAME gmb_tui_code_complete_selfcheck COMMAND gmb_tui_code_complete_selfcheck)

# P7 blocco 7 — UI dichiarativa: descrizione YAML -> controlli del form.
add_executable(gmb_form_decl_selfcheck tests/gmb_form_decl_selfcheck.c)
target_link_libraries(gmb_form_decl_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_form_decl_selfcheck PRIVATE include)
add_test(NAME gmb_form_decl_selfcheck COMMAND gmb_form_decl_selfcheck)

# P7 blocco 9 — INPUT a campi: regole pure dei quattro campi (text/mask/money/date).
add_executable(gmb_input_field_selfcheck tests/gmb_input_field_selfcheck.c)
target_link_libraries(gmb_input_field_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_input_field_selfcheck PRIVATE include)
add_test(NAME gmb_input_field_selfcheck COMMAND gmb_input_field_selfcheck)

add_executable(gmb_form_events_selfcheck tests/gmb_form_events_selfcheck.c)
target_link_libraries(gmb_form_events_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_form_events_selfcheck PRIVATE include)
add_test(NAME gmb_form_events_selfcheck COMMAND gmb_form_events_selfcheck)
add_executable(gmb_win_events_selfcheck tests/gmb_win_events_selfcheck.c)
target_link_libraries(gmb_win_events_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_win_events_selfcheck PRIVATE include)
add_test(NAME gmb_win_events_selfcheck COMMAND gmb_win_events_selfcheck)

# Tastiera → finestra focalizzata (tui_key_focus_sync): il tasto non deve andare al controllo
# di una finestra di sfondo quando la finestra attiva è un'altra.
add_executable(gmb_tui_focus_selftest tests/gmb_tui_focus_selftest.c)
target_link_libraries(gmb_tui_focus_selftest PRIVATE gmb_runtime)
target_include_directories(gmb_tui_focus_selftest PRIVATE include)
add_test(NAME gmb_tui_focus_selftest COMMAND gmb_tui_focus_selftest)

# Finestre PIXEL: capacità portate dal C# GfxWindowManager al runtime C (colori per-finestra,
# client rect in pixel, hit-test titlebar/bordi, chip taskbar).
add_executable(gmb_pixel_wm_selftest tests/gmb_pixel_wm_selftest.c)
target_link_libraries(gmb_pixel_wm_selftest PRIVATE gmb_runtime)
target_include_directories(gmb_pixel_wm_selftest PRIVATE include)
add_test(NAME gmb_pixel_wm_selftest COMMAND gmb_pixel_wm_selftest)
add_executable(gmb_tui_events_selfcheck tests/gmb_tui_events_selfcheck.c)
target_link_libraries(gmb_tui_events_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_tui_events_selfcheck PRIVATE include)
add_test(NAME gmb_tui_events_selfcheck COMMAND gmb_tui_events_selfcheck)

add_executable(gmb_form_dropdown_keys_selfcheck tests/gmb_form_dropdown_keys_selfcheck.c)
target_link_libraries(gmb_form_dropdown_keys_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_form_dropdown_keys_selfcheck PRIVATE include)
add_test(NAME gmb_form_dropdown_keys_selfcheck COMMAND gmb_form_dropdown_keys_selfcheck)

add_executable(gmb_form_win_selfcheck tests/gmb_form_win_selfcheck.c)
target_link_libraries(gmb_form_win_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_form_win_selfcheck PRIVATE include)
add_test(NAME gmb_form_win_selfcheck COMMAND gmb_form_win_selfcheck)

add_executable(gmb_form_dialog_selfcheck tests/gmb_form_dialog_selfcheck.c)
target_link_libraries(gmb_form_dialog_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_form_dialog_selfcheck PRIVATE include)

add_executable(gmb_vm_input_drain_selfcheck tests/gmb_vm_input_drain_selfcheck.c src/gmb_gfx_input.c)
target_link_libraries(gmb_vm_input_drain_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_vm_input_drain_selfcheck PRIVATE include)
add_test(NAME gmb_vm_input_drain_selfcheck COMMAND gmb_vm_input_drain_selfcheck)

add_executable(gmbimgdiff tools/gmb_imgdiff.c)
target_link_libraries(gmbimgdiff PRIVATE gmb_runtime)
target_include_directories(gmbimgdiff PRIVATE include src)
gmb_exe_relocatable(gmbimgdiff)

# P1 del piano 3D (docs/Piano-Motore-3D.md §6): oracolo headless. Rende con il raster
# vendored, consegna al TARGET 3D del runtime, cattura DAL TARGET e confronta le golden
# per RID. Il raster della suite si compila SOLO in questo eseguibile: il runtime non
# dipende ancora da gm_* (lo farà in P2/P3, con i sorgenti vendorizzati).
# Stessi percorsi della suite già definiti per core/min (GMB_GFX_SUITE*), non
# una seconda copia da tenere allineata.
add_executable(gmb_3d_oracle tools/gmb_3d_oracle.c tools/gmb_3d_oracle_world.c
    tools/gmb_3d_oracle_terrain.c
    "${GMB_GFX_SUITE}/src/gm_gfx_raster.c" "${GMB_GFX_SUITE}/src/gm_gfx_sector.c")
target_link_libraries(gmb_3d_oracle PRIVATE gmb_runtime gmb_3d)
target_include_directories(gmb_3d_oracle PRIVATE include src ${GMB_GFX_SUITE_INCLUDES})
# La dylib gmb_3d (gmb_3d_audio.c) chiama due funzioni di gmb_audio.c che nessun oggetto
# dell'oracolo referenzia: il linker statico non estrae `gmb_audio.c.o` dall'archivio, i
# due simboli restano `U` nella dylib e il primo SCENE SOUND muore nel dynamic_lookup
# (SIGSEGV). `-u` li forza dentro l'eseguibile come farebbe un riferimento esplicito:
# UNA sola copia, quella dell'archivio (mai compilare gmb_audio.c in un secondo target),
# e `-export_dynamic` (INTERFACE di gmb_runtime) la rende visibile alla dylib.
if(APPLE)
    target_link_options(gmb_3d_oracle PRIVATE
        -Wl,-u,_gmb_audio_sound_panned_slot
        -Wl,-u,_gmb_audio_update_panned)
else()
    target_link_options(gmb_3d_oracle PRIVATE
        -Wl,-u,gmb_audio_sound_panned_slot
        -Wl,-u,gmb_audio_update_panned)
endif()

# gltfdump — ispettore glTF/GLB degli asset 3D (piano §P8 tooling): parla del GLB che il
# runtime carica con `SCENE LOAD`, usando lo stesso parser JSON (`gmb_json_parse`, §0bis).
add_executable(gltfdump tools/gltfdump.c)
target_link_libraries(gltfdump PRIVATE gmb_runtime)
target_include_directories(gltfdump PRIVATE include)

add_executable(gmb_audio_selfcheck tests/gmb_audio_selfcheck.c)
target_link_libraries(gmb_audio_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_audio_selfcheck PRIVATE include)
add_test(NAME gmb_audio_selfcheck COMMAND gmb_audio_selfcheck)

# Parita' TUI C vs C#: Control/ApplyCase, Button, TextInput, ComboBox, FocusManager.
add_executable(tui_widgets_selfcheck tests/tui_widgets_selfcheck.c)
target_link_libraries(tui_widgets_selfcheck PRIVATE gmb_runtime)
target_include_directories(tui_widgets_selfcheck PRIVATE include)
add_test(NAME tui_widgets_selfcheck COMMAND tui_widgets_selfcheck)

# Integrazione SDL→input: usa la dylib gmb_gfx col driver dummy (headless).
if(SDL2_FOUND)
    add_executable(gmb_gfx_present_input_selfcheck tests/gmb_gfx_present_input_selfcheck.c)
    target_link_libraries(gmb_gfx_present_input_selfcheck PRIVATE gmb_gfx SDL2::SDL2)
    target_include_directories(gmb_gfx_present_input_selfcheck PRIVATE include)
    add_test(NAME gmb_gfx_present_input_selfcheck COMMAND gmb_gfx_present_input_selfcheck)
elseif(GMB_SDL2_LIB AND GMB_SDL2_INCLUDE_DIR)
    add_executable(gmb_gfx_present_input_selfcheck tests/gmb_gfx_present_input_selfcheck.c)
    target_link_libraries(gmb_gfx_present_input_selfcheck PRIVATE gmb_gfx ${GMB_SDL2_LIB})
    target_include_directories(gmb_gfx_present_input_selfcheck PRIVATE include ${GMB_SDL2_INCLUDE_DIR})
    add_test(NAME gmb_gfx_present_input_selfcheck COMMAND gmb_gfx_present_input_selfcheck)
endif()

# SdlConsole a CELLE headless (driver dummy): creazione senza finestra + ponte input -> controlli.
if(SDL2_FOUND)
    add_executable(gmb_sdl_console_selfcheck tests/gmb_sdl_console_selfcheck.c)
    target_link_libraries(gmb_sdl_console_selfcheck PRIVATE gmb_runtime SDL2::SDL2)
    target_include_directories(gmb_sdl_console_selfcheck PRIVATE include)
    add_test(NAME gmb_sdl_console_selfcheck COMMAND gmb_sdl_console_selfcheck)
elseif(GMB_SDL2_LIB AND GMB_SDL2_INCLUDE_DIR)
    add_executable(gmb_sdl_console_selfcheck tests/gmb_sdl_console_selfcheck.c)
    target_link_libraries(gmb_sdl_console_selfcheck PRIVATE gmb_runtime ${GMB_SDL2_LIB})
    target_include_directories(gmb_sdl_console_selfcheck PRIVATE include ${GMB_SDL2_INCLUDE_DIR})
    add_test(NAME gmb_sdl_console_selfcheck COMMAND gmb_sdl_console_selfcheck)
endif()

add_executable(gmb_ffi_selfcheck tests/gmb_ffi_selfcheck.c)
target_link_libraries(gmb_ffi_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_ffi_selfcheck PRIVATE include)
add_test(NAME gmb_ffi_selfcheck COMMAND gmb_ffi_selfcheck)

add_executable(gmb_gaps_selfcheck tests/gmb_gaps_selfcheck.c)
target_link_libraries(gmb_gaps_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_gaps_selfcheck PRIVATE include)
add_test(NAME gmb_gaps_selfcheck COMMAND gmb_gaps_selfcheck)

add_executable(gmb_clock_selfcheck tests/gmb_clock_selfcheck.c)
target_link_libraries(gmb_clock_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_clock_selfcheck PRIVATE include)
add_test(NAME gmb_clock_selfcheck COMMAND gmb_clock_selfcheck)

# Ruoli semantici del tema (STYLE "role=…") e limiti/quota del layout manager:
# verifica pura dei colori (WCAG AA su ogni preset) e dei rect, senza interfaccia.
add_executable(gmb_theme_roles_selfcheck tests/gmb_theme_roles_selfcheck.c)
target_link_libraries(gmb_theme_roles_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_theme_roles_selfcheck PRIVATE include)
add_test(NAME gmb_theme_roles_selfcheck COMMAND gmb_theme_roles_selfcheck)

# P7 — layer 2D: palette per layer, priorita', backdrop, dirty, composizione, screenshot.
add_executable(gmb_graphics_layers_selfcheck tests/gmb_graphics_layers_selfcheck.c)
target_link_libraries(gmb_graphics_layers_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_graphics_layers_selfcheck PRIVATE include)
add_test(NAME gmb_graphics_layers_selfcheck COMMAND gmb_graphics_layers_selfcheck)

# Collisione per pixel OPACO: due sprite con buchi trasparenti non collidono dove non si vede
# nulla (gmb_gfx_collide resta l'AABB delle 4 gambe).
add_executable(gmb_gfx_collide_pixels_selfcheck tests/gmb_gfx_collide_pixels_selfcheck.c)
target_link_libraries(gmb_gfx_collide_pixels_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_gfx_collide_pixels_selfcheck PRIVATE include)
add_test(NAME gmb_gfx_collide_pixels_selfcheck COMMAND gmb_gfx_collide_pixels_selfcheck)

# P7 blocco 3: gruppi di sprite, MOVETO a tick e path degli sprite.
add_executable(gmb_gfx_sprite_groups_selfcheck tests/gmb_gfx_sprite_groups_selfcheck.c)
target_link_libraries(gmb_gfx_sprite_groups_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_gfx_sprite_groups_selfcheck PRIVATE include)
add_test(NAME gmb_gfx_sprite_groups_selfcheck COMMAND gmb_gfx_sprite_groups_selfcheck)

# P7 blocco 4: schermo di testo 80×25 a celle (modello + render deterministico).
add_executable(gmb_gfx_textscreen_selfcheck tests/gmb_gfx_textscreen_selfcheck.c)
target_link_libraries(gmb_gfx_textscreen_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_gfx_textscreen_selfcheck PRIVATE include)
add_test(NAME gmb_gfx_textscreen_selfcheck COMMAND gmb_gfx_textscreen_selfcheck)

# P7 blocco 5: formattatore PRINT USING, DESIGN da righe ASCII, PEEK/POKE di memoria.
add_executable(gmb_print_using_selfcheck tests/gmb_print_using_selfcheck.c)
target_link_libraries(gmb_print_using_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_print_using_selfcheck PRIVATE include)
add_test(NAME gmb_print_using_selfcheck COMMAND gmb_print_using_selfcheck)

add_executable(gmb_gfx_design_selfcheck tests/gmb_gfx_design_selfcheck.c)
target_link_libraries(gmb_gfx_design_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_gfx_design_selfcheck PRIVATE include)
add_test(NAME gmb_gfx_design_selfcheck COMMAND gmb_gfx_design_selfcheck)

# Stati del puntatore (riposo/hover/pressed) su chip e widget per ogni preset di tema:
# stati distinti (regressione qbasic: hover e press sullo stesso colore) e riposo invariato.
add_executable(gmb_ui_hover_states_selfcheck tests/gmb_ui_hover_states_selfcheck.c)
target_link_libraries(gmb_ui_hover_states_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_ui_hover_states_selfcheck PRIVATE include)
add_test(NAME gmb_ui_hover_states_selfcheck COMMAND gmb_ui_hover_states_selfcheck)
# disegna su una superficie offscreen: nessuna finestra durante ctest/CI
set_tests_properties(gmb_ui_hover_states_selfcheck PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy")

# Copertura opaca: pixel identici con/senza skip + caso che scatta/non scatta.
add_executable(gmb_opaque_cover_selfcheck tests/gmb_opaque_cover_selfcheck.c)
target_link_libraries(gmb_opaque_cover_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_opaque_cover_selfcheck PRIVATE include)
add_test(NAME gmb_opaque_cover_selfcheck COMMAND gmb_opaque_cover_selfcheck)
set_tests_properties(gmb_opaque_cover_selfcheck PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy")

# P7 blocco 6: DRAW con S (scala in quarti) e A (rotazione), su canvas offscreen.
add_executable(gmb_gfx_draw_selfcheck tests/gmb_gfx_draw_selfcheck.c)
target_link_libraries(gmb_gfx_draw_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_gfx_draw_selfcheck PRIVATE include)
add_test(NAME gmb_gfx_draw_selfcheck COMMAND gmb_gfx_draw_selfcheck)

add_executable(gmb_peek_selfcheck tests/gmb_peek_selfcheck.c)
target_link_libraries(gmb_peek_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_peek_selfcheck PRIVATE include)
add_test(NAME gmb_peek_selfcheck COMMAND gmb_peek_selfcheck)

add_executable(gmb_gfx_sprite_path_selfcheck tests/gmb_gfx_sprite_path_selfcheck.c)
target_link_libraries(gmb_gfx_sprite_path_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_gfx_sprite_path_selfcheck PRIVATE include)
add_test(NAME gmb_gfx_sprite_path_selfcheck COMMAND gmb_gfx_sprite_path_selfcheck)

# WrapBox / Grid: solver puro del layout (posizioni esatte, limiti, wrap).
add_executable(gmb_layout_flow_selfcheck tests/gmb_layout_flow_selfcheck.c)
target_link_libraries(gmb_layout_flow_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_layout_flow_selfcheck PRIVATE include)
add_test(NAME gmb_layout_flow_selfcheck COMMAND gmb_layout_flow_selfcheck)

# Motore di animazione tick-driven: parsing, easing, durata, snap, forget.
add_executable(gmb_anim_selfcheck tests/gmb_anim_selfcheck.c)
target_link_libraries(gmb_anim_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_anim_selfcheck PRIVATE include)
add_test(NAME gmb_anim_selfcheck COMMAND gmb_anim_selfcheck)

# Inspector della UI: interruttore dal registro, testo del pannello, costo frame.
add_executable(gmb_inspector_selfcheck tests/gmb_inspector_selfcheck.c)
target_link_libraries(gmb_inspector_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_inspector_selfcheck PRIVATE include)
add_test(NAME gmb_inspector_selfcheck COMMAND gmb_inspector_selfcheck)

# Command palette: registro azioni, filtro per pertinenza, navigazione, esecuzione
# accodata (mai inline nel percorso del tasto).
add_executable(gmb_palette_selfcheck tests/gmb_palette_selfcheck.c)
target_link_libraries(gmb_palette_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_palette_selfcheck PRIVATE include)
add_test(NAME gmb_palette_selfcheck COMMAND gmb_palette_selfcheck)

# Filtro daltonia (ui.color_filter): parsing, registro, matrici pure.
add_executable(gmb_color_filter_selfcheck tests/gmb_color_filter_selfcheck.c)
target_link_libraries(gmb_color_filter_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_color_filter_selfcheck PRIVATE include)
add_test(NAME gmb_color_filter_selfcheck COMMAND gmb_color_filter_selfcheck)

# Vista testuale virtuale (LISTBOX STYLE "mode=markdown|diff" / "virtual=1"): righe,
# stili simbolici, wrapping, tabelle, lista grande senza limite.
add_executable(gmb_textview_selfcheck tests/gmb_textview_selfcheck.c)
target_link_libraries(gmb_textview_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_textview_selfcheck PRIVATE include)
add_test(NAME gmb_textview_selfcheck COMMAND gmb_textview_selfcheck)

# STILE per HANDLE → control TUI omonimo: gli handle di g_wid/g_btns e di g_reg_ctrl si
# sovrappongono, quindi minw=/maxw=/grow= potevano restare sul widget pixel e il reflow
# TUI li ignorava. Il test crea apposta la collisione (stesso handle, stesso nome).
add_executable(gmb_form_style_sync_selfcheck tests/gmb_form_style_sync_selfcheck.c)
target_link_libraries(gmb_form_style_sync_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_form_style_sync_selfcheck PRIVATE include)
add_test(NAME gmb_form_style_sync_selfcheck COMMAND gmb_form_style_sync_selfcheck)

# §0ter — guardia delle attese BLOCCANTI (un worker GPM non si blocca mai): i casi che la
# guardia deve FERMARE (exit 2) girano in un processo figlio, gli altri in-process. Senza
# questo selfcheck la guardia tornerebbe a essere una promessa non verificata.
add_executable(gmb_tick_guard_selfcheck tests/gmb_tick_guard_selfcheck.c)
target_link_libraries(gmb_tick_guard_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_tick_guard_selfcheck PRIVATE include)
add_test(NAME gmb_tick_guard_selfcheck COMMAND gmb_tick_guard_selfcheck)

# §0ter — SOUND/MML asincroni (nessuna attesa sul worker) e guardia "parcheggia al syscall":
# il caso VM/C, dove una syscall non può attendere dentro il proprio frame C.
add_executable(gmb_audio_park_selfcheck tests/gmb_audio_park_selfcheck.c)
target_link_libraries(gmb_audio_park_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_audio_park_selfcheck PRIVATE include)
add_test(NAME gmb_audio_park_selfcheck COMMAND gmb_audio_park_selfcheck)

add_executable(gmb_sb_selfcheck tests/gmb_sb_selfcheck.c)
target_link_libraries(gmb_sb_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_sb_selfcheck PRIVATE include)
add_test(NAME gmb_sb_selfcheck COMMAND gmb_sb_selfcheck)

add_executable(gmb_ingest_selfcheck tests/gmb_ingest_selfcheck.c)
target_link_libraries(gmb_ingest_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_ingest_selfcheck PRIVATE include)
add_test(NAME gmb_ingest_selfcheck COMMAND gmb_ingest_selfcheck)

add_executable(bench_vault_27k tests/bench_vault_27k.c)
target_link_libraries(bench_vault_27k PRIVATE gmb_runtime)
target_include_directories(bench_vault_27k PRIVATE include)

add_executable(gmb_rag_selfcheck tests/gmb_rag_selfcheck.c)
target_link_libraries(gmb_rag_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_rag_selfcheck PRIVATE include)
add_test(NAME gmb_rag_selfcheck COMMAND gmb_rag_selfcheck)

# Provider embedding HTTP (ollama/openai) contro un server LOCALE: URL, body, Bearer,
# parsing della risposta e FitDimensions (parità dei provider managed).
add_executable(gmb_rag_http_selfcheck tests/gmb_rag_http_selfcheck.c)
target_link_libraries(gmb_rag_http_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_rag_http_selfcheck PRIVATE include)
add_test(NAME gmb_rag_http_selfcheck COMMAND gmb_rag_http_selfcheck)

# Provider ONNX: errore esplicito senza modello; embedding reale se il modello fixture
# (non versionato) è presente. Richiede DYLD_LIBRARY_PATH con shared/libs/onnx.
add_executable(gmb_rag_onnx_selfcheck tests/gmb_rag_onnx_selfcheck.c)
target_link_libraries(gmb_rag_onnx_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_rag_onnx_selfcheck PRIVATE include)
add_test(NAME gmb_rag_onnx_selfcheck COMMAND gmb_rag_onnx_selfcheck)

# Rifondazione "C unico motore" (fase 1): l'eseguibile e una dylib separata, linkati alla
# STESSA libgmb_runtime_core, condividono lo stato (provider/RAG). Nessun mirroring.
add_library(gmb_state_probe SHARED tests/gmb_state_probe.c)
target_link_libraries(gmb_state_probe PRIVATE gmb_runtime_core_shared)
target_include_directories(gmb_state_probe PRIVATE include)
add_executable(gmb_shared_state_selfcheck tests/gmb_shared_state_selfcheck.c)
target_link_libraries(gmb_shared_state_selfcheck PRIVATE gmb_runtime_core_shared ${CMAKE_DL_LIBS})
target_include_directories(gmb_shared_state_selfcheck PRIVATE include)
target_compile_definitions(gmb_shared_state_selfcheck PRIVATE GMB_STATE_PROBE_PATH="$<TARGET_FILE:gmb_state_probe>")
add_dependencies(gmb_shared_state_selfcheck gmb_state_probe)
add_test(NAME gmb_shared_state_selfcheck COMMAND gmb_shared_state_selfcheck)

# Self-Consistency / Semantic Entropy (Spanda R_sc) — P1 gate
add_executable(gmb_uncertainty_selfcheck tests/gmb_uncertainty_selfcheck.c)
target_link_libraries(gmb_uncertainty_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_uncertainty_selfcheck PRIVATE include)
add_test(NAME gmb_uncertainty_selfcheck COMMAND gmb_uncertainty_selfcheck)

add_executable(mcp_server_selfcheck tests/mcp_server_selfcheck.c)
target_link_libraries(mcp_server_selfcheck PRIVATE gmb_runtime)
target_include_directories(mcp_server_selfcheck PRIVATE include)
add_test(NAME mcp_server_selfcheck COMMAND mcp_server_selfcheck)

add_executable(gmb_agents_selfcheck tests/gmb_agents_selfcheck.c)
target_link_libraries(gmb_agents_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_agents_selfcheck PRIVATE include)
add_test(NAME gmb_agents_selfcheck COMMAND gmb_agents_selfcheck)

find_package(Threads REQUIRED)
add_executable(gmb_dag_selfcheck tests/gmb_dag_selfcheck.c)
target_link_libraries(gmb_dag_selfcheck PRIVATE gmb_runtime Threads::Threads)
target_include_directories(gmb_dag_selfcheck PRIVATE include)
add_test(NAME gmb_dag_selfcheck COMMAND gmb_dag_selfcheck)

add_executable(gmb_vecquant_selfcheck tests/gmb_vecquant_selfcheck.c)
target_link_libraries(gmb_vecquant_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_vecquant_selfcheck PRIVATE include)
add_test(NAME gmb_vecquant_selfcheck COMMAND gmb_vecquant_selfcheck)

add_executable(gmb_sql_selfcheck tests/gmb_sql_selfcheck.c)
target_link_libraries(gmb_sql_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_sql_selfcheck PRIVATE include)
add_test(NAME gmb_sql_selfcheck COMMAND gmb_sql_selfcheck)

add_executable(gmb_sb_graph_selfcheck tests/gmb_sb_graph_selfcheck.c)
target_link_libraries(gmb_sb_graph_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_sb_graph_selfcheck PRIVATE include)
add_test(NAME gmb_sb_graph_selfcheck COMMAND gmb_sb_graph_selfcheck)

add_executable(gmb_finetune_selfcheck tests/finetune_selfcheck.c)
target_link_libraries(gmb_finetune_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_finetune_selfcheck PRIVATE include)
add_test(NAME gmb_finetune_selfcheck COMMAND gmb_finetune_selfcheck)

# R2: IPC fake host + selfcheck
add_executable(ipc_fake_host tests/ipc_fake_host.c)
target_link_libraries(ipc_fake_host PRIVATE gmb_runtime)
target_include_directories(ipc_fake_host PRIVATE include)

add_executable(gmb_ipc_selfcheck tests/ipc_selfcheck.c)
target_link_libraries(gmb_ipc_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_ipc_selfcheck PRIVATE include)
add_test(NAME gmb_ipc_selfcheck COMMAND gmb_ipc_selfcheck)
set_tests_properties(gmb_ipc_selfcheck PROPERTIES
    ENVIRONMENT "PATH=${CMAKE_CURRENT_BINARY_DIR}:${CMAKE_CURRENT_SOURCE_DIR}/tests:$ENV{PATH}")

# R2.6: certificazione IPC
add_executable(gmb_ipc_cert_selfcheck tests/ipc_cert_selfcheck.c)
target_link_libraries(gmb_ipc_cert_selfcheck PRIVATE gmb_runtime)
target_include_directories(gmb_ipc_cert_selfcheck PRIVATE include)
add_test(NAME gmb_ipc_cert_selfcheck COMMAND gmb_ipc_cert_selfcheck)
set_tests_properties(gmb_ipc_cert_selfcheck PROPERTIES
    ENVIRONMENT "PATH=${CMAKE_CURRENT_BINARY_DIR}:${CMAKE_CURRENT_SOURCE_DIR}/tests:$ENV{PATH}")

# ── Dylib nativa del MODEL COMPILER LLM (`gmb_ai_llm`) — per P/Invoke dal mondo gestito ──
# Espone gmb_llm_model_*/llmdesc_*/gmb_llm_{arch,policy}_cmd ai backend C# (IL, PCodeVM).
# La logica resta UNA (queste sorgenti C): il C# la CHIAMA, non la ricopia (AGENTS: C#→C ammesso;
# C→C# mai). Nome `gmb_ai_llm` → risolta da Basic.Providers.AiNativeResolver.
# NB: i sorgenti del MODEL COMPILER (gmb_llm_model.c/llmdesc.c/…) vivono nel progetto
# `gmb_model_io` (STATIC). Se la dylib si limitasse a LINKARE la static lib, il linker macOS
# scarterebbe `gmb_llm_model.o` (nessun riferimento dagli altri oggetti) e i simboli `gmb_llm_*`
# NON verrebbero esportati → i backend gestiti (IL/PCodeVM) fallivano la P/Invoke
# ("Unable to find an entry point named 'gmb_llm_*'"). I sorgenti vanno quindi COMPILATI
# direttamente nella dylib (come il target originale `fbeee5a58`): così ogni simbolo globale è
# incluso ed esportato. Le dipendenze (gmb_arch/ggml_codec/…) arrivano dai target linkati.
add_library(gmb_ai_llm SHARED
    ${CMAKE_CURRENT_SOURCE_DIR}/../../gmbllm/src/llmmodelio_model.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../gmbllm/src/llmmodelio_imatrix.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../gmbllm/src/llmmodelio_infer.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../gmbllm/src/quant/llmcodec_iq2_xxs.c   # F3a: quant-ENCODE iq (PUL)
    ${CMAKE_CURRENT_SOURCE_DIR}/../../gmbllm/src/quant/llmcodec_moe_quant.c   # F3c: encode affine MoE (PUL)
    ${LLMENV}/LLMEngine/moe/src/llmengine_moe_quant_alloc.c
    src/gmb_distill.c
    src/gmb_asr_cmd.c)   # ASR: entry-point P/Invoke `gmb_asr_cmd` (superficie ASR.TRANSCRIBE; engine in gmb_runtime)
target_include_directories(gmb_ai_llm PRIVATE include src
    ${CMAKE_CURRENT_SOURCE_DIR}/../../gmbllm/include
    ${CMAKE_CURRENT_SOURCE_DIR}/../../gmbllm/include/quant
    ${LLMENV}/LLMDesc
    ${LLMENV}/LLMEngine/moe/include
    ${CMAKE_CURRENT_SOURCE_DIR}/../gmb_doc_c/include
    ${CMAKE_CURRENT_SOURCE_DIR}/../gmb_torch/include)
target_link_libraries(gmb_ai_llm PRIVATE gmb_runtime llmcodec llmcodec_ggml llmcodec_mlx_affine llmcodec_fp8 llmengine_plugin llmdesc llm_asr llmtoken gmbllm_core)   # IQ2_XXS + affine = plugin
# Forza l inclusione/esportazione di gmb_opt_env (usato da GmbEnv C#) dalla runtime static.
if(APPLE)
    target_link_options(gmb_ai_llm PRIVATE "-Wl,-u,_gmb_opt_env")
endif()

set_target_properties(gmb_ai_llm PROPERTIES
    PREFIX "lib" OUTPUT_NAME "gmb_ai_llm"
    LIBRARY_OUTPUT_DIRECTORY "${GMB_LIBS_OUT}")
set_target_properties(gmb_runtime PROPERTIES INSTALL_RPATH "@loader_path")

# ── Theme snapshot CLI (read-only) per l'IDE: palette + stile pixel del tema.
add_executable(gmbtheme tools/gmb_theme_cli.c src/gmb_tui_theme.c)
target_include_directories(gmbtheme PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_compile_options(gmbtheme PRIVATE -Wall -Wextra)
# gmb_tui_theme.c chiama gmb_control_style_set_theme, definita in src/gmb_tui_style.c (piu'
# gmb_screen_setchar): senza la runtime il link finiva con "Undefined symbols:
# _gmb_control_style_set_theme", quindi gmbtheme non veniva costruito affatto.
target_link_libraries(gmbtheme PRIVATE gmb_runtime)
gmb_exe_relocatable(gmbtheme)

# Cartella ABI di LLMEnv: settings JSONC (paths.abiDir) + risoluzione alla prima esecuzione. Include il .c: prova anche le statiche.
add_executable(test_abi_settings tests/test_abi_settings.c ${LLMENV}/LLMDesc/llmdesc.c src/gmb_paths.c src/gmb_paths_host_abi.c)
target_include_directories(test_abi_settings PRIVATE include ${LLMENV}/LLMDesc)
target_compile_options(test_abi_settings PRIVATE -w)
add_test(NAME test_abi_settings COMMAND test_abi_settings)

# La cartella ABI presa dall'AMBIENTE (`$LLMDESC_ABI_DIR`) vince sulla scoperta interna e NON
# finisce nei settings: la prova end-to-end manuale del 2026-11-11 resa permanente e ripetibile.
add_executable(test_abi_env_precedence tests/test_abi_env_precedence.c ${LLMENV}/LLMDesc/llmdesc.c src/gmb_paths.c src/gmb_paths_host_abi.c)
target_include_directories(test_abi_env_precedence PRIVATE include ${LLMENV}/LLMDesc)
target_compile_options(test_abi_env_precedence PRIVATE -w)
add_test(NAME test_abi_env_precedence COMMAND test_abi_env_precedence)

# `paths.abiDir` si scrive SOLO in `app.settings.json`: stesso sorgente, due contesti di
# compilazione — APP (runtime: scrive il file dell'applicazione) e SYSTEM (`gmb_ai_modelio`,
# `-DGMB_ABI_SCOPE_SYSTEM`: non scrive NULLA, i settings di sistema sono condivisi e versionati).
add_executable(test_abi_per_app tests/test_abi_per_app.c ${LLMENV}/LLMDesc/llmdesc.c src/gmb_paths.c src/gmb_paths_host_abi.c)
target_include_directories(test_abi_per_app PRIVATE include ${LLMENV}/LLMDesc)
target_compile_options(test_abi_per_app PRIVATE -w)
add_test(NAME test_abi_per_app COMMAND test_abi_per_app)

add_executable(test_abi_per_app_system tests/test_abi_per_app.c ${LLMENV}/LLMDesc/llmdesc.c src/gmb_paths.c src/gmb_paths_host_abi.c)
target_include_directories(test_abi_per_app_system PRIVATE include ${LLMENV}/LLMDesc)
target_compile_options(test_abi_per_app_system PRIVATE -w)
target_compile_definitions(test_abi_per_app_system PRIVATE GMB_ABI_SCOPE_SYSTEM)
add_test(NAME test_abi_per_app_system COMMAND test_abi_per_app_system)
