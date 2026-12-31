# deprecated/

Codice **morto** tolto dai percorsi compilati e conservato solo come riferimento storico.
Non è referenziato da nessun progetto, non entra in nessuna build e non va riutilizzato:
se serve una funzionalità, la si riprende dal motore C (fonte unica) o si riscrive qui
il minimo indispensabile.

## ai/jinja/ — motore Jinja C# (3 file, 1.165 righe)

`GmBasic.Jinja` era il motore Jinja2 gestito usato da `ChatTranscripts` per renderizzare i
`chat_template` dei modelli MLX/GGUF. Il motore è nel runtime C condiviso (`LLMJinja` di
LLMEnv, già usato da VM/C e C99Native; `gmb_chat_template_build` in `libgmb_bsp`).
La migrazione (2026-12-15) aggiunge `gmb_chat_template_render_messages` in
`gmb_chat_template.c/h` (render di un template con `messages=[{role,content}]`,
`add_generation_prompt`, `bos_token`, `eos_token`) e il bridge `JinjaNative` in
`common/AI/Providers/JinjaNative.cs` (P/Invoke `gmb_bsp`, resolver `AiNativeResolver`);
`ChatTranscripts` usa `JinjaNative` e lancia `JinjaRenderException` in caso di errore.
Rimosso il `ProjectReference` da `AI.csproj` e il progetto da `GMBasicSharp.slnx`.
`SelfTest.cs` (non referenziato) archiviato qui; i test del bridge sono in
`AI.Tests/ChatTranscriptsJinjaTests.cs`.

## commonlib/numerics/ — kernel numerici C# sostituiti dal runtime C (8 file, 1.350 righe)

Implementazioni managed sostituite dai kernel condivisi in `gmb_analysis_flat` /
`gmb_matrix_flat` (P/Invoke `gmb_anf_*` / `gmb_matrix_*`), stessi valori sulle 4 gambe:
- `FFT.cs`: FFT/IFFT/Piatto su MathNet → `gmb_fft_matrix`/`gmb_fft_complex_matrix` e
  `gmb_fftfreq`/`gmb_fftshift`/`gmb_ifftshift`; bridge `FftNative.cs`.
- `VectorMetrics.cs`: distanze L1/L∞/coseno/Minkowski → `gmb_vector_*_flat` (in
  `gmb_vector_metrics.c`, wrappers `gmb_anf_vector_*`); bridge `VectorMetricsNative.cs`.
- `Boost.cs`: training/predizione/score gradient boosting → `gmb_mv_boost_*`; bridge
  `BoBoostNative.cs`.
- `Integrate.cs`: quadratura Gauss-Kronrod/Simpson/trapezoid, RK4 e RK45 adattivo →
  `gmb_integrate.c` (`gmb_quad_gk_tol`, `gmb_quad_gk_error`, `gmb_simpson_ctx`,
  `gmb_trapezoid`, `gmb_cumtrapezoid`, `gmb_solve_ode_ctx`, `gmb_solve_ivp_rk45`) via
  wrappers `gmb_anf_*`; bridge `IntegrateNative.cs`.
- `LinAlg.cs`: determinante/rango/traccia/norma/pseudoinversa/spazio nullo/Kronecker/
  block-diag/solve e dot/norm vettoriali → `gmb_matrix_*`/`gmb_vector_*_flat` tramite
  `MatrixNativeKernels` e `VectorMetricsNative`.
- `MatrixFuncs.cs`: `expm/kron/sqrtm/logm/hessenberg` → `gmb_matrix_*` tramite
  `MatrixNativeKernels` (nessun fallback MathNet).
- `Simulation.cs`: RNG SplitMix64, `Tpe` (`gmb_sim_tpe_ctx`, callback C#→C con rilancio
  eccezioni) e `ParticleFilter` (`gmb_sim_particle_filter`, dict letto dal bridge
  `gmb_anf_sim_particle_filter`) tutti nel runtime C; bridge `SimulationNative.cs`.
- `Bo.cs`: `BoEi/BoPi/BoUcb/GamblerRuin/Ate*` e `BoNext` (`gmb_mv_bo_next` via
  `gmb_anf_bo_next`) nel runtime C; bridge `BoBoostNative.cs`.
Inoltre sono stati spostati sul C senza copia archiviata (solo wrapper/guardie):
`Math.cs` (scalari `gmb_sqr/fix/fact/perm/comb/hypot/dist2d/dist3d/polarx/polary/angle2d`,
bridge `MathNative.cs`), `Analysis.cs` (`AdfTest` via `gmb_adf_test`, `ArimaFit` via
`gmb_arima_fit`; bridge `AnalysisNative.cs`) e `Advanced.cs` (`Anova` via
`gmb_analysis_anova`, `HoltWintersFit` via `gmb_holt_winters_forecast`, `PCA` via
`gmb_analysis_pca` resa dinamica oltre le 8 colonne, `CholeskySolve` via
`gmb_cholesky_solve` resa dinamica oltre 64; restano `KMeansCluster` e le utility
portfolio/rolling). Migrate anche le parti numeriche di `SimdMatrix.*`: decomposizioni
`LU/QR/Cholesky/SVD/Eigen` via `NativeDecomposition`/`MatrixNativeKernels.TryDecomposeFlat`
(kernel C `gmb_matrix_*`), norme (`gmb_matrix_frobenius_norm/one_norm/infinity_norm`),
riduzioni righe/colonne (`gmb_matrix_*_alloc`), slice/reshape/concat e broadcasting
(`gmb_matrix_slice/reshape/concat_rows/concat_cols/add_row_vector/add_col_vector`) tramite
`gmb_matrix_flat`. Migrati anche il core aritmetico (`+`, `-`, scalare, prodotto,
prodotto vettoriale, trasposta, determinante, inversa), `Properties` (`IsSymmetric/
IsOrthogonal/IsUpperTriangular/IsLowerTriangular` con tolleranza → nuovo `gmb_matrix_extra.c`:
`gmb_matrix_add_new/sub_new/scale_new` e `gmb_matrix_is_*_tol`) e `Utils`
(`Max/Min/ArgMax/ArgMin/Mask/GreaterThan` via `gmb_matrix_max_value/min_value/argmax_alloc/
argmin_alloc/above_mask_alloc`); restano in C# solo rappresentazione, `Map/Clamp/Fill`,
`Equals/Swap` e serializzazione. In `Advanced.cs`/`Analysis.cs` usano ora il runtime C:
`Outliers` (indici via `gmb_ts_outliers`, allineato a VM/C/C99), `RollingRegression`
(`gmb_ts_rolling_regression`), `KMeansCluster` (`gmb_kmeans_max` deterministico, ordinato),
`MaxDrawdown`/`ConditionalVaR` (`gmb_analysis_extra.c`), `MaxReturn` (via `gmb_anf_max`);
restano `AutoCorrelation` (MathNet, non usata dal runtime) e `SubtractRowVector` come
orchestrazione. In `Stats.cs`/`StatsCommon.cs`/`HypothesisTests.cs`: `MvGaussLogPdf/Pdf`,
`MvStudentPdf`, `CopulaClayton/Gumbel/FrankCdf` → kernel C `gmb_mv_*`/`gmb_copula_*`;
`ZTestOneSample` → `gmb_stf_ztest`; rimossi gli helper privati managed morti
(`SkewTestZ`, `KurtosisTestZ`, `NcTTilde`, `PearsonPValue`, `MvPrepare`, `StudentResult`,
`HypergeometricProbability`, `KolmogorovSmirnovInsideProbability`, `EvaluatePolynomial`,
`SampleVariance`) e gli `using MathNet` residui in quei file.

## commonlib/ — utility CommonLib senza riferimenti (4 file, 204 righe)

Spostate dopo la deprecazione di CommonGraphics (erano referenziate solo da codice
archiviato lì): `AudioUtils.cs` (envelope/MIDI, ora in `gmb_audio.c`), `GraphicsUtils.cs`
(conversioni RGB), `Numerics/NumericalGradientObjective.cs` (gradiente numerico, ora in
`gmb_math.c`), `Screens/DisplayModeInfo.cs` (record display mode). Zero riferimenti nel
codice compilato.

## graphics/commongraphics/ — motore grafico/SDL gestito CommonGraphics (42 file, 39 `.cs` / 12.983 righe)

`CommonGraphics` era il motore grafico, console SDL, audio, font, tastiera e Vulkan gestito
(`GraphicsManager` partial + `SdlGraphicsService`, `AudioManager`/`SdlAudioService`,
`SdlConsole`/`SdlManager`/`SdlRenderer`/`SdlContext`, `Fonts`, `Screens`, `Keyboard`,
`Vulkan`, `Clipboard`, shader); era anche il fallback del vecchio `GMB_GFX_C=0`. Il motore
C unico (`libgmb_gfx`: `gmb_graphics*`, `gmb_gfx_input/present`, `gmb_tui_*`,
`gmb_gfx_vulkan`, `gmb_audio*`, `gmb_sdl_*`) è il default dal 2026-10 e copre tutte le
funzioni usate dai 4 backend.

Migrazione 2026-12-15:
- façade C-backed ancora vive spostate in `common/CommonLib/Graphics/`:
  `GfxWindowManager.cs` (`PixelWindow`/`GfxWindowManager`, P/Invoke `gmb_window_manager_*`,
  `gmb_winstmt_*`, `gmb_managed_window_*`; `CharWidth/Height` dalle metriche testo C) e
  `GfxWmNative.cs`; `CommonLib/Consoles/Terminal/{EscapeSequences,ITerminalBuffer}.cs`
  (consumatori morti di `SdlConsole`) spostati qui in `Terminal/`;
- C runtime: `gmb_gfx_resolve_color_argb/rgba` (COLOR finestre PIXEL),
  `gmb_gfx_collide_all` (COLLIDE(id) come VM-C), `gmb_gfx_collide_batch` usato da
  `CGfxGraphicsService`, coda eventi finestra `gmb_gfx_input_push_window/poll_window`
  (Close=0, Resize=1, Quit=2, Paste=8) alimentata dalla pump SDL e drenata in
  `CGfxInputService` → `IlRuntime.DispatchCGfxWindowEvents` (`ON WINDOW ... OF 0`);
- `IlRuntime`/PCode: rimosso il fallback `SdlGraphicsService`/`GraphicsManager`/`SdlManager`
  e l'env `GMB_GFX_C`; `PrepareGraphicsHost` usa sempre i servizi C; `PCodeGraphics` usa
  sempre `CGfxGraphicsService` (CHART.SAVE via `gmb_gfx_chart_save`, matrici 3D no-op come
  IL, `COLLIDE(id)`/`COLLIDEBATCH`/`COLORE` dal runtime C); audio PCode via `IAudioService`
  (`CGfxAudioService.SoundOnVoice` → `gmb_audio_sound_voice`); mouse delle finestre PCode
  instradato dal drain C (`PCodeProcessor.OnCGfxMouseEventPCode`); pixel window
  `CommonLib.Graphics`;
- rimossi `CommonGraphics.csproj` da `GMBasicSharp.slnx` e i `ProjectReference` da
  `CompilerCli`, `Executor`, `IlBackendCodegen`, `IlBackendRuntime` e `Freshness` del
  runner IL.

Verifica: build C# verde (`CommonLib`, `CompilerCli`, `Executor`, `test_ilrun`,
`IlBackend.Tests`); selfcheck C `gmb_gfx_input_selfcheck` (OK), `gmb_gfx_draw_selfcheck`
(39 check), `gmb_gfx_collide_pixels_selfcheck` (30 check) verdi; MiniTest mirati 4 gambe
(`graphics/graphics_all`, `graphics/collections`, `graphics/sprite_collide_parity`,
`graphics/gfx_surface_parity`, `graphics/canvas_core`, `graphics/headless_nonblocking`,
`graphics/chart_config`, `graphics/chart_draw`, `graphics/chart_financial`,
`graphics/coord_space`, `tui/window_parity`, `tui/mouse_parity`,
`windows/window_events_matrix`, `audio/sound_play`, `audio/sound_then_assign`,
`chart/chart_all`, `joy/basic`, `mouse/mouse_all`, `fonts/fonts_all`) verdi.

## ui/clipperlib/ — emulatore Clipper/TUI gestito (79 file, 15.692 righe)

`ClipperLib` era l'emulatore console xBase/Clipper e il toolkit widget gestiti (App,
Clipper, Controls, Inputs; 78 `.cs` + `ClipperLib.csproj`), usato dai backend gestiti
(IL/PCode) per TUI, finestre, prompt/messaggi e costanti tasto/mouse.

Il motore è nel runtime C (`gmb_tui*.c` 147 export, `gmb_tui_windowstmt.c` 46,
`gmb_tui_clipper.c` 165, `gmb_tui_drawapi`, `gmb_window_manager_*`): VM/C e C99Native lo
usavano già; IL e PCode hanno poi deleghato i widget a `UiAdd*`→C e le finestre a
`gmb_window_manager_*`. La migrazione (2026-12-15) ha spostato in
`common/CommonLib/Consoles/Tui/` le sole façade ancora vive, tutte C-backed:
- `TuiWindowManager.cs` — `WindowManager`, `ManagedWindow`, `TileGrid` (P/Invoke
  `gmb_window_manager_*`/`gmb_managed_window_*` via `ClipperWmNative`), `FrameStyle`,
  `WindowState`, `SnapZone`;
- `TuiTheme.cs`, `TuiControlStyle.cs` — proxy C (`gmb_theme_named`/`gmb_ui_*`) via `NativeTheme`;
- `TuiPrimitives.cs` — `ScreenRect`, `KeyConstants`, `KeyModifiers`, `UiEvent`/`UiKey`/`UiMouse`,
  `MouseAction`, `TuiKeyMapper` (stessi valori `GMB_K_*` del C);
- `TuiClipperState.cs` — stato minimo di render (`Buffer`, `RenderHook`, messaggio/prompt)
  e `TuiWidgetPainter` (`gmb_tui_draw_control`).

Rimosso il `ProjectReference` da `IlBackendRuntime.csproj` e da `GMBasicSharp.slnx`, tolta la
voce dal `Freshness` del runner IL. Nessun riferimento residuo nel codice compilato
(solo commenti storici).

Verifica (2026-12-15): sweep `tui/`, `controls/`, `console/`, `windows/`, `ui/`, `clipper/`
— C99Native 160 PASS / 0 FAIL / 8 SKIP (gli 8 interattivi esclusi per progetto); parità
gestita 120/124 file verdi. I 4 fallimenti residui (`console/input_order_parity` timeout IL,
`controls/layout_anim` VMC, `controls/ui_golden` PCode, `controls/ui_inspector` PCode) sono
pre-esistenti e identici su `origin/main` (`eedef39f`). `controls/ui_textview.bas` aveva
l'oracolo sul byte UTF-8 `CHR$(226)` invece del carattere `│` (U+2502): corretto l'assert,
PASS su `cc` e `zcc` (A/B).

## ai/knowledge/ — wrapper BrainVault builder morto (1 file, 47 righe)

`BrainVaultBuilder` era il wrapper `BuildBrainVault`/`BuildFromCommandsTxt` attorno a
`BrainVault` per CodeGenLoop/CLI: zero chiamate nel repo (nemmeno per reflection). La
funzione BASIC `AI.BRAINVAULTBUILD` è implementata in `IlRuntime.BrainVaultBuild` con la
stessa sequenza (pagine → WritePages → IndexTo → BrainRegistry.Register), quindi la copia
managed è stata deprecata l'2026-12-11. Restano vivi `BrainVault`, `BrainRegistry` e
`IlRuntime.BrainVaultBuild/Query/Write`, coperti da `BrainVaultTests`/`AgentBrainScopeTests`.

## database/speed/ — storage gestito e utility di SPEED (14 file, 1.574 righe)

Motore KV gestito (`Memtable`, SSTable, Bloom filter, WAL, compattazione, cursori) rimasto
orfano dopo la migrazione di SPEED al runtime C (2026-12-01, `NativeSpeed` → `gmb_db_speed_*`
in `libgmb_db`). Da allora memtable, WAL, SST, cursori, indici e manifest vivono **solo** nel
C: la façade `Basic.Databases.Speed.Database` è un ponte P/Invoke e il formato su disco lo
legge/scrive il motore C.

Verifica con cui è stato dichiarato morto (2026-12-05): zero riferimenti fuori dal grappolo
`Memtable`/`Sst*`/`Compactor`/`Wal`/`TransactionState`/`DatabaseIterator`/`BloomFilter`/
`SpeedDatabaseLock`/`ByteArrayEqualityComparer`/`DataTypeExtensions`; `Memtable` compariva nei
file vivi solo in due commenti. `DatabaseIterator` (il lettore SST) non era istanziato da
nessuno.

Dal 2026-12-11 (commit "SPEED: utility e metodi morti deprecati") si sono aggiunti:
- `Helpers.cs` (80) — `ImmutableArrayEqualityComparer` con solo auto-riferimenti e le
  estensioni `Sum`/`Average` su `IEnumerable<decimal?>` mai usate;
- `Database.RowCounts.cs` (12) — `RebuildManifestRowCounts`, il conteggio lo mantiene il C;
- i metodi `ForceFlushTableSync` (flush globale via `FlushDurability`) e
  `ValidateIntegrityQuick` (alias di `ValidateIntegrity`) rimossi dai partial `Database`.

Restano vivi in `GMBasicSharp/modules/Database/SPEED/`: `NativeSpeed` (P/Invoke), `Database`
(façade), `Manifest` (formato del manifest, letto anche dal C), `Config`,
`SpeedRecordJson`, `SpeedQueryPlan`, `SpeedDurabilityMode` e i partial di `Database`.

## database/dbf/ — storage gestito di DBF (26 file, 13.170 righe)

Motore DBF interamente gestito (`DbfEngine`, `DbfFile`, parser/scrittore campi, MEMO,
indici NTX/NDX/CDX/MDX, cursori, schema manager, replication log/applier, versioning,
aggregati) **eliminato** dal commit `9a5a10e1` ("DBF: elimina il motore gestito (26 file);
CREATE/EXPORT/IMPORT sul C") dopo la migrazione al motore C di `native/gmb_db_c`
(`DbfEngine.c`, `gmb_dbf.c`, `gmb_dbf_index.c`, `DbfFile.c`, … dentro `libgmb_db`).
Qui è conservato come riferimento storico, ricostruito dal commit padre `9a5a10e1^`.

Da allora lo storage DBF vive **solo** nel C: la catena C# è
`NativeDbf`/`NativeDbfEngine` (P/Invoke) + `DbfDriver` (driver RDD), `DbfDurabilityMode`
(enum) e i servizi (`DatabaseService.Native`, `IlRuntime`); parser, formati su disco,
indici, MEMO e transazioni li leggono/scrive il motore C.

Nessun file di questa cartella è compilato: non appartiene a un progetto (`GMBasicSharp/`),
non è referenziato e non entra nella build.

## database/isam/ — WAL/repair/checksum, replication, schema, header e format policy gestiti di ISAM (18 file, 2.417 righe)

`WriteAheadLog` (720), `WalLogSummary` (86), `IsamRepair` (127) e `IsamPageChecksum` (83)
erano il recupero WAL, la riparazione offline e il checksum delle pagine B+ scritti in C#.
Il motore ISAM è nel C dal 2026-12-05 (`native/gmb_db_c/src/isam/`), e le stesse funzioni
erano già portate 1:1 (`WriteAheadLog.c`, `IsamRepair.c`, `IsamPageChecksum.c`) ed esportate
da `libgmb_db`.

Dal 2026-12-10 (commit "ISAM: toolkit offline → P/Invoke C") `IsamOfflineToolkit` è un
client diretto:
- `RecoverWal` → `IsamOfflineToolkit_RecoverWal`
- `Repair` → `IsamOfflineToolkit_Repair` (prepare WAL+header, open, `Engine_Reindex`)
- `InspectPage` → `IsamPageChecksum_TryValidate`
Le P/Invoke vivono in `NativeIsam` (`gmb_db`), l'unico ponte ISAM. Nessun riferimento di
codice resta ai 4 file, che quindi non entrano più nella build.

Con la stessa ondata (`replication/`, 2026-12-10, commit "ISAM: replication → P/Invoke C")
anche il cluster di replica TCP è deprecato: `ReplicationTcpShipper`, `ReplicationTcpReceiver`,
`ReplicationTcpProtocol`, `ReplicationLogEncoding`, `ReplicationLogLine`,
`ReplicationLogFollower`, `ReplicationApplyState`, `ReplicationShipState`,
`ReplicationSchemaMetadata` (9 file, 749 righe). `ShipReplicationTcp` chiama
`ReplicationTcpShipper_ShipOnce` (stessi HELLO/ACK/offset/checkpoint del mittente C#);
la ricezione era già `gmb_db_isam_replication_recv` via `NativeIsamEngine.ReplicationRecvTcp`.
Il motore C ha i port 1:1 in `native/gmb_db_c/src/Replication/`.

Verifica: `IsamNativeEngineTests` 5/5 (recover/repair/inspect, validazione argomenti e
`ShipReplicationTcp` end-to-end su un receiver loopback che verifica HELLO/ACK/2 righe/BYE)
+ `DbfNativeEngineTests` 3/3 che usano `ReadSnapshot`/`OpenEngine`/`BuildMinimalUdt`
(restano managed: schema e UDT sono tipi del runtime, non del formato su disco).

Con la migrazione dello **schema** (2026-12-10, commit "ISAM: schema ISCH dal motore C")
`ReadSnapshot` non deserializza più l'ISCH in C#: `IsamOfflineToolkit_SchemaJson` (C) legge
il blocco e lo rende come JSON, e il runtime lo converte in `Config.IsamSchema`. Deprecati
`SchemaManager` (460), `RecordMetadata` (19) e `IsamSlowOpLog` (69 — già senza riferimenti).

Con la pulizia dell'**header** (2026-12-10, commit "ISAM: header C, niente marshal gestito")
`ReadSnapshot` non legge più `Config.FileHeader` in C#: magic e header sono validati dal
motore C dentro `IsamOfflineToolkit_SchemaJson` (`IsamFileHeader_Read` /
`IsamFileHeader_ValidateMagic`), e `IsamFileSnapshot` è diventato
`(FilePath, Schema, FileSize)` senza `Header`. Deprecato `MarshalHelper` (71), l'ultimo uso
(`ReadStructure<FileHeader>`).

Con la stessa pulizia (2026-12-10, commit "ISAM: layout fisico solo nel C") `Config` non tiene
più la copia managed del formato file: rimossi da `ISAM/Constants.cs` la struct
`Config.FileHeader`, `MagicBytes`/`MagicString`, `HeaderSize`, `FormatVersion`,
`FileHeaderFieldsPrefixSize`, `RecordStatusActive`/`RecordStatusDeleted` e `MaxKeysInNode`
(153 righe; gli stessi valori vivono in `native/gmb_db_c/include/gmb_db_port.h`). Deprecata
`IsamFormatPolicy` (33), l'unico residuo che leggeva `Config.FileHeader.Version`.

## database/locks/ — lock manager gestito (6 file, 922 righe)

`CrossProcessLockManager`, `IntraProcessLockManager`, `LockManagerBase`, `ILockManager`,
`DeadlockMonitor` e l'enum `LockingStrategy` erano il vecchio lock manager di processo/
cross-process. Il locking dei formati su disco è nel motore C (`isam`/`dbf`/`speed` usano
lock/flock e il WAL), e il runtime RDD usa il proprio `Basic.Databases.Rdd.LockManager`
(ancora vivo): il cluster `modules/Database/Locks/` non aveva più riferimenti di codice.
L'unico uso residuo era una riga morta in `PCodeProcessor.Syscalls` (`lockMode` calcolato
e mai passato a nessuna open), rimossa con questa pulizia (2026-12-10, commit "DB: lock
manager gestito deprecato"). Nessun file compilato.

## database/support/ — utility DB senza riferimenti (3 file, 172 righe)

`LruCache` (132), `DeadlockException` (21) e `LockTimeoutException` (19) erano utility del
vecchio layer DB gestito rimaste senza alcun riferimento dopo le migrazioni (il caching e
la gestione dei lock/deadlock sono nel motore C e nel `Rdd/LockManager` vivo). Deprecati il
2026-12-10 (`git grep` zero riferimenti in `GMBasicSharp/`, `REPL/`, `tools/`); build
`Databases`/`AI.Tests`/`Database.Native.Tests` verde.

## database/sqlite/ — TestSql helper senza riferimenti (1 file, 59 righe)

`TestSql` era un helper xUnit per aprire `SqlDriver` (`Basic.SQLite.TestSql`), sostituito
dai setup diretti dei test e mai referenziato (zero `using`/chiamate nel repo). Deprecato il
2026-12-10.

## database/vectordb/ — storage gestito di VectorDB (17 file, 2.279 righe)

Motore vettoriale gestito (`SqlVectorSchema`, `SqlVectorIndexer`, `SqlVectorSearch`,
`SqlVectorFts`, `SqlVectorModelGuard`, `VectorHnswIndex`, `ReciprocalRankFusion`,
`TextChunker`, `SqlConnectionLocks`, `VectorMetadataJson`, `VectorSearchFilter`,
`VectorSearchOptions`, `VectorSearchJson`, `BertWordPieceTokenizer`, `VectorMetric`,
`DocumentMetadata`, `HybridSearchOptions`)
**eliminato** dai percorsi compilati dopo la migrazione di `AiVectorRuntime` al motore C
(2026-12-10, commit "VectorDB: storage vettoriale sul motore C"): schema, chunking,
embedding, indice HNSW, FTS5, RRF, query audit e purge vivono **solo** in
`native/gmb_runtime_c` (`gmb_rag*.c`, `gmb_vectordb.c`, `gmb_vecquant.c`, dentro
`libgmb_runtime_core`).

`BertWordPieceTokenizer` è stato deprecato con la migrazione P/Invoke dei provider ONNX
(2026-12-10, commit "VectorDB: provider ONNX → P/Invoke libgmbonnx"): `OnnxEmbeddingProvider`
e `OnnxCrossEncoderReranker` ora chiamano `gmb_onnx_embed`/`gmb_onnx_rerank` di
`libgmbonnx`, che contiene ORT (C API) e il tokenizer WordPiece di LLMToken — **una sola**
implementazione (§0bis). La conformità del tokenizer C contro l'oracolo HF
(`tokenizer_golden.json`) è coperta da `LLMEnv/LLMToken/llmtoken_wordpiece_selfcheck.c`;
il vecchio golden test C# è stato rimosso insieme all'implementazione managed.

Con la stessa ondata (2026-12-10, commit "VectorDB: reranker/fixture → P/Invoke C,
VectorMath sfoltito") anche `KeywordReranker.Score` (`gmb_rag_keyword_score`) e
`FixtureEmbeddingProvider.Embed` (`gmb_fixture_embed`) sono client del runtime C: lo score
lessicale e l'hash FNV/sin non hanno più una copia managed. `VectorMath` conserva solo
`Normalize`/`CosineSimilarity` (usati dai provider HTTP); SQ8, blob e metriche di ricerca
erano già solo nel C, quindi `VectorMetric` è deprecato e `VectorSq8Tests` rimosso (la
copertura SQ8 resta nei MiniTest `vectordb/sq8quant`/`sq8params`).

La catena C# viva è: `AiVectorRuntime` (API managed) → `NativeVectorRuntime` (P/Invoke a
`gmb_rag_*`/`gmb_aiv_*`) per lo storage; `RagContextBundle`/`RagAskPipeline` restano il
pipeline managed (LLM completer, formattazione del context) ma consumano gli hit del JSON C.
Restano vivi in `GMBasicSharp/common/Databases/VectorDB/` i **contratti e i provider**, non
lo storage: `IndexTextOutcome`, `VectorSearchResult`, `VectorMetric`, `VectorSettings`,
`ChunkingOptions`, `DocumentMetadata`, `HybridSearchOptions`, `IEmbeddingProvider` e le
implementazioni (`Fixture`, ONNX — ora client P/Invoke del runtime C),
`IReranker`/`KeywordReranker`/`RerankerScoring` (score Keyword dal C), `VectorMath`
(solo `Normalize`/`CosineSimilarity`, usati dai provider), `EmbeddingProviderResolver`.

`DocumentMetadata` e `HybridSearchOptions` erano contratti puramente managed dell'API C#
(schema metadati e knob RRF) senza più consumatori dopo la migrazione: il motore C riceve
il metadata come **stringa JSON** (`rag_parse_meta`) e i knob di ricerca come parametri
scalari, quindi non esistono tipi C equivalenti da cui fare P/Invoke. Deprecati il
2026-12-10 (commit "DB: pulizia contratti morti").

La guardia d'integrità del modello (digest per collection) è rimasta una **policy managed**
(`AiVectorRuntime.GuardNativeModel`, stesso digest `ModelVersion`+dimensioni di
`SqlVectorModelGuard`) ma lo **storage** è nel C (`gmb_rag_model_info` /
`gmb_rag_set_model_digest`: backfill del digest e della `model_version`, rifiuto su mismatch).

Isolamento `:memory:`: un alias SQL su `Data Source=:memory:` diventa un DB C dedicato
`mem:<alias>#<driverId>` (`gmb_rag_open_memory`/`gmb_rag_reset_memory`); il letterale
`":memory:"` resta il DB storico delle gambe C. Questo ha permesso di eliminare le
connessioni SQLite managed tenute in vita solo per il vettoriale.

Verifica: `AI.Tests` — `AiVectorRuntimeTests` 15/15, `VectorModelDigestTests` 5/5 (guardia
portata), `OnnxEmbeddingProviderTests` 4/4 (i due nuovi test verificano l'errore esplicito
del backend C con modello invalido), `RerankerTests`/`RagAskPipelineTests`/
`RagContextBundleTests`/`FtsDiacriticsTests`, più ingestion/BrainVault/MultiBrain/Enricher
(70 test mirati verdi) e le classi che usano il fixture (EvalHarness/RagAgentLoop/RagBuild/
ProviderServer/ProviderPersistence/AgentBrainScope, 58/58).
I test che esercitavano il motore gestito sono stati riscritti sulla API pubblica
(`AiVectorRuntime`) o rimossi quando coprivano solo internals ora in C (SQ8, HNSW, FTS).

Nessun file di questa cartella è compilato: non appartiene a un progetto (`GMBasicSharp/`),
non è referenziato e non entra nella build.

Ripristino: `git log --follow -- <file>` (la storia è conservata dal `git mv`).

## commonlib/collections/ — collezioni CommonLib sostituite dal runtime C (13 file, 4.212 righe)

Implementazioni managed storiche archiviate (le classi pubbliche CommonLib restano vive come
wrapper P/Invoke sulla lib piatta `gmb_collections_flat`, stessa sorgente delle gambe C):
- `HyperLogLog.cs` (289): sketch HLL, xxHash64, payload canonico e serializzazione →
  `gmb_hll_*` (`gmb_hll.c`), wrapper `gmb_colf_hll_*`.
- `Trie.cs` (286): albero di prefissi + lista companion in ordine di inserimento →
  `gmb_coll_trie_*` / `gmb_collections_create(11)` (`gmb_collections.c`), wrapper
  `gmb_colf_trie_*`. Il kernel C è stato reso fedele a CommonLib (byte arbitrari
  case-sensitive, `FindAll("")` = tutte le parole, `Clear` libera anche l'albero).
- `SparseSet.cs` (175): dense/sparse set → `gmb_sparseset_*`
  (`gmb_collections_extra.c`), wrapper `gmb_colf_sparseset_*`; aggiunto
  `gmb_sparseset_capacity` per `Capacity`.
- `BinaryIndexedTree.cs` (158): Fenwick `Query/QueryRange/Update` → typeCode 10
  (`gmb_coll_bitree_*`), wrapper `gmb_colf_bitree_*` (valori double, costruzione con
  update sequenziali come il managed).
- `ConsistentHash.cs` (224): anello, repliche virtuali, MurmurHash2 e ricerca binaria →
  `gmb_hashring_*` (`gmb_collections_extra.c`), wrapper `gmb_colf_hashring_*`; rimossa la
  copia managed `MurmurHash2`.
- `CircularQueue.cs` (181): buffer circolare (capacità, overflow, ordine, dequeue/peek) →
  typeCode 20 (`gmb_coll_enqueue/dequeue/peek/at`), wrapper `gmb_colf_ring_*`; i valori
  generici T sono mappati a token double nel bridge C#.
- `BinaryHeap.cs` (225): heap binario con comparatore callback →
  `gmb_heap.c` (`gmb_heap_*` token double + `gmb_heap_cmp_fn`), wrapper `gmb_colf_heap_*`.
- `OrderedSet.cs` (41): insieme ordinato su `object?` → typeCode 3, wrapper
  `gmb_colf_set_*`; indice managed per l'uguaglianza di `object?`.
- `Timeline.cs` (171): timeline ordinata per chiave `DateTimeOffset` (UTC ticks) →
  typeCode 18 con chiavi int64 (ordinamento esatto anche oltre 2^53), wrapper
  `gmb_colf_timeline_*`.
- `Cache.cs` (245): TTL, scadenza, capacity FIFO e pulizia nel kernel C typeCode 16
  (`gmb_coll_cache_set/cleanup/capacity`), wrapper `gmb_colf_cache_*`; timer managed solo
  per invocare la pulizia.
- `RedBlackTree.cs` (599) e `BPlusTree.cs` (649): mappe ordinate su kernel C typeCode 9/26
  con comparatore `IComparer<TKey>` callback (`gmb_coll_set_key_cmp`), wrapper
  `gmb_colf_map_*` e `NativeMap<TKey,TValue>` condiviso.
- `Graph.cs` (969): tutti gli algoritmi sul grafo C (`gmb_graph.c` + `gmb_graph_alg.c`,
  inclusi Floyd-Warshall, closeness e A* con euristica callback), wrapper
  `gmb_colf_graph_*`; id stringa interno ↔ TNode.
Bridge C#: `GMBasicSharp/common/CommonLib/Collections/CollectionsNative.cs`,
`NativeCallbacks.cs`, `NativeMap.cs`.
Verifica: `CollectionsCBackedTests` 13/13; `AI.Tests.GraphAlgorithmsTests` 16/16; MiniTest
`collections/*` (mappe, timeline, cache, heap, set, graph, default, typed) e
`graph/functions`, `graph/graph_container_helpers` verdi su IL/PCode (output identico).

## commonlib/http/ — client HTTP, utility e parser C# sostituiti dal runtime C (14 file, 2.327 righe)

- `HttpClientHelper.cs` (324): client HTTP su `System.Net.Http.HttpClient`/`SocketsHttpHandler`
  → wrapper P/Invoke della lib piatta `gmb_network_flat` (`gmb_ntf_request` →
  `gmb_net_http_request_url` in `gmb_network.c`, che restituisce anche l'URL effettivo dopo
  i redirect). `FetchResult`/`HttpOptions`/`CookieJar` restano l'API pubblica CommonLib, con
  `CookieContainer` per istanza e cattura dei `Set-Cookie`; `PerformRequestAsync` esegue la
  chiamata C su `Task.Run` per non bloccare il GPM. Parsing/raggruppamento header risposta e
  estrazione `Set-Cookie` → `gmb_http_headers_parse`/`gmb_http_extract_set_cookies`
  (`gmb_http_parse.c`, wrapper `HttpProtocolNative`); `CookieContainer` resta il parser
  delle attribuzioni cookie richiesto dall'API pubblica.
- `HttpRange.cs` (122): parse `Range` → `gmb_http_parse_range` (fix C condiviso: multi-range
  rifiutato come da contratto; `ReadSlice` resta I/O managed).
- `HttpCompression.cs` (87): negoziazione `Accept-Encoding` e compressione br/gzip →
  `gmb_http_pick_encoding`/`gmb_http_ctype_is_compressible`/`gmb_http_compress_body`
  (queste ultime esposte dal server C condiviso, qualità brotli 5 come il server).
- `HttpSecurity.cs` (72): header di sicurezza e IP allow/block CIDR →
  `gmb_http_security_header`/`gmb_http_ip_allowed` (tabella unica C).
- `FileUpload.cs` (63): whitelist estensione, Magic sniff, nome sicuro →
  `gmb_upload_allowed_extension` (nuovo, in `gmb_encoding.c`), `gmb_upload_detect_type`,
  `gmb_upload_safe_name`.
- `BrowserPresets.cs` (66): tabella preset browser rimossa dal managed → wrapper di
  `gmb_net_preset_headers` (tabella unica C usata dal client).
- `RequestParser.cs` (209): parser HTTP/1.1 incrementale (request line, header, query, body
  Content-Length) → `gmb_http_parser_*` in `gmb_http_parse.c` (esportato da
  `gmb_runtime_core`), wrapper `HttpProtocolNative.cs`.
- `RequestBodyParser.cs` (101): form-urlencoded e multipart/form-data → parser unico C
  `gmb_http_form_parse_body` / `gmb_http_multipart_parse_bin` (file con lunghezza binaria
  esplicita, anche NUL); `gmb_network.c` e i backend C delegano allo stesso parser. Rimossa
  la dipendenza managed `HttpMultipartParser` da `CommonLib.csproj`.
- `HttpStreamSink.cs` (183): framing chunked, frase di stato e filtro header di framing →
  `gmb_http_reason_phrase`/`gmb_http_build_chunked_head`/`gmb_http_format_chunk_prefix`/
  `gmb_http_is_framing_header` in `gmb_http_parse.c`; il sink resta solo trasporto Stream.
- `HttpServerCertificate.cs` (61): risoluzione PEM (cert+chiave stesso file o chiave
  accanto) / fallback PKCS#12 → `gmb_http_cert_resolve` (condivisa con `ssl_load_cert` del
  server C); X509Certificate2 costruito dal wrapper managed.
- `ArchiveFetcher.cs` (104): download via `gmb_archive_download` → motore `gmb_fetch`
  (curl, progress/cancel callback), verifica SHA-256 via `gmb_fetch_verify_file`,
  estrazione `.zip/.tar.gz/.tgz/.tar/.gz`/file singolo via `gmb_archive_extract`
  (nuovo `gmb_archive.c`, ZIP/TAR/GZIP con path-safe). Resta in C# solo l'orchestrazione
  del temp di `FetchArchiveAsync`.
- `BspCompiler.cs` (528): compilatore completo `.bsp` (direttive/IMPORT/MODEL/AUTHORIZE,
  layout/sezioni/partial, `@RenderSection`, `@Html.Encode/Raw`, `@Model.Prop`, anti-XSS,
  `RENDERBODY/RENDERCOMPONENT`, stringhe BASIC con `CHR$(34)`) → `gmb_bsp_compile_page`
  in `gmb_bsp_page.c` (nuovo file C, esportato da `gmb_runtime_core`), wrapper `BspNative.cs`.
- `BspRuntime.cs` (204): ETag debole FNV-1a, matching `If-None-Match`, gzip e
  `AcceptsGzip` → `gmb_http_etag_weak`/`gmb_http_etag_matches`/`gmb_http_accepts_gzip`/
  `gmb_http_gzip_fast` in `gmb_http_parse.c`. La cache dei chunk P-Code (array managed) e la
  selezione motore restano facciata API managed.
- `BspSessionManager.cs` (203): ciclo di vita sessioni (id random 32 hex, cookie GMBSESSION,
  timeout ms, scadenza, destroy, cleanup, snapshot) → `gmb_http_session_store_*` in
  `gmb_http_session.c`; restano in managed la cache dei `JsonObject` vivi e l'adapter
  `ISessionPersistence` (SQLite).
Verifica: `HttpClientCBackedTests` 4/4; nuovi `HttpUtilsCBackedTests` 3/3; `HttpSecurityTests`
6/6; `FileUploadTests` 3/3; `IlHttpFetchTests`/`HttpGpmTests` verdi; `HttpParserCBackedTests`
3/3 + `HttpSessions*`/`IlHttpFetchTests`/`HttpUtils*`/`HttpClient*` 15/15; nuovi
`HttpStreamCBackedTests` 2/2 + `HttpTlsServerTests`/`HttpSessionsServerTests` 5/5; nuovi
`ArchiveFetcherCBackedTests` 3/3 (SHA-256, zip/tar.gz/gz/file, download HTTP locale);
`BspAntiXssCompilationTests` + sezioni/partial/Model e pagine Security/MVC 13/13;
`BspRuntimeCBackedTests` 1/1; `SessionStoreCBackedTests` + `HttpSessionsTests` +
`SqliteSessionStorageTests` 5/5.
**Superficie rimasta managed (API/modelli/bridge):** `HttpConfig`, `HttpOptions`/`HttpHeaders`/
`CookieJar`, `HttpRequest`, `HttpPostedData` (DTO), `HttpSessions`/`SessionStores` (facade di
processo), `BspC` (bridge P/Invoke), i bridge `*Native.cs`; nessuna logica di protocollo HTTP
duplicata.

## commonlib/mouse/ — MouseInput C# sostituito dal kernel C (1 file, 180 righe)

`MouseInput.cs` gestiva in managed stato, parser SGR, coda `ConcurrentQueue`, limiti e
sequenze ANSI. Il kernel condiviso esisteva già in `gmb_mouse_input.c` / `gmb_mouse_input.h`
(compilato in `gmb_runtime_core`): `MouseInput` è ora un wrapper P/Invoke tramite
`Mouse/MouseNative.cs`; resta in C# solo il thread di trasporto che legge stdin e chiama
`gmb_mouse_input_process`, con un lock sul bridge per la thread-safety della vecchia coda
concorrente. Verifica: nuovo `MouseInputCBackedTests`; build standard verdi.

## commonlib/text/ — RegexWrapper morto e WebEncoding sul runtime C (2 file, 171 righe)

- `RegexWrapper.cs` (103): `CommonLib.Text.RegexWrapper`/`RegexMatchWrapper` non era
  referenziato da alcun file del repository; la regex viva è `Basic.RegexNative.RegexWrapper`
  (PCRE2 via `gmb_regex_*`, condivisa con le gambe C). Archiviato come codice morto.
- `WebEncoding.cs` (68): `CoreHtmlEncode`/`CoreUrlEncode`/`CoreJsEncode` erano l'ultima copia
  managed degli encoder; ora wrappano `gmb_html_encode`/`gmb_url_encode`/`gmb_js_encode`
  (`gmb_encoding.c`, esportati da `gmb_runtime_core`) tramite `WebEncodingNative.cs`.
  Verifica: nuovo `WebEncodingCBackedTests`; test `Strings_HtmlEncode`/`UrlEncode`/`JsEncode`
  verdi.

## commonlib/validation/ — SecurityValidation sul runtime C (1 file, 62 righe)

`SecurityValidation.cs` (`IsRequired`/`IsEmail`/`IsUrl`/`IsCreditCard`/`IsLengthBetween`)
delegava a una copia managed delle regole già in `gmb_validation.c`: ora è un wrapper
P/Invoke tramite `SecurityValidationNative.cs` su `gmb_validation_*` in `gmb_runtime_core`.
Verifica: `SecurityValidationTests` 21/21 verdi.

## commonlib/compression/ — CompressionUtils C# sostituita dal runtime C (1 file, 238 righe)

`CompressionUtils.cs` usava `System.IO.Compression` (gzip/deflate/brotli/zlib),
BouncyCastle (bzip2) e `System.IO.Compression.ZipFile`; ora è un wrapper di
`NativeCompress` → `gmb_compress.c` (`gmb_compress_algo`/`gmb_decompress_algo`,
`gmb_compress_b64`/`gmb_decompress_b64`, `gmb_zip_create`/`gmb_unzip_files`/`gmb_zip_list`).
Supporta GZIP/DEFLATE/BROTLI/ZLIB/BZIP2/ZSTD/LZ4/XZ, `CompressString`/`DecompressString` e
ZIP create/extract/list; `NativeCompress` espone le ABI binarie e ZIP.
Verifica: nuovo `CompressionCBackedTests` 2/2 (round-trip tutti i codec + ZIP).

## commonlib/clipboard/ e commonlib/memory/ — ClipboardService e SystemMemory sul runtime C

- `ClipboardService.cs` (18): fallback in-memory → wrapper `gmb_clipboard_get_buf`/
  `gmb_clipboard_set`/`gmb_clipboard_clear` (`gmb_console.c`, esportati da
  `gmb_runtime_core`), via `ClipboardNative.cs`; originale in
  `deprecated/commonlib/clipboard/ClipboardService.cs`.
- `SystemMemory.cs` (138): query memoria di sistema (macOS/Linux/Windows) → wrapper
  `gmb_mem_available_bytes`/`gmb_mem_total_bytes` (`gmb_sysinfo.c`), via
  `SystemMemoryNative.cs`; originale in `deprecated/commonlib/memory/SystemMemory.cs`.
Verifica: nuovo `ClipboardMemoryCBackedTests` 2/2.

## commonlib/media/ — ImageUtils e VideoUtils sul runtime C condiviso (2 file, 429 righe)

- `ImageUtils.cs` (282): codec PNG RGBA in-memory, resize/crop nearest e embedding
  percettivo → nuove API `gmb_image_*_rgba` in `gmb_image.c` + encoder
  `png_encode_rgba_bytes_mem` in `gmb_graphics_screenshot.c`, wrapper `MediaNative.cs`.
- `VideoUtils.cs` (147): info Y4M e frame RGBA in-memory → `gmb_video_info_ints`/
  `gmb_video_frame_rgba` in `gmb_video.c` (helper `video_load_frame_px` condiviso con
  `gmb_video_frame`).
Originali in `deprecated/commonlib/media/`. Verifica: nuovo `MediaCBackedTests` 2/2.

## commonlib/screens/ — PaletteManager sul runtime C condiviso (1 file, 119 righe)

`PaletteManager.cs` (registro built-in VGA16/VGA256/C64/C64CRT/C64Classic + 21 palette named
+ palette custom) usa il nuovo registro C thread-safe `gmb_color_palette_*`
(`gmb_color_palette.c`, esportato da `gmb_runtime_core`) tramite `PaletteNative.cs`;
restano managed l'API pubblica e `PaletteConverter` JSON. Originale in
`deprecated/commonlib/screens/PaletteManager.cs`.
Verifica: nuovo `PaletteManagerCBackedTests` 1/1.

## commonlib/format/ — FormatUtils sul runtime C condiviso (1 file, 638 righe)

`FormatUtils.cs`: maschere numeriche, token data/ora, sezioni, specificatori standard e
formattazione booleana passano al kernel C gia' presente `gmb_format.c`
(`gmb_fmt_value`, con nuovo kind `GMB_FMT_BOOL`, export piatti `gmb_fmt_value_alloc`/
`gmb_fmt_contains_datetime_tokens`/`gmb_fmt_is_boolean_format`/`gmb_fmt_next_datetime_token`)
tramite `FormatNative.cs`; in managed resta solo lo smistamento per tipo C# e l'API pubblica
(converter `DateOnly/TimeOnly/TimeSpan` -> seriale). Originale in
`deprecated/commonlib/format/FormatUtils.cs`.
Verifica: nuovo `FormatCBackedTests` 3/3; MiniTest FORMAT (sections, standard specifiers,
datetime canon, format_datetime, negative sign, numeric rounding, trailing literal) verdi su
IL/PCode con output identico all'oracolo.

## commonlib/text/ — StringUtils sul runtime C condiviso (1 file, 375 righe)

`StringUtils.cs` (LEFT/RIGHT/MID/INSTR/STR/CHARCOUNT/BYTECOUNT/TITLE/SENTENCE/PASCAL/CAMEL/
REPEAT/DUPLICATE/COUNT/WRAP/PADCENTER) delega ai kernel C `gmb_str_*`/`gmb_string_padc`/
`gmb_str_basic` (`gmb_strings.c`, `gmb_core.c`) tramite la nuova ABI piatta
`gmb_string_abi.c` (`gmb_str_abi_*`) e `StringUtilsNative.cs`; aggiornati `gmb_str_pascal`/
`gmb_str_camel` per separatori `' '`/`'_'` e case folding UTF-8. In managed restano l'API
pubblica e l'adattamento `decimal`/`char`. Originale in `deprecated/commonlib/text/StringUtils.cs`.
Verifica: nuovo `StringUtilsCBackedTests` 2/2; MiniTest stringhe (strings_all, left/right/mid/
len/lenb/instr, pad_parity, pad_utf8_asc, chr_unicode, ucase_lcase_unicode) verdi su IL/PCode
con output identico all'oracolo.

## commonlib/io/ — RandomRecordCodec sul runtime C condiviso (1 file, 210 righe)

`RandomRecordCodec.cs`: layout canonico RECORD (t/y/Y/i/I/f/l/d/c/sN packed little-endian),
`ParseDescriptor`, `RecordSize`, `Encode` e `Decode` vivono nel nuovo `gmb_record.c`
(`gmb_record_size_tokens`, `gmb_record_parse_descriptor`, `gmb_record_encode_tokens`,
`gmb_record_decode_tokens`) esportato da `gmb_runtime_core` e usato anche da
`gmb_file_put_record`/`gmb_file_get_record` (`gmb_file.c`, rimossi la copia duplicata del
codec); `RandomRecordCodec` e' wrapper via `RandomRecordNative.cs`, resta managed solo
l'associazione `Stream → LEN` e l'I/O su `System.IO.Stream` di Put/Get. Originale in
`deprecated/commonlib/io/RandomRecordCodec.cs`.
Verifica: nuovo `RandomRecordCodecCBackedTests` 3/3; MiniTest io/random_udt_record e
random_udt_record_toolong verdi su IL/PCode con output identico all'oracolo.

## commonlib/datetime/ — DateUtils sul runtime C condiviso (1 file, 304 righe)

`DateUtils.cs` (DATEADD/DATEDIFF/DATEVALUE/CTOD/CDOW/CMONTH/DTOC/EOMONTH/ISOWEEK/
DAYSINMONTH/ISLEAPYEAR/FIRSTDAYOFMONTH/UNIX/DATEFROMUNIX/clock) delega ai kernel C
`gmb_dt_*` di `gmb_datetime.c` tramite la nuova ABI piatta `gmb_datetime_abi.c`
(`gmb_dt_abi_datevalue/stod/dateserial/timeserial/dateadd/datediff/ctod/cdow/cmonth/dtoc/
dtos/date_string/time_string/free`) e `DateUtilsNative.cs`; aggiunte in `gmb_datetime.c` le
varianti checked (`gmb_dt_datevalue_checked`, `gmb_dt_stod_checked`,
`gmb_dt_dateserial_checked`, `gmb_dt_timeserial_checked`) e il wrapper `dateadd/datediff`
valida l'intervallo con `gmb_dt_interval_valid` prima di chiamare il kernel (niente errore
runtime su input non valido: il managed lancia l'eccezione attesa). In managed restano l'API
pubblica e la conversione OADate ↔ DateTime/DateOnly/TimeOnly. Originale in
`deprecated/commonlib/datetime/DateUtils.cs`.
Verifica: nuovo `DateUtilsCBackedTests` 2/2; MiniTest datetime (dateadd, datediff, dateedge,
dateserial, ctod, dtoc, dtos_stod, cdow_cmonth, isoweek, eomonth, unixts, date_time_canon,
time_hms, time_now, ymd/ymd2/ymd3) verdi su IL/PCode con output identico all'oracolo.

## commonlib/io/ — FileReadWriteUtils INI/JSONC sul runtime C condiviso (1 file, 621 righe)

`FileReadWriteUtils.cs`: `ReadValue`, `ReadSection`, `ReadSectionObject`, `WriteValue` e
`WriteSection` (parsing INI/JSONC, coerzione tipizzata e scrittura a sezioni) non
reimplementano piu' nulla in managed: delegano ai kernel C `gmb_ini_*` di `gmb_file.c`
(usati anche da VM/C e C99Native) tramite le nuove funzioni piatte `gmb_ini_abi.c`
(`gmb_ini_abi_section_object_json` che serializza il dict C in JSON canonico,
`gmb_ini_abi_write_section`, `gmb_ini_free`, `gmb_ini_free_section`) e
`FileReadWriteNative.cs`; in managed restano i wrapper `System.IO.File`/`BinaryReader`,
`SplitCsvLine` e la conversione del JSON C nei tipi managed (`long`/`double`/bool -1/0/
`string`/dict/list). Originale in `deprecated/commonlib/io/FileReadWriteUtils.cs`.
Verifica: nuovo `FileReadWriteCBackedTests` 3/3; MiniTest json (readvalue, readsection,
readsection_json, commands, commands_variants, json_all) verdi su IL/PCode con output
identico all'oracolo.

## commonlib/convert/ — ConversionUtils sul runtime C condiviso (1 file, 244 righe)

`ConversionUtils.cs`: `Val` → `gmb_parse_num`; `CStr` numerico → `gmb_str_basic` (G15,
spazio per >=0, -0→0) e helper interi/unsigned/errore canonico; `Hex`/`Oct`/`Bin` →
`gmb_str_hex/oct/bin`; `AppendFormattedValue`/`AppendFormattedGfxValue` delegano a
`gmb_conv_abi.c` (`gmb_conv_fmt_print`/`fmt_gfx`/`fmt_print_int`/`fmt_print_ulong` sopra
`gmb_exp_upper`) e a `FormatNative` (`gmb_format.c`) per DateTime/DateOnly/TimeOnly;
restano in managed l'API pubblica, la visita dei grafi .NET (Array/IDictionary/IEnumerable)
e l'adattamento dei tipi host `float`/`decimal`. Originale in
`deprecated/commonlib/convert/ConversionUtils.cs`.
Verifica: nuovo `ConversionCBackedTests` 3/3; MiniTest (cstr_numeric_format,
str_exponent_format, str_num_coercion, str_cstr_leading_space, str_val_member, val_two_dots,
input_hash_num_prefix, line_input_val_prefix, str_format, str_len) verdi su IL/PCode con
output identico all'oracolo.

## commonlib/providers/ — GmbEnv fallback settings sul runtime C (1 file, 143 righe)

`GmbEnv.cs`: il fallback `TrySettings` non ri-parsa più a mano la sezione `engine` di
`system.settings.json`/`app.settings.json`: usa `FileReadWriteNative.ReadValue`
(`gmb_ini_read_value` in `gmb_file.c`, parser JSONC/INI condiviso) sui 4 file con la stessa
precedenza (app accanto all'eseguibile → app CWD → system CWD → system eseguibile) e
`gmb_opt_env`/env per il resto. Originale in `deprecated/commonlib/providers/GmbEnv.cs`.
Verifica: nuovo `GmbEnvCBackedTests` 1/1; build standard verdi.

## commonlib/tui/ e screens/ — Ansi/TuiPrimitives/ScreenConfig sul runtime C condiviso

- `Ansi.cs`: `FgRgb`/`BgRgb`/`Fg256`/`Bg256`/`MoveTo` delegano ai kernel C `gmb_ansi_*`
  (`gmb_screen_buffer.c`) tramite `TuiPrimitivesNative.cs`; restano le costanti escape e i
  modelli/record/public API.
- `TuiPrimitives.cs`: `KeyConstants.DecodeMouseKey` usa `gmb_key_decode_mouse` (`gmb_tui.c`);
  restano geometria/record/eventi/`TuiKeyMapper`.
- `NativeScreenConfig.cs`/`ScreenConfig.cs`: la libreria P/Invoke passa a `gmb_runtime_core`
  (gli stessi simboli `gmb_screen_config_*`/`gmb_screen_palette_*`); rimossi la tabella
  `Vga16Managed` duplicata (ora `PaletteManager` → registro C) e `ManagedTextDefault`
  duplicato (ora `GetDefault(Text)` dal C). Originali in `deprecated/commonlib/tui/` e
  `deprecated/commonlib/screens/`.
Verifica: nuovo `TuiPrimitivesCBackedTests` 2/2; build standard verdi.

## commonlib/udt/ — UdtUtils sul runtime C condiviso (1 file, 42 righe)

`UdtUtils.cs`: il registro handle VARPTR/STRPTR (stesso spazio handle della VM/C,
>= 0x100000, thread-safe) e il calcolo dell'allineamento UDT vivono in `gmb_udt_abi.c`
(`gmb_udt_varptr`, `gmb_udt_aligned`) in `gmb_runtime_core`, via `UdtUtilsNative.cs`.
In managed resta solo la chiave d'identità C# (identity hash o hash per valore).
Originale in `deprecated/commonlib/udt/UdtUtils.cs`.
Verifica: nuovo `UdtUtilsCBackedTests` 1/1; build standard verdi.

## commonlib/tui/ — ControlStyle sul runtime C condiviso (1 file, 178 righe)

`TuiControlStyle.cs` (`ControlStyle`: Default/FromTheme/Clone/WithColors/WithFocusColors/
WithErrorColors/WithSelectedColors/WithFill/Effective) delega agli kernel C
`gmb_control_style_*` (`gmb_tui_style.c`, esportati da `gmb_runtime_core`) tramite
`ControlStyleNative.cs` (struct `CStyle` specchio del layout C); restano l'API pubblica C#
con `CellColor?`, il mapping `Theme`→`CTheme` e la proprietà `Explicit`. Originale in
`deprecated/commonlib/tui/TuiControlStyle.cs`.
Verifica: nuovo `ControlStyleCBackedTests` 2/2; build standard verdi.

## commonlib/crypto/ — CryptoUtils sul runtime C condiviso (1 file, 414 righe)

`CryptoUtils.cs`: hashing (MD5/SHA1/SHA256/SHA512/RIPEMD160/Keccak256/Blake2b-256),
HMAC (SHA256/384/512), AES-GCM con password, PBKDF2, random sicuro, Base64/Base64URL/Hex,
ChaCha20/Poly1305 e password hash/verify vivono nel runtime C condiviso (`gmb_runtime_core`)
tramite `CryptoNative.cs` (`gmb_crypto_abi.c`, `gmb_crypto.c`, `gmb_aes.c`, `gmb_encoding.c`).
Restano in managed l'API pubblica, gli hash non ancora nel C (SHA224/SHA384/SHA3, via
BouncyCastle), HMAC SHA1/MD5 e l'adattatore chiavi asimmetriche BouncyCastle/`AsymmetricKeyParameter`.
Originale in `deprecated/commonlib/crypto/CryptoUtils.cs`.
Verifica: nuovo `CryptoCBackedTests` 3/3; `ProvenanceManagerTests`+`AgentIdentityTests` 15/15; build standard verdi.

## commonlib/env/ — EnvFile sul runtime C condiviso (1 file, 127 righe)

`EnvFile.cs`: parsing dotenv (commenti, trim, quote singole/doppie) e aggiornamento
in-place del file (`key=value`, preservando le altre righe) vivono in `gmb_envfile_abi.c`
(`gmb_envfile_parse_file`, `gmb_envfile_set_value`) in `gmb_runtime_core`, via `EnvFileNative.cs`.
Restano in managed l'API pubblica, gli override di test e il mapping verso
`Environment.Get/SetEnvironmentVariable` (stato host del processo). Originale in
`deprecated/commonlib/env/EnvFile.cs`.
Verifica: nuovo `EnvFileCBackedTests` 1/1; build standard verdi.

## commonlib/paths/ — GmbiPaths sul runtime C condiviso (1 file, 669 righe)

`GmbiPaths.cs`: discovery root, settings condivisi, Resources/Samples, cache libs, packages,
componenti, espansione `~`/`%VAR%` e override di test vivono in `gmb_paths.c` +
`gmb_paths_host_abi.c` (`gmb_runtime_core`) tramite `GmbiPathsNative.cs`. Restano in managed
l'API pubblica, il modello `PathSettings` (valori raw dal C) e i semplici join host.
`GmbBoot.FindBootLibs` conserva il piccolo bootstrap host `~/.gmbasic/libs` + root discovery
per rompere il ciclo chicken-and-egg con `gmb_runtime_core`. Originale in
`deprecated/commonlib/paths/GmbiPaths.cs`.
Verifica: `GmbiPathsPackagesTests` 4/4 + nuovo `GmbiPathsCBackedTests` 1/1; test AI su paths 36/36; build standard verdi.

## commonlib/fsutils/ — FileSystemUtils sul runtime C condiviso (1 file, 735 righe)

`FileSystemUtils.cs`: normalizzazione/risoluzione percorsi, `cwd`/`chdir`, project path e
source project root, copia/move/delete di directory e file, dimensione directory, conteggio
righe, esistenza, dimensione file e creazione file vuoto vivono in `gmb_fs_abi.c`
(`gmb_runtime_core`) tramite `FileSystemUtilsNative.cs`. Restano in managed le API .NET
(`FileInfo`/`DirectoryInfo`/`DateTime`), gli overload con predicato, i percorsi speciali
host e le enumerazioni `System.IO`/`Path` (adattatore host). Originale in
`deprecated/commonlib/FileSystemUtils.cs`.
Verifica: nuovo `FileSystemUtilsCBackedTests` 3/3; build standard verdi.

## commonlib/numerics/ — Advanced.cs sul runtime C condiviso (1 file, 214 righe)

`Advanced.cs`: dopo le migrazioni precedenti restavano due algoritmi managed:
`AutoCorrelation` (MathNet `Correlation.Auto`) e `SubtractRowVector` (cicli sulla matrice).
Ora delegano a `gmb_anf_autocorrelation` (ACF lag 0..maxLag con media globale e lag 0 = 1,
stessa formula di MathNet) e `gmb_anf_subtract_row_vector` in `gmb_analysis_flat.c`, via
`AnalysisNative.cs`. Restano validazioni e conversione verso i tipi MathNet pubblici.
Originale in `deprecated/commonlib/numerics/Advanced.cs`.
Verifica: `NumericsCBackedTests` 13/13 (nuovo test ACF e SubtractRowVector); build standard verdi.

## commonlib/numerics/ — Numerics.cs e Math.cs sul runtime C condiviso (2 file, 787 righe)

`Numerics.cs` (operazioni scalari: aritmetica, confronto, clamp, arrotondamenti, funzioni
trigonometriche/log/exp, min/max, conversioni angolo, GCD/LCM, somma/media e fattoriale
double) e `Math.cs` (`Asin`, `Acos`, `ComputeModMulInverse(long)`) delegano ai wrapper
`gmb_anf_*` in `gmb_analysis_flat.c` tramite `MathNative.cs`. Restano in managed i metodi
che operano su tipi .NET (decimal, `IReadOnlyList<object?>`, `BigInteger`) e le guardie di
dominio/overflow. Originali in `deprecated/commonlib/numerics/Numerics.cs` e
`deprecated/commonlib/numerics/Math.cs`.
Verifica: `NumericsCBackedTests` 14/14 (nuovo test della facciata scalare); build standard verdi.

## commonlib/tui/ — ConsoleRenderer sul runtime C condiviso (1 file, 126 righe)

`ConsoleRenderer.cs`: costruzione del frame ANSI (home, posizionamento per riga, SGR
differenziale fg/bg, clipping a terminale, padding, pulizia righe sotto e reset finale)
delegata a `gmb_screen_render_ansi_frame` in `gmb_screen_buffer.c` (lib `gmb_screen`),
usata da `Write` nel percorso Console diretta e testabile via `RenderAnsiFrame`.
Restano host adapter la scelta della console attiva, `IConsole.Put`/`Present` e la scrittura
su `System.Console`/`PositionCursor`. Originale in `deprecated/commonlib/tui/ConsoleRenderer.cs`.
Verifica: nuovo `ConsoleRendererCBackedTests` 2/2; build standard verdi.

## commonlib/numerics/ — Interpolation.cs sul runtime C condiviso (1 file, 250 righe)

`Interpolation.cs`: i kernel di interpolazione erano già C; ora anche validazione input
(null/lunghezze/minimo punti/ordinamento stretto/duplicati) e clamp ai bordi delegano a
`gmb_ipf_validate` e `gmb_ipf_clamp_bounds` in `gmb_interp_flat.c` via
`InterpolationNative.cs`. Restano in managed le eccezioni tipate, la selezione del metodo
in `InterpolateGeneric` e la chiamata al delegate in `InterpolateClamp`. Originale in
`deprecated/commonlib/numerics/Interpolation.cs`.
Verifica: `NumericsCBackedTests`+`SciPyIntegrateInterpFftTests` 24/24; build standard verdi.

## commonlib/settings/ — SettingsLoader discovery sul runtime C (1 file, 208 righe)

`SettingsLoader.cs`: normalizzazione del project dir (file → directory), discovery di
`app.settings.json` risalendo le cartelle e scelta di `system.settings.json` (esplicito →
locale → dir eseguibile → `Assets/Config`) vivono in `gmb_settings_abi.c`
(`gmb_runtime_core`) via `SettingsLoaderNative.cs`. Restano host adapter la lettura JSON
(`System.Text.Json` sui record) e la fusione dei modelli in `Merge`. Originale in
`deprecated/commonlib/settings/SettingsLoader.cs`.
Verifica: nuovo `SettingsLoaderCBackedTests` 2/2; build standard verdi.

## commonlib/bundle/ — ProgramBundle helper IO sul runtime C (1 file, 334 righe)

`ProgramBundle.cs`: `SamePath`, `WriteIfChanged` (confronto contenuto + scrittura) e
`CopyIfNewer` (confronto size/mtime + copia con creazione cartelle) delegano a
`gmb_fsabi_same_path`, `gmb_fsabi_write_if_changed` e `gmb_fsabi_copy_if_newer` in
`gmb_fs_abi.c` via `FileSystemUtilsNative.cs`. Restano host adapter la selezione delle
sezioni runtime/merge JSON (`System.Text.Json`), la lettura di `app.settings.json` e
l'enumerazione cartelle in `CopyDeclared`. Originale in `deprecated/commonlib/bundle/ProgramBundle.cs`.
Verifica: nuovo `ProgramBundleCBackedTests` 1/1; build standard verdi.

## commonlib/ — ArrayUtils sul runtime C condiviso (1 file, 176 righe)

`ArrayUtils.cs`: gli algoritmi (Fisher-Yates shuffle con random sicuro C, reverse, binary
search, join UTF-8, chunk, flatten DFS iterativo, pad, zip) vivono in `gmb_arrayutils_abi.c`
(`gmb_runtime_core`) tramite `ArrayUtilsNative.cs`. Il managed fornisce solo i callback
statici di accesso all'`Array` .NET (get/set/compare/len/write, nodi per flatten) e le
validazioni/eccezioni. Originale in `deprecated/commonlib/ArrayUtils.cs`.
Verifica: nuovo `ArrayUtilsCBackedTests` 2/2; build standard verdi.

## commonlib/libs/ — LibsResolver estrazione/alias sul runtime C (1 file, 513 righe)

`LibsResolver.cs`: l'estrazione di una singola entry ZIP (match per nome o suffisso,
preferenza `extractRoot/`, STORE/DEFLATE) e la creazione dell'alias relativo del linker per
soname versionati (`libzstd.1.5.7.dylib` → `libzstd.dylib`) vivono in `gmb_libs_abi.c`
(`gmb_runtime_core`) via `LibsResolverNative.cs`. Restano host adapter il manifest JSON,
l'orchestrazione HTTP (`ArchiveFetcher`/C), i modelli e i log. Originale in
`deprecated/commonlib/libs/LibsResolver.cs`.
Verifica: nuovo `LibsResolverCBackedTests` 2/2; build standard verdi.

## commonlib/tui/ — ScreenBuffer scrittura testo/rettangolo sul runtime C (1 file, 141 righe)

`ScreenBuffer.cs`: `SetString`, `SetStringN` e `FillRect` (scrittura UTF-8 codepoint per
codepoint e riempimento rettangolare, con clipping e conservazione per-cella dei colori
quando fg/bg sono null) vivono in `gmb_screen_setstring_opts`, `gmb_screen_setstring_n_opts`
e `gmb_screen_fillrect_opts` (`gmb_screen_buffer.c`, lib `gmb_screen`). Restano adapter
C# le chiamate singole `SetChar`, la vista `CellsView` e la creazione/distruzione handle.
Originale in `deprecated/commonlib/tui/ScreenBuffer.cs`.
Verifica: nuovo `ScreenBufferCBackedTests` 1/1; build standard verdi.

## commonlib/screens/ — ScreenConfig heuristiche sul runtime C (1 file, 273 righe)

`ScreenConfig.cs`: l'heuristica del font monospaziato legacy (`Monaco`/`AndaleMono`/
`CourierNewPS`, con rimozione spazi/trim) e la tabella dei 27 rimappaggi box-drawing
Unicode → PETSCII C64 vivono in `gmb_screen_font_is_legacy_mono` e
`gmb_screen_c64_petscii_pairs` (`gmb_screen_config.c`, `gmb_runtime_core`). Restano in
managed i record/modelli, il mapping nomi palette e `GetDefault` (già C). Originale in
`deprecated/commonlib/screens/ScreenConfig.cs`.
Verifica: nuovo `ScreenConfigCBackedTests` 1/1; build standard verdi.

## commonlib/numerics/ — Survival e BoUcb senza formule managed (3 file)

`Stats.cs`/`StatsInverse.cs`: `ChiSf`, `BetaSf`, `LogisticSf`, `TriangularSf` e `UniformSf`
delegavano a `1.0 - Cdf` in managed; ora usano i wrapper C `gmb_dstf_chi_sf`,
`gmb_dstf_beta_sf`, `gmb_dstf_logistic_sf`, `gmb_dstf_triangular_sf` e
`gmb_dstf_uniform_sf` in `gmb_dist_flat.c` (`gmb_dist_flat`), conservando le guardie di
dominio/eccezioni. `Bo.cs`: `BoUcb` usa il kernel C già esistente `gmb_anf_bo_ucb` via
`BoBoostNative.cs` invece della formula `mu + kappa * sd`.
Verifica: `NumericsCBackedTests` 16/16 (nuovo test survival/BoUcb); build standard verdi.

## Perimetro residuo di CommonLib — solo modelli, bridge e adattatori host (chiusura audit)

Completata la migrazione della logica di business condivisa al runtime C; i file ancora vivi
in `GMBasicSharp/common/CommonLib` rientrano esclusivamente nelle categorie ammesse
(API/facciate, modelli, bridge P/Invoke, adattatori host) e non contengono copie di algoritmi
del runtime C. Stato finale al 2026-12-30 (inclusi gli ultimi blocchi: `CryptoUtils` OpenSSL
completo senza BouncyCastle, `CompressionUtils`/`SettingsLoader`/`ProgramBundle` policy in C,
`CookieJar` sul jar C, `Keyboard.LineEditor`, `EventDispatcher` additivi e `TuiWindowManager`
editing/clipboard nel runtime C, rimosse le dipendenze inutilizzate BouncyCastle/QLNet;
tutti i messaggi di errore e le righe di log di policy di `CommonLib` sono stati
centralizzati in helper C con free: `gmb_fs_error_text`, `gmb_crypto_error_text`,
`gmb_dt_abi_error_text`, `gmb_compress_error_text`, `gmb_settingsabi_bundle_log_text`,
`gmb_colf_error_text`, `gmb_archive_error_text`, `gmb_http_error_text`,
`gmb_anf_error_text`/`gmb_anf_fft_invalid_text`, `gmb_ipf_error_text`,
`gmb_tsf_error_text`, `gmb_mxf_error_text`, `gmb_stf_error_text`,
`gmb_flf_error_text`, `gmb_libs_message_text`, `gmb_line_edit_abi_error_text`,
`gmb_clipmsg_error_text`, `gmb_http_abi_error_text`, `gmb_color_palette_error_text`,
`gmb_settingsabi_error_text`, `gmb_arr_error_text`, `gmb_darwin_framework_path`,
`gmb_boot_error_text`, `gmb_record_error_text`):

- **Bridge P/Invoke / facciate C-backed**: tutti i `*Native.cs`, `FileSystemUtils`,
  `FileReadWriteUtils`, `FormatUtils`, `StringUtils`, `ConversionUtils`, `DateUtils`,
  `CryptoUtils` (tutte le primitive su `gmb_crypto.c`/OpenSSL EVP; `CryptoKey` solo adapter
  PEM), `GmbiPaths`, `EnvFile`, `GmbEnv`, `ArrayUtils`, `UdtUtils`, `ControlStyle`,
  `ScreenConfig`, `ScreenBuffer`, `ConsoleRenderer`, `TuiWindowManager`, `TuiClipperState`,
  `TuiPrimitives`, `TuiTheme`, `Ansi`, `PaletteManager`, `EventDispatcher`, `MouseInput`,
  `App`/`Graphics`/`Collections`/`Numerics`/`Http`/`SecurityValidation`/`WebEncoding`,
  `NativeBrains`/`NativeCompress`/`NativeFixtures`/`TrayUtils`/`ImageUtils`/`VideoUtils`,
  `CompressionUtils`, `SettingsLoader`, `ProgramBundle`, `LibsResolver`, `Keyboard.LineEditor`,
  `Http.CookieJar`.
- **Adattatori host (operano solo su tipi/servizi .NET)**: `SettingsLoader` (deserializzazione
  JSON nei modelli + merge palette/compiler policy in C), `ProgramBundle` (orchestrazione
  bundle/copia + dispatch `Action<string>` di log; merge JSONC, copia, formattazione log e
  lettura array in C), `LibsResolver` (manifest JSON + orchestrazione HTTP; errori/log in C),
  `FileSystemUtils` (residui `System.IO`/`Path`/`FileInfo`), `GmbiPaths` (join host),
  `GmbBoot` (bootstrap chicken-and-egg di `libgmb_boot`; restano in managed solo i due
  messaggi di boot non trovata/utilizzabile + fallback bootstrap prima del caricamento),
  `FirstUseBootstrap` (processo CLI), `EntrySource`, `TeeTextWriter` (decoratore
  `TextWriter`), `ActiveConsoleIO`/`IConsole`, `NetworkHandles`/`NetworkUtils` (socket .NET),
  `KeyboardServiceConsole`/`HeadlessKeyboardService` (`System.Console`/`ConsoleKeyInfo`/
  segnali; editing cursore/testo in C), `Http/BspRuntime` (cache server host),
  `Http/BspSessionManager` (adapter `ISessionPersistence` host), `App/EventDispatcher`
  (facciata bridge C; dispatcher key/window/mouse e additivi sprite/control in `libgmb_gfx`),
  `Graphics/GfxWindowManager` (facciata bridge C; ricerca titolo in C), `RandomRecordCodec`
  (mapping oggetti/Stream host; layout/codec e messaggio errore in C).
- **Modelli/record/contratti**: `SettingsRecords`, modelli `Screens/*` (`CellColor`,
  `ScreenCell`, `ScreenMode`, `ScreenCellAttributes`), modelli `Http/*` (`HttpOptions`,
  `HttpConfig`, `HttpRequest`, `HttpPostedData`), `Keyboard/*` (`IKeyboardService`,
  `KeyboardTypes`, `KeyCombination`), `Collections/IKeyValueIndexable`, `Numerics/MatrixValue`
  e `SimdMatrix` (rappresentazione host con kernel C per calcolo, utility, conversione e
  serializzazione).

Nessuna di queste classi duplica un algoritmo del runtime C; le eventuali nuove funzionalità
condivise vanno aggiunte nel runtime C con bridge P/Invoke nella facciata CommonLib.

## commonlib/numerics/ — SimdMatrix utility (Identity/Equals/Swap) sul kernel C

`SimdMatrix.cs`/`MatrixNativeKernels.cs`: `Identity`, `Equals` (confronto con tolleranza
`1e-10`), `SwapRows` e `SwapCols` non eseguono più cicli managed; delegano alle funzioni
piatte `gmb_mxf_identity`, `gmb_mxf_equal_tol`, `gmb_mxf_swap_rows`, `gmb_mxf_swap_cols`
di `gmb_matrix_flat.c` (lib `gmb_matrix_flat`). Restano rappresentazione `_data`, accesso
per indice, `ToString` e serializzazione CSV/JSON host.
Verifica: `NumericsCBackedTests` 17/17; build standard verdi.

## commonlib/bundle/ — copy tree/top-level di ProgramBundle sul runtime C

`ProgramBundle.cs`: la copia di `Resources/` (solo file top-level) e quella ricorsiva delle
cartelle dichiarate in `skills`/`plugins` (`CopyDeclared`) non usano più
`Directory.EnumerateFiles`/`Path.GetRelativePath` gestiti: delegano a
`gmb_fsabi_copy_top_files_newer` e `gmb_fsabi_copy_tree_newer` in `gmb_fs_abi.c` (copy-if-newer
per ogni file, lista destinazioni copiate separata da `\n`). Restano host adapter JSON
`app.settings.json`, merge sezioni runtime e scrittura config. Originale già in
`deprecated/commonlib/bundle/ProgramBundle.cs`.
Verifica: `ProgramBundleCBackedTests` 2/2; build standard verdi.

## commonlib/numerics/ — SimdMatrix serializzazione CSV/JSON sul kernel C

`SimdMatrix.Serialization.cs`: `ToCsv`, `ToJson`, `LoadCsv` e `LoadJson` delegano a
`gmb_mxf_to_csv`, `gmb_mxf_to_json`, `gmb_mxf_load_csv` e `gmb_mxf_load_json` in
`gmb_matrix_flat.c` (lib `gmb_matrix_flat`), con formattazione double shortest-round-trip
equivalente a `double.ToString(InvariantCulture)` (`-0`, `NaN`, `Infinity`, soglia
scientifica `E±NN`). Restano host adapter `File.WriteAllText`/`File.Exists` e la
costruzione `SimdMatrix`. Originale in `deprecated/commonlib/numerics/SimdMatrix.Serialization.cs`.
Verifica: nuovo `SimdMatrixSerializationCBackedTests` 1/1; build standard verdi.

## commonlib/http/ — cache render BSP sul runtime C

`BspRuntime.cs`: `RenderGet`, `RenderPut`, `RenderInvalidate` e `ClearAll` non usano più la
cache managed `_renderCache`; la cache (chiave, body, TTL, invalidazione per prefisso, mutex,
timestamp monotonic) vive in `gmb_bsp_cache_abi.c` (`gmb_bsp_rc_put/get/invalidate/clear/free`).
Il bridge P/Invoke è `BspRuntimeNative.cs`. Restano facciata API (TTL `RenderCacheTtlMs`,
`ClearAll` per la cache dei chunk P-Code) e selezione motore. L'originale pre-migrazione è in
`deprecated/commonlib/http/BspRuntime.cs` (l'archivio del commit `76d8a063`, che copre gli
helper HTTP, è preservato).
Verifica: `BspRuntimeCBackedTests` 2/2; build standard verdi.

## commonlib/numerics/ — SimdMatrix Clamp/Fill/Map/ToString sul kernel C

`SimdMatrix.Utils.cs` e `SimdMatrix.cs`: `Clamp`, `Fill`, `MapInPlace`, `Map` e
`ToString` non eseguono più cicli/formattazione managed; delegano a `gmb_mxf_clamp`,
`gmb_mxf_fill`, `gmb_mxf_map_in_place`, `gmb_mxf_map_new` e `gmb_mxf_to_string` in
`gmb_matrix_flat.c` (lib `gmb_matrix_flat`). `ToString` replica `0.###` culture-aware
(decimali shortest round-trip arrotondati a 3 cifre half-away-from-zero, separatori/segni/
simboli NaN/Infinito dalla `NumberFormat` corrente, tab e `Environment.NewLine`). I callback
`Func<double,double>` passano C#→C con cattura e rilancio delle eccezioni. Restano
rappresentazione `_data`, indicizzatore e costruzione oggetti. Originali in
`deprecated/commonlib/numerics/SimdMatrix.cs` e `SimdMatrix.Utils.cs`.
Verifica: nuovo `SimdMatrixUtilsCBackedTests` 2/2 + `SimdMatrixSerializationCBackedTests`
2/2 + `NumericsCBackedTests` verdi; build standard verdi.

## commonlib/app/ — EventDispatcher: dispatcher C unico (rimosso fallback managed)

`EventDispatcher.cs`: le registrazioni key/window/mouse e il dispatch usano sempre il
dispatcher C `gmb_event_dispatcher_*` (lib `gmb_gfx`) via nuovo bridge
`EventDispatcherNative.cs`; rimosse le liste fallback managed (`_keyFb`/`_winFb`/`_mouseFb`)
e il ramo che le selezionava (che di fatto rendeva il percorso C irraggiungibile).
Restano in managed i trampolini/handle GCHandle per i callback e gli additivi sprite
collision / control event. Se `libgmb_gfx` non è disponibile il dispatcher fallisce con
`NotSupportedException` esplicito. Originale in `deprecated/commonlib/app/EventDispatcher.cs`.
Verifica: nuovo `EventDispatcherCBackedTests` 1/1; build standard verdi.

## commonlib/tui/ — TuiPrimitives geometria e mapping tasti sul runtime C

`TuiPrimitives.cs`: `ScreenRect.Contains`/`Intersect` e `TuiKeyMapper.ToInternalKey`
(mapping ConsoleKey .NET → codici `GMB_K_*`) delegano a `gmb_tui_rect_contains`,
`gmb_tui_rect_intersect` e `gmb_tui_key_from_console` in `gmb_primitives_abi.c`
(`gmb_runtime_core`), tramite `TuiPrimitivesNative.cs`; il calcolo riusa i primitivi
`gmb_rect_*` di `gmb_tui.h`. Restano modelli/enum, record eventi e accessori `Right`/`Bottom`.
Originale già in `deprecated/commonlib/tui/TuiPrimitives.cs` (commit `d52ec7e7`).
Verifica: `TuiPrimitivesCBackedTests` esteso e 18/18; build standard verdi.

## commonlib/io/ — SplitCsvLine sul runtime C

`FileReadWriteUtils.SplitCsvLine`: il parser CSV (virgolette di apertura solo su campo
vuoto/whitespace Unicode, `""` escape, virgola separatore, apice non iniziale letterale)
vive in `gmb_ini_split_csv_line`/`gmb_ini_free_fields` (`gmb_ini_abi.c`,
`gmb_runtime_core`) via `FileReadWriteNative.cs`; resta solo il marshalling dell'array
`string[]`. Originale già in `deprecated/commonlib/io/FileReadWriteUtils.cs`.
Verifica: `FileReadWriteCBackedTests` 4/4 (nuovo test SplitCsvLine); build standard verdi.

## commonlib/tui/ — ManagedWindow e WindowManager senza fallback managed

`TuiWindowManager.cs`: rimosso il modello locale/fallback di `ManagedWindow` (campi managed
duplicati, operazioni su `_localLines`, coordinate/control/resize calcolati in C#). Ogni
proprietà e metodo (`Rect`, titolo/nome, stato, `Lines`, `AppendLine`, `SetLines`,
`ScrollTo/By`, `SayAt`, `BoxAt`, `ContentRect`, `TitlebarRect`, `ControlAt`,
`ResizeEdgeAt`) delega ora direttamente a `gmb_managed_window_*` (lib `gmb_gfx`). Snapshot e
restore usano le nuove ABI C `gmb_managed_window_snapshot_new` (copia heap, liberata dal
finalizer/`Dispose`), `gmb_managed_window_snapshot_free` e
`gmb_managed_window_restore_content` (solo lines/scroll/cursore/editable, parità
`RestoreFrom`). Restano solo la facade, il proxy `CWindowLines` e l'orchestrazione eventi di
`WindowManager`. Originale in `deprecated/commonlib/tui/TuiWindowManager.cs`.
Verifica: nuovo `TuiWindowManagerCBackedTests` 1/1; build standard verdi.

## commonlib/tui/ — TileGrid e MouseAction.FromInkeyCode sul runtime C

`TileGrid` (normalizzazione righe/colonne, `Cells`, `RowCol`) delega a
`gmb_tui_tilegrid_init/cells/rowcol` (`gmb_primitives_abi.c`, riuso
`gmb_tile_grid_*`). `MouseAction.FromInkeyCode` delega la decodifica di kind/coordinate/
modificatori a `gmb_tui_mouse_from_inkey_state` (stessi `GMB_MA_*`/`GMB_MODKEY_*` del
runtime). Restano modelli/enum/record e la lettura dei campi di stato host. Originali già
in `deprecated/commonlib/tui/TuiPrimitives.cs` e `TuiWindowManager.cs`.
Verifica: `TuiPrimitivesCBackedTests` esteso e 20/20; build standard verdi.

## commonlib/graphics/ — PixelWindow sul modello C unico

`GfxWindowManager.cs`: rimosso il fallback managed di `PixelWindow` (campi locali, `_localLines`,
calcoli client rect/say/box/append). Tutte le proprietà e i metodi delegano a
`gmb_managed_window_*` (lib `gmb_gfx`). Il layout testo pixel (append riga con metrica
`char_h`, `SayAt` UTF-8 codepoint-aware con `maxCols = clientWidth/char_w`, `BoxAt` con bordi
Unicode) vive nelle nuove ABI C `gmb_managed_window_pixel_append_line`,
`gmb_managed_window_pixel_say_at`, `gmb_managed_window_pixel_box_at`. Snapshot/restore usano
`gmb_managed_window_snapshot_new`/`snapshot_free` (copia heap con finalizer/`Dispose`) e
`gmb_managed_window_restore_content` (solo contenuto/scroll/cursore/editable). Restano
facade, enumerazioni/mappatura stato e orchestrazione del compositor.
Originale in `deprecated/commonlib/graphics/GfxWindowManager.cs`.
Verifica: nuovo `PixelWindowCBackedTests` 1/1; build standard verdi.

## commonlib/bundle/ — BuildRuntimeSettings sul runtime C

`ProgramBundle.BuildRuntimeSettings` non esegue più il merge JSONC in managed: il runtime C
(`gmb_settingsabi_build_runtime_settings` in `gmb_settings_abi.c`, con
`gmb_jsonc_strip_comments_alloc` in `gmb_file.c` e rimozione delle trailing comma) legge
`system`/`app`, tiene solo le sezioni runtime `paths`/`consoleConfiguration`/`engine`,
unisce gli oggetti chiave per chiave con precedenza all'app e serializza il JSON. Restano in
C# la conversione del risultato in `JsonObject` (`ProgramBundleNative.cs`) e l'uso nel
bundling. Originale già in `deprecated/commonlib/bundle/ProgramBundle.cs`.
Verifica: `ProgramBundleCBackedTests` 3/3 (nuovo test merge JSONC/commenti/trailing comma);
build standard verdi.

## commonlib/compression/ — risoluzione algoritmi sul runtime C

`CompressionUtils.cs`: rimossa la mappa managed nome→codice (`AlgoCode`). Le nuove funzioni
C `gmb_compress_algo_code` (trim, case-insensitive, alias `LZMA`→`xz`, ritorna codice e nome
canonico) e `gmb_compress_named` in `gmb_compress.c` sono usate da `NativeCompress.cs`
(`ResolveAlgo`, `CompressNamed`, `DecompressNamed`) per codec binari/Base64; restano in C#
l'API pubblica, la validazione degli argomenti e gli errori. Originale già in
`deprecated/commonlib/compression/CompressionUtils.cs`.
Verifica: `CompressionCBackedTests` 2/2 (aggiunto caso trim/LZMA alias); build standard
verdi.

## commonlib/crypto/ — hash e HMAC residui sul runtime C

`CryptoUtils.cs`: `CoreHashData`/`CoreHashFile`/`CoreHmac` non usano più BouncyCastle né
`HMACSHA1`/`HMACMD5` managed. Nuove primitive in `gmb_crypto.c`: `gmb_sha224` (IV FIPS 180-4
su SHA-256), `gmb_sha384` (riuso `sha384_full`), `gmb_sha3_256`/`gmb_sha3_512` (Keccak-f[1600]
con padding SHA-3 NIST), `gmb_hmac_md5`/`gmb_hmac_sha1` (RFC 2104). Bridge in
`CryptoNative.cs`; restano in C# l'API pubblica e la crittografia asimmetrica BouncyCastle
(tipi chiave `AsymmetricKeyParameter`). Originale già in
`deprecated/commonlib/crypto/CryptoUtils.cs`.
Verifica: `CryptoCBackedTests` 3/3 (aggiunti vettori SHA-224/SHA-384/SHA3-256/SHA3-512 e
HMAC-MD5/HMAC-SHA1 RFC); build standard verdi.

## commonlib/settings/ — risoluzione palette di SettingsLoader.Merge sul runtime C

`SettingsLoader.Merge`: la policy di risoluzione della palette per ogni `ScreenConfig`
(inline+nome con registrazione, lookup per nome, fallback `VGA16`/`Console`, inline senza
nome) vive in `gmb_settingsabi_resolve_palette` (`gmb_settings_abi.c`), che usa il registro
palette C (`gmb_color_palette_*`) e ritorna RGB piatto + status; restano in managed il
flatten/unflatten `byte[][]` e i messaggi di avviso. Originale già in
`deprecated/commonlib/settings/SettingsLoader.cs`.
Verifica: `SettingsLoaderCBackedTests` 3/3 (nuovo test merge palette: nome, inline, fallback,
inline senza nome, nome blank); build standard verdi.

## commonlib/crypto/ — crittografia asimmetrica su OpenSSL EVP (BouncyCastle rimosso)

`CryptoUtils.cs`: `GenerateKeyPair` (RSA ≥2048, ECDSA con nome curva via `OBJ_txt2nid`),
`ExportKeyToPem`, `ImportKeyFromPem`, `GetSignatureAlgorithm`, `SignData`,
`VerifySignature`, `EncryptAsymmetric`, `DecryptAsymmetric` non usano più BouncyCastle.
Nuove ABI OpenSSL EVP in `gmb_crypto.c` (`gmb_crypto_curve_supported`,
`gmb_crypto_keygen_pem`, `gmb_crypto_key_info_pem`, `gmb_crypto_public_pem`,
`gmb_crypto_sign_pem`, `gmb_crypto_verify_pem`, `gmb_crypto_rsa_oaep_*`), bridge in
`CryptoNative.cs`; nuovo tipo `CryptoKey` (PEM + `IsPrivate` + kind). Rimossa la dipendenza
`BouncyCastle.Cryptography` da `CommonLib.csproj` e i tipi BouncyCastle da
`CryptoKeyRegistry`/`IlRuntime`. Originale già in `deprecated/commonlib/crypto/CryptoUtils.cs`.
Verifica: `CryptoCBackedTests` 4/4 (ECDSA secp256k1, RSA 2048, sign/verify, PEM
export/import/public-from-private, RSA-OAEP multi-blocco); `AI.Tests` `AgentIdentityTests`
verde; build standard verdi.

## commonlib/bundle/ — lettura array stringhe JSONC di ProgramBundle sul runtime C

`ProgramBundle.ReadStringArray` (per `skills`, `plugins`, `config` di `CopyNextTo`) delega a
`gmb_settingsabi_read_string_array` / `gmb_settingsabi_free_strings` in `gmb_settings_abi.c`:
lettura JSONC (commenti/trailing comma), array di stringhe con filtro dei non-stringa, ritorno
heap liberato dal bridge `ProgramBundleNative.cs`. Rimossi `ReadObject`/`ParseOpts` managed
da `ProgramBundle.cs` (resta solo la conversione del merge in `JsonObject`).
Verifica: `ProgramBundleCBackedTests` 4/4 (nuovo test array JSONC con commenti, trailing
comma, elementi non-stringa, empty array, chiave mancante); build standard verdi.

## commonlib/numerics/ — inverso modulare BigInteger su OpenSSL BIGNUM

`Numerics.ComputeModMulInverse(BigInteger, BigInteger)` non usa più l'algoritmo di Euclide
esteso managed (`ComputeGcd`/Bézout): delega a `gmb_crypto_bn_mod_inverse` in `gmb_crypto.c`
(OpenSSL BIGNUM, conversione decimale, `BN_mod_inverse`), tramite `CryptoNative.ModInverseDecimal`.
Restano in C# solo la conversione `BigInteger`↔decimale, la guardia e l'eccezione
`ArithmeticException`. Originale già in `deprecated/commonlib/numerics/Math.cs`.
Verifica: `CryptoCBackedTests` 5/5 (nuovo test inverso modulare BigInteger piccolo e a 78 cifre,
non invertibile); build standard verdi.

## commonlib/tui/ — editing da tastiera delle finestre TUI nel runtime C

`WindowManager.HandleEditKey` / `ProcessKeyOnActive` non eseguono più la state machine managed
di editing (frecce/Home/End/Invio/Backspace/inserimento caratteri stampabili, gestione
scroll/cursore): delega a `gmb_managed_window_handle_edit_key` in `gmb_tui_windowmanager.c`
(lib `gmb_gfx`/`gmb_runtime_core`), tramite `ManagedWindow.HandleEditKey` e
`ClipperWmNative.cs`. Il C opera direttamente su linee/cursore/scroll della finestra C.
Restano in managed il dispatch eventi (`HandleEvent`), clipboard e routing mouse.
Originale già in `deprecated/commonlib/tui/TuiWindowManager.cs`.
Verifica: `TuiWindowManagerCBackedTests` 2/2 (nuovo test editing: digitazione, invio,
Home/BS, merge righe, frecce, End, inserimento, non-editabile); build standard verdi.

## commonlib/settings/ — CompilerSettings.Apply/Resolve sul runtime C

`SettingsRecords.cs`: `CompilerSettings.Apply` non esegue più il merge managed per chiave
(`Cc` trim/blank-check e sostituzione liste `CFlags`/`LdFlags`/`Defines`/`SearchFolders` con
clonazione): delega a `gmb_settingsabi_compiler_apply` in `gmb_settings_abi.c`
(liste codificate `\n`, override presente anche vuoto vince, assente conserva, `cc`
normalizzato), via `SettingsLoaderNative.CompilerApply`. `Resolve` resta la composizione
`Apply(Apply(system, app), cli)`. Originale in `deprecated/commonlib/settings/SettingsRecords.cs`.
Verifica: `CompilerSettingsTests` + `SettingsLoaderCBackedTests` 18/18; build standard verdi.

## commonlib/http/ — CookieJar e cookie HTTP sul jar C condiviso

`HttpOptions.cs`/`HttpClientHelper.cs`: `CookieJar` non usa più `System.Net.CookieContainer`
(rimossa anche la cattura managed `CaptureCookies`/`SetCookies`); ogni jar è un handle sul
dict C condiviso (`gmb_http_jar_cookie_header`/`gmb_http_jar_capture` di `gmb_network.c`)
tramite nuove ABI `gmb_http_jar_abi_new/free/clear/header/capture/free_str` in
`gmb_http_jar_abi.c` e bridge `HttpJarNative.cs`. `HttpClientHelper` costruisce l'header
Cookie dal jar C, invia la richiesta invariata e cattura i `Set-Cookie` dal blocco header
della risposta C. Restano API/modelli, marshalling `HttpOptions` e trasporto .NET.
Originali in `deprecated/commonlib/http/HttpOptions.cs` e `HttpClientHelper.cs`.
Verifica: `HttpClientCBackedTests` + `HttpSessionsTests` 6/6 (incluso cookie jar, capture e
`Clear`); build standard verdi.

## commonlib/keyboard/ — editor di riga di ReadLineRequest/ConsoleKeyboardService sul runtime C

`ReadLineRequest`/`ConsoleKeyboardService.cs`: il buffer di editing e il cursore vivono nel
nuovo handle C `gmb_line_edit_abi_*` (`gmb_line_edit_abi.c`: testo code point UTF-8,
inserimento, Backspace/Delete, frecce/Home/End con esito testo-cambiato/cursore-mosso);
`LineEditor.cs`/`LineEditorNative.cs` sono la facciata managed. `ReadLineAsync` e
`ReadLineBlocking` non duplicano più la manipolazione `StringBuilder`/`CursorPosition`:
chiamano `ApplyKey`/`InsertChar`/`Text` sul C, mantenendo rendering console, stack
`StringBuilder` di compatibilità e `charConversionRule`. Originali in
`deprecated/commonlib/keyboard/KeyboardTypes.cs` e `ConsoleKeyboardService.cs`.
Verifica: nuovo `KeyboardLineEditorCBackedTests` 1/1 (UTF-8 `caffè`, frecce, Home/End,
Backspace/Delete, inserimento, tasto no-op); build standard verdi.

## commonlib/tui/ — clipboard delle finestre TUI sul runtime C

`WindowManager.HandleClipboardKey`: copy/cut non costruiscono più il testo con
`string.Join(Lines)` né il paste con `Split('\n')`/`TrimEnd('\r')`/`AppendLine`; delegano
alle nuove ABI C `gmb_managed_window_join_lines`, `gmb_managed_window_paste_text` e
`gmb_managed_window_clear_content` (`gmb_tui_windowmanager.c`), con
`gmb_managed_window_free_str`. Restano in managed il servizio clipboard (`IClipboardService`)
e la mappatura tasti Ctrl+C/V/X. Originale già in
`deprecated/commonlib/tui/TuiWindowManager.cs`.
Verifica: `TuiWindowManagerCBackedTests` 3/3 (nuovo test clipboard: copy, paste con CRLF e
riga vuota finale, cut con clear di scroll/cursore); build standard verdi.

## commonlib/graphics/ — ricerca finestra PIXEL per titolo sul runtime C

`GfxWindowManager.Find`: il fallback per titolo non scorre più `Windows` in managed;
delega a `gmb_window_manager_find_pixel_by_title` in `gmb_tui_windowmanager.c` (match
case-insensitive limitato alle finestre con flag `pixel`, parità del vecchio confronto
`OrdinalIgnoreCase`), via `GfxWmNative.cs`. Restano API, enumerazioni e orchestrazione.
Verifica: `PixelWindowCBackedTests` 1/1 (aggiunta ricerca per titolo); build standard
verdi.

## commonlib/app/ — additivi EventDispatcher (sprite collision/control) sul runtime C

`EventDispatcher.cs`: le liste managed `_spriteCollisionHandlers`/`_controlHandlers` sono
state sostituite da registri C in `gmb_tui_app.c` (`gmb_event_add_sprite_register/unregister/
dispatch`, `gmb_event_add_control_register/unregister/dispatch`), con dispatch in C su
snapshot dei callback (limite 64 per registro, come gli altri registri del dispatcher); in
managed restano solo gli handle GCHandle per il ciclo di vita dei delegate e i trampolini.
Bridge in `EventDispatcherNative.cs`. Originale già in `deprecated/commonlib/app/EventDispatcher.cs`.
Verifica: `EventDispatcherCBackedTests` 1/1 (esteso a sprite collision e control event);
build standard verdi.

## commonlib/crypto/ — import PEM multiplo sul runtime C

`CryptoUtils.ImportKeyFromPem`: lo scanner dei blocchi `-----BEGIN/END-----` non è più
managed; `gmb_crypto_import_pem_list` in `gmb_crypto.c` (OpenSSL) estrae e valida ogni
blocco con `gmb_crypto_key_info_pem`, restituendo PEM/flags/kind heap (liberati con
`gmb_crypto_free_pem_list`). `CryptoNative.ImportPemList` fa il marshalling; `CryptoUtils`
costruisce i `CryptoKey`. Test esteso a import multiplo privata+pubblica e input non PEM.
Verifica: `CryptoCBackedTests` 5/5; build standard verdi.

## commonlib/crypto/ — rimossi i generatori random managed morti

`CryptoUtils.cs`: rimossi `CoreRandomInt`, `CoreRandomDouble`, `CoreRandomNormal` e
`DefaultRandom` (`System.Random`), API senza chiamanti nel repo; resta
`CoreRandomCryptoBytes` → `CoreGetRandomBytes` sul RNG C (`gmb_crypto_abi_random`).
Build standard verdi.

## commonlib/tui+gfx/ — enumerazione, z-order e id del WindowManager nel runtime C

`WindowManager.AddWindow` non calcola più `nextId` con un ciclo managed su
`TotalWindowCount`: usa `gmb_window_manager_next_id` (max id esistente + 1).
`WindowManager.ZOrdered` e `GfxWindowManager.ZOrdered` delegano a
`gmb_window_manager_zordered_ids` (filtro desktop, opzione solo-PIXEL, ordinamento per z
crescente in C); `GfxWindowManager.Windows` usa `gmb_window_manager_pixel_ids`,
`GfxWindowManager.WindowCount` usa `gmb_window_manager_pixel_count`. `ManagedWindow.ControlColumns`
legge `(2, w-8, w-5)` da `gmb_managed_window_control_columns`. Tutte le ABI sono in
`gmb_tui_windowmanager.c`/`gmb_tui_widgets.h`; restano facciate, eventi e routing host.
Verifica: `TuiWindowManagerCBackedTests` 4/4 + `PixelWindowCBackedTests` 1/1 (next id,
z-order dopo `Raise`, desktop multiplo, control columns, WindowCount/Windows PIXEL); build
standard verdi.

## commonlib/tui/ — ricerca righe del contenuto finestra nel runtime C

`CWindowLines.Contains`/`IndexOf` non scorrono più le righe managed con `this[i] == item`:
delegano a `gmb_managed_window_line_index_of` (`gmb_tui_windowmanager.c`, `strcmp` da
`start`) tramite `ClipperWmNative.LineIndexOf`. Restano l'adapter `IList<string>` e la
copia/enumerazione host. Verifica: `TuiWindowManagerCBackedTests` 4/4 (esteso a
Contains/IndexOf); build standard verdi.

## commonlib/settings/ — merge Distinct delle liste settings nel runtime C

`SettingsLoader.Merge` non usa più LINQ `Distinct()` sulle liste `DefaultNamespaces`,
`ImportFolders`, `ImportFiles` e `LibraryFolders`: la deduplicazione ordinale conservando
l'ordine di prima occorrenza vive in `gmb_settingsabi_distinct_list`
(`gmb_settings_abi.c`), esposta da `SettingsLoaderNative.DistinctList`; resta in managed
solo il marshalling `string`↔array C e la composizione base+app. Verifica:
`SettingsLoaderCBackedTests` 4/4 (nuovo test merge liste con duplicati); build standard
verdi.

## commonlib/numerics/ — conversione frazione→percentuale di Percentile nel runtime C

`Numerics.Percentile` non calcola più in managed `(int)Math.Round(fraction * 100)`:
delega a `gmb_anf_percentile_fraction` in `gmb_analysis_flat.c`, che converte la frazione
in percentuale con arrotondamento ties-to-even (parità `Math.Round`) e chiama il kernel
`gmb_percentile`; in managed restano solo le guardie e il marshalling. Originale in
`deprecated/commonlib/numerics/Stats.cs`. Verifica: `NumericsCBackedTests` 18/18 (nuovo
test 0.125/0.5/0.375 su 1..100); build standard verdi.

## commonlib/graphics/ — default finestre PIXEL e resize minimo nel runtime C

`GfxWindowManager.AddWindow` non imposta più in managed `Closable/Draggable/Resizable`
né `BorderRadius=6`: `gmb_window_manager_init_pixel` (`gmb_tui_windowmanager.c`) applica i
default C dopo il DEFINE; `ResizeTo` delega a `gmb_window_manager_resize_pixel` (clamp
minimo 16x24 pixel in C, delta e `resize_by` nel runtime). `WindowManager.AddWindow` TUI
non riscrive più `Closable/Draggable` (già default di `gmb_window_manager_add`). Restano
facciate ed enum. Verifica: `TuiWindowManagerCBackedTests` 4/4 +
`PixelWindowCBackedTests` 1/1 (default PIXEL e resize clamp 16x24); build standard verdi.

## commonlib/collections/ — ordinamento di PageRank e ConnectedComponents nel runtime C

`Graph.PageRank` non ordina più in managed con `OrderByDescending`: `gmb_colf_graph_pagerank`
(`gmb_collections_flat.c`) applica l'ordinamento stabile per rank decrescente in C.
`Graph.ConnectedComponents` usa il nuovo `gmb_colf_graph_components_sorted`, che
raggruppa i nodi per componente e ordina i gruppi per dimensione decrescente (ordine
stabile) in C, restituendo `char***` liberato con `gmb_colf_graph_free_scc`; in managed
restano solo mapping id→TNode e costruzione delle liste. Originale già in
`deprecated/commonlib/collections/Graph.cs`. Verifica: `GraphAlgorithmsTests` 17/17
(esteso a ordinamento componenti per dimensione e PageRank); build standard verdi.

## commonlib/strings+graphics/ — ulteriore pulizia adattatori (STR interi e Lines PIXEL)

`StringUtils.Str` per i tipi interi (`sbyte/short/int/long`, `byte/ushort/uint/ulong`)
non costruisce più la stringa con `ToString`/`Convert.ToDouble`: delega a
`ConversionNative.CStrInt/CStrUlong` (`gmb_conv_cstr_int/ulong` del runtime C). Restano
solo i casi host `decimal` e il default `IConvertible`. `PixelWindow.Lines` setter non fa
più `LinesClear`+`LineInsert` per riga: chiama in batch `gmb_managed_window_set_lines`
attraverso `GfxWmNative.SetLines`. Verifica: `StringUtilsCBackedTests` 2/2 +
`PixelWindowCBackedTests` 1/1 (incluso `Lines = null` e set batch); build standard verdi.

## commonlib/collections/ — QueryRange di BinaryIndexedTree nel runtime C

`BinaryIndexedTree.QueryRange` non ricalcola più la somma come `Query(end)-Query(start-1)`
in managed: delega a `gmb_colf_bitree_query_range` → `gmb_coll_bitree_query_range`
(`gmb_collections.c`), reso bounds-safe (fuori range contributo 0, come i guard di
`Query`). Restano solo la conversione `T`↔double e `start > end`. Verifica:
`CollectionsCBackedTests` 13/13 (aggiunti range 0..2, 0..10 e albero vuoto); build
standard verdi.

## commonlib/collections/ — formato HLL (header/validazione/dimensione) nel runtime C

`HyperLogLog.Serialize/Load` non conoscono più il formato (magic `GMBHLL1`, header 9 byte,
hash id, precisione): il runtime C `gmb_hll.c` espone `gmb_hll_serialized_size` e
`gmb_hll_deserialize_checked` (con codici diagnostici per magic/hash/precisione/registri),
poi esposti da `gmb_collections_flat.c` a `CollectionsNative`; `HyperLogLog` delega e si
limita a costruire l'eccezione dal codice e alla conversione Latin-1 string↔byte. Anche il
clamp di precisione del costruttore e la decisione di `Merge` (precisioni diverse)
vivono nel kernel C; restano i soli `const` pubblici di API. Originale in
`deprecated/commonlib/collections/HyperLogLog.cs`. Verifica: `CollectionsCBackedTests`
13/13 (blob valido + magic/hash/precisione errati); build standard verdi.

## commonlib/tui/ — Prompt/message di TuiClipper sul runtime C

`TuiClipper.Prompt` non costruisce più in managed la riga di spazi per cancellare il
vecchio messaggio né chiama due `ScreenBuffer.SetString`: delega a
`gmb_screen_prompt_message` in `gmb_screen_buffer.c` (cancellazione old text da
`*message_col`, scrittura nuovo text in `(col,row)`, aggiornamento `*message_col`), la
stessa funzione ora usata da `gmb_clipper_scrn_prompt` in `gmb_tui_clipper.c`; in
managed restano `MessageRow/MessageText` e `ScreenBuffer.PromptMessage`. Originale in
`deprecated/commonlib/tui/TuiClipperState.cs`. Verifica: `TuiPrimitivesCBackedTests` +
`ScreenBufferCBackedTests` 22/22 (nuovo test prompt/cancellazione/riga non messaggio);
build standard verdi.

## commonlib/format/ — riconoscimento placeholder numerici di FORMAT nel runtime C

`FormatUtils.HasNumericTokens` non scorre più la maschera in managed con
`AsSpan().IndexOfAny('#', '0')`: delega a `gmb_fmt_has_numeric_tokens` in `gmb_format.c`
(esposta da `FormatNative.HasNumericTokens`). Restano dispatch per tipo host e conversione
OADate/seriali. Verifica: `FormatCBackedTests` 3/3 (aggiunti TimeSpan con maschera
numerica `0` e data `HH:mm`); build standard verdi.

## commonlib/tui/ — SetChar con colori opzionali di ScreenBuffer nel runtime C

`ScreenBuffer.SetChar` non legge più la cella esistente in managed (`GetCell` + fallback
`ForegroundRgb/BackgroundRgb ?? White/Black`) per i colori null: delega a
`gmb_screen_setchar_opts` in `gmb_screen_buffer.c` (use_fg/use_bg=0 conserva il colore
della cella), la stessa primitiva usata da SetString/FillRect. Originale già in
`deprecated/commonlib/tui/ScreenBuffer.cs`. Verifica: `ScreenBufferCBackedTests` +
`ConsoleRendererCBackedTests` 3/3 (aggiunto SetChar con colore preservato); build
standard verdi.

## commonlib/crypto/ — validazione Base64URL nel runtime C

`CryptoUtils.CoreFromBase64Url` non fa più in managed `Trim()` né il controllo
`s.Length % 4 == 1`: `gmb_base64url_decode` (`gmb_encoding.c`) trimma gli spazi esterni e
rifiuta `len % 4 == 1` restituendo NULL (→ `FormatException` dal bridge); la validazione
dei caratteri resta nel kernel condiviso. Originale già in
`deprecated/commonlib/crypto/CryptoUtils.cs`. Verifica: `CryptoCBackedTests` 5/5
(aggiunti input con spazi, "A" e caratteri invalidi); build standard verdi.

## commonlib/collections/ — strategia di Graph.FindPath normalizzata nel runtime C

`Graph.FindPath` non applica più `strategy.ToLowerInvariant()` in managed: passa la stringa
grezza a `gmb_graph_find_path` (`gmb_graph.c`), che confronta `bfs`/`breadth`/`astar`/`a*`
in modo ASCII case-insensitive (`graph_ieq_ascii`). Restano mapping id→nodo e decodifica
path. Originale già in `deprecated/commonlib/collections/Graph.cs`. Verifica:
`GraphAlgorithmsTests` 17/17 (aggiunti BFS/Breadth/A* maiuscoli); build standard verdi.

## commonlib/crypto/ — selezione hash/HMAC per nome nel runtime C

`CryptoUtils.CoreHashData`/`CoreHmac` non contengono più gli switch sugli algoritmi né le
dimensioni dei digest: `gmb_crypto_hash_named`/`gmb_crypto_hmac_named`
(`gmb_crypto_abi.c`) confrontano i nomi in modo ASCII case-insensitive e invocano il kernel
C, ritornando la lunghezza del digest; `CryptoNative.HashNamed/HmacNamed` fanno il
marshalling. Restano in managed solo l'eccezione per algoritmo sconosciuto e la copia del
buffer. Originale già in `deprecated/commonlib/crypto/CryptoUtils.cs`. Verifica:
`CryptoCBackedTests` 5/5 (aggiunti nomi lowercase e algoritmi sconosciuti); build
standard verdi.

## commonlib/http/ — gate Content-Type di form/multipart nel runtime C

`RequestBodyParser.ParseFormDictionary` non controlla più in managed il prefisso
`application/x-www-form-urlencoded`: usa `gmb_http_form_parse` (`gmb_network.c`, gate di
prefisso `strncasecmp` corretto — prima `strcasestr` accettava il tipo in qualunque
posizione) via `HttpProtocolNative.FormParse`. `ParseMultipartData` rimuove il controllo
managed `StartsWith("multipart/form-data")`: il gate resta in
`gmb_http_multipart_parse_bin`. Restano la conversione C→dizionario `FormField/FileField`
e il marshalling. Originale già in `deprecated/commonlib/http/RequestBodyParser.cs`.
Verifica: `HttpParserCBackedTests` 3/3 (aggiunti content-type con form in coda e null);
build standard verdi.

## commonlib/datetime/ — DateDiff oggetto/TimeSpan nel runtime C

`DateUtils.CoreDateDiff` non normalizza più l'intervallo né sceglie i tick per d/h/n/s in
managed: `gmb_dt_abi_datediff_object` (`gmb_datetime_abi.c`) valida l'intervallo, calcola
il diff col kernel C e per d/h/n/s ritorna i tick con arrotondamento ties-to-even (pari a
`Math.Round`), altrimenti il valore troncato; `DateUtilsNative.DateDiffObject` fa il
marshalling e `DateUtils` converte solo in `TimeSpan`/`long`. Originale già in
`deprecated/commonlib/datetime/DateUtils.cs`. Verifica: `DateUtilsCBackedTests` 2/2
(aggiunti `D` maiuscolo, h/n/s con TimeSpan); build standard verdi.

## commonlib/crypto/ — AES-GCM password decrypt con status nel runtime C

`CryptoUtils.CoreAesDecrypt` non controlla più in managed la lunghezza minima
`salt(16)+nonce(12)+tag(16)` né i costanti privati AES: `gmb_crypto_aes_decrypt_checked`
(`gmb_aes.c`) distingue formato invalido (1 → `ArgumentException`) da auth fallita (2 →
`AuthenticationTagMismatchException`) e ritorna il buffer plaintext; `gmb_aes_decrypt_password`
delega allo stesso helper. `CryptoNative.AesDecryptChecked` fa il marshalling. Originale già
in `deprecated/commonlib/crypto/CryptoUtils.cs`. Verifica: `CryptoCBackedTests` 5/5
(aggiunto input cifrato troppo corto); build standard verdi.

## commonlib/crypto/ — policy keygen RSA/ECDSA nel runtime C

`CryptoUtils.GenerateKeyPair` non contiene più dispatch algoritmo/default/validazioni
chiave-curva: `gmb_crypto_keygen_named` (`gmb_crypto_abi.c`) riconosce RSA/ECDSA
case-insensitive, valida RSA ≥2048 e curva ECDSA supportata (default `secp256k1`),
invoca `gmb_crypto_keygen_pem` e ritorna status + kind (1 ECDSA / 2 RSA) e PEM;
`CryptoNative.KeygenNamed` fa il marshalling e `CryptoUtils` mappa gli status nelle
eccezioni e costruisce i `CryptoKey`. Originale già in
`deprecated/commonlib/crypto/CryptoUtils.cs`. Verifica: `CryptoCBackedTests` 5/5
(aggiunti algoritmo sconosciuto, RSA 1024 e curva non supportata); build standard verdi.

## commonlib/screens/ — flag configurazione ottimale REPL nel runtime C

`ScreenConfig.GetOptimalConfigForMonospaceRepl` non decide più in managed tra font
legacy-mono e moderno: `gmb_screen_config_optimal_mono_flags` (`gmb_screen_config.c`)
ritorna un bitmask con hinting (bit0-1), `use_logical_size_scaling` (bit2) e
`use_native_resolution_rendering` (bit3), usando `gmb_screen_font_is_legacy_mono`;
`NativeScreenConfig` fa il bridge e `ScreenConfig` mappa il bitmask nel record. Restano
i campi host (font/griglia) e il modello. Originale già in
`deprecated/commonlib/screens/ScreenConfig.cs`. Verifica: `ScreenConfigCBackedTests` 1/1
(esteso a griglia); build standard verdi.

## commonlib/crypto/ — decode Base64 validato nel runtime C

`CryptoUtils.CoreFromBase64` non chiama più separatamente `Base64Valid` + `Base64Decode`
né il helper managed `ConvertBool`: `gmb_crypto_base64_decode_checked`
(`gmb_crypto_abi.c`) valida con `gmb_crypto_abi_b64_valid` e decodifica in un solo passo,
ritornando 1/0 + buffer heap; `CryptoNative.Base64DecodeChecked` fa il marshalling. Resta
solo il `FormatException` managed sul fallimento. Originale già in
`deprecated/commonlib/crypto/CryptoUtils.cs`. Verifica: `CryptoCBackedTests` 5/5
(aggiunti Base64 vuoto e con spazi/padding); build standard verdi.

## commonlib/crypto/ — validazione ChaCha20/Poly1305 nel runtime C

`CryptoUtils` non controlla più in managed le lunghezze chiave (32), nonce (12) e tag
(16) né decide il fallimento AEAD: `gmb_crypto_chacha20_checked`,
`gmb_crypto_chacha20poly1305_encrypt_checked` e
`gmb_crypto_chacha20poly1305_decrypt_checked` (`gmb_crypto_abi.c`) validano i formati e
invocano i kernel C ritornando status espliciti (1 key, 2 nonce, 3 tag, 4 cifratura,
5 auth); `CryptoNative` fa il marshalling e `CryptoUtils` mappa gli status in
`ArgumentException`/`CryptographicException`/null. Originale già in
`deprecated/commonlib/crypto/CryptoUtils.cs`. Verifica: `CryptoCBackedTests` 5/5
(aggiunti key/nonce/tag invalidi); build standard verdi.

## commonlib/paths/ — PackagesSearchPath con dedup/ordine nel runtime C

`GmbiPaths.PackagesSearchPath` non calcola più in managed `Path.GetFullPath(local)==
Path.GetFullPath(cache)` né costruisce l'array: `gmb_paths_host_packages_search`
(`gmb_paths_host_abi.c`) normalizza i due percorsi, li confronta in modo ASCII
case-insensitive e ritorna `local\ncache` oppure solo `cache`; `GmbiPathsNative` fa il
marshalling e `GmbiPaths` divide in lista. Restano API e join host. Originale già in
`deprecated/commonlib/paths/GmbiPaths.cs`. Verifica: `GmbiPathsCBackedTests` 1/1 (percorsi
assoluti + contiene cache); build standard verdi.

## commonlib/numerics/ — Chi2Contingency total==0 nel kernel C

`StatsCommon.Chi2Contingency` non somma più la tabella né decide il caso `total == 0`:
`gmb_chi2con_flat` (`gmb_stats.c`) rileva `total == 0` e ritorna
Statistic/PValue/DegreesOfFreedom a NaN; `StatsCommon` mantiene solo le guardie
strutturali `rows == 0`/`cols == 0` e il flatten row-major. Originale archiviato in
`deprecated/commonlib/numerics/StatsCommon.cs`. Verifica: `NumericsCBackedTests` +
`SciPyStatsInverseTests` 31/31 (nuovo test tabella tutta-zero/colonne vuote); build
standard verdi.

## commonlib/numerics/ — guardie normalità/descrittive nel runtime C

`StatsCommon` non decide più in managed i casi vuoti/piccoli: `SkewTest`,
`KurtosisTest`, `JarqueBeraTest`, `Mode`, `Moment` e `Describe` inoltrano direttamente
ai kernel. `gmb_jarquebera` (`gmb_stats.c`) ritorna dict a NaN per `n < 3` (prima
0/0, ora parità con IL/PCode) e `gmb_describe` gestisce `n <= 0` ritornando `Nobs=0`
e NaN senza accedere a `a[0]`. Originale già in
`deprecated/commonlib/numerics/StatsCommon.cs`. Verifica: `NumericsCBackedTests` +
`SciPyStatsInverseTests` 32/32 (nuovo test guardie); build standard verdi.

## commonlib/numerics/ — ANOVA caso ssWithin zero nel kernel C

`Advanced.Anova` non decide più in managed i casi degeneri: `gmb_analysis_anova`
(`gmb_math.c`) con `sswV == 0` ritorna `NaN`/`NaN` con ss a 0 quando anche `ssbV == 0`,
oppure `+Inf`/p=1 con `ssWithin=0` quando `ssbV > 0`; `Anova` inoltra direttamente il
risultato di `AnalysisNative.Anova`, mantenendo solo validazione, flatten e sizes.
Originale già in `deprecated/commonlib/numerics/Advanced.cs`. Verifica:
`NumericsCBackedTests` + `SciPyAnovaParityTests.CommonLibAnovaMatchesSciPyFOneWay` verdi
(aggiunti casi gruppi identici/gruppi separati); build standard verdi.

## commonlib/numerics/ — guardie duplicate Bo/Boost rimosse dalle facciate

`Bo` (`BoNext`, `AteIpw`, `AteMatching`) e `Boost` (`BoostFit`, `BoostPredict`,
`BoostScore`) non duplicano più in managed i controlli già presenti nei kernel C:
`gmb_mv_boost_score` (`gmb_math.c`) aggiunge il controllo `mlen < 4` e `BoostFit`
lascia a `gmb_mv_boost_fit_alloc` la validazione e il default `lr=0.1`. Restano
l'adattamento dei parametri (min lunghezze, flatten `double[][]`) e la guardia su `x`
vuota in `BoostPredict` (ABI senza lunghezza). Originali già in
`deprecated/commonlib/numerics/Bo.cs` e `Boost.cs`. Verifica:
`NumericsCBackedTests` 20/20 (aggiunti casi invalidi/default lr); build standard
verdi.

## commonlib/numerics/ — guardie Fitting nel runtime C

`Fitting.ChebEval`, `PolyLs` e `RSquared` non duplicano più in managed le guardie già
presenti nei kernel C: `gmb_fit_cheb_eval` (`gmb_math.c`) aggiunge il controllo
`!coef || m < 1 → NAN`; `gmb_fit_poly_ls` e `gmb_fit_rsquared` gestiscono già input
vuoti/invalidi con gli stessi valori restituiti. Resta solo l'adattamento delle
lunghezze in `AnalysisNative.PolyLs` (`Math.Min`). Originale archiviato in
`deprecated/commonlib/numerics/Fitting.cs`. Verifica: `NumericsCBackedTests` 20/20 +
test PolyLs/RSquared 23/23; build standard verdi.

## commonlib/numerics/ — validazione dominio Special nei kernel C

`Special.cs` non applica più guardie di dominio managed (NaN/infiniti/range): i controlli
sono nei kernel `gmb_math.c` — `gmb_gamma_p` e `gmb_incbeta` rifiutano con NaN i domini
non validi (incluso `a<=0`/`b<=0`), `gmb_gammaincc`/`gmb_betaln`/`gmb_erfinv`/
`gmb_erfcinv`/`gmb_gammaincinv`/`gmb_gammainccinv`/`gmb_betaincinv` gestiscono NaN e
range, `gmb_besselj`/`gmb_besseli` rifiutano argomenti NaN. `Special.cs` resta pura
inoltro a `SpecialNative`; originali in `deprecated/commonlib/numerics/Special.cs`.
Verifica: `NumericsCBackedTests` + `SciPySpecialTests` (escluso il test PCode
`PCode_Dispatches_Vector_Metrics` per cache `gmbmath`/`ofx_vector_create` mancante)
27/27; build standard verdi.

## commonlib/numerics/ — guardie distribuzioni Stats/StatsInverse nei kernel C

`Stats` e `StatsInverse` non duplicano più in managed le guardie di dominio delle
distribuzioni già presenti nei kernel (`gmb_math.c`): rimosse le guardie/reindirizzi
per lognormale, chi, chi-quadro, beta, Weibull, F, esponenziale, Pareto, logistica,
triangolare, Poisson, geometrica, binomiale negativa, ZTPoisson e non-centrali;
restano solo le eccezioni tipate dell'API (`ArgumentOutOfRangeException`/`ArgumentException`)
e l'adattamento d'ordine `StatsDistNative`. `gmb_dist_pareto_cdf`,
`gmb_dist_logistic_cdf` e `gmb_dist_uniform_cdf` ora ritornano `NaN` su parametri
invalidi (parità con la facciata); `gmb_dstf_uniform_sf` inoltra direttamente.
Originali in `deprecated/commonlib/numerics/Stats.cs` e `StatsInverse.cs`. Verifica:
`NumericsCBackedTests` + `SciPyStatsInverseTests` 35/35; build standard verdi.

## commonlib/numerics/ — guardie piccoli campioni e RMT nel runtime C

`StatsCommon` (`PearsonR`, `SpearmanR`, `KendallTau`, `FTest`, `LinRegress`,
`MannWhitneyU`, `GammaPdf/Cdf/Ppf`), `Stats` (`RmtLambdaPlus/Minus`, `RmtCoherence`,
`RmtPrincipalAngle`) e `Advanced.MaxReturn` non duplicano più le guardie managed:
`gmb_stats.c` (`gmb_pearsonr`/`spearmanr`/`kendalltau`/`linregress`/`mannwhitney`)
ritorna dict a NaN per `n < 2` (o input vuoto), mentre gamma/RMT/max usano già i
controlli dei kernel `gmb_math.c`. Restano l'API managed e le eccezioni host.
Originali già in `deprecated/commonlib/numerics/{StatsCommon,Stats,Advanced}.cs`.
Verifica: `NumericsCBackedTests` + `SciPySpecialTests` 29/29; build standard verdi.

## commonlib/numerics/ — fase ellittica (asin sn) nel runtime C

`SignalFilters.EllipSnCnDn` non calcola più `Math.Asin(sn)` in managed: la fase
`am(u,m) = asin(sn(u,m))` è nel kernel `gmb_ellip_phase` (`gmb_filters.c`), esposto
da `gmb_flf_ellip_phase` (`gmb_filter_flat.c`/`.h`) e chiamato da `SignalFiltersNative`.
Originale in `deprecated/commonlib/numerics/SignalFilters.cs`. Verifica:
`SciPySignalFiltersTests` + `NumericsCBackedTests` 35/35; build standard verdi.

## commonlib/numerics/ — validazioni Advanced nel runtime C

`Advanced` delega al C le guardie di `EuclideanDistanceSquared` (lunghezze uguali),
`YuleWalker` (ACF troppo corta/null), `SubtractRowVector` (colonne/vettore) e `Anova`
(gruppi sufficienti e gradi di libertà): `gmb_stats_check_same_len` e
`gmb_stats_check_anova` (`gmb_stats.c`) ritornano status espliciti, esposti da
`gmb_anf_check_same_len/anova` (`gmb_analysis_flat.c`/`.h`) e
`AnalysisNative.CheckSameLen/CheckAnova` (YuleWalker usa `CheckArray` già esistente);
`Advanced.cs` mappa gli status nelle stesse eccezioni. Originale già in
`deprecated/commonlib/numerics/Advanced.cs`. Verifica: `NumericsCBackedTests` +
`CommonLibAnovaMatchesSciPyFOneWay` 37/37; build standard verdi.

## commonlib/ — validazioni ArrayUtils Pad/Zip nel runtime C

`ArrayUtils.Pad` e `ArrayUtils.Zip` non eseguono più in managed le guardie su
lunghezza negativa / array mancanti: `gmb_arr_check_pad_len`
(`gmb_arrayutils_abi.c`) espone lo status per `Pad`, mentre `Zip` usa il codice di
ritorno -1 di `gmb_arr_zip`; `ArrayUtilsNative.Pad/Zip` mappano i codici nelle stesse
eccezioni (`ArgumentOutOfRangeException`/`ArgumentException`). Originali già in
`deprecated/commonlib/ArrayUtils.cs` e `ArrayUtilsNative.cs`. Verifica:
`ArrayUtilsCBackedTests` 2/2; build standard verdi.

## commonlib/numerics/ — validazione ChiSquareGoodnessOfFit nel runtime C

`HypothesisTests.ChiSquareGoodnessOfFit` non esegue più in managed controlli su
lunghezze, valori non finiti, negatività, attese positive e somma delle frequenze:
`gmb_chi2_gof_check` (`gmb_stats.c`) ritorna uno status esplicito (1..10), esposto da
`gmb_stf_chi2_check` (`gmb_stats_flat.c`/`.h`) e `HypothesisNative.Chi2Check`;
`HypothesisTests` mappa gli status nelle stesse eccezioni tipate. Originale in
`deprecated/commonlib/numerics/HypothesisTests.cs`. Verifica: `NumericsCBackedTests`
25/25 (nuovo test validazione/successo); build standard verdi.

## commonlib/numerics/ — validazione campioni HypothesisTests nel runtime C

`HypothesisTests.ValidateSample` non controlla più in managed nullità, lunghezza
minima e finitezza dei campioni: `gmb_stats_check_sample` (`gmb_stats.c`) ritorna
status 1/2/3, esposto da `gmb_stf_check_sample` (`gmb_stats_flat.c`/`.h`) e
`HypothesisNative.CheckSample`; `ValidateSample` mappa gli status nelle stesse
eccezioni (`ArgumentNullException`/`ArgumentException`). Originale già in
`deprecated/commonlib/numerics/HypothesisTests.cs`. Verifica: `NumericsCBackedTests`
+ `SciPyStatsInverseTests` 38/38; build standard verdi.

## commonlib/numerics/ — serie vuote/degeneri e interpolazione polinomiale nel C

`Advanced.AutoCorrelation`, `YuleWalker` (`p == 0`) e `MaCoefficients` non decidono
più in managed i casi vuoti/degeneri: il kernel/facciata C gestisce `n <= 1`, `max_lag < 0`,
`q <= 0`/`q >= n` e varianza nulla ritornando buffer vuoto (`out_len = 0`), e
`AnalysisNative.Take` interpreta `len <= 0` come `[]`; resta solo l'eccezione API per
ACF troppo corto in `YuleWalker`. `gmb_interp_polynomial` (`gmb_math.c`) ritorna `NaN`
per `n <= 0` (o puntatori nulli), rimuovendo la guardia managed in
`InterpolatePolynomial`. Originali già in `deprecated/commonlib/numerics/{Advanced,
Interpolation}.cs`. Verifica: `NumericsCBackedTests` 26/26; build standard verdi.

## commonlib/numerics/ — guardie serie temporali degeneri nel runtime C

`TimeSeries` non decide più in managed i casi vuoti/degeneri: `Returns`, `Volatility`,
`Outliers`, `FracDiff`, `BmaWeights`, `Kalman1D`, `StationaryBootstrap`, `OuFit`,
`Garch11`, `Granger` e `HurstDfa` inoltrano direttamente ai kernel C, che già
ritornano array vuoti o NaN nei casi limite. `TimeSeriesNative.TakeAllowEmpty` tratta
`out_len <= 0` come `[]` solo per i kernel che allocano buffer opzionali, preservando
il lancio su errore per le altre funzioni. Restano le eccezioni API
(`ArgumentNullException`/`ArgumentException`) e la selezione metodo Z/IQR.
Originali in `deprecated/commonlib/numerics/TimeSeries.cs` e `TimeSeriesNative.cs`.
Verifica: `NumericsCBackedTests` + `NumericsPortedKernelsTests` 38/38; build standard
verdi.

## commonlib/numerics/ — Kruskal gruppi vuoti/insufficienti nel runtime C

`StatsCommon.Kruskal` non decide più in managed i casi `k < 2` o totale osservazioni
zero: `gmb_kruskal_flat`, `gmb_kruskal_jagged` e `gmb_kruskal` (`gmb_stats.c`)
ritornano il dict a `NaN` (parità con la facciata) invece di un errore. Restano in
managed il conteggio totale e il flatten/sizes. Originale già in
`deprecated/commonlib/numerics/StatsCommon.cs`. Verifica: `NumericsCBackedTests`
28/28; build standard verdi.

## commonlib/numerics/ — validazioni coppie/Fisher/Z/Shapiro nel runtime C

`HypothesisTests` delega al C anche i controlli su coppie di campioni
(`gmb_stats_check_pair`: null/lunghezza/non-finiti/lunghezze diverse per
`TTestIndependent`, `TTestPaired`, `KolmogorovSmirnovTwoSample`), conteggi Fisher
(`gmb_stats_check_fisher4`), deviazione standard dello Z-test
(`gmb_stats_check_ztest`) e limite massimo Shapiro (`gmb_stats_check_max_len`);
wrapper `gmb_stf_check_*` in `gmb_stats_flat.c`/`.h` e metodi in
`HypothesisNative`. `ValidatePair` mappa gli status nelle stesse eccezioni tipate.
Originale già in `deprecated/commonlib/numerics/HypothesisTests.cs`. Verifica:
`NumericsCBackedTests` + `SciPyStatsInverseTests` 40/40; build standard verdi.

## commonlib/ — SetStringN e guardia Chunk delegate al C

`ScreenBuffer.SetStringN` non calcola più in managed `Math.Min(s.Length, maxLen)` né
il cursore `x + n`: passa `maxLen` al kernel `gmb_screen_setstring_n_opts`, che conta
i caratteri UTF-8 e ritorna direttamente la nuova colonna. `ArrayUtils.Chunk` non
duplica più `ArgumentOutOfRangeException.ThrowIfNegativeOrZero`: `ArrayUtilsNative.Chunk`
solleva già `ArgumentOutOfRangeException` sul codice negativo del kernel C. Originali
già in `deprecated/commonlib/tui/ScreenBuffer.cs` e `deprecated/commonlib/ArrayUtils.cs`.
Verifica: `ScreenBufferCBackedTests` + `ArrayUtilsCBackedTests` 3/3; build standard
verdi.

## commonlib/numerics/ — validazioni parametri distribuzioni nel runtime C

`Stats.cs` non esegue più in managed i controlli sui parametri che sollevano
eccezioni: `gmb_dist_check_positive`, `check_probability`, `check_binomial`,
`check_negbinom` e `check_bounds` (`gmb_math.c`) ritornano status espliciti, esposti da
`gmb_dstf_check_*` (`gmb_dist_flat.c`/`.h`) e `StatsDistNative.Check*`.
`NormalPdf/Cdf`, `ChiCdf/Sf`, `ChiSquaredCdf`, `StudentTPdf/Cdf`, `ExponentialCdf`,
`LogisticPdf`, `UniformPdf`, `SkewedNormalPdf`, `BernoulliPmf`, `BinomialPmf`,
`GeometricPmf`, `NegativeBinomialPmf` mappano gli status nelle stesse eccezioni
tipate. Originale già in `deprecated/commonlib/numerics/Stats.cs`. Verifica:
`NumericsCBackedTests` + `SciPyStatsInverseTests` 41/41; build standard verdi.

## commonlib/http/ — freschezza cache pagine BSP (dipendenze) nel runtime C

`BspRuntime.CacheGet` non controlla più in managed `File.Exists`/`File.GetLastWriteTimeUtc`
della pagina e di ogni `.inc` dipendente: `gmb_bsp_rc_page_fresh` (`gmb_bsp_cache_abi.c`)
confronta l'mtime (in tick .NET 100ns) della pagina e delle dipendenze esistenti con
`SourceModified`, ritornando 1 solo se la pagina esiste e nessuna dipendenza è più
recente. `BspRuntimeNative.PageFresh` fa il marshalling del path e dell'array di
dipendenze (UTF-8). Restano in managed la cache dei `CachedPage` e il calcolo di
`SourceModified` in `CacheStore` (adattatore host). Originali in
`deprecated/commonlib/http/BspRuntime.cs` e `BspRuntimeNative.cs`. Verifica:
`BspRuntimeCBackedTests` 3/3 (incluso test con dipendenze aggiornate/mancanti/pagina
cancellata); build standard verdi.

## commonlib/numerics/ — validazioni GP/GMM/SVM/RMT/multivariate nel C

`Stats` non valuta più in managed i controlli di validità di GP regression, GMM EM 1D,
SVM multiclasse, RMT spectral norm e distribuzioni multivariate: `gmb_mv_check_gp`,
`check_gmm`, `check_svm`, `check_rmt_spectral`, `check_dim`, `check_student` in
`gmb_math.c` ritornano status espliciti; wrapper in `gmb_stats_flat.c`/`.h`
(`gmb_stf_check_gp/gmm`) e `gmb_analysis_flat.c`/`.h` (`gmb_anf_check_*`) con bridge
`HypothesisNative.CheckGpRegress/CheckGmm` e `AnalysisNative.CheckSvm/CheckRmtSpectral/
CheckMvDim/CheckMvStudent`. Originale già in `deprecated/commonlib/numerics/Stats.cs`.
Verifica: `NumericsCBackedTests` 30/30; build standard verdi.

## commonlib/numerics/ — validazioni statistiche descrittive nel C

`Stats` non valuta più in managed nullità/lunghezza minima di `Mean`, `Median`,
`Variance`, `StdDev`, `Skewness`, `Kurtosis`, `Correlation`, `Min`, `Max`, `Percentile`
e `Mad`: `gmb_stats_check_array`, `gmb_stats_check_correlation` e
`gmb_stats_check_fraction` (`gmb_stats.c`) ritornano status espliciti, esposti da
`gmb_anf_check_array/correlation/fraction` (`gmb_analysis_flat.c`/`.h`) e
`AnalysisNative.CheckArray/CheckCorrelation/CheckFraction`; `Stats.cs` mappa gli
status nelle stesse eccezioni. Originale già in `deprecated/commonlib/numerics/Stats.cs`.
Verifica: `NumericsCBackedTests` + `SciPyStatsInverseTests` 43/43; build standard
verdi.

## commonlib/http/ — SourceModified cache pagine BSP nel runtime C

`BspRuntime.CacheStore` non legge più in managed `File.Exists`/`File.GetLastWriteTimeUtc`
per calcolare `SourceModified`: `gmb_bsp_rc_source_ticks` (`gmb_bsp_cache_abi.c`)
calcola in C il massimo tra mtime della pagina e delle dipendenze esistenti (in tick
.NET, fallback `DateTime.UtcNow.Ticks` se la pagina manca); `BspRuntimeNative.SourceTicks`
fa il marshalling UTF-8 e `CacheStore` costruisce solo il `DateTime` UTC. Originale già
in `deprecated/commonlib/http/BspRuntime.cs` (e `BspRuntimeNative.cs`). Verifica:
`BspRuntimeCBackedTests` 3/3 (verificato anche `SourceModified` = max pagina/dipendenza);
build standard verdi.

## commonlib/numerics/ — Chi2Contingency tabella vuota nel runtime C

`StatsCommon.Chi2Contingency` non decide più in managed i casi `rows == 0`/`cols == 0`:
calcola solo `rows`/`cols` per il flatten e delega; `gmb_chi2con_flat` e
`gmb_chi2con_jagged` (`gmb_stats.c`) ritornano il dict a `NaN` anche per tabella
vuota/invalida (parità con la facciata). Originale già in
`deprecated/commonlib/numerics/StatsCommon.cs`. Verifica: `NumericsCBackedTests`
31/31; build standard verdi.

## commonlib/numerics/ — validazioni base TimeSeries nel runtime C

`TimeSeries` delega al C le validazioni di `MovingAverage`, `Ema`, `Difference`,
`Returns`, `Autocorrelation`, `Deseasonalize`, `Decompose` e `MinMax`:
`gmb_ts_check_window`, `check_ema`, `check_difference`, `check_lag`,
`check_season` (`gmb_timeseries.c`) e `gmb_stats_check_array` ritornano status
espliciti, esposti da `gmb_tsf_check_*` (`gmb_ts_flat.c`/`.h`) e
`TimeSeriesNative.CheckWindow/CheckEma/CheckDifference/CheckLag/CheckSeason/CheckSeries`;
la facciata mappa gli status nelle stesse eccezioni. Originali già in
`deprecated/commonlib/numerics/TimeSeries.cs` e `TimeSeriesNative.cs`. Verifica:
`NumericsCBackedTests` + `NumericsPortedKernelsTests` 43/43; build standard verdi.

## commonlib/numerics/ — validazioni funzioni rolling TimeSeries nel C

`TimeSeries` delega al C le validazioni di tutte le funzioni `Rolling*`
(`Mean`, `StdDev`, `Skewness`, `Kurtosis`, `Median`, `Quantile`, `Sharpe`, `Mad`,
`ZScore`, `Autocorrelation`, `Covariance`, `Regression`, `RegressionPairs`, `Delta`,
`Sortino`, `MinMax`, `Correlation`): `gmb_ts_check_rolling`, `check_rolling2`,
`check_rolling_lag` (`gmb_timeseries.c`) e `gmb_stats_check_fraction` ritornano status
espliciti, esposti da `gmb_tsf_check_*` (`gmb_ts_flat.c`/`.h`) e
`TimeSeriesNative.CheckRolling/CheckRolling2/CheckRollingLag/CheckFraction`;
la facciata mappa gli status nelle stesse eccezioni. Originali già in
`deprecated/commonlib/numerics/TimeSeries.cs` e `TimeSeriesNative.cs`. Verifica:
`NumericsCBackedTests` + `NumericsPortedKernelsTests` 44/44; build standard verdi.

## commonlib/numerics/ — validazioni modelli TimeSeries nel C

`TimeSeries` delega al C le guardie di `Johansen`, `Dfgls`, `EngleGranger`, `Kpss`,
`Qlr`, `HmmForward`, `HmmViterbi` e `HmmFit`: `gmb_ts_check_johansen`, `check_dfgls`,
`check_engle_granger`, `check_kpss`, `check_qlr`, `check_hmm`, `check_hmm_fit`
(`gmb_timeseries.c`) ritornano status espliciti, esposti da `gmb_tsf_check_*`
(`gmb_ts_flat.c`/`.h`) e `TimeSeriesNative.Check*`; la facciata ritorna gli stessi
valori neutrali (`NaN`/array vuoti) sui casi invalidi. Originali già in
`deprecated/commonlib/numerics/TimeSeries.cs` e `TimeSeriesNative.cs`. Verifica:
`NumericsCBackedTests` + `NumericsPortedKernelsTests` 45/45; build standard verdi.

## commonlib/numerics/ — validazioni scalari Math nel runtime C

`Math` delega al C le guardie di `Sqr`, `Asin`, `Acos`, `Factorial`, `Perm` e
`Comb`: `gmb_math_check_nonneg`, `gmb_math_check_unit_range`,
`gmb_math_check_factorial`, `gmb_math_check_perm_comb` (`gmb_math.c`) ritornano
status espliciti, esposti da `gmb_anf_check_*` (`gmb_analysis_flat.c`/`.h`) e
`MathNative.Check*`; `Math.cs` mappa gli status nelle stesse eccezioni
(`ArgumentOutOfRangeException`/`OverflowException`/`ArgumentException`). Originale
già in `deprecated/commonlib/numerics/Math.cs`. Verifica: `NumericsCBackedTests`
35/35; build standard verdi.

## commonlib/numerics/ — default/null residui TimeSeries e HoltWinters nel C

`TimeSeries.Volatility(null)` non controlla più null in managed: `TimeSeriesNative.Volatility`
passa il puntatore nullable al kernel `gmb_ts_volatility`, che già ritorna 0.0 tramite
`gmb_ts_returns`; `TimeSeries.Outliers` usa `CheckSeries` per il null;
`HmmFit` delega il default `nIter < 1 → 100` al kernel `gmb_ts_hmm_fit`; `HoltWintersFit`
non normalizza più null in managed e `gmb_anf_holt_winters` (`gmb_analysis_flat.c`)
gestisce `n == 0` (incluso puntatore nullo) ritornando mse 0 e successo.
Originali in `deprecated/commonlib/numerics/{TimeSeries,TimeSeriesNative,Advanced,
AnalysisNative}.cs`. Verifica: `NumericsCBackedTests` + `NumericsPortedKernelsTests`
48/48; build standard verdi.

## commonlib/numerics/ — validazioni Analysis (ADF/KMeans) nel runtime C

`Analysis.AdfTest` usa `AnalysisNative.CheckArray` (minimo 5 poi 6 punti) e
`Analysis.KMeansCluster` usa il nuovo `gmb_math_check_kmeans` (`gmb_math.c`, status
`k<=0` / `n<k`), esposto da `gmb_anf_check_kmeans` (`gmb_analysis_flat.c`/`.h`) e
`AnalysisNative.CheckKmeans`; la facciata mappa gli status nelle stesse
`ArgumentException`. Originale archiviato in `deprecated/commonlib/numerics/Analysis.cs`.
Verifica: `NumericsCBackedTests` 38/38; build standard verdi.

## commonlib/numerics/ — ARIMA nd effettivo nel runtime C

`Analysis.ArimaFit` non calcola più in managed `nd` né normalizza null: il nuovo
`gmb_math_arima_nd` (`gmb_math.c`), esposto da `gmb_anf_arima_nd`
(`gmb_analysis_flat.c`/`.h`) e chiamato da `AnalysisNative.ArimaFit`, valida
`n`/`d` e ritorna la lunghezza effettiva della serie differenziata (o `-1`);
`AnalysisNative` alloca `fitted` solo se valido e passa il puntatore nullable al
kernel `gmb_anf_arima_fit`. La facciata inoltra direttamente. Originali già in
`deprecated/commonlib/numerics/Analysis.cs` e `AnalysisNative.cs`. Verifica:
`NumericsCBackedTests` 38/38 (inclusi ARIMA vuoto/null); build standard verdi.

## commonlib/numerics/ — validazione valori finiti FFT nel runtime C

`FFT.ValidateFinite` non scorre più gli array in managed: `gmb_math_check_finite_index`
(`gmb_math.c`) trova il primo indice non finito in re/im e ritorna -1 se tutto è
valido, esposto da `gmb_anf_check_finite_index` (`gmb_analysis_flat.c`/`.h`) e
`FftNative.CheckFiniteIndex`; `FFT.cs` usa l'indice per costruire la stessa
`ArgumentException` (incluso il ramo `Complex[]`). Originali già in
`deprecated/commonlib/numerics/FFT.cs` e `FftNative.cs`. Verifica:
`SciPyIntegrateInterpFftTests` + `NumericsCBackedTests` 47/47; build standard verdi.

## commonlib/numerics/ — validazioni residue FFT e matrici nel runtime C

`FFT` (`Fft`/`Ifft`/`FftFreq`/`FftShift`/`IfftShift`) usa `AnalysisNative.CheckArray`,
`CheckSameLen` e il nuovo `gmb_math_check_zero` (`gmb_math.c`, esposto da
`gmb_anf_check_zero` e `AnalysisNative.CheckZero`) per nullità, lunghezze e `d == 0`.
`LinAlg` e `MatrixFuncs` usano `AnalysisNative.CheckSameLen` per le verifiche di
matrice quadrata/uguali dimensioni (`MatrixDeterminant`, `VectorDotProduct`,
`MatrixTrace`, `MatrixExp`, `MatrixSqrt`, `MatrixLogm`, `MatrixHessenberg`).
Originali già in `deprecated/commonlib/numerics/{FFT,LinAlg,MatrixFuncs}.cs`.
Verifica: `SciPyIntegrateInterpFftTests` + `NumericsCBackedTests` 47/47; build
standard verdi.

## commonlib/numerics/ — validazioni Integrate nel runtime C

`Integrate` delega al C le guardie di `IntegrateQuad`/`IntegrateSimpson`/`IntegrateQuadError`
(intervallo NaN o `a == b`, nuovo `gmb_math_check_interval` in `gmb_math.c`, esposto da
`gmb_anf_check_interval` e `AnalysisNative.CheckInterval`) e di
`IntegrateTrapezoid`/`IntegrateCumulativeTrapezoid` (null, lunghezze diverse, `< 2` punti,
nuovo `gmb_stats_check_pair_shape` in `gmb_stats.c`, esposto da
`gmb_anf_check_pair_shape` e `AnalysisNative.CheckPairShape`); la facciata mappa gli
status nelle stesse eccezioni/valori. Originali in
`deprecated/commonlib/numerics/Integrate.cs` e `IntegrateNative.cs`. Verifica:
`SciPyIntegrateInterpFftTests` + `NumericsCBackedTests` 47/47; build standard verdi.

## commonlib/numerics/ — validazioni MatrixScipyLinalg nel runtime C

`MatrixScipyLinalg` delega a `AnalysisNative.CheckSameLen` le verifiche di
quadratezza/compatibilità di `SolveTriangular`, `GeneralEigen` e `RealSchur`,
mantenendo solo il mapping status → `ArgumentException`/`NotSupportedException`.
Originale archiviato in `deprecated/commonlib/numerics/MatrixScipyLinalg.cs`.
Verifica: `NumericsCBackedTests` 39/39; build standard verdi.

## commonlib/collections/ — validazioni collezioni CommonLib nel runtime C

Le collezioni CommonLib delegano al C anche le guardie di dominio, non più duplicate in managed:
`gmb_sparseset_check_init`/`gmb_sparseset_check_value` (`gmb_collections_extra.c`),
`gmb_bptree_check_order`, `gmb_coll_check_ring_capacity` (`gmb_collections.c`) e i limiti
di `gmb_coll_bitree_update`/`gmb_coll_bitree_query` (fuori range = no-op/0, come
`QueryRange`), esposti da `gmb_collections_flat.c` a `CollectionsNative`
(`SparseCheckInit/Value`, `MapCheckBptreeOrder`, `RingCheckCapacity`). `SparseSet`,
`CircularQueue`, `BPlusTree` e `BinaryIndexedTree` rimuovono i controlli managed;
`BinaryHeap` e `Timeline` fanno affidamento solo sul codice di ritorno dei kernel C
(estrazione/peek/min/max su vuoto → errore). Originali già in
`deprecated/commonlib/collections/{SparseSet,CircularQueue,BPlusTree,BinaryIndexedTree,BinaryHeap,Timeline}.cs`.
Verifica: `CollectionsCBackedTests` 13/13; build standard verdi.

## commonlib/text+convert/ — Duplicate e PadOrTruncate nel runtime C

`StringUtils.Duplicate(count, char)` usa il kernel C già esistente `gmb_str_abi_dup_cp`
(ripetizione del code point in UTF-8, nessun `new string` managed). `ConversionUtils.PadOrTruncate`
delega al nuovo `gmb_str_pad_or_truncate` (`gmb_strings.c`, in code point, con status per lunghezza
negativa) esposto da `gmb_str_abi_pad_or_truncate` (`gmb_string_abi.c`/`.h`) e
`StringUtilsNative.PadOrTruncate`; la facciata mappa lo status in `ArgumentOutOfRangeException`.
Originali in `deprecated/commonlib/text/StringUtils.cs`/`StringUtilsNative.cs` e
`deprecated/commonlib/convert/ConversionUtils.cs`. Verifica: `StringUtilsCBackedTests` +
`ConversionCBackedTests` 6/6; build standard verdi.

## commonlib/numerics/ — dispatch residui TimeSeries e Boost nel runtime C

`TimeSeries.Outliers` delega al C metodo e soglia di default (`gmb_ts_outliers_method` in
`gmb_timeseries.c`: "Z"→3.0, "IQR"→1.5, case-insensitive, status per metodo non supportato);
`Returns`/`Volatility` usano `gmb_ts_returns_is_log`; `CovarianceMatrix` usa
`gmb_ts_check_covariance_obs` (n_obs>=2, n_vars>0). Wrapper in `gmb_ts_flat.c`/`.h`
(`gmb_tsf_outliers_method`, `gmb_tsf_returns_is_log`, `gmb_tsf_check_covariance_obs`) e
`TimeSeriesNative` (con `TakeIndices` condiviso); `TimeSeries` mappa solo status/eccezioni.
`Boost.BoostPredict` non controlla più `x.Length` in managed: nuovo
`gmb_mv_boost_predict_n` (`gmb_math.c`) esposto da `gmb_anf_boost_predict_n` e usato da
`BoBoostNative.BoostPredictN`. Originali in `deprecated/commonlib/numerics/TimeSeries.cs`,
`TimeSeriesNative.cs`, `Boost.cs` e nuovo archivio `BoBoostNative.cs`. Verifica:
`NumericsCBackedTests` + `NumericsPortedKernelsTests` 51/51; build standard verdi.

## commonlib/numerics/ — dispatch di InterpolateGeneric nel runtime C

`Interpolation.InterpolateGeneric` non seleziona più in managed il metodo né applica il clamp:
delega a `gmb_ipf_generic` (`gmb_interp_flat.c`), che riconosce il tipo case-insensitive
(`LINEAR`, `SPLINE`, `POLY`/`POLYNOMIAL`, `PCHIP`, `STEP`), applica la validazione condivisa
(`gmb_ipf_validate`, punti minimi per metodo) e il clamping ai bordi, ritornando l'eventuale
status (stessi codici 1..6 + 7 tipo non supportato) e `min_count` per il messaggio; la facciata
mappa solo status → eccezione. Originale `Interpolation.cs` già archiviato, nuovo archivio
`InterpolationNative.cs` in `deprecated/commonlib/numerics/`. Verifica: `NumericsCBackedTests` +
`NumericsPortedKernelsTests` + `SciPyIntegrateInterpFftTests` 60/60; build standard verdi.

## commonlib/numerics/ — validazioni di forma SimdMatrix nel runtime C

`SimdMatrix` e i suoi partial delegano al C le guardie di forma/quadratezza, non più
confronti managed: nuovi `gmb_mxf_check_flat_len`, `check_same_shape`, `check_dim_eq`,
`check_square`, `check_reshape` (`gmb_matrix_flat.c`/`.h`, shape prodotti in long long)
esposti da `MatrixNativeKernels.CheckFlatLen/SameShape/DimEq/Square/Reshape`. Coprono
costruttore da flat, operatori `+`/`-`/`*`, `Multiply`, `MultiplyFromLeft`, `Determinant`,
`Inverse`, `Equals`, `AddRowVector`/`AddColVector`, `LU`/`Cholesky`, proprietà
`IsSymmetric`/`IsOrthogonal`/`IsUpperTriangular`/`IsLowerTriangular`,
`ConcatCols`/`ConcatRows`/`Reshape`. Originali già in `deprecated/commonlib/numerics/SimdMatrix.cs`
e nuovi archivi `SimdMatrix.{Broadcasting,Decomposition,Properties,SliceConcat}.cs` +
`MatrixNativeKernels.cs`. Verifica: `NumericsCBackedTests` + `NumericsPortedKernelsTests` +
test SimdMatrix 55/55; build standard verdi.

## commonlib/http+io/ — guardie residue Http, RandomRecord e Cache nel runtime C

`HttpRange.Parse`, `HttpCompression.PickEncoding/IsCompressible`, `FileUpload.DetectContentType`
e `BrowserPresets.GetHeaders` non applicano più guardie/trim in managed: il C già gestisce
null/empty/whitespace (`gmb_http_parse_range`, `gmb_http_pick_encoding`,
`gmb_http_ctype_is_compressible`, `gmb_upload_detect_type`) e `gmb_net_preset_table`
(`gmb_network.c`) ora fa trimming del preset; `HttpNative.UploadDetectType` accetta `byte[]?`.
`RandomRecordCodec` delega a `gmb_record_mark_len` (default 128 / clamp int.Max) e
`gmb_record_check_len` (layout > recLen → -2) in `gmb_record.c`/`.h`, esposte da
`RandomRecordNative.MarkLen/CheckLen`. `Cache` passa la capacity direttamente al C (già
normalizzata in `gmb_coll_cache_set_capacity`). Originali in `deprecated/commonlib/http/`,
`io/RandomRecordCodec.cs`, `collections/Cache.cs` e nuovi archivi `http/HttpNative.cs` e
`io/RandomRecordNative.cs`. Verifica: `HttpUtilsCBackedTests` + `FileUploadTests` +
`RandomRecordCodecCBackedTests` 9/9, `CollectionsCBackedTests` 13/13; build standard verdi.

## commonlib/crypto/ — confronto constant-time e guardia random nel runtime C

`CryptoUtils.CoreConstantTimeEquals` non controlla più lunghezze/array vuoti in managed:
delega a `gmb_crypto_abi_ct_eq_len` (`gmb_crypto_abi.c`/`.h`, confronto in lunghezza e XOR
costante); `CoreGetRandomBytes` usa `gmb_crypto_abi_random_status` per la guardia `count < 0`,
esposti da `CryptoNative.ConstantTimeEqualLen/RandomStatus`. Originale `CryptoUtils.cs` già
archiviato, nuovo archivio `deprecated/commonlib/crypto/CryptoNative.cs`. Verifica:
`CryptoCBackedTests` 5/5; build standard verdi.

## commonlib/screens+env/ — validazione nome palette e chiave .env nel runtime C

`PaletteManager.RegisterPalette` e `EnvFile.Set` non usano più
`ArgumentException.ThrowIfNullOrWhiteSpace` in managed: `gmb_color_palette_name_status`
(`gmb_color_palette.c`/`.h`) e `gmb_envfile_key_status` (`gmb_envfile_abi.c`/`.h`) ritornano
`1` (null) / `2` (vuoto o soli whitespace) e le facciate mappano nelle stesse
`ArgumentNullException`/`ArgumentException`; anche `pal_set_unlocked` e
`gmb_envfile_set_value` usano gli stessi helper come unica fonte. Esposti da
`PaletteNative.NameStatus` e `EnvFileNative.KeyStatus`. Originali già in
`deprecated/commonlib/screens/PaletteManager.cs` e `deprecated/commonlib/env/EnvFile.cs`,
nuovi archivi `PaletteNative.cs` e `EnvFileNative.cs`. Verifica:
`PaletteManagerCBackedTests` + `EnvFileCBackedTests` 2/2; build standard verdi.

## commonlib/compression/ — validazione percorsi ZIP e filtro sorgenti nel runtime C

`CompressionUtils.CreateZip/ExtractZip` non usano più `string.IsNullOrWhiteSpace` in managed:
nuovo `gmb_compress_path_blank` (`gmb_compress.c`/`.h`, usato anche da `gmb_zip_create` come
unica fonte) esposto da `NativeCompress.PathBlank`; il filtro delle sorgenti vuote/whitespace
è rimosso da `CreateZip` perché `gmb_zip_create` già salta le sorgenti vuote. Originale
`CompressionUtils.cs` già archiviato, nuovo `deprecated/commonlib/compression/NativeCompress.cs`.
Verifica: `CompressionCBackedTests` 2/2; build standard verdi.

## commonlib/io/ — guardie file di NativeBrains e NativeFixtures nel runtime C

`NativeBrains.EmitIndex` non fa più `File.Delete`/`File.Exists` in managed: `gmb_brains_emit_index`
(`gmb_brains.c`) rimuove l'indice anche quando non ci sono dichiarazioni e ritorna il numero di
righe scritte; la facciata controlla solo `rc > 0`. `NativeFixtures.EnsureDeclared` non controlla
più path vuoto/File.Exists in managed: `fx_ensure_declared` (`gmb_fixtures.c`) già gestisce
path null/vuoto/assente ritornando 0. Nuovi archivi `deprecated/commonlib/io/NativeBrains.cs` e
`NativeFixtures.cs`. Verifica: `ProgramBundleCBackedTests` 5/5; build standard verdi.

## commonlib/fs/ — esistenza file/cartelle via `gmb_fsabi_*` nelle facciate host

Le guardie di esistenza di `CompressionUtils` (`ExtractZip`/`ListZip`),
`SimdMatrix.Serialization` (`LoadCsv`/`LoadJson`), `SettingsLoader.LoadApp`, `EnvFile.EnsureLoaded`,
`GmbEnv.TrySettings`, `FileReadWriteUtils.ReadValue/ReadSection/ReadSectionObject`,
`ProgramBundle` e `NativeBrains` (`LookupIn`/`IsBrainDir`) non usano più `File.Exists`/
`Directory.Exists` managed: passano da `FileSystemUtilsNative.FileExists/DirExists`
(`gmb_fsabi_file_exists`/`gmb_fsabi_dir_exists` nel runtime C). Originali già in
`deprecated/commonlib/` (`compression/`, `numerics/`, `settings/`, `env/`, `providers/`, `io/`,
`bundle/`). Verifica: `CompressionCBackedTests` + `SimdMatrixSerializationCBackedTests` +
`SettingsLoaderCBackedTests` + `EnvFileCBackedTests` + `GmbEnvCBackedTests` +
`FileReadWriteCBackedTests` + `ProgramBundleCBackedTests` 18/18; build standard verdi.

## commonlib/fs/ — esistenza file/cartelle in LibsResolver e FileSystemUtils via C

Le guardie `File.Exists`/`Directory.Exists` residue di `LibsResolver` (manifest, cache,
candidati e alias) e di `FileSystemUtils` (metadati, enumerazioni, user data path) passano da
`FileSystemUtilsNative.FileExists/DirExists` (`gmb_fsabi_file_exists`/`gmb_fsabi_dir_exists`);
restano host solo le API .NET di lettura/metadati (`File.ReadAllText`, `File.GetLastWriteTime`,
`Directory.GetFiles`, `File.Delete` best-effort). Originali già in `deprecated/commonlib/`.
Verifica: `FileSystemUtilsCBackedTests` + `LibsResolverCBackedTests` 5/5; build standard verdi.

## commonlib/text/ — suffix case-insensitive (`gmb_str_endswith`) nel runtime C

Nuovo wrapper `gmb_str_abi_endswith` (`gmb_string_abi.c`/`.h`) sul kernel esistente
`gmb_str_endswith` (`gmb_strings.c`, case-insensitive) esposto da
`StringUtilsNative.EndsWith`. `ImageUtils.HasPngExt`, `VideoUtils.HasY4mExt` e la scelta del
suffisso `.tar.gz` in `ArchiveFetcher` non usano più `string.EndsWith` managed. Originali già
in `deprecated/commonlib/media/`, `http/` e `text/StringUtilsNative.cs`. Verifica:
`MediaCBackedTests` + `ArchiveFetcherCBackedTests` + `StringUtilsCBackedTests` 7/7; build
standard verdi.

## commonlib/http+crypto+screens/ — guardie residue HttpClient/FileUpload/Archive/Palette/Crypto nel C

`HttpClientHelper` non normalizza più `Method`/`Timeout` in managed: il runtime C
(`gmb_net_http_request_impl`) già applica i default `GET`/`30000`. `FileUpload.HasAllowedExtension`
lascia a `gmb_upload_allowed_extension` il caso lista vuota (nessun ritorno anticipato managed).
`gmb_fetch_verify_file` (`gmb_fetch.c`) fa trim dello sha256 atteso (64 hex dopo trim, vuoto →
skip hash), quindi `ArchiveFetcher.VerifySha256` non chiama più `.Trim()` in managed (resta solo
il fast-path `IsNullOrEmpty`). `PaletteManager.GetPalette/TryGetPalette` usano
`PaletteNative.NameStatus` invece di `ThrowIfNull`/`is null` managed. `CryptoUtils.ImportKeyFromPem`
non pre-controlla più `IsNullOrWhiteSpace`: `gmb_crypto_import_pem_list` ritorna lista vuota per
input vuoto/whitespace. Originali già in `deprecated/commonlib/http/`, `screens/`, `crypto/`.
Verifica: `PaletteManagerCBackedTests` + `FileUploadTests` + `ArchiveFetcherCBackedTests` +
`CryptoCBackedTests` + `HttpClientCBackedTests` 16/16; build standard verdi.

## commonlib/tui+graphics/ — clamp area di lavoro e finestre pixel nel runtime C

`gmb_window_manager_sync_workarea` (`gmb_tui_windowmanager.c`) clampa `width`/`height` a minimo 1
(fonte unica): `TuiWindowManager.WorkArea/SyncWorkArea`, `GfxWindowManager.ScreenW/ScreenH` non
applicano più `Math.Max(1, …)` in managed. `GfxWindowManager.AddWindow` non clampa più
`w`/`h` a 16/24: `gmb_winstmt_define` (`gmb_tui_windowstmt.c`) già impone i minimi pixel.
Originali già in `deprecated/commonlib/tui/TuiWindowManager.cs` e
`graphics/GfxWindowManager.cs`. Verifica: `PixelWindowCBackedTests` +
`TuiWindowManagerCBackedTests` 5/5 (incluso test finestra/clamp); build standard verdi.

## commonlib/brains/ — elenco nomi cervelli (`gmb_brain_list_names`) nel runtime C

`gmb_brains.c` estrae la raccolta comune `br_collect_brains` e aggiunge
`gmb_brain_list_names` (soli nomi unici, separati da `;`), esposta da `gmb_pkg_brains.c`
(`gmb_pkg_brain_list_names`). `NativeBrains.List` non estrae più il nome da `nome@versione`
né deduplica con `Distinct` in managed: legge direttamente i nomi dal C. Originale in
`deprecated/commonlib/io/NativeBrains.cs`. Verifica: `ProgramBundleCBackedTests` 5/5
(incluso `NativeBrains.List` senza `@`); build standard verdi.

## commonlib/ — rimozione guardie ridondanti già coperte dal C (SimdMatrix/TuiWindowManager/GfxWindowManager)

`SimdMatrix.SwapRows/SwapCols` non controllano più `rowA == rowB`/`colA == colB`: il kernel C
`gmb_mxf_swap_rows/cols` già fa no-op sugli indici uguali. `WindowManager.MoveWindowToDesktop(int)`
non pre-verifica più l'esistenza della finestra (`gmb_window_manager_move_to_desktop` no-op su id
assente). `GfxWindowManager.Close` rimuove la variabile morta `wasFocused` (il C azzera il focus).
Originali già in `deprecated/commonlib/numerics/SimdMatrix.cs`, `tui/TuiWindowManager.cs`,
`graphics/GfxWindowManager.cs`. Verifica: `NumericsCBackedTests` + `TuiWindowManagerCBackedTests` +
`PixelWindowCBackedTests` 46/46; build standard verdi.

## commonlib/tui+graphics/ — ricerca finestre per titolo/nome delegata al C

`WindowManager.FindByTitle/FindByName` e `GfxWindowManager.Find` non pre-controllano più
stringa vuota/null in managed: il C (`gmb_window_manager_find_by_title/find_by_name/
find_pixel_by_title`, `gmb_winstmt_id`) ritorna `-1` per titolo/nome assente o vuoto e
`Find` mappa in `null`. Originali già in `deprecated/commonlib/tui/TuiWindowManager.cs` e
`graphics/GfxWindowManager.cs`. Verifica: `TuiWindowManagerCBackedTests` +
`PixelWindowCBackedTests` 5/5; build standard verdi.

## commonlib/collections/ — validazione stringhe vuote di Trie nel runtime C

`gmb_coll_trie_add/contains/remove` (`gmb_collections.c`) rifiutano `s` null o vuoto;
`gmb_coll_trie_startswith` ritorna vero (semanticamente valido) per prefisso null/vuoto
anche su Trie vuoto. `Collections.Trie` rimuove i pre-check `string.IsNullOrEmpty` managed
in `Add/Contains/Remove/StartsWith`. Originale già in `deprecated/commonlib/collections/Trie.cs`.
Verifica: `CollectionsCBackedTests` 13/13 (inclusi vuoto/null e clear); build standard verdi.

## commonlib/http/ — sessionId vuoto di BspSessionManager nel runtime C

`BspSessionManager.GetSession/Destroy` non pre-controllano più `string.IsNullOrEmpty(sessionId)` in
managed: `gmb_http_session_store_get/destroy` (`gmb_http_session.c`) ritornano 0 per id vuoto
(nessuna entry), quindi il comportamento resta `null`/no-op. Originale già in
`deprecated/commonlib/http/BspSessionManager.cs`. Verifica: `SessionStoreCBackedTests` +
`HttpSessionsTests` + `HttpSessionsServerTests` 6/6; build standard verdi.

## commonlib/tui/ — default tema gestito dal C (TuiControlStyle/TuiTheme/NativeTheme)

`ControlStyle.SetTheme` non sostituisce più un nome vuoto con `"turbovision"` in managed:
`gmb_ui_set_theme_name` (`gmb_tui_theme.c`) normalizza null/vuoto/spazi al preset di default.
`Theme.Named` passa il nome direttamente a `gmb_theme_named` (che normalizza alias e default in C).
`NativeTheme.gmb_theme_named/gmb_ui_set_theme_name` accettano `string?`. Originale
`TuiControlStyle.cs` già archiviato; nuovi archivi `TuiTheme.cs` e `NativeTheme.cs` in
`deprecated/commonlib/tui/`. Verifica: `ControlStyleCBackedTests` +
`TuiPrimitivesCBackedTests` + `TuiWindowManagerCBackedTests` 27/27; build standard verdi.

## commonlib/http/ — guardie vuote di RequestBodyParser e CookieJar nel runtime C

`RequestBodyParser.ParseFormData/ParseFormDictionary` non ritornano più in anticipo su
null/vuoto/Content-Type mancante in managed: `gmb_http_form_parse_body` (`gmb_http_parse.c`)
ritorna 0 coppie per body null/vuoto e `gmb_http_form_parse` (`gmb_network.c`) -1 se il
Content-Type non è form-urlencoded. `CookieJar.CaptureRawHeaders` chiama sempre
`gmb_http_jar_abi_capture` (già no-op su null/vuoto). Originali in
`deprecated/commonlib/http/RequestBodyParser.cs` e `HttpOptions.cs`. Verifica:
`HttpParserCBackedTests` + `HttpClientCBackedTests` + `HttpUtilsCBackedTests` 10/10; build
standard verdi.

## commonlib/providers/ — ricerca settings `engine` di GmbEnv nel runtime C

`GmbEnv.TrySettings` non contiene più l'ordine dei 4 file né il sentinella di chiave assente:
`gmb_opt_settings_lookup` (`gmb_opts.c`, `gmb_runtime_core`) cerca la chiave nella sezione
`engine` con la stessa precedenza (base/app → app CWD → system CWD → base/system), rifiuta
nome null/vuoto e ritorna il valore trovato (anche vuoto) in un buffer. In managed resta solo
il P/Invoke e la decodifica del buffer. Originale già in `deprecated/commonlib/providers/GmbEnv.cs`.
Verifica: `GmbEnvCBackedTests` + `EnvFileCBackedTests` 3/3; build standard verdi.

## commonlib/screens/ — fallback PaletteConverter nel runtime C

`PaletteConverter.Read` non sceglie più in managed la palette Console per nome vuoto o
non registrato: chiama `gmb_settingsabi_resolve_palette` (`gmb_settings_abi.c`,
`gmb_runtime_core`) con solo il nome, che ritorna la palette trovata oppure Console
(status 3 = nome mancante, warning managed; status 5 = nome vuoto). Originale già in
`deprecated/commonlib/screens/PaletteManager.cs`. Verifica: `PaletteManagerCBackedTests` +
`SettingsLoaderCBackedTests` 6/6; build standard verdi.

## commonlib/tui/ — nome/pattern tema e guardie TuiWindowManager nel runtime C

`Theme.Named` non normalizza più `Name` (blank → `TurboVision`) né converte il pattern desktop
in managed: `gmb_theme_display_name` e `gmb_theme_pattern_cp` (`gmb_tui_theme.c`, in
`gmb_runtime_core` e `gmb_gfx`) restituiscono nome visualizzato e primo code point UTF-8 del
pattern. `TuiWindowManager.Select(string?)` non pre-controlla `IsNullOrEmpty(title)` (il C
ritorna -1 su titolo null/vuoto) e `RenderWm` passa `header` direttamente (il C ignora
null/vuoto come prima). Originali già in `deprecated/commonlib/tui/TuiTheme.cs`,
`NativeTheme.cs` e `TuiWindowManager.cs`. Verifica: `ControlStyleCBackedTests` +
`TuiPrimitivesCBackedTests` + `TuiWindowManagerCBackedTests` 27/27; build standard verdi.

## commonlib/http/ — policy opzioni HttpClientHelper nel runtime C flat

`HttpClientHelper` non filtra/riaggiunge più `Content-Type` in managed (rimosso dalla lista e
riaggiunto in coda solo con body presente e valore non vuoto), non fa più `Math.Max(1,
MaxRedirects)` né i fallback managed per `ErrorMessage`/URL efficace: tutto sta in
`gmb_ntf_request` (`gmb_network_flat.c`, `gmb_network_flat`). Originale già in
`deprecated/commonlib/http/HttpClientHelper.cs`. Verifica: `HttpClientCBackedTests` +
`HttpUtilsCBackedTests` + `HttpParserCBackedTests` 11/11; build standard verdi.

## commonlib/http/ — elenco pagine motore C di BspRuntime nel runtime C

`BspRuntime.SetEngineCPages` non esegue più split/trim/`Path.GetFileName`/HashSet case-insensitive
in managed e `UseCEngine` non contiene più la ricerca; `gmb_bsp_engine_pages_set/use`
(`gmb_bsp_cache_abi.c`, `gmb_runtime_core`) mantengono l'elenco e confrontano il basename in modo
ASCII case-insensitive. Restano in managed `EnginePreference` e l'API pubblica. Originale già in
`deprecated/commonlib/http/BspRuntime.cs`. Verifica: `BspRuntimeCBackedTests` 4/4; build standard
verdi.

## commonlib/http e graphics/ — guardie residue certificato/archive/find nel runtime C

`ArchiveFetcher.DownloadSync` non applica più il messaggio di fallback `"HTTP download failed"`:
`gmb_archive_download` (`gmb_archive.c`, `gmb_runtime_core`) garantisce un errore non vuoto su
fallimento. `HttpServerCertificate.Load` non pre-controlla `string.IsNullOrEmpty(path)`:
`gmb_http_cert_resolve` rifiuta null/vuoto. `GfxWindowManager.Find` passa `name` direttamente a
`GfxWmNative.Id(string?)` (Il C tratta null come assente). Originali già in
`deprecated/commonlib/http/ArchiveFetcher.cs`, `HttpServerCertificate.cs`,
`graphics/GfxWindowManager.cs`; nuovo archivio `graphics/GfxWmNative.cs`. Verifica:
`ArchiveFetcherCBackedTests` + `HttpStreamCBackedTests` + `PixelWindowCBackedTests` 7/7; build
standard verdi.

## commonlib/tui e graphics/ — clamp desktop nel runtime C

`gmb_window_manager_switch_desktop`, `gmb_window_manager_move_to_desktop` e
`gmb_winstmt_desktop` (`gmb_tui_windowmanager.c`/`gmb_tui_windowstmt.c`) clamps `desktop < 1` a
1; `TuiWindowManager.SwitchDesktop/MoveWindowToDesktop` e
`GfxWindowManager.SwitchDesktop/MoveWindowToDesktop` rimuovono `Math.Max(1, desktop)` managed.
Originali già in `deprecated/commonlib/tui/TuiWindowManager.cs` e
`graphics/GfxWindowManager.cs`. Verifica: `TuiWindowManagerCBackedTests` +
`PixelWindowCBackedTests` 7/7; build standard verdi.

## commonlib/tui e http/ — page scroll finestre e sessioni residue nel runtime C

`WindowManager.HandleEvent` per PgUp/PgDn delega a `gmb_managed_window_page_scroll`
(`gmb_tui_windowmanager.c`), che calcola/clampa l'altezza viewport e chiama lo scroll C; il
calcolo `Math.Max(1, ContentRect.H)` sparisce dal managed. `BspSessionManager.Persist` non salta
più id vuoti in managed (gli id sono validati dallo store C) e `GetOrCreate` usa il flag
`created` del C per decidere se decodificare `SetCookie` invece di `string.IsNullOrEmpty`.
Originali già in `deprecated/commonlib/tui/TuiWindowManager.cs` e
`http/BspSessionManager.cs`; nuovo archivio `tui/ClipperWmNative.cs`. Verifica:
`TuiWindowManagerCBackedTests` + `SessionStoreCBackedTests` 8/8; build standard verdi.

## commonlib/http/ — policy TTL cache render BspRuntime nel runtime C

`BspRuntime.RenderGet/RenderPut` non controllano più `RenderCacheTtlMs <= 0` in managed: la
policy TTL vive nel C della cache (`gmb_bsp_rc_put_ttl` in `gmb_bsp_cache_abi.c` e il controllo
già presente in `gmb_bsp_rc_get`), il bridge `BspRuntimeNative` passa sempre il TTL. Originali già
in `deprecated/commonlib/http/BspRuntime.cs` e `BspRuntimeNative.cs`. Verifica:
`BspRuntimeCBackedTests` 4/4; build standard verdi.

## commonlib/keyboard/ — testo iniziale di LineEditor nel runtime C

`LineEditor` non converte più il testo iniziale in un ciclo `foreach` di char managed:
`gmb_line_edit_abi_set_text` (`gmb_line_edit_abi.c`, `gmb_runtime_core`) azzera buffer/cursore e
decodifica UTF-8 in code point inserendoli nel buffer C. Restano API pubblica, handle e
adattatore stringa. Nuovi archivi `deprecated/commonlib/keyboard/LineEditor.cs` e
`LineEditorNative.cs`. Verifica: `KeyboardLineEditorCBackedTests` 1/1; build standard verdi.

## commonlib/http e fs/ — policy sha256 vuoto e resolveFilePath nel runtime C

`ArchiveFetcher.VerifySha256` non corto-circuita più in managed su `expectedSha` vuoto:
`gmb_archive_verify_sha256` (`gmb_archive.c`, `gmb_runtime_core`) ritorna 1 per sha vuoto e delega
altrimenti a `gmb_fetch_verify_file` (trim/hex case-insensitive). `FileSystemUtils.CoreResolveFilePath`
non controlla più `string.IsNullOrWhiteSpace(fileName)` in managed: `gmb_fsabi_resolve_file` già
ritorna vuoto per nome null/blank. Originali già in `deprecated/commonlib/http/ArchiveFetcher.cs`
e `FileSystemUtils.cs`; nuovo archivio `http/ArchiveNative.cs`. Verifica:
`ArchiveFetcherCBackedTests` + `FileSystemUtilsCBackedTests` 7/7; build standard verdi.

## commonlib/bundle e http/ — guardie residue ProgramBundle/certificato

`ProgramBundle.ReadStringArray` non pre-controlla più `string.IsNullOrWhiteSpace(path)` /
`FileExists` in managed: `gmb_settingsabi_read_string_array` (`gmb_settings_abi.c`) ritorna 0 per
path null/blank/assente. `HttpServerCertificate.Load` usa `keyPath is null` (il C ritorna NULL o
un path non vuoto). Originali già in `deprecated/commonlib/bundle/ProgramBundle.cs` e
`http/HttpServerCertificate.cs`. Verifica: `ProgramBundleCBackedTests` +
`HttpStreamCBackedTests` 7/7; build standard verdi.

## commonlib/tui/ — allocazione/retry frame ANSI ConsoleRenderer nel runtime C

`ConsoleRenderer.RenderAnsiFrame` non calcola più la cap iniziale né il ciclo di tentativi in
managed: `gmb_screen_render_ansi_frame_alloc` (`gmb_screen_buffer.c`, lib `gmb_screen`) alloca,
tenta fino a 8 volte e ritorna la stringa NUL-terminata (free via `gmb_screen_ansi_free`); qui
resta solo la decodifica UTF-8. Originale già in `deprecated/commonlib/tui/ConsoleRenderer.cs`.
Verifica: `ConsoleRendererCBackedTests` 2/2; build standard verdi.

## commonlib/tui/ — policy statusbar in RenderWm nel runtime C

`TuiWindowManager.RenderWm` non applica più `if (!string.IsNullOrEmpty(status)) SetStatusBar`
in managed: `gmb_window_manager_render_named_opts` (`gmb_tui_windowmanager.c`) aggiorna la
statusbar solo se `status` è non null/vuoto e poi renderizza; `ClipperWmNative.RenderNamed`
passa theme/header/status. Restano `ControlStyle.SetTheme` e API pubblica. Originale già in
`deprecated/commonlib/tui/TuiWindowManager.cs`/`ClipperWmNative.cs`. Verifica:
`TuiWindowManagerCBackedTests` 7/7; build standard verdi.

## commonlib/screens/ — conteggio coppie PETSCII C64 nel runtime C

`gmb_screen_c64_petscii_pairs` (`gmb_screen_config.c`) ritorna il numero di coppie effettivamente
scritte (`<= cap`) invece del totale fisso; `ScreenConfig.GetC64PetsciiRemapping` rimuove il
`Math.Min(...)` managed. Originale già in `deprecated/commonlib/screens/ScreenConfig.cs`.
Verifica: `ScreenConfigCBackedTests` 1/1; build standard verdi.

## commonlib/compression/ — creazione cartelle ZIP nel runtime C

`CompressionUtils.CreateZip`/`ExtractZip` non creano più le cartelle destinazione in managed:
`gmb_zip_create` (`gmb_compress.c`) crea la cartella padre del file ZIP e `gmb_unzip_files` crea
`outdir` (mkdir -p) prima di estrarre. Originale già in
`deprecated/commonlib/compression/CompressionUtils.cs`.
Verifica: `CompressionCBackedTests` 2/2; build standard verdi.

## commonlib/env/ — creazione cartella padre di EnvFile.Set nel runtime C

`EnvFile.Set` non usa più `Path.GetDirectoryName`/`Directory.CreateDirectory` in managed:
`gmb_envfile_set_value` (`gmb_envfile_abi.c`, `gmb_runtime_core`) crea la cartella padre del
file `.env` con mkdir -p prima di scrivere. Originale già in `deprecated/commonlib/env/EnvFile.cs`.
Verifica: `EnvFileCBackedTests` 1/1 (include path annidato); build standard verdi.

## commonlib/bundle e http/ — cartelle ridondanti ProgramBundle e guardia BspC

`ProgramBundle.CopyNextTo` non crea più `settings/` e `config/` in managed: `CopyIfNewer`
(`gmb_fsabi_copy_if_newer` in `gmb_fs_abi.c`) crea già la cartella padre della destinazione.
`BspC.EnsureProbe` applica sempre `_concurrentPages` (anche vuoto) quando il simbolo esiste:
`gmb_bsp_shared_set_concurrent_pages` tratta vuoto come reset. Originali già in
`deprecated/commonlib/bundle/ProgramBundle.cs`; nuovo archivio `http/BspC.cs`. Verifica:
`ProgramBundleCBackedTests` + `BspRuntimeCBackedTests` 9/9; build standard verdi.

## commonlib/io/ — status file mancante di FileReadWriteUtils nel runtime C

`FileReadWriteUtils.ReadValue/ReadSection/ReadSectionObject` non controllano più
`FileSystemUtilsNative.FileExists` in managed per impostare `FileError=2`: nuove varianti
`gmb_ini_abi_read_value_status`, `gmb_ini_abi_read_section_status` e
`gmb_ini_abi_section_object_json_status` (`gmb_ini_abi.c`, `gmb_runtime_core`) verificano
l'esistenza del file tramite `gmb_fsabi_file_exists` e ritornano lo status (0 ok, 2 file
assente, 1 errore). Originale già in `deprecated/commonlib/io/FileReadWriteUtils.cs`; nuovo
archivio `io/FileReadWriteNative.cs`. Verifica: `FileReadWriteCBackedTests` 4/4; build standard
verdi.

## commonlib/fs/ — mkdir -p condiviso nel runtime C

Nuova `gmb_fsabi_mkdir_p` (`gmb_fs_abi.c`, `gmb_runtime_core`) con wrapper
`FileSystemUtilsNative.MkdirP`: `FileSystemUtils.CoreCreateDirectory`/`CoreCreateDirectoryFromFileInfo`/
`CoreUserDataPath` e `ProgramBundle.CopyNextTo` (cartella output) non usano più
`Directory.CreateDirectory` managed. Originali già in `deprecated/commonlib/FileSystemUtils.cs`,
`deprecated/commonlib/bundle/ProgramBundle.cs`; nuovo archivio `FileSystemUtilsNative.cs`.
Verifica: `FileSystemUtilsCBackedTests` + `ProgramBundleCBackedTests` 8/8; build standard verdi.

## commonlib/libs/ — directory di cache LibsResolver con mkdir -p C

`LibsResolver` non usa più `Directory.CreateDirectory` in managed: i punti di preparazione
della cache (`CacheRoot`, directory della libreria, `.downloads`, cache RID ed entry) passano
da `EnsureDir` su `FileSystemUtilsNative.MkdirP` (`gmb_fsabi_mkdir_p`). Originale già in
`deprecated/commonlib/libs/LibsResolver.cs`. Verifica: `LibsResolverCBackedTests` 2/2; build
standard verdi.

## commonlib/tui/ — lunghezza tecnica ANSI clampata nel runtime C

Le funzioni `gmb_ansi_fgrgb/bgrgb/fg256/bg256/moveto` (`gmb_screen_buffer.c`) ritornano la
lunghezza effettivamente scritta (`< out_cap`), non il valore `snprintf` che può superare il
buffer; `Ansi.Take` rimuove `Math.Min(n, buf.Length)` managed ed usa direttamente `n` (contratto
C). Originale già in `deprecated/commonlib/tui/Ansi.cs`. Verifica:
`TuiPrimitivesCBackedTests` + `ConsoleRendererCBackedTests` 23/23; build standard verdi.

## commonlib/tui/ — selezione finestra decide il C

`WindowManager.Select(int?)` non pre-controlla più `Get(nid) is null` in managed né ignora
l'esito di `gmb_window_manager_select`: usa il valore ritornato dal C (`-1` → null, finestra
inesistente o su altro desktop; altrimenti id selezionato e evento solo se cambia il focus).
Originale già in `deprecated/commonlib/tui/TuiWindowManager.cs`. Verifica:
`TuiWindowManagerCBackedTests` 7/7; build standard verdi.

## commonlib/bundle e libs/ — copia/move/delete file su `gmb_fsabi_*`

`ProgramBundle.CopyNextTo` copia l'indice cervelli accanto all'eseguibile con
`FileSystemUtilsNative.CopyFile` (`gmb_fsabi_copy_file`); `LibsResolver` usa
`FileSystemUtilsNative.CopyFile/MoveFile/DeleteFile` per import checkout, `.part` → destinazione,
pulizia `.part`/archivio e retry SHA. Rimossi `File.Copy/Move/Delete` managed. Originali già in
`deprecated/commonlib/bundle/ProgramBundle.cs` e `libs/LibsResolver.cs`. Verifica:
`LibsResolverCBackedTests` + `ProgramBundleCBackedTests` 7/7; build standard verdi.

## commonlib/http/ — cartella temporanea di ArchiveFetcher nel runtime C

`ArchiveFetcher.FetchArchiveAsync` crea la cartella temporanea con
`FileSystemUtilsNative.MkdirP` (`gmb_fsabi_mkdir_p`) e la rimuove con
`FileSystemUtilsNative.DeleteDir` (`gmb_fsabi_delete_dir`), rimuovendo
`Directory.CreateDirectory`/`Directory.Delete` managed. Originale già in
`deprecated/commonlib/http/ArchiveFetcher.cs`. Verifica: `ArchiveFetcherCBackedTests` 4/4;
build standard verdi.

## commonlib/http e libs/ — scrittura file e dimensione archivio su `gmb_fsabi_*`

`FetchResult.SaveToFile` (`HttpClientHelper`) scrive il corpo con
`FileSystemUtilsNative.WriteIfChanged` (`gmb_fsabi_write_if_changed`) invece di
`File.WriteAllBytes`; `ArchiveFetcher.FetchArchiveAsync` legge i byte scaricati con
`FileSystemUtilsNative.FileSize` (`gmb_fsabi_file_size`) invece di `FileInfo.Length`;
`LibsResolver` salva il manifest in cache con `WriteIfChanged`. Originali già in
`deprecated/commonlib/http/HttpClientHelper.cs`, `ArchiveFetcher.cs` e
`libs/LibsResolver.cs`. Verifica: `HttpClientCBackedTests` + `ArchiveFetcherCBackedTests` +
`LibsResolverCBackedTests` 11/11; build standard verdi.

## commonlib/media/ — scrittura PNG di ImageUtils su `gmb_fsabi_write_if_changed`

`ImageUtils.TryWritePng` non usa più `File.WriteAllBytes` in managed: scrive il buffer PNG
tramite `FileSystemUtilsNative.WriteIfChanged` (`gmb_fsabi_write_if_changed`), mappando l'esito
negativo in `IOException` e mantenendo il catch con messaggio `[AI Image: scrittura fallita]`.
Originale già in `deprecated/commonlib/media/ImageUtils.cs`. Verifica: `MediaCBackedTests` 2/2;
build standard verdi.

## commonlib/crypto/ — hash di file nel runtime C

`CryptoUtils.CoreHashFile` non legge più il file con `File.ReadAllBytes` in managed: nuova
`gmb_crypto_hash_file_named` (`gmb_crypto_abi.c`, `gmb_runtime_core`) legge il file in C e delega
a `gmb_crypto_hash_named`; status 0 ok, 1 algoritmo sconosciuto, 2 file assente, 3 errore lettura,
mappati in `ArgumentException`/`FileNotFoundException`/`IOException`. Originali già in
`deprecated/commonlib/crypto/CryptoUtils.cs` e `CryptoNative.cs`. Verifica:
`CryptoCBackedTests` 6/6; build standard verdi.

## commonlib/text/ — CHR$ nel runtime C (`gmb_str_abi_chr`)

`StringUtils.Chr` non converte più il codice in `char` managed: nuova `gmb_str_abi_chr`
(`gmb_string_abi.c`, `gmb_runtime_core`) delega a `gmb_chr` e ritorna UTF-8 (code point Unicode,
inclusi > U+FFFF). Originali già in `deprecated/commonlib/text/StringUtils.cs` e
`StringUtilsNative.cs`. Verifica: `StringUtilsCBackedTests` 2/2 (ASCII, è, emoji); build standard
verdi.

## commonlib/tui e graphics/ — restore-if-minimized nel runtime C

Nuova `gmb_window_manager_restore_if_minimized` (`gmb_tui_windowmanager.c`): ripristina solo se
la finestra esiste ed è minimizzata, ritornando `1` se ha agito. `GfxWindowManager.Restore` e
`TuiWindowManager.Restore` non pre-controllano più `Get`/`State`/`Minimized` in managed; il primo
chiama poi `unminimize` + `Raise`, il secondo emette gli eventi di stato/restore. Originali già
in `deprecated/commonlib/graphics/GfxWindowManager.cs` e `tui/TuiWindowManager.cs` (bridge
`GfxWmNative.cs`/`ClipperWmNative.cs`). Verifica: `TuiWindowManagerCBackedTests` +
`PixelWindowCBackedTests` 11/11; build standard verdi.

## commonlib/tui e graphics/ — StartResize condizionato nel runtime C

Nuova `gmb_window_manager_start_resize_checked` (`gmb_tui_windowmanager.c`): avvia il resize
solo se la finestra è `FLOATING` e, quando richiesto, `resizable`; ritorna 1 se avviato.
`GfxWindowManager.StartResize` (`requireResizable: true`) e `TuiWindowManager.StartResize`
(`requireResizable: false`) rimuovono i pre-check `Get`/`Resizable`/`State` managed. Originali
già in `deprecated/commonlib/graphics/GfxWindowManager.cs` e `tui/TuiWindowManager.cs` (bridge
`GfxWmNative.cs`/`ClipperWmNative.cs`). Verifica: `TuiWindowManagerCBackedTests` +
`PixelWindowCBackedTests` 12/12; build standard verdi.

## commonlib/graphics/ — ResizeEdgeAt condizionato nel runtime C

Nuova `gmb_winstmt_pixel_resize_edge_at_checked` (`gmb_tui_windowstmt.c`) con controllo
`require_resizable` (resizable + FLOATING) oltre a esistenza/minimizzata; `GfxWindowManager.ResizeEdgeAt`
rimuove i pre-check `w.Resizable`/`w.State` managed e usa `GfxWmNative.ResizeEdgeAt(M,...)`.
Originali già in `deprecated/commonlib/graphics/GfxWindowManager.cs` e `GfxWmNative.cs`.
Verifica: `PixelWindowCBackedTests` 4/4; build standard verdi.

## commonlib/io/ — NativeBrains.Lookup con radice override nel runtime C

Nuova `gmb_brain_lookup_in_root` (`gmb_brains.c`, esportata dal ponte `gmb_pkg_brains.c` come
`gmb_pkg_brain_lookup_in_root`): stessa risoluzione di `gmb_brain_lookup` su una singola radice
esplicita (versione esplicita, directory non versionata, poi sottocartella con verifica
`rag`/`graphs`/`brain.manifest.json` in ordine decrescente ordinale). `NativeBrains.Lookup` unifica
il ramo `_rootsOverride` e quello normale via C; rimosse `LookupIn`/`IsBrainDir` managed.
Originale in `deprecated/commonlib/io/NativeBrains.cs` (archivio preesistente, non sovrascritto).
Verifica: `BrainRegistryTests` 6/6, `BrainVaultTests` 5/5, `NativeBrains_E_NativeFixtures_Guardie_Sul_C`
1/1; build standard verdi.

## commonlib/crypto/ — policy ruoli/tipo chiave di CryptoUtils nel runtime C

Nuove funzioni in `gmb_crypto_abi.c` (esposte da `gmb_runtime_core`):
`gmb_crypto_export_pem_checked` (copia la PEM o esporta la pubblica dalla privata),
`gmb_crypto_sigalg_for_kind` (ECDSA→SHA256withECDSA, altrimenti RSA) e le varianti
`gmb_crypto_sign_pem_checked`, `gmb_crypto_verify_pem_checked`,
`gmb_crypto_rsa_oaep_encrypt_pem_checked`, `gmb_crypto_rsa_oaep_decrypt_pem_checked` con
guardie di ruolo (privata/pubblica), tipo RSA e status espliciti. `CryptoUtils` rimuove i
pre-check managed `IsPrivate`/`Kind` e delega la policy via `CryptoNative`; restano in
managed l'API pubblica, `ArgumentNullException.ThrowIfNull` sugli oggetti `CryptoKey` e
la mappatura degli status nelle eccezioni .NET. Originali già in
`deprecated/commonlib/crypto/CryptoUtils.cs` e `CryptoNative.cs` (non sovrascritti).
Verifica: `CryptoCBackedTests` 6/6 + `AgentIdentityTests` 3/3; build standard verdi.

## commonlib/compression/ — tabella algoritmi e status ZIP nel runtime C

`gmb_compress.c`: tabella unica algoritmi (usata da `gmb_compress_algo_code` e dalla nuova
`gmb_compress_supported_algorithms`), più status espliciti per le guardie/errori ZIP:
`gmb_compress_zip_create_status` (0 ok, 1 destinazione vuota, 2 errore),
`gmb_compress_zip_extract_status` (0 ok, 1 destinazione vuota, 2 archivio assente,
3 estrazione fallita) e `gmb_compress_zip_list_status` (0 ok, 1 archivio assente,
2 lettura fallita). `CompressionUtils.SupportedAlgorithms` legge la tabella C e
`CreateZip`/`ExtractZip`/`ListZip` rimuovono i pre-check managed `PathBlank`/`FileExists`
e mappano gli status nelle eccezioni .NET. Originali già in
`deprecated/commonlib/compression/CompressionUtils.cs` e `NativeCompress.cs` (non
sovrascritti). Verifica: `CompressionCBackedTests` 2/2 (elenco algoritmi + ListZip
archivio assente); build standard verdi.

## commonlib/numerics/ — guardie e policy min-lunghezza nel runtime C

`gmb_analysis_flat.c`: `gmb_anf_linear_regression_min` (n = min lunghezze x/y),
`gmb_anf_ate_ipw_min` / `gmb_anf_ate_matching_min` (n = min delle tre lunghezze) e
`gmb_anf_sim_tpe_ready` / `gmb_anf_sim_particle_filter_ready` (guardie delegate presente,
dimensioni/iterazioni/N) spostano in C le policy residue. `Advanced.LinearRegression`,
`Bo.AteIpw`/`AteMatching`, `Simulation.Tpe`/`ParticleFilter` non calcolano più `Math.Min`
né i pre-check managed; `AnalysisNative.Outliers` rimuove il guard `Length < 3` (già
deciso da `gmb_anf_outliers`). Originali in `deprecated/commonlib/numerics/Bo.cs`,
`Advanced.cs`, `AnalysisNative.cs`, `Simulation.cs`, `BoBoostNative.cs` e
`SimulationNative.cs` (nuovo archivio pre-modifica). Verifica: `NumericsCBackedTests`
41/41 (inclusi min-lunghezza e guardie TPE/ParticleFilter); build standard verdi.

## commonlib/numerics/ — policy intervallo e ODE di Integrate nel runtime C

`gmb_analysis_flat.c`: `gmb_anf_quad`/`gmb_anf_quad_error`/`gmb_anf_simpson` applicano la
policy intervallo (`intervallo degenere → 0`, `NaN → NaN`), e nuova
`gmb_anf_solve_ode_alloc` implementa `steps < 1 → 1`, `t0 == t1 → [y0]` senza invocare il
callback, restituendo il buffer C allocato. `Integrate.cs` rimuove i controlli
`CheckInterval` e le guardie `steps`/`t0==t1`; `IntegrateNative.SolveOde` rimuove il clamp
duplicato e copia/libera il buffer C. Originali già in `deprecated/commonlib/numerics/Integrate.cs`
e `IntegrateNative.cs` (non sovrascritti). Verifica: `NumericsCBackedTests` 41/41 +
`SciPyIntegrateInterpFftTests` 9/9 (inclusi intervallo NaN/degenere e ODE steps=0/t0==t1);
build standard verdi.

## commonlib/crypto/ — tabella hash e default keygen nel runtime C

`gmb_crypto_abi.c`: tabella unica hash (usata da `gmb_crypto_hash_named` e dalla nuova
`gmb_crypto_supported_hashes`, ordine storico preservato) e nuova
`gmb_crypto_keygen_with_default` (se `has_key_size == 0` usa 2048, altrimenti mantiene la
validazione esplicita). `CryptoUtils.CoreSupportedHashAlgorithms` legge l'elenco dal C e
`GenerateKeyPair` delega il default `keySize ?? 2048` al C, rimuovendo il default managed.
Originali già in `deprecated/commonlib/crypto/CryptoUtils.cs` e `CryptoNative.cs` (non
sovrascritti). Verifica: `CryptoCBackedTests` 6/6 (elenco hash + generazione di tutti gli
hash, default RSA e rifiuto esplicito di 0) + `AgentIdentityTests` 3/3; build standard verdi.

## commonlib/numerics/ — I/O e status di SimdMatrix.Serialization nel runtime C

`gmb_matrix_flat.c`: nuove `gmb_mxf_save_csv`/`gmb_mxf_save_json` (0 ok, 1 path
vuoto/whitespace, 2 errore scrittura) e `gmb_mxf_load_csv_status`/`gmb_mxf_load_json_status`
(0 ok, 1 file assente, 2 formato/lettura); `MatrixNativeKernels` espone `SaveCsv`/`SaveJson`
e `LoadCsv`/`LoadJson` con status. `SimdMatrix.Serialization` rimuove `File.WriteAllText` e
i pre-check `FileExists`, mappando gli status in `ArgumentException`/`FileNotFoundException`/
`IOException`/`InvalidOperationException`. Originali già in
`deprecated/commonlib/numerics/SimdMatrix.Serialization.cs` e `MatrixNativeKernels.cs` (non
sovrascritti). Verifica: `SimdMatrixSerializationCBackedTests` 1/1 (round-trip, file assente
CSV/JSON, path vuoto); build standard verdi.

## commonlib/numerics/ — policy min-lunghezza/finestra di RollingRegression nel runtime C

`gmb_analysis_flat.c`: nuova `gmb_anf_rolling_regression_alloc` (n = min delle lunghezze
x/y; finestra invalida o n<=0 → vettore di zeri/vuoto; errore kernel → `*out_len=-1`).
`AnalysisNative.RollingRegression` rimuove `Math.Min`, l'allocazione managed e le guardie
finestra, copiando/liberando il buffer C. Originali già in
`deprecated/commonlib/numerics/Advanced.cs` e `AnalysisNative.cs` (non sovrascritti).
Verifica: `NumericsCBackedTests` 41/41 (x/y disuguali, finestra oltre n, serie vuota);
build standard verdi.

## commonlib/http/ — elenco id rimossi di cleanup sessioni nel runtime C

`gmb_http_session.c`: nuova `gmb_http_session_store_cleanup_removed` (rimuove le sessioni
scadute e restituisce l'elenco dei loro id, con `gmb_http_session_store_cleanup_free`),
usata da `BspSessionManager.CleanupExpired`. Rimossa la scansione managed di `_sessions`
con `Has` per ogni chiave: la cache `JsonObject` viene potata solo sugli id rimossi dal C.
Originali `deprecated/commonlib/http/BspSessionManager.cs` e
`SessionStoreNative.cs` (nuovo archivio pre-modifica). Verifica: `SessionStoreCBackedTests`
3/3 (cleanup via riflessione pota anche la cache); build standard verdi.

## commonlib/tui/ — accesso colori e flag Explicit di ControlStyle nel runtime C

`gmb_tui_style.c` / `gmb_tui_widgets.h`: `gmb_control_style_t` aggiunge `is_explicit`
(impostato da `gmb_control_style_with_*` e `gmb_control_style_set_color` con has=1) e
nuove `gmb_control_style_get_color` / `gmb_control_style_set_color` (campo 0..7) /
`gmb_control_style_is_explicit`. `TuiControlStyle` rimuove gli switch managed su
flag/colore e le assegnazioni `Explicit` (`Default`/`FromTheme`/`Clone`/`With*`),
leggendo/aggiornando lo stato C. Originali in `deprecated/commonlib/tui/TuiControlStyle.cs`
e `ControlStyleNative.cs` (nuovo archivio pre-modifica). Verifica:
`ControlStyleCBackedTests` 3/3 (inclusi get/set proprietà ed Explicit); build standard
verdi.

## commonlib/bundle/ — elenco config del bundle ProgramBundle nel runtime C

`gmb_settings_abi.c`: nuova `gmb_settingsabi_bundle_config_names` (SEMPRE `providers.json`
in testa, poi voci non blank e deduplicate di `config` dall'app, ordine preservato).
`ProgramBundleNative` la espone e `ProgramBundle.CopyNextTo` rimuove la lista managed
`providers.json` + `IsNullOrWhiteSpace`/`Contains` sul config dichiarato. Originali in
`deprecated/commonlib/bundle/ProgramBundle.cs` e `ProgramBundleNative.cs` (nuovo archivio
pre-modifica). Verifica: `ProgramBundleCBackedTests` 6/6 (incluso dedup/spazi/providers e
file assente); build standard verdi.

## commonlib/graphics/ — stato unificato finestra PIXEL e restore con raise nel runtime C

`gmb_tui_windowmanager.c`: nuove `gmb_managed_window_get_gfx_state` /
`gmb_managed_window_set_gfx_state` (mappatura unica fra stato C + minimized e
`GfxWindowState`) e `gmb_window_manager_restore_raised_if_minimized` (restore + raise se
minimizzata). `PixelWindow.State` delega get/set al C e `GfxWindowManager.Restore` usa la
nuova funzione, rimuovendo switch e la sequenza `restore_if_minimized`/`unminimize`/`Raise`
managed. Originali già in `deprecated/commonlib/graphics/GfxWindowManager.cs` e
`GfxWmNative.cs` (non sovrascritti). Verifica: `PixelWindowCBackedTests` 5/5 (tutti gli
stati + restore con focus); build standard verdi.

## commonlib/http/ — preferenza motore C e fallback orario SourceTicks di BspRuntime nel C

`gmb_bsp_cache_abi.c`: nuova `gmb_bsp_engine_use_with_pref` (preferenza globale
`EnginePreference == C` oppure elenco per pagina, tutto in C) e
`gmb_bsp_rc_source_ticks_now` (fallback ora UTC in tick .NET calcolato nel C con
CLOCK_REALTIME/FILETIME). `BspRuntime.UseCEngine` delega la policy di preferenza e
`BspRuntime.CacheStore` non passa più `DateTime.UtcNow.Ticks` a `SourceTicks`. Originali
già in `deprecated/commonlib/http/BspRuntime.cs` e `BspRuntimeNative.cs` (non sovrascritti).
Verifica: `BspRuntimeCBackedTests` 4/4; build standard verdi.

## commonlib/providers/ — risoluzione completa di GmbEnv.Get nel runtime C

`gmb_opts.c`: nuova `gmb_opt_resolve(name, base_dir, out, cap)` che combina in C la
già presente `gmb_opt_env` (registro/ambiente), `gmb_opt_settings_lookup` (sezione
`engine`) e il fallback ambiente, restituendo 1 anche per valore vuoto. `GmbEnv.Get`
chiama `gmb_opt_resolve` via `gmb_runtime_core` e non orchestra più i tre passi managed
(rimossi `gmb_opt_env` P/Invoke e `TrySettings`). Originale già in
`deprecated/commonlib/providers/GmbEnv.cs` (non sovrascritto). Verifica:
`GmbEnvCBackedTests` 2/2; build standard verdi.

## commonlib/collections/ — policy TTL di Cache.Set nel runtime C

`gmb_collections_flat.c` / `gmb_collections_flat.h`: nuova
`gmb_colf_cache_set_ttl_ticks` che applica la policy TTL espressa in tick .NET
(`has_ttl=0` → nessuna scadenza 0; `ticks <= 0` → scadenza immediata -1; altrimenti
secondi). `CollectionsNative.CacheSetTtlTicks` sostituisce `CacheSet` e `Cache.Set`
non converte più `TimeSpan` in secondi né applica il sentinella `-1` managed.
Originali in `deprecated/commonlib/collections/Cache.cs` e `CollectionsNative.cs`
(nuovo archivio pre-modifica). Verifica: `CollectionsCBackedTests` 13/13 (incluso TTL
positivo che scade); build standard verdi.

## commonlib/collections/ — eviction token del ring buffer e clock ms della Cache nel C

`gmb_collections_flat.c`: nuova `gmb_colf_ring_enqueue_evicted` (se pieno restituisce il
token più vecchio sovrascritto e accoda il nuovo; 0 senza eviction). `CircularQueue.Enqueue`
rimuove il pre-check managed `Capacity/Count/RingPeek` e usa l'esito C per rimuovere il
valore dalla mappa token→T. In `gmb_collections.c` `cache_now_epoch` usa ora
`clock_gettime(CLOCK_REALTIME)` / `FILETIME` (precisione sub-secondo) invece di
`time(NULL)` intero, rendendo stabile la scadenza TTL in `Cache.Set`. Originali in
`deprecated/commonlib/collections/CircularQueue.cs` e `CollectionsNative.cs`. Verifica:
`CollectionsCBackedTests` 13/13 (inclusi eviction ring e TTL); build standard verdi.

## commonlib/http/ — timeout di default di BspSessionManager nel runtime C

`gmb_http_session.c`: nuova `gmb_http_session_store_new_with_default(timeout_ms, has_timeout)`
che applica il default CommonLib (timeout assente → 30 minuti = 1800000 ms).
`SessionStoreNative.NewWithDefault` sostituisce `New`; `BspSessionManager` rimuove il campo
`_timeout` e il default `TimeSpan.FromMinutes(30)` managed. Originali già in
`deprecated/commonlib/http/BspSessionManager.cs` e `SessionStoreNative.cs` (non
sovrascritti). Verifica: `SessionStoreCBackedTests` 3/3; build standard verdi.

## commonlib/tui/ — move/resize con stato floating e StartDrag condizionato nel runtime C

`gmb_tui_windowmanager.c`: nuove `gmb_window_manager_move_by_floating`,
`gmb_window_manager_move_to_floating`, `gmb_window_manager_resize_to_floating` (spostano/
ridimensionano, riportano lo stato a FLOATING e ritornano 1 se il rect è cambiato) e
`gmb_window_manager_start_drag_checked` (draggable + FLOATING). Inoltre
`gmb_window_manager_init` inizializza `drag_id`/`resize_id` a -1 (prima 0 da calloc rendeva
`IsDragging`/`IsResizing` veri a inizio vita). `TuiWindowManager` rimuove i pre-check Get/
vecchio rect/stato Floating e il controllo `Draggable/State` dello StartDrag. Originali già
in `deprecated/commonlib/tui/TuiWindowManager.cs` e `ClipperWmNative.cs` (non sovrascritti).
Verifica: `TuiWindowManagerCBackedTests` 10/10 (nuovo test move/resize/stato/StartDrag);
build standard verdi.

## commonlib/bundle/ — filtro voci non blank skills/plugins di ProgramBundle nel runtime C

`gmb_settings_abi.c`: nuova `gmb_settingsabi_bundle_declared_names(app_path, key, ...)`
che legge la lista dall'app e restituisce solo le voci non blank (ordine preservato,
nessuna deduplica); `gmb_settingsabi_bundle_config_names` ora riusa questa base. In
`ProgramBundle` skills/plugins passano da `ReadDeclaredNames`/`BundleDeclaredNames` e
`CopyDeclared` non contiene più `string.IsNullOrWhiteSpace`; decodifica dei buffer C
unificata in `DecodeNativeStrings`. Originali già in `deprecated/commonlib/bundle/ProgramBundle.cs`
e `ProgramBundleNative.cs` (non sovrascritti). Verifica: `ProgramBundleCBackedTests` 6/6
(incluso helper dichiarati con spazi filtrati); build standard verdi.

## commonlib/providers/ — correzione GmbEnv.Get (registro engine separato)

`libgmb_ai_llm` ha una copia propria del registro opzioni (`gmb_opt_set/env`): `GmbEnv.Get`
legge prima `gmb_opt_env` da `gmb_ai_llm` (come `SetRegistry`) e solo se assente usa
`gmb_opt_resolve_after_env` in `gmb_runtime_core` (settings `engine` → ambiente).
`gmb_opt_resolve` resta disponibile in C ma non è più il percorso di `GmbEnv.Get`.
Aggiunto test `Registry_Option_Visible_In_Get` in `GmbEnvCBackedTests` (3/3); build
standard verdi.

## commonlib/tui/ — orchestrazione UpdateDrag/UpdateResize di TuiWindowManager nel runtime C

`gmb_tui_windowmanager.c`: nuove `gmb_window_manager_update_drag_tui` e
`gmb_window_manager_update_resize_tui` che verificano drag/resize attivo, leggono il rect
prima/dopo, aggiornano (resize riporta lo stato a FLOATING) e restituiscono `id` e flag
`changed`; `TuiWindowManager.UpdateDrag`/`UpdateResize` rimuovono i pre-check managed
`IsDragging`/`is_resizing`/`resize_id`, lettura vecchio rect e assegnazione `State`.
Originali già in `deprecated/commonlib/tui/TuiWindowManager.cs` e `ClipperWmNative.cs`
(non sovrascritti). Verifica: `TuiWindowManagerCBackedTests` 11/11 (nuovo test update drag/
resize); build standard verdi.

## commonlib/libs e http/ — RID macchina delegato a GmbBoot/C `gmb_rid`

`LibsResolver.Rid()` e `BspC.ResolveLibraryPath()` non calcolano più il RID con
`RuntimeInformation.ProcessArchitecture`/`OperatingSystem`: delegano a `GmbBoot.Rid()` (boot
lib C `gmb_rid`). In `GmbBoot.FindBootLibs` il bootstrap usa `FallbackRid()` (unica
mappatura managed residua, necessaria prima di caricare `libgmb_boot`), eliminando la
dipendenza ciclica da `LibsResolver`. Originali in `deprecated/commonlib/libs/LibsResolver.cs`,
`http/BspC.cs` e nuovo archivio pre-modifica `deprecated/commonlib/GmbBoot.cs`. Verifica:
`LibsResolverCBackedTests` 3/3 (nuovo test Rid==GmbBoot.Rid); build standard verdi.

## commonlib/tui/ — aggregazione modificatori MouseAction.FromInkeyCode nel runtime C

`gmb_primitives_abi.c`: nuova `gmb_tui_mouse_from_inkey_flags` che aggrega i tre flag
shift e i tre flag ctrl (ball/left/middle/right) e delega la decodifica a
`gmb_tui_mouse_from_inkey_state`; `MouseAction.FromInkeyCode` rimuove il calcolo
`shift`/`ctrl` in managed e chiama `MouseFromInkeyFlags` tramite `TuiPrimitivesNative.cs`.
Originale `deprecated/commonlib/tui/TuiPrimitives.cs` già presente; nuovo archivio
pre-modifica `deprecated/commonlib/tui/TuiPrimitivesNative.cs`. Verifica:
`TuiPrimitivesCBackedTests` 21/21 (inclusi flag da indici diversi e nessun modificatore);
build standard verdi.

## commonlib/tui/ — routing mouse di TuiWindowManager nel runtime C

`gmb_tui_windowmanager.c`: nuova `gmb_window_manager_handle_mouse_tui` che esegue il
routing di click/double-click/drag/release/scroll: chip taskbar (restore), raise e focus,
controllo titlebar, avvio drag dalla titlebar o resize dai bordi/corner, update drag/resize,
fine drag/resize e scroll righe; ritorna l'azione (`GMB_WM_TUI_MOUSE_*`) con id e arg.
`TuiWindowManager.HandleMouse` rimuove la logica di routing e si limita a emettere gli
eventi (WindowFocused/Moved/Resized) e a delegare Restore/ControlAction. Originali in
`deprecated/commonlib/tui/TuiWindowManager.cs` e `ClipperWmNative.cs` (non sovrascritti).
Verifica: `TuiWindowManagerCBackedTests` 12/12 (nuovo test routing mouse: drag, scroll,
chiusura annullata, resize dal bordo, chip taskbar); build standard verdi.

## commonlib/tui/ — stati Snap/SendToCell/TileAll di TuiWindowManager nel runtime C

`gmb_tui_windowmanager.c`: nuove `gmb_window_manager_snap_zone_tui`,
`gmb_window_manager_send_to_cell_tui` e `gmb_window_manager_tile_all_tui` che applicano
geometria e stato C (FLOATING, SNAPPED_LEFT/RIGHT, TILED); `tile_all_tui` raccoglie le
finestre visibili del desktop in ordine z e ritorna i loro id. `WindowManager.Snap`,
`SendToCell` e `TileAll` rimuovono le assegnazioni di stato e la raccolta `ZOrdered`
managed. `ManagedWindow.State` mappa esplicitamente lo stato C (0..5) su `WindowState`
invece del cast diretto (prima Maximized/Snapped/Tiled/Minimized erano disallineati).
Originali in `deprecated/commonlib/tui/TuiWindowManager.cs` e `ClipperWmNative.cs`.
Verifica: `TuiWindowManagerCBackedTests` 13/13 (nuovo test layout Snap/TileAll/
SendToCell/Maximize); build standard verdi.

## commonlib/tui/ — routing tastiera di TuiWindowManager nel runtime C

`gmb_tui_windowmanager.c`: nuova `gmb_window_manager_handle_key_tui` che valuta clipboard
CDX (precondizioni finestra focalizzata/editable), editing della finestra focalizzata
(`gmb_managed_window_handle_edit_key`) e, con `allow_shortcuts`, TAB/BTAB/F6 (focus next),
PGUP/PGDN, nuova finestra n/N, chiusura DEL e massimizza m/M; ritorna l'azione
`GMB_WM_TUI_KEY_*` con id e lettera clipboard. `TuiWindowManager.HandleKey` mappa le
azioni su eventi/operazioni managed; `HandleEditKey` privato rimosso e `HandleClipboardKey`
usa la lettera già normalizzata dal C. Originali in `deprecated/commonlib/tui/
TuiWindowManager.cs` e `ClipperWmNative.cs` (non sovrascritti). Verifica:
`TuiWindowManagerCBackedTests` 14/14 (nuovo test routing tastiera: focus TAB/BTAB/F6,
maximize, nuova finestra, DEL); build standard verdi.

## commonlib/tui/ — transizioni focus/stato di TuiWindowManager nel runtime C

`gmb_tui_windowmanager.c`: nuove `gmb_window_manager_raise_tui`, `deactivate_tui`,
`select_tui`, `maximize_toggle_tui`, `minimize_tui` e `unminimize_tui` che verificano
esistenza della finestra/focus ed eseguono la transizione, restituendo i flag
`changed`/`was_focused`/`new_focus` necessari agli eventi managed.
`TuiWindowManager.Raise/Deactivate/Select/MaximizeToggle/Minimize/Unminimize` rimuovono i
pre-check `Get(id)`/`Focused` e i confronti managed, limitandosi a emettere gli eventi.
Originali in `deprecated/commonlib/tui/TuiWindowManager.cs` e `ClipperWmNative.cs`.
Verifica: `TuiWindowManagerCBackedTests` 15/15 (nuovo test transizioni focus/stato: select,
raise, deactivate, minimize/unminimize, maximize toggle, id inesistenti); build standard verdi.

## commonlib/fs/ — utility di stringhe percorso di FileSystemUtils nel runtime C

`gmb_fs_abi.c`: nuove `gmb_fsabi_trim_trailing_seps`, `gmb_fsabi_path_dirname`,
`gmb_fsabi_path_parent_of_file_dir`, `gmb_fsabi_path_extension`,
`gmb_fsabi_path_filename`, `gmb_fsabi_path_filename_noext`,
`gmb_fsabi_path_change_extension`, `gmb_fsabi_path_combine_joined` e
`gmb_fsabi_path_is_rooted` che replicano la semantica di `System.IO.Path` sui separatori
della piattaforma (inclusi root/trailing separator, dotfile ed estensioni vuote).
`FileSystemUtils` delega a `FileSystemUtilsNative` per `CoreAppPath`,
`CoreGetParentDirectoryFromFilePath` (status 1/2/3), `CoreCompilationProjectPathNormalized`,
`CoreSourceCodeDirectory`, `CoreGetExtension/FileName/FileNameWithoutExtension/
DirectoryName/ChangeExtension`, `CoreCombinePaths`, `CoreIsPathRooted` e
`CoreGetRelativePath`; restano in C# solo i tipi host e `Path.GetTemp*`.
Originali in `deprecated/commonlib/FileSystemUtils.cs` e `FileSystemUtilsNative.cs`.
Verifica: `FileSystemUtilsCBackedTests` 4/4 (nuovo test stringhe percorso con parity
contro `System.IO.Path` e `Path.GetRelativePath`, casi root/trailing separator/dotfile,
errori parent); build standard verdi.

## commonlib/fs/ — percorso relativo FileSystemUtils nel runtime C

`gmb_fs_abi.c`: nuova `gmb_fsabi_relative_path` che normalizza base e target con
`gmb_fs_normalize_path`, trova il prefisso comune dei segmenti e costruisce il percorso
relativo (con `..` e `.` nei casi corretti). `CoreGetRelativePath` delega a
`FileSystemUtilsNative.RelativePath`; non resta più alcun `Path.GetRelativePath` managed.
Originali in `deprecated/commonlib/FileSystemUtils.cs` e `FileSystemUtilsNative.cs`.
Verifica: `FileSystemUtilsCBackedTests` 4/4 (parity con `Path.GetRelativePath` su cartelle
annidate, risalite, percorsi relativi e root); build standard verdi.

## commonlib/numerics/ — regole descrittore MatrixValue nel runtime C

`gmb_matrix_flat.c` (lib `gmb_matrix_flat`): nuove `gmb_matrix_desc_fill_identity`,
`gmb_matrix_desc_is_contiguous`, `gmb_matrix_desc_view`, `gmb_matrix_desc_transpose` e
`gmb_matrix_desc_copy` che concentrano nel runtime C le regole di strides/offset,
validazione view, trasposizione, continuità e copia indipendente (allineate a
`gmb_matrix_value.c`). `MatrixValue.Create/View/TransposeView/IsContiguous/Clone` delegano
tramite il nuovo bridge `MatrixValueNative.cs`; restano in managed solo accesso Get/Set per
elemento e conversioni host rect/array. Originale pre-modifica archiviato in
`deprecated/commonlib/numerics/MatrixValue.cs`. Verifica: `MatrixValueDescriptorTests`
8/8 (nuovo test view fuori range/empty, transpose e clone vuota); build standard verdi.

## commonlib/io e fs/ — coercizione RandomRecordCodec ed EntrySource sul runtime C

`gmb_record.c`: nuove `gmb_record_bool_to_double` (TRUE=-1/FALSE=0) e
`gmb_record_string_to_double` (parse NumberStyles.Float invariante con trim esterno,
esponente, rifiuto prefisso hex, default 0 su vuoto/non numerico);
`RandomRecordCodec.ToDouble` delega a `RandomRecordNative` per bool/string, restando in C#
solo la classificazione del tipo host e `Convert.ToDouble` per gli altri tipi.
`EntrySource.Set/Dir` usano `FileSystemUtilsNative.Normalize/PathDirName/Cwd` invece di
`Path.GetFullPath/GetDirectoryName/Directory.GetCurrentDirectory`. Originali
`RandomRecordCodec.cs`/`RandomRecordNative.cs` già in `deprecated/commonlib/io/`; nuovo
archivio pre-modifica `deprecated/commonlib/EntrySource.cs`. Verifica:
`RandomRecordCodecCBackedTests` 3/3 (nuovi casi stringa numerica, testo non numerico,
hex rifiutato, TRUE=-1); build standard verdi.

## commonlib/http/ — ricerca libreria BspC delegata al risolutore unico C

`BspC.ResolveLibraryPath` rimuove la scansione managed di nome piattaforma e candidati
(`AppContext.BaseDirectory`, walk fino alla root per `native/gmb_vm_c/build`, cache
`~/.gmbasic/libs/<rid>`): usa `GmbBoot.LibPathAny("gmb_bsp")`, che interroga il risolutore
unico C `gmb_lib_path_any` (build repo se più recente, cache, accanto all'eseguibile).
Originale già in `deprecated/commonlib/http/BspC.cs` (non sovrascritto). Verifica:
`BspRuntimeCBackedTests` 5/5 (nuovo test `BspC.LoadedPath == GmbBoot.LibPathAny("gmb_bsp")`
quando la lib è presente); build standard verdi.

## commonlib/io/ — ReadSectionObject senza conversione JSON managed

`gmb_ini_abi.c`: nuove `gmb_ini_abi_section_object_entries` e
`gmb_ini_abi_free_entries` che espongono le voci tipizzate della sezione (kind
0=null/1=int64/2=double/3=string/4=bool) con la stessa coercizione INI/JSONC del canone
C e la stessa normalizzazione del JSON (double integrale dentro 1e15 → int64, bool →
1/0 per il mapping managed -1.0/0.0). `FileReadWriteUtils.ReadSectionObject` rimuove
`JsonDocument`, `JsonElementToValue` e il parsing JSON managed, costruendo solo il
`Dictionary` dallo struct C. Originali già in `deprecated/commonlib/io/FileReadWriteUtils.cs`
e `FileReadWriteNative.cs`. Verifica: `FileReadWriteCBackedTests` 4/4 (nuovi casi bool
false e double integrale 2.0→long); build standard verdi.

## commonlib/bundle/ — copia config e skills/plugins dichiarati nel runtime C

`gmb_settings_abi.c`: nuove `gmb_settingsabi_bundle_copy_config` e
`gmb_settingsabi_bundle_copy_declared` che:
- per i config dichiarati (sempre `providers.json` + chiave `config` dell'app) scelgono
  `<dir app>/config/<nome>` se presente, altrimenti `shared/settings/<nome>`, copiano con
  `gmb_fsabi_copy_if_newer` in `<out>/config/` e restituiscono liste `written`/`missing`;
- per skills/plugins dichiarati copiano l'albero dalla cartella sorgente con
  `gmb_fsabi_copy_tree_newer` in `<out>/<kind>/<nome>` e restituiscono `written`/`missing`.
`ProgramBundle` rimuove i loop managed di scelta/copia config e dichiarati, i metodi privati
`ReadDeclaredNames`/`ReadConfigNames` e si limita a decodificare le liste `\n`-separate dal C
(log warning mancanti). Originali in `deprecated/commonlib/bundle/ProgramBundle.cs` e
`ProgramBundleNative.cs`. Verifica: `ProgramBundleCBackedTests` 7/7 (nuovo test config
propria, warning mancanti, copia dichiarati via reflection e idempotenza); build standard verdi.

## commonlib/graphics/ — ricerca finestra e metriche char di GfxWindowManager nel runtime C

`gmb_tui_windowmanager.c`: nuove `gmb_window_manager_find_pixel_tui` (ricerca per nome
win-statement con fallback sul titolo pixel), `gmb_window_manager_char_width` e
`gmb_window_manager_char_height` (fallback 8/16). `GfxWindowManager.Find` e
`GfxWindowManager.CharWidth/Height` delegano tramite `GfxWmNative` (nuovi `FindPixel`,
`CharWidth`, `CharHeight`); restano in C# solo facade e wrapper dei modelli pixel.
Originali in `deprecated/commonlib/graphics/GfxWindowManager.cs` e `GfxWmNative.cs`.
Verifica: `PixelWindowCBackedTests` 5/5 (Find per nome e titolo, null/vuoto, metriche
char); build standard verdi.

## commonlib/keyboard/ — classificazione tasti ReadLine nel runtime C (LineEditor)

`gmb_line_edit_abi.c`: nuova `gmb_line_edit_abi_handle_key(h, key_code, key_char)` che
classifica il tasto in `GMB_LINE_KEY_*`: Enter → ENTER, BS/Del → applica editing e ritorna
EDIT, frecce/Home/End → applica movimento e ritorna MOVE, caratteri di controllo (Cc
C0/DEL/C1) → NONE, altrimenti TEXT. `LineEditor.HandleKey` e
`ConsoleKeyboardService.ReadLineAsync/ReadLineBlocking` rimuovono i due switch duplicati su
`ConsoleKey` e `char.IsControl`, gestendo solo le azioni TEXT/ENTER/EDIT/MOVE e il
rendering host. Originali in `deprecated/commonlib/keyboard/ConsoleKeyboardService.cs`,
`LineEditor.cs` e `LineEditorNative.cs`. Verifica: `KeyboardLineEditorCBackedTests` 2/2
(nuovo test classificazione tasti, controlli, edit/move); build standard verdi.

## commonlib/bundle/ — assets e cervelli di ProgramBundle nel runtime C

`gmb_settings_abi.c`: nuove `gmb_settingsabi_bundle_copy_resources` e
`gmb_settingsabi_bundle_prepare_brains` che copiano i file top-level di
`shared Resources` in `<out>/Resources`, il manifest `settings/brains-manifest.json`, e
emettono l'indice `<out>/brains.txt` con `gmb_brains_emit_index` (più copia in
`<exe>.brains.txt` se `exePath` è dato), ritornando `written` e `index` come stringhe heap.
`ProgramBundle.CopyNextTo` rimuove le fasi 2/3 managed e il metodo `CopyIfNewer` non più
usato; in C# restano settings JSON formattati, fixtures e logging/decodifica liste.
Originali in `deprecated/commonlib/bundle/ProgramBundle.cs` e `ProgramBundleNative.cs`.
Verifica: `ProgramBundleCBackedTests` 8/8 (nuovo test assets/cervelli: indice, beside,
manifest); build standard verdi.

## commonlib/bundle/ — fixture dichiarate di ProgramBundle nel runtime C

`gmb_settings_abi.c`: nuova `gmb_settingsabi_bundle_ensure_fixtures(app_path)` che verifica
l'esistenza del file settings e chiama `gmb_fixtures_ensure_declared` con `gmb_fetch_opts`
quiet (best-effort, 0 se app assente oppure nessuna fixture dichiarata).
`ProgramBundle.CopyNextTo` rimuove il pre-check `FileExists` managed e delega via
`ProgramBundleNative.EnsureFixtures`. Originali in `deprecated/commonlib/bundle/
ProgramBundle.cs` e `ProgramBundleNative.cs`. Verifica: `ProgramBundleCBackedTests` 8/8
(incluso percorso app senza fixture); build standard verdi.

## commonlib/bundle/ — scrittura settings runtime di ProgramBundle nel runtime C

`gmb_json_pretty.h`: esposta `gmb_json_pretty_csharp` (Function resa pubblica dal file
`gmb_brain_graph.c`, unica implementazione del pretty-print WriteIndented a 2 spazi).
`gmb_settings_abi.c`: nuova `gmb_settingsabi_bundle_write_runtime_settings(system, app,
dest)` che fa merge runtime (`build_runtime_settings`), pretty-print C, controllo
`same_path(dest, app)` per non riscrivere l'origine e scrittura via `write_if_changed`;
ritorna 1 scritto, 0 invariato/assente, <0 errore. `ProgramBundle.CopyNextTo` rimuove
`JsonNode.Parse`/`ToJsonString`/`WriteIndented` e i helper managed `SamePath`/`WriteIfChanged`.
La facciata pubblica `ProgramBundle.BuildRuntimeSettings` resta per l'API JsonObject.
Originali in `deprecated/commonlib/bundle/ProgramBundle.cs` e `ProgramBundleNative.cs`.
Verifica: `ProgramBundleCBackedTests` 8/8 (merge e scrittura settings del bundle); build
standard verdi.

`gmb_settingsabi_bundle_app_path` deriva in C il path `app.settings.json` dalla entry
normalizzata; `gmb_settingsabi_bundle_write_runtime_settings` riceve le directory
(`sharedConfigDir`, `outputDir`) e compone in C i path di `system.settings.json` e
`app.settings.json`; `ProgramBundle.CopyNextTo` rimuove i `Path.*` per app e settings.
Verifica: `ProgramBundleCBackedTests` 8/8; build standard verdi.

## commonlib/keyboard/ — policy input tastiera iniettato nel runtime C

`gmb_line_edit_abi.c`: nuove `gmb_kbd_abi_split_input`/`gmb_kbd_abi_free_split`
(split su unità UTF-16 come i char C#: le unità non CR/LF diventano tasti, CR/LF chiude
la riga corrente solo se non vuota, la riga residua non vuota è emessa in coda) e
`gmb_kbd_abi_key_for_char` (CR/LF→Enter 13, BS→Backspace 8, altri→0).
`HeadlessKeyboardService.QueueInputString` rimuove StringBuilder e ciclo managed;
`KeyboardServiceConsole.SendKeys` rimuove lo switch su ConsoleKey; nuovo bridge
`KeyboardInputNative.cs`. Originali in `deprecated/commonlib/keyboard/
HeadlessKeyboardService.cs` e `ConsoleKeyboardService.cs`.
Verifica: `KeyboardInputCBackedTests` 2/2 + `KeyboardLineEditorCBackedTests` 2/2; build
standard verdi.

## commonlib/ — discovery gmbadmin e marker di primo uso nel runtime C

`gmb_first_use.c`: nuove `gmb_first_use_marker_present` (scan di `.first-use-*` nella
root della cache), `gmb_first_use_find_admin` (cerca `gmbadmin` nei layout relativi a
`app_base`: `.`, `bin`, `../gmbadmin`, `../gmbadmin/build`, `../native/gmbadmin/build`,
`../../gmbadmin/build`, `../../../gmbadmin/build`, `../../../bin`, risalendo fino a 7
livelli, poi nel `path_env`) e `gmb_first_use_host_admin` (esito 0 skip/marker, 1 avviare
admin, 2 assente). `FirstUseBootstrap` rimuove `MarkerPresent`/`FindAdmin` managed e usa
nuovo `FirstUseBootstrapNative.cs`; restano host `Process.Start`, `--no-bootstrap` e
logging. Originale in `deprecated/commonlib/FirstUseBootstrap.cs`.
Verifica: `FirstUseBootstrapCBackedTests` 2/2 + `GmbiPathsCBackedTests`/`GmbEnvCBackedTests`
6/6; build standard verdi.

## commonlib/numerics/ — guardie di dominio metriche vettoriali nel runtime C

`gmb_analysis_flat.c`: nuove `gmb_anf_vector_manhattan_checked`,
`gmb_anf_vector_chebyshev_checked`, `gmb_anf_vector_cosine_checked` e
`gmb_anf_vector_minkowski_checked` (array null o lunghezze dichiarate diverse → NaN;
Minkowski richiede `p > 0` e non NaN) sopra i kernel `gmb_vector_*_flat`.
`VectorMetrics` rimuove `CheckPair` e i pre-check managed e delega con lunghezze a
`VectorMetricsNative`. Originali in `deprecated/commonlib/numerics/VectorMetrics.cs` e
`VectorMetricsNative.cs`. Verifica: `VectorMetricsCBackedTests` 1/1; build standard verdi.

## commonlib/mouse/ e tui/ — transizione enabled e InkeyCode nel runtime C

`gmb_mouse_input.c`: nuova `gmb_mouse_input_set_enabled(int on)` che ritorna 1 solo quando
lo stato cambia (abilitato→disabilitato o viceversa), 0 se era già nello stato richiesto;
`MouseInput.Enable/Disable` rimuovono il pre-check `Enabled` managed e avviano/fermano il
thread reader solo sulla transizione (via `MouseNative.SetEnabled`).
`gmb_primitives_abi.c`: nuova `gmb_tui_mouse_inkey_from_kind` che delega a
`gmb_mouse_action_inkey`; `MouseAction.InkeyCode` usa il wrapper C invece della formula
managed. Originali in `deprecated/commonlib/mouse/MouseInput.cs`, `MouseNative.cs`,
`deprecated/commonlib/tui/TuiPrimitives.cs` e `TuiPrimitivesNative.cs`.
Verifica: `MouseInputCBackedTests` 2/2 + `TuiPrimitivesCBackedTests` 22/22; build standard
verdi.

## commonlib/tui/ — lettera VALTYPE nel runtime C (`gmb_valtype_letter`)

`NativeValtype.Letter` rimuove lo switch managed e chiama `gmb_valtype_letter` di
`gmb_core.c` (esportata da `gmb_runtime_core`, con resolver CommonLib): il mapping
U/L/N/C/D/A/O resta in un'unica sorgente C con VM/C e C99Native. Originale in
`deprecated/commonlib/tui/NativeValtype.cs`. Verifica: `ValTypeCBackedTests` 1/1; build
standard verdi.

## commonlib/tui/ — azioni clipboard e titolo focalizzato nel runtime C

`gmb_tui_windowmanager.c`: `gmb_window_manager_handle_key_tui` restituisce in `out_arg`
l'azione clipboard `GMB_WM_TUI_CLIP_COPY/PASTE/CUT` (copia sempre possibile, incolla e
taglia solo su finestra modificabile) invece della lettera C/V/X; nuova
`gmb_window_manager_set_focused_title_tui` che aggiorna il titolo del focus e ritorna l'id
(o -1 se nessun focus).
`TuiWindowManager.HandleClipboardKey` usa id e azione dal C, rimuovendo i controlli
`Editable` duplicati; `SetStatusBar`/`SetFocusedTitle` usano i wrapper tipizzati di
`ClipperWmNative` (`SetStatusBar`/`SetFocusedTitle`). Originali in
`deprecated/commonlib/tui/TuiWindowManager.cs` e `ClipperWmNative.cs`.
Verifica: `TuiWindowManagerCBackedTests` 16/16; build standard verdi.

## commonlib/graphics/ — accessori PIXEL di GfxWindowManager nel runtime C

`gmb_tui_windowmanager.c`: nuove `gmb_window_manager_get_pixel` (finestra solo se esiste
ed è PIXEL, NULL altrimenti) e `gmb_window_manager_focused_pixel` (id della PIXEL
focalizzata, -1 se nessuna/TUI). `gmb_tui_windowstmt.c`: nuove
`gmb_winstmt_pixel_title_height` e `gmb_winstmt_pixel_client_padding` (geometria 24/6).
`GfxWindowManager.Get/FocusedId` e `PixelWindow.TitleHeight/ClientPadding` rimuovono il
magic field 27 e le costanti managed usando `GfxWmNative`. Originali in
`deprecated/commonlib/graphics/GfxWindowManager.cs` e `GfxWmNative.cs`.
Verifica: `PixelWindowCBackedTests` 5/5 + `TuiWindowManagerCBackedTests` 16/16; build
standard verdi.

## commonlib/tui/ — mappatura stato TUI ManagedWindow.State nel runtime C

`gmb_tui_windowmanager.c`: nuove `gmb_managed_window_get_tui_state` e
`gmb_managed_window_set_tui_state` che mappano lo stato pubblico TUI (`WindowState`:
0 Floating, 1 SnappedLeft, 2 SnappedRight, 3 Maximized, 4 Tiled) sugli stati C
`GMB_WSTATE_*`. `ManagedWindow.State` rimuove il doppio switch managed e usa i wrapper
`ClipperWmNative.GetTuiState/SetTuiState`. Originali in
`deprecated/commonlib/tui/TuiWindowManager.cs` e `ClipperWmNative.cs`.
Verifica: `TuiWindowManagerCBackedTests` 17/17 (nuovo test mapping stato); build standard
verdi.

## commonlib/http/ — validazione URL del client HTTP nel runtime C

`gmb_network_flat.c`: `ntf_url_ok` valida l'URL assoluto `http://`/`https://` con host
non vuoto e senza spazi/controlli; `gmb_ntf_request` ritorna un errore esplicito se non
valido. `HttpClientHelper.PerformSync` rimuove il `new Uri(url, UriKind.Absolute)`
managed. Originale già in `deprecated/commonlib/http/HttpClientHelper.cs`.
Verifica: `HttpClientCBackedTests` 6/6 (nuovo test URL invalidi); build standard verdi.

## commonlib/tui/ — helper titolo e fine resize di WindowManager nel runtime C

`gmb_tui_windowmanager.c`: nuove `gmb_window_manager_select_by_title_tui` (seleziona per
titolo, azzera il focus se il titolo non esiste come il vecchio `Select(FindByTitle)`),
`gmb_window_manager_move_to_desktop_by_title_tui` e
`gmb_window_manager_end_resize_tui` (termina il resize e alza la finestra valida,
ritornando l'id o -1). `WindowManager.Select(string)`/`MoveWindowToDesktop(string)`/
`EndResize` rimuovono ricerca/chiamate managed e usano `ClipperWmNative`. Originali in
`deprecated/commonlib/tui/TuiWindowManager.cs` e `ClipperWmNative.cs`.
Verifica: `TuiWindowManagerCBackedTests` 18/18 (nuovo test helper per titolo); build
standard verdi.

## commonlib/graphics/ — nomi controllo/bordo PIXEL e FindPixel nel runtime C

`gmb_winstmt_pixel_control_name` ("close"/"minimize"/"maximize") e
`gmb_winstmt_pixel_resize_edge_name` ("n"/"s"/"e"/"w"/"ne"/"nw"/"se"/"sw") in
`gmb_tui_windowstmt.c` mappano i codici C; `GfxWindowManager.ControlAt/ResizeEdgeAt`
rimuovono i due switch managed. `GfxWmNative.FindPixel` rimuove il pre-check
`IsNullOrEmpty` (C ritorna -1 su nome null/vuoto). Originali in
`deprecated/commonlib/graphics/GfxWindowManager.cs` e `GfxWmNative.cs`.
Verifica: `PixelWindowCBackedTests` 5/5 (casi controllo titlebar e 8 bordi); build
standard verdi.

## commonlib/screens/ e settings/ — flatten righe RGB palette nel runtime C

`gmb_color_palette_flatten_rows` in `gmb_color_palette.c` appiattisce righe RGB
(puntatori + lunghezze) in `count*3` byte: riga null/vuota → nero, canali mancanti → 0.
`PaletteNative.FlattenRows` pinna le righe e delega; `PaletteManager.RegisterPalette`
e `SettingsLoader.Merge` rimuovono i due loop di packing managed duplicati. Originali
in `deprecated/commonlib/screens/PaletteManager.cs`, `PaletteNative.cs` e
`deprecated/commonlib/settings/SettingsLoader.cs`.
Verifica: `PaletteManagerCBackedTests` + `SettingsLoaderCBackedTests` 6/6 (nuovo caso
righe corte/vuote/null); build standard verdi.

## commonlib/graphics/ — creazione finestra PIXEL di GfxWindowManager nel runtime C

`gmb_winstmt_pixel_define` in `gmb_tui_windowstmt.c` converte il rect logico
(x,y,w,h) negli estremi di DEFINE, imposta `GMB_WINSTMT_PIXEL|SHADOW`, applica il
default pixel (`init_pixel`: closable/draggable/resizable/radius) e alza la finestra
in z. `GfxWindowManager.AddWindow` usa `GfxWmNative.DefinePixel`, rimuovendo mapping
coordinate/flag e chiamate init/raise managed. Originali in
`deprecated/commonlib/graphics/GfxWindowManager.cs` e `GfxWmNative.cs`.
Verifica: `PixelWindowCBackedTests` 5/5; build standard verdi.

## commonlib/http/ — fetch completo archivio nel runtime C

`gmb_archive_fetch` in `gmb_archive.c` orchestra l'intero fetch: crea la cartella
temporanea (`gmb_paths_temp_dir` + `gmb_fs_mkdir_p`), calcola l'estensione dall'URL
(`.tar.gz` o estensione del path), scarica, verifica lo sha256, estrae in `dest_dir`
e rimuove sempre la cartella temp (`gmb_fs_rmtree`); esiti 0 ok, 1 sha non combacia,
-1 download/argomenti, -2 annullato, -3 temp, -4 estrazione; errore heap liberato con
`gmb_archive_free_str`. `FetchArchiveAsync` rimuove Path/Uri/Guid/cleanup managed e
mappa gli esiti in tuple o eccezioni. Originali in
`deprecated/commonlib/http/ArchiveFetcher.cs` e `ArchiveNative.cs`.
Verifica: `ArchiveFetcherCBackedTests` 4/4 (nuovi casi sha mismatch e URL `.tar.gz`
via fetch completo); build standard verdi.

## commonlib/app/ — encoding combinazione tasti EventDispatcher nel runtime C

`gmb_event_dispatcher_encode_key(key, modifiers)` in `gmb_tui_app.c` definisce il
formato `key | (modifiers << 16)` usato dallo store del dispatcher;
`EventDispatcher.Encode` usa `EventDispatcherNative.EncodeKey`, rimuovendo l'operazione
bitwise managed. Originali in `deprecated/commonlib/app/EventDispatcher.cs` e
`EventDispatcherNative.cs`. Verifica: `EventDispatcherCBackedTests` 1/1 (nuova verifica
stessa key con modificatori diversi); build standard verdi.

## commonlib/http/ — lettura fetta file di HttpRange nel runtime C

`gmb_fsabi_read_slice` in `gmb_fs_abi.c` apre il file, cerca a `start` e legge fino a
`count` nel buffer fornito; ritorna i byte letti (0..cap), -1 per argomenti/seek non
validi, -2 se l'apertura fallisce. `FileSystemUtilsNative.ReadSlice` espone la P/Invoke;
`HttpRange.ReadSlice` rimuove FileStream e il loop di lettura managed, mappando gli esiti
in FileNotFoundException/IOException. Originali in `deprecated/commonlib/HttpRange.cs`
e `FileSystemUtilsNative.cs`. Verifica: `HttpUtilsCBackedTests` 3/3 (nuovo test fette:
inizio, fine, oltre EOF, count 0, file mancante); build standard verdi.

## commonlib/format/ — politica segno della maschera numerica nel runtime C

`gmb_fmt_number_with_mask_alloc` in `gmb_format.c` applica `fabs(value)` prima della
formattazione numerica; `FormatNative.NumberWithMask` e `FormatUtils.FormatNumberWithMask`
rimuovono il `Math.Abs` managed. Originali in `deprecated/commonlib/format/FormatUtils.cs`
e `FormatNative.cs`. Verifica: `FormatCBackedTests` 3/3 (nuovo caso negativo con maschera);
build standard verdi.

## commonlib/tui/ — render WindowManager e sincronizzazione work area nel runtime C

`gmb_window_manager_render_wm_tui` in `gmb_tui_windowmanager.c` imposta il tema globale
(`gmb_ui_set_theme_name`) e compone con `render_named_opts`; `WindowManager.RenderWm` usa
un solo wrapper `ClipperWmNative.RenderWm` (rimosso `ControlStyle.SetTheme` separato).
`WindowManager.SyncWorkArea` rimuove lettura/confronto `int[4]` managed e delega sempre a
`gmb_window_manager_sync_workarea` (clamp C). Originali in
`deprecated/commonlib/tui/TuiWindowManager.cs` e `ClipperWmNative.cs`.
Verifica: `TuiWindowManagerCBackedTests` 18/18 + `ControlStyleCBackedTests` 3/3; build
standard verdi.

## commonlib/tui/ — statusbar TUI e costanti cursore di ConsoleRenderer

`gmb_tui_draw_statusbar` in `gmb_tui_drawapi.c` costruisce la richiesta
`GMB_DK_STATUSBAR` (kind/rect/text) e disegna nel buffer; `TuiWidgetPainter.DrawStatusBar`
usa il wrapper `NativeControlDraw.gmb_tui_draw_statusbar` senza costruire `Req` né
controlli width/handle managed. `ConsoleRenderer.PositionCursor` usa le costanti
`Ansi.CursorHide/CursorShow` (rimossi gli escape letterali). Originali in
`deprecated/commonlib/tui/NativeControlDraw.cs`, `TuiClipperState.cs` e `ConsoleRenderer.cs`.
Verifica: `TuiPrimitivesCBackedTests` 23/23 (nuovo test statusbar) + `ConsoleRendererCBackedTests`
2/2; build standard verdi.

## commonlib/format/ — policy formattazione TimeOnly/TimeSpan nel runtime C

`gmb_fmt_time_value_alloc` in `gmb_format.c` sceglie il numero (`total_days`, se il formato
ha token numerici) oppure la seriale OADate `gmb_dt_today() + total_days`; `FormatNative.TimeValue`
espone la P/Invoke; `FormatUtils.FormatValue` (TimeOnly/TimeSpan) rimuove `HasNumericTokens`
e `DateTime.Today.Add/ToOADate` managed. Originali in `deprecated/commonlib/format/FormatUtils.cs`
e `FormatNative.cs`. Verifica: `FormatCBackedTests` 3/3 (nuovi casi TimeOnly data e numerico);
build standard verdi.

## commonlib/compression/ — elenco ZIP nel runtime C

`gmb_compress_zip_list_joined_status` in `gmb_compress.c` restituisce l'elenco ZIP in una
stringa heap (una voce per riga) con status 0 ok / 1 archivio assente / 2 lettura fallita;
`gmb_compress_zip_list_joined_free` libera. `NativeCompress.ZipListJoined` espone la
P/Invoke; `CompressionUtils.ListZip` rimuove `string.Join("\n", names)` e la decodifica
array managed. Originali in `deprecated/commonlib/compression/CompressionUtils.cs` e
`NativeCompress.cs`. Verifica: `CompressionCBackedTests` 2/2 (nuova verifica 2 righe);
build standard verdi.

## commonlib/io/ — offset record RANDOM nel runtime C

`gmb_record_seek_offset` in `gmb_record.c` calcola l'offset del record 1-based
`(record-1)*recLen` (status 0 = posizione corrente per `record <= 0`, -1 se `recLen < 0`);
`RandomRecordNative.SeekOffset` espone la P/Invoke; `RandomRecordCodec.Put/Get` rimuovono
il calcolo `record > 0`/`(record-1)*recLen` managed. Originali in
`deprecated/commonlib/io/RandomRecordCodec.cs` e `RandomRecordNative.cs`. Verifica:
`RandomRecordCodecCBackedTests` 3/3 (nuove verifiche record 3 e posizione corrente con
record 0); build standard verdi.

## commonlib/libs/ — import librerie legacy di LibsResolver nel runtime C

`gmb_libs_legacy_dirs_joined` in `gmb_libs_abi.c` compone le tre cartelle legacy
(`<libsDir>/<rid>`, `<repoLibs>`, `<appBase>/libs/<rid>`); `gmb_libs_import_legacy` cerca
`<dir>/<file>` con fallback in `<dir>/tessdata/<basename>`, copia con overwrite verso la
cache e ritorna status 1 importato / 2 copia fallita / 0 non trovato / -1 argomenti; l'elenco
tentativi è unito nel C con ` · `. `LibsResolver.LegacyDirs` e `EnsureOneAsync` usano
`LibsResolverNative.LegacyDirs/ImportLegacy`, rimuovendo `Path.Combine`,
`Path.GetFileName`, `CopyFile` e `string.Join` managed. Originali in
`deprecated/commonlib/libs/LibsResolver.cs` e `LibsResolverNative.cs`. Verifica:
`LibsResolverCBackedTests` 4/4 (nuovo test LegacyDirs + import con fallback tessdata e non
trovato); build standard verdi.

## commonlib/libs/ e commonlib/paths/ — percorso cache e stato file nel runtime C

`gmb_paths_host_libs_cache_dir_for` in `gmb_paths_host_abi.c` compone `<libsCacheRoot>/<rid>`
ed è usato da `GmbiPaths.LibsCacheDir` e `LibsResolver.CacheDir`; `gmb_libs_cache_path` in
`gmb_libs_abi.c` compone `<cache>/<rid>/<name>` normalizzando i separatori;
`gmb_libs_file_status` verifica esistenza e sha256 (0 Cached / 1 Missing / 2 BadSha / -1
invalido). `LibsResolverNative.CachePath/FileStatus` espongono le P/Invoke e
`LibsResolver.Status`/`CachePath` rimuovono `Path.Combine`, `name.Replace`, `FileExists` e
`VerifySha256` managed. Originali in `deprecated/commonlib/paths/GmbiPaths.cs`,
`GmbiPathsNative.cs` e `deprecated/commonlib/libs/LibsResolver.cs`, `LibsResolverNative.cs`.
Verifica: `LibsResolverCBackedTests` 5/5 (nuovo test CacheDir/CachePath e stati
Cached/Missing/BadSha); build standard verdi.

## commonlib/text/ e liste — split in token nel runtime C

`gmb_str_abi_tokens` / `gmb_str_abi_free_tokens` in `gmb_string_abi.c` delegano a
`gmb_str_tokens_strings` (delimitatori come insieme di caratteri, token vuoti scartati) e
restituiscono un array heap di stringhe; `StringUtilsNative.SplitTokens` espone la P/Invoke.
`GmbiPaths.PackagesSearchPath`, `NativeBrains.Versions/List`, `ProgramBundle.DecodeLines`
(con `AddCopiedLines` che riceve direttamente le righe, senza `string.Join`) e
`LibsResolverNative.LegacyDirs` rimuovono `.Split` managed. Originali in
`deprecated/commonlib/text/StringUtilsNative.cs`, `paths/GmbiPaths.cs`,
`io/NativeBrains.cs`, `bundle/ProgramBundle.cs`, `libs/LibsResolverNative.cs`. Verifica:
`StringUtilsCBackedTests` 3/3 (nuovo test split), `GmbiPathsCBackedTests` 1/1,
`ProgramBundleCBackedTests` 8/8, `LibsResolverCBackedTests` 5/5; build standard verdi.

## commonlib/libs/ — percorsi manifest e download di LibsResolver nel runtime C

`gmb_libs_manifest_local_path` / `gmb_libs_manifest_shipped_path` /
`gmb_libs_manifest_cache_path`, `gmb_libs_downloads_dir` e
`gmb_libs_download_archive_path` in `gmb_libs_abi.c` compongono i percorsi del manifest e
dei download (incluso il fallback `<group>.zip`) tramite `libs_path_join`.
`LibsResolverNative` espone i wrapper P/Invoke; `LibsResolver` rimuove gli ultimi
`Path.Combine`, `Path.GetDirectoryName`/`Path.GetFileName` (sostituiti dai kernel
`gmb_fsabi_path_dirname`/`filename`) e il no-op `name.Replace('/', '/')`. Originali in
`deprecated/commonlib/libs/LibsResolver.cs` e `LibsResolverNative.cs`. Verifica:
`LibsResolverCBackedTests` 6/6 (nuovo test percorsi manifest/download); build standard verdi.

## commonlib/fs/ — metadati tempi file nel runtime C

`gmb_fsabi_file_time_ticks` in `gmb_fs_abi.c` legge con `stat` accesso/scrittura/creazione
in tick Unix (100ns): birthtime su macOS, `st_ctim` su Linux come fallback .NET, `st_ctime`
su Windows; ritorna 0 se il file è assente o il percorso è invalido.
`FileSystemUtilsNative.FileTimeTicks` espone la P/Invoke; `FileSystemUtils` converte i tick
in `DateTime` locale in `CoreGetLastWriteTime`/`CoreGetCreationTime`/`CoreGetLastAccessTime`
(file mancante → `DateTime.MinValue`), rimuovendo `File.Get*Time` managed. Originali in
`deprecated/commonlib/FileSystemUtils.cs` e `FileSystemUtilsNative.cs`. Verifica:
`FileSystemUtilsCBackedTests` 5/5 (nuovo test metadati tempi e file assente); build
standard verdi.

## commonlib/fs/ — Path.Combine residuo delle facciate nel runtime C

`gmb_fsabi_path_join` in `gmb_fs_abi.c` compone due segmenti con controllo root e
separatore piattaforma (su `gmb_fsabi_path_combine_joined`); `FileSystemUtilsNative.PathJoin`
espone la P/Invoke. `ProgramBundle`, `FileSystemUtils.CoreProjectFolder`/`CoreUserDataPath`,
`GmbiPaths.AiConfigFile`/`IdeSettingsFile` e `EnvFile.DefaultPath` usano il kernel C; i log
di `ProgramBundle` usano `gmb_fsabi_path_filename` invece di `Path.GetFileName`. Originali
in `deprecated/commonlib/bundle/ProgramBundle.cs`, `FileSystemUtils.cs`,
`FileSystemUtilsNative.cs`, `paths/GmbiPaths.cs`, `env/EnvFile.cs`. Verifica:
`FileSystemUtilsCBackedTests` 5/5, `GmbiPathsCBackedTests` 1/1 (nuove verifiche su
CoreProjectFolder/AiConfigFile/IdeSettingsFile/EnvFile.DefaultPath),
`ProgramBundleCBackedTests` 8/8; build standard verdi.

## commonlib/http/ — conversione tempo persistenza sessioni nel runtime C

`gmb_http_session_filetime_to_unix_ms` e `gmb_http_session_unix_ms_to_filetime` in
`gmb_http_session.c` convertono i tick FILETIME (`DateTime.ToFileTimeUtc`, 100ns dal 1601)
e i millisecondi Unix dello store C. `SessionStoreNative.FileTimeToUnixMs` /
`UnixMsToFileTime` espongono le P/Invoke; `BspSessionManager` rimuove
`DateTime.FromFileTimeUtc`, `DateTimeOffset.FromUnixTimeMilliseconds`,
`ToUnixTimeMilliseconds` e `ToFileTimeUtc`, oltre al campo `SessionEntry.Created` mai usato
(con i relativi `DateTime.UtcNow`). Originali in `deprecated/commonlib/http/BspSessionManager.cs`
e `SessionStoreNative.cs`. Verifica: `SessionStoreCBackedTests` 4/4 (nuovo test conversione),
`SqliteSessionStorageTests` 1/1 (round-trip persistenza); build standard verdi.

## commonlib/fs/ — directory e file temporanei nel runtime C

`gmb_fsabi_temp_dir` e `gmb_fsabi_temp_file` in `gmb_fs_abi.c` delegano a
`gmb_path_temp_dir`/`gmb_path_temp_file` del core C (stessa semantica di
`Path.GetTempPath`/`GetTempFileName`, directory sistema con separatore finale e file
`tmpXXXXXX.tmp` creato). `FileSystemUtilsNative.TempDir`/`TempFile` espongono le P/Invoke;
`FileSystemUtils.CoreGetTempDirectory` e `CoreGetTempFileName` rimuovono
`Path.GetTempPath`/`GetTempFileName` managed. Originali in
`deprecated/commonlib/FileSystemUtils.cs` e `FileSystemUtilsNative.cs`. Verifica:
`FileSystemUtilsCBackedTests` 6/6 (nuovo test directory/file temporanei); build standard
verdi.

## commonlib/fs/ — enumerazione directory nel runtime C

`gmb_fsabi_list_dir` / `gmb_fsabi_free_list` in `gmb_fs_abi.c` elencano file, directory o
entrambe le voci, con pattern glob (`*`/`?`, pattern nullo/vuoto = tutte) e supporto
ricorsivo (senza seguire symlink nelle sottodirectory). `FileSystemUtilsNative.ListDir`
espone la P/Invoke; `FileSystemUtils.CoreGetFiles`, `CoreGetDirectories`,
`CoreEnumerateFileSystemEntries` e i `CoreGetFilesWhere` rimuovono
`Directory.EnumerateFiles`/`GetFiles`/`GetDirectories`/`EnumerateFileSystemEntries`
managed, mantenendo il filtro predicato e la deduplica dei pattern in C#. Originali in
`deprecated/commonlib/FileSystemUtils.cs` e `FileSystemUtilsNative.cs`. Verifica:
`FileSystemUtilsCBackedTests` 7/7 (nuovo test enumerazione, pattern, ricorsione,
multi-pattern distinct e directory assente); build standard verdi.

## commonlib/numerics/ — validazione ISNUMERIC stringa nel runtime C

`gmb_anf_is_numeric` in `gmb_analysis_flat.c` inoltra a `gmb_is_numeric` (UNICA
validazione del runtime C: rifiuta esadecimale/inf/nan, accetta decimali/esponente con spazi
esterni). `MathNative.IsNumeric` espone la P/Invoke; `Numerics.IsNumeric(string)` rimuove
`decimal.TryParse(NumberStyles.Any, InvariantCulture)` managed, lasciando il solo dispatch
sui tipi numerici host. Originali in `deprecated/commonlib/numerics/Math.cs` (archivio
preesistente) e nuovo `deprecated/commonlib/numerics/MathNative.cs`. Verifica:
`NumericsCBackedTests` 41/41 (nuovi casi validazione stringhe numeriche e non numeriche);
build standard verdi.

## commonlib/format/ e convert/ — formattazione DateOnly/TimeOnly GFX nel runtime C

`gmb_fmt_date_ymd_alloc` in `gmb_format.c` calcola la seriale data dalle componenti
anno/mese/giorno (`gmb_dt_dateserial`) e la formatta in C; `FormatNative.DateYmd` espone la
P/Invoke. `FormatUtils.FormatValue` (DateOnly) e `ConversionUtils.AppendFormattedGfxValue`
(DateOnly/TimeOnly) rimuovono `DateOnly.ToDateTime(TimeOnly.MinValue).ToOADate()` e
`DateTime.Today.Add(...).ToOADate()` managed; TimeOnly usa `FormatNative.TimeValue` già nel
runtime C. Originali in `deprecated/commonlib/format/FormatUtils.cs`, `FormatNative.cs` e
`deprecated/commonlib/convert/ConversionUtils.cs`. Verifica: `FormatCBackedTests` 3/3 +
`ConversionCBackedTests` 4/4 (nuovi casi DateOnly/TimeOnly); build standard verdi.

## commonlib/http/ — transizioni Begin/End del sink streaming nel runtime C

`gmb_http_sink_try_begin` e `gmb_http_sink_try_end` in `gmb_http_parse.c` eseguono la
transizione atomica idempotente 0→1 sui flag del sink (ritorno 1 se il chiamante deve
eseguire l'azione, 0 se già eseguita). `HttpProtocolNative.SinkTryBegin/SinkTryEnd`
espongono le P/Invoke; `HttpStreamSink.Begin`/`End` rimuovono `Interlocked.Exchange`.
Originali in `deprecated/commonlib/http/HttpStreamSink.cs` (archivio preesistente) e nuovo
`deprecated/commonlib/http/HttpProtocolNative.cs`. Verifica: `HttpStreamCBackedTests` 3/3
(nuovo test Begin/End idempotenti, seconda Begin ignorata, End singolo); build standard
verdi.

## commonlib/libs/ — download per-file di LibsResolver nel downloader C condiviso

`LibsResolver.InstallFileAsync` usa `ArchiveFetcher.DownloadAsync` (che delega a
`gmb_archive_download`/`gmb_fetch_to_file`, trasporto C condiviso) invece di
`HttpClient.GetAsync` + `File.Create` + `Stream.CopyToAsync` managed. Restano in C#
solo orchestrazione e mapping: verifica sha256 C, rename C e alias linker. Originale già
in `deprecated/commonlib/libs/LibsResolver.cs`. Verifica: `LibsResolverCBackedTests` 6/6 +
`ArchiveFetcherCBackedTests` 4/4; build standard verdi.

## commonlib/convert/ e text/ — wrapping testi numerici CSTR/PRINT nel runtime C

`gmb_conv_text_wrap` in `gmb_conv_abi.c` applica la convenzione BASIC di spaziatura:
spazio iniziale se `value >= 0` e, quando richiesto, spazio finale (stile PRINT).
`ConversionNative.TextWrap` espone la P/Invoke; `ConversionUtils.CStr`
(float/decimal/IConvertible), `ConversionUtils.AppendFormattedValue`
(decimal/IConvertible) e `StringUtils.Str` (decimal/default) rimuovono la logica managed
di prefisso/spaziatura. Originali in `deprecated/commonlib/convert/ConversionUtils.cs`,
`deprecated/commonlib/convert/ConversionNative.cs` (nuovo archivio) e
`deprecated/commonlib/text/StringUtils.cs`. Verifica: `ConversionCBackedTests` 4/4 +
`StringUtilsCBackedTests` 3/3 (nuovi casi decimal/float/negative zero e wrapping PRINT);
build standard verdi.

## commonlib/numerics/ — casi speciali PERM/COMB/FACTORIAL nel runtime C

`gmb_anf_perm` in `gmb_analysis_flat.c` applica nel C il limite di overflow
`n > 170 → +Infinity` (come la facciata precedente); `Numerics.Perm` rimuove il ramo
managed, `Numerics.Comb` rimuove i casi ridondanti `k == 0`/`k == n` e
`Numerics.Factorial` rimuove `n == 0` (entrambi già coperti dai kernel C
`gmb_perm`/`gmb_comb`/`gmb_fact`). Originali già in
`deprecated/commonlib/numerics/Math.cs` e `MathNative.cs`. Verifica:
`NumericsCBackedTests` 41/41 (nuovi casi Perm(171,0)=+Inf, Perm(5,0)=1,
Comb(5,0/5)=1, Factorial(0)=1); build standard verdi.

## commonlib/fs/ — lettura righe file nel runtime C

`gmb_fsabi_read_lines` in `gmb_fs_abi.c` legge il file in memoria, rimuove il BOM UTF-8 e
separa le righe su CR/LF/CRLF con buffer dinamico (nessun limite di 8192 byte per riga);
status 1 ok (anche file vuoto), 2 file non apribile/mancante, 0 errore memoria/lettura.
`FileSystemUtilsNative.ReadLines` espone la P/Invoke; `FileReadWriteUtils.CoreReadAllLines`
e `FileSystemUtils.CoreCountLines(FileInfo, predicate)` rimuovono `File.ReadAllLines`
managed, mantenendo `FileNotFoundException` sul file mancante e `0` per il conteggio.
Originali in `deprecated/commonlib/io/FileReadWriteUtils.cs`,
`deprecated/commonlib/FileSystemUtils.cs` e `FileSystemUtilsNative.cs`. Verifica:
`FileReadWriteCBackedTests` 5/5 (nuovo test BOM/CRLF/riga da 9000 char/file vuoto/mancante)
+ `FileSystemUtilsCBackedTests` 7/7; build standard verdi.

## commonlib/libs/ — download manifest di LibsResolver nel downloader C condiviso

`LibsResolver.LoadManifestAsync` scarica l'indice GitHub in
`<cache>/.manifest.json.part` tramite `ArchiveFetcher.DownloadAsync` (motore C
`gmb_fetch_to_file` / `gmb_archive_download`) invece di `HttpClient.GetStringAsync`; dopo
la deserializzazione aggiorna la cache con `WriteIfChanged` e rimuove sempre il file
temporaneo `.part` in `finally`. Originale già in `deprecated/commonlib/libs/LibsResolver.cs`.
Verifica: `LibsResolverCBackedTests` 6/6 + `ArchiveFetcherCBackedTests` 4/4; build
standard verdi.

## commonlib/tui/ — hit-test titlebar e bordo resize nel runtime C

`gmb_managed_window_control_public_id`/`gmb_managed_window_control_id` e
`gmb_managed_window_resize_edge_name` in `gmb_tui_windowmanager.c` mappano il codice hit
della titlebar sul codice pubblico WinControl (0 nessuno, 1 Minimize, 2 Maximize, 3
Close) e la maschera del bordo sul nome (`wm_edge_str`, stringa statica). In managed
restano solo adapter: `ClipperWmNative.ControlAt`/`ControlFromHit`/`ResizeEdgeAt` e
`ManagedWindow.ControlAt`/`ResizeEdgeAt`/`WmMouseRaiseControl` non hanno più switch.
Originali in `deprecated/commonlib/tui/TuiWindowManager.cs` e `ClipperWmNative.cs`.
Verifica: `TuiWindowManagerCBackedTests` 18/18 + `PixelWindowCBackedTests` 5/5; build
standard verdi.

## commonlib/fs/ — lettura/scrittura file interi nel runtime C

`gmb_fsabi_read_all`, `gmb_fsabi_read_all_text`, `gmb_fsabi_write_all` e
`gmb_fsabi_write_lines` in `gmb_fs_abi.c` leggono/scrivono byte, testo (BOM UTF-8 rimosso)
e righe (newline di piattaforma) con status espliciti; `FileSystemUtilsNative` espone
`ReadAllBytes`/`ReadAllText`/`WriteAllBytes`/`WriteAllText`/`WriteLines`.
`FileReadWriteUtils` usa il runtime C per gli overload UTF-8 di default (restano
adattatori managed per `Encoding` host e stream `BinaryReader`/`BinaryWriter`);
`LibsResolver` e `SettingsLoader` leggono i JSONC via `CoreReadAllText`. Originali già in
`deprecated/commonlib/io/FileReadWriteUtils.cs`, `FileSystemUtilsNative.cs`,
`libs/LibsResolver.cs`, `settings/SettingsLoader.cs`. Verifica:
`FileReadWriteCBackedTests` 6/6 + `SettingsLoaderCBackedTests` 4/4 +
`LibsResolverCBackedTests` 6/6; build standard verdi.

## commonlib/settings/ — palette custom e warning di risoluzione nel runtime C

`gmb_settingsabi_register_palette_status` in `gmb_settings_abi.c` centralizza la
validazione (nome nullo/vuoto, data nulla) e la registrazione nel registro palette;
`gmb_settingsabi_custom_palette_warning` e `gmb_settingsabi_palette_resolve_warning`
formattano in C le righe di warning. `SettingsLoader.Merge` non cattura più eccezioni e
non costruisce messaggi: `PaletteManager.RegisterPalette` mappa solo gli status C nelle
eccezioni host. Originali in `deprecated/commonlib/settings/SettingsLoader.cs`,
`deprecated/commonlib/screens/PaletteManager.cs` e nuovo archivio
`deprecated/commonlib/settings/SettingsLoaderNative.cs` (copia da HEAD prima della
modifica). Verifica: `SettingsLoaderCBackedTests` 5/5 + `PaletteManagerCBackedTests`
2/2; build standard verdi.

## commonlib/fs/ — enumerazione multi-pattern con deduplica nel runtime C

`gmb_fsabi_list_dir_multi` in `gmb_fs_abi.c` enumera più pattern preservando ordine di
pattern e voci e deduplicando per path; `FileSystemUtilsNative.ListDirMulti` espone la
P/Invoke; `FileSystemUtils.CoreGetFilesWhere(DirectoryInfo, string[] patterns,
SearchOption, predicate)` non mantiene più `HashSet`/loop di pattern in managed, ma solo il
filtro `FileInfo`. Originali già in `deprecated/commonlib/FileSystemUtils.cs` e
`FileSystemUtilsNative.cs`. Verifica: `FileSystemUtilsCBackedTests` 7/7; build standard
verdi.

## commonlib/tui/ — copia celle con clamp del buffer nel runtime C

`gmb_screen_copy_clamped` in `gmb_screen_buffer.c` clampa a max_w/max_h e copia le celle
in una griglia piatta di 10 int per cella (stesso layout di `gmb_screen_get_cell`) con una
sola chiamata; `ScreenBuffer.CopyCellsClipped` converte il risultato in `ScreenCell`;
`ConsoleRenderer.Write` usa il metodo bulk e non esegue più `Cells[y,x]` (una P/Invoke per
cella) né `Math.Min` in managed. Originali già in `deprecated/commonlib/tui/ScreenBuffer.cs`
e `ConsoleRenderer.cs`. Verifica: `ConsoleRendererCBackedTests` 3/3; build standard verdi.

## commonlib/tui/ — attributi cella preservati nel bridge ScreenBuffer

`ScreenBuffer.GetCell` legge il campo `attrs` (9) di `gmb_screen_get_cell` e `SetCell`
inoltra `cell.Attributes` a `gmb_screen_set_cell` (prima passava 0), allineando il bridge a
`CopyCellsClipped`. Originale già in `deprecated/commonlib/tui/ScreenBuffer.cs`. Verifica:
`ConsoleRendererCBackedTests` 4/4; build standard verdi.

## commonlib/libs/ — filtro/ordinamento gruppi e riepilogo nel runtime C

`gmb_libs_group_files` in `gmb_libs_abi.c` filtra i file per gruppo case-insensitive e li
ordina per nome (ordinale); `gmb_libs_groups_summary` raggruppa case-insensitive, conta i
file, somma i byte e ordina per chiave, restituendo righe `gruppo\tfile\tbyte`.
`LibsResolverNative` espone `GroupFiles`/`GroupsSummary`; `LibsResolver.GroupFiles` e
`LibsResolver.Groups` rimuovono le operazioni LINQ managed di filtro, raggruppamento,
ordinamento e somma. Originali già in `deprecated/commonlib/libs/LibsResolver.cs` e
`LibsResolverNative.cs`. Verifica: `LibsResolverCBackedTests` 7/7; build standard verdi.

## commonlib/libs/ — scansione stato cache nel runtime C

`gmb_libs_status_scan_filtered` in `gmb_libs_abi.c` filtra opzionalmente per gruppo
(case-insensitive), ordina per nome ordinale e calcola per ogni file cache path e stato
(`gmb_libs_file_status`); `LibsResolverNative.ScanStatus` espone la P/Invoke;
`LibsResolver.Status`/`CheckAsync` rimuovono ordinamento, filtro e scan per-file managed.
Originali già in `deprecated/commonlib/libs/LibsResolver.cs` e `LibsResolverNative.cs`.
Verifica: `LibsResolverCBackedTests` 8/8; build standard verdi.

## commonlib/libs/ — deduplica e partizione file mancanti nel runtime C

`gmb_libs_distinct_names` in `gmb_libs_abi.c` deduplica preservando l'ordine di prima
occorrenza; `gmb_libs_partition_missing` raggruppa per gruppo (case-insensitive, ordine di
prima occorrenza) e per ciascun gruppo elenca prima i file con URL diretto poi quelli da
archivio. `LibsResolverNative` espone `DistinctNames`/`PartitionMissing`; `EnsureAsync`
rimuove `Distinct`/`GroupBy`/`Where` managed. Originali già in
`deprecated/commonlib/libs/LibsResolver.cs` e `LibsResolverNative.cs`. Verifica:
`LibsResolverCBackedTests` 9/9; build standard verdi.

## commonlib/libs/ — scelta gruppi base nel runtime C

`gmb_libs_base_groups_for_manifest` in `gmb_libs_abi.c` decide i gruppi base del RID
(`runtime` se esiste, altrimenti i tre storici `support/core/engine`, accodando `ffi` se
presente, tutto case-insensitive); `LibsResolverNative.BaseGroups` espone la P/Invoke;
`LibsResolver.BaseGroupsFor` rimuove i controlli LINQ sul manifest. Originali già in
`deprecated/commonlib/libs/LibsResolver.cs` e `LibsResolverNative.cs`. Verifica:
`LibsResolverCBackedTests` 10/10; build standard verdi.

## commonlib/libs/ — ordine candidati manifest nel runtime C

`gmb_libs_manifest_candidates` in `gmb_libs_abi.c` compone in C la lista ordinata dei
candidati manifest (`repo condiviso → copia spedita → cache`); `LibsResolverNative`
espone `ManifestCandidates` e `LibsResolver.LoadManifestAsync` itera la lista C.
Originali già in `deprecated/commonlib/libs/LibsResolver.cs` e `LibsResolverNative.cs`.
Verifica: `LibsResolverCBackedTests` 11/11; build standard verdi.

## commonlib/settings/ — warning di lettura settings e PaletteConverter nel runtime C

`gmb_settingsabi_system_read_warning`, `gmb_settingsabi_app_read_warning` e
`gmb_settingsabi_palette_converter_warning` in `gmb_settings_abi.c` formattano in C le righe
di warning di `SettingsLoader.LoadSystem/LoadApp` e `PaletteManager.PaletteConverter`;
`SettingsLoaderNative` espone i wrapper e i chiamanti managed stampano il testo C.
Originali già in `deprecated/commonlib/settings/SettingsLoader.cs`, `SettingsLoaderNative.cs`
e `deprecated/commonlib/screens/PaletteManager.cs`. Verifica:
`SettingsLoaderCBackedTests` 6/6 + `PaletteManagerCBackedTests` 2/2; build standard verdi.

## commonlib/first-use/ — parsing argomenti e warning nel runtime C

`gmb_first_use_skip_bootstrap`, `gmb_first_use_admin_missing_warning` e
`gmb_first_use_exec_failed_warning` in `gmb_first_use.c` riconoscono `--no-bootstrap` e
formattano i warning di `gmbadmin` assente o avvio fallito; `FirstUseBootstrapNative` espone
`SkipBootstrap`/`AdminMissingWarning`/`ExecFailedWarning`; `FirstUseBootstrap` rimuove
`args.Any` e le stringhe di warning managed. Originali in
`deprecated/commonlib/FirstUseBootstrap.cs` e nuovo archivio
`deprecated/commonlib/FirstUseBootstrapNative.cs` (copia da HEAD prima della modifica).
Verifica: `FirstUseBootstrapCBackedTests` 3/3; build standard verdi.

## commonlib/io/ — overload Encoding e split righe condiviso nel runtime C

`gmb_file_split_lines_bytes` e `gmb_file_bom_kind` in `gmb_file.c` centralizzano lo split
delle righe UTF-8 (CR/LF/CRLF, BOM opzionale) e il riconoscimento BOM UTF-8/16/32;
`gmb_fsabi_read_lines` riusa lo splitter C. `FileReadWriteNative` espone
`BomKind`/`SplitLinesBytes`; gli overload con `Encoding` di `FileReadWriteUtils` usano
I/O byte nel runtime C con BOM/preamble e newline dell'encoding (adapter host Encoding).
Originali già in `deprecated/commonlib/io/FileReadWriteUtils.cs` e
`FileReadWriteNative.cs`. Verifica: `FileReadWriteCBackedTests` 7/7 +
`FileSystemUtilsCBackedTests` 7/7; build standard verdi.

## commonlib/settings/ — riga flag CompilerSettings nel runtime C

`gmb_settingsabi_flags_line` in `gmb_settings_abi.c` produce la riga pronta per la command
line (vuota senza flag, spazio iniziale, separatori spazio); `SettingsLoaderNative.FlagsLine`
espone la P/Invoke e `CompilerSettings.CFlagsLine`/`LdFlagsLine`/`DefinesLine` rimuovono il
formattatore managed. Originali già in `deprecated/commonlib/settings/SettingsRecords.cs` e
`SettingsLoaderNative.cs`. Verifica: `CompilerSettingsTests` 16/16 +
`SettingsLoaderCBackedTests` 6/6; build standard verdi.

## commonlib/numerics/ — min/max lista e clamp oggetti nel runtime C

`gmb_arr_minmax_index` e `gmb_arr_clamp_index` in `gmb_arrayutils_abi.c` eseguono in C il
ciclo di selezione min/max e la scelta clamp (valore/min/max, errore min>max) con callback
di confronto per `IComparable`; `ArrayUtilsNative` espone `MinMaxIndex`/`ClampIndex` con
l'adapter callback; `Numerics.MinInList`/`MaxInList`/`Clamp` rimuovono loop e
`OfType<IComparable>` managed. Originali già in `deprecated/commonlib/numerics/Math.cs` e
`ArrayUtilsNative.cs`. Verifica: `NumericsCBackedTests` 42/42; build standard verdi.

## commonlib/fs/ — parsing cartelle speciali nel runtime C

`gmb_fs_special_folder_parse` in `gmb_fsutil.c` mappa i nomi di
`Environment.SpecialFolder` (case-insensitive, trim, lista separata da virgole con OR,
numero decimale) e valida; `FileSystemUtilsNative.SpecialFolderParse` espone la P/Invoke e
`FileSystemUtils.CoreGetFolderPath` usa il valore C delegando a `Environment.GetFolderPath`.
Originali già in `deprecated/commonlib/FileSystemUtils.cs` e `FileSystemUtilsNative.cs`.
Verifica: `FileSystemUtilsCBackedTests` 8/8; build standard verdi.

## commonlib/io/ — scrittura testi/righe codificati nel runtime C

`gmb_fsabi_write_encoded_text` e `gmb_fsabi_write_encoded_lines` in `gmb_fs_abi.c`
gestiscono in C apertura append/overwrite, decisione preamble (file nuovo/vuoto in
append), scrittura byte e newline per riga; `FileSystemUtilsNative.WriteEncodedText`/
`WriteEncodedLines` espongono le P/Invoke; `FileReadWriteUtils` delega la scrittura al C
preparando solo i byte via host Encoding. Originali già in
`deprecated/commonlib/io/FileReadWriteUtils.cs` e `FileSystemUtilsNative.cs`. Verifica:
`FileReadWriteCBackedTests` 7/7 + `FileSystemUtilsCBackedTests` 8/8; build standard verdi.

## commonlib/libs/ — formattazione dimensione nel runtime C

`gmb_libs_format_size` in `gmb_libs_abi.c` formatta byte/KB/MB con il separatore decimale
fornito dall'adapter host (`CultureInfo.CurrentCulture`); `LibsResolverNative.FormatSize`
espone la P/Invoke e `LibsResolver.Fmt` rimuove l'interpolazione managed. Originali già in
`deprecated/commonlib/libs/LibsResolver.cs` e `LibsResolverNative.cs`. Verifica:
`LibsResolverCBackedTests` 12/12; build standard verdi.

## commonlib/libs/ — controllo file mancanti in cache nel runtime C

`gmb_libs_missing_files` in `gmb_libs_abi.c` verifica in C cache path e sha per ogni nome
preservando l'ordine e restituisce solo i file mancanti/non verificati;
`LibsResolverNative.MissingFiles` espone la P/Invoke e `LibsResolver.EnsureAsync` rimuove
il loop managed `FileExists`/`VerifySha256`. Originali già in
`deprecated/commonlib/libs/LibsResolver.cs` e `LibsResolverNative.cs`. Verifica:
`LibsResolverCBackedTests` 13/13; build standard verdi.

## commonlib/libs/ — verifiche file/archivio su `gmb_libs_file_status`

`InstallFileAsync`, `EnsureOneAsync` e `InstallFromArchiveAsync` in `LibsResolver.cs`
usano `LibsResolverNative.FileStatus(path, sha)` (C: esistenza + sha256) al posto delle
combinazioni managed `FileExists`/`ArchiveFetcher.VerifySha256` per cache hit, `.part`
scaricato, archivio riusato, tentativi CDN ed entry estratta. Originale già in
`deprecated/commonlib/libs/LibsResolver.cs`. Verifica: `LibsResolverCBackedTests` 13/13;
build standard verdi.

## commonlib/tui/ — stato message/prompt TuiClipperState nel runtime C

In `gmb_screen_buffer.c` lo stato message/prompt (riga nullable, colonna, testo heap e
prompt tramite `gmb_screen_prompt_message`) vive in un handle C `gmb_clipmsg_t` con API
`gmb_clipmsg_*`; `TuiPrimitivesNative` espone le P/Invoke e `TuiClipperState`
`MessageRow`/`MessageText`/`MessageCol` delegano al C; `TuiClipper.Prompt` chiama
`gmb_clipmsg_prompt`. Rimossi `ScreenBuffer.PromptMessage` e la logica di stato managed.
Originali già in `deprecated/commonlib/tui/TuiClipperState.cs`, `TuiPrimitivesNative.cs` e
`ScreenBuffer.cs`. Verifica: `TuiPrimitivesCBackedTests` 23/23 +
`TuiWindowManagerCBackedTests` 18/18 + `ConsoleRendererCBackedTests` 4/4; build standard
verdi.

## commonlib/media/ — messaggi errore Image/Video nel runtime C

`gmb_image_error_text`/`gmb_image_write_error_text` in `gmb_image.c` e
`gmb_video_error_text` in `gmb_video.c` gestiscono fallback e formattazione degli errori
media; `MediaNative` espone `ImageErrorText`/`ImageWriteError`/`VideoErrorText` e
`ImageUtils`/`VideoUtils` rimuovono fallback e stringa di scrittura managed. Originali già
in `deprecated/commonlib/media/ImageUtils.cs`, `VideoUtils.cs` e nuovo archivio
`deprecated/commonlib/media/MediaNative.cs` (copia da HEAD prima della modifica). Verifica:
`MediaCBackedTests` 2/2; build standard verdi.

## commonlib/fs/ — messaggio errore cartelle speciali nel runtime C

In `gmb_fsutil.c` la tabella nomi/valori delle cartelle speciali è condivisa e
`gmb_fs_special_folder_invalid_error` formatta in C il messaggio con l'elenco canonico dei
nomi validi; `FileSystemUtilsNative.SpecialFolderInvalidError` espone la P/Invoke e
`FileSystemUtils.CoreGetFolderPath` la usa in `ArgumentException` al posto di
`Enum.GetNames`/interpolazione managed. Originali già in
`deprecated/commonlib/FileSystemUtils.cs` e `FileSystemUtilsNative.cs`. Verifica:
`FileSystemUtilsCBackedTests` 8/8; build standard verdi.

## commonlib/tui/ — copia celle con clamp/allocazione ScreenBuffer nel runtime C

`gmb_screen_copy_clamped_alloc` e `gmb_screen_copy_free` in `gmb_screen_buffer.c`
calcolano il clamp, allocano il buffer piatto (10 int/cella) e copiano le celle;
`ScreenBuffer.CopyCellsClipped` rimuove `Math.Min`/allocazione managed e converte solo il
buffer C in `ScreenCell[,]`. Originale già in `deprecated/commonlib/tui/ScreenBuffer.cs`.
Verifica: `ConsoleRendererCBackedTests` 4/4; build standard verdi.

## commonlib/crypto/ — messaggi errore CryptoUtils nel runtime C

`gmb_crypto_error_text` in `gmb_crypto_abi.c` centralizza in C i messaggi di
validazione/errore di hash, HMAC, AES-GCM, Base64/Hex, PEM, chiavi asimmetriche, password
hash e ChaCha20/Poly1305 (kind 1..34, con algoritmo/path/curva parametrici);
`CryptoNative.ErrorText` espone la P/Invoke con free C e `CryptoUtils` rimuove stringhe e
interpolazioni managed mantenendo solo il mapping agli eccezionali host. Originali già in
`deprecated/commonlib/crypto/CryptoUtils.cs` e `CryptoNative.cs`. Verifica:
`CryptoCBackedTests` 6/6 (assert messaggi errore); build standard verdi.

## commonlib/fs/ — messaggi errore FileSystemUtils nel runtime C

`gmb_fs_error_text`/`gmb_fs_error_free` in `gmb_fsutil.c` centralizzano in C i 20 messaggi
di errore di cartelle/file (creazione, rimozione, spostamento, copia, esistenza, percorsi
non validi) con path/src/dest parametrici; `FileSystemUtilsNative.ErrorText` espone la
P/Invoke con free C e `FileSystemUtils` rimuove stringhe/interpolazioni managed mantenendo
i tipi di eccezione host. Originali già in `deprecated/commonlib/FileSystemUtils.cs` e
`FileSystemUtilsNative.cs`. Verifica: `FileSystemUtilsCBackedTests` 8/8 (assert messaggi);
build standard verdi.

## commonlib/datetime/ — messaggi errore DateUtils nel runtime C

`gmb_dt_abi_error_text` in `gmb_datetime_abi.c` centralizza in C i messaggi di intervallo
DATEADD/DATEDIFF non valido, date/orari fuori range e stringa data non valida (kind 1..5,
arg intervallo/stringa); `DateUtilsNative.ErrorText` espone la P/Invoke con free C e
`DateUtils` rimuove le stringhe/interpolazioni managed. Originale `DateUtils.cs` già in
`deprecated/commonlib/datetime/DateUtils.cs`; nuovo archivio `DateUtilsNative.cs` (copia da
HEAD prima della modifica). Verifica: `DateUtilsCBackedTests` 2/2 (assert messaggi); build
standard verdi.

## commonlib/compression/ — messaggi errore CompressionUtils nel runtime C

`gmb_compress_error_text` in `gmb_compress.c` centralizza in C i messaggi di algoritmo
sconosciuto (con elenco supportati), compressione/decompressione fallita, ZIP
mancante/destinazione/creazione/estrazione/lettura (kind 1..9, arg algoritmo/nome/path);
`NativeCompress.ErrorText` espone la P/Invoke con free C e `CompressionUtils` rimuove
stringhe/interpolazioni managed. Originali già in
`deprecated/commonlib/compression/CompressionUtils.cs` e `NativeCompress.cs`. Verifica:
`CompressionCBackedTests` 2/2 (assert messaggi); build standard verdi.

## commonlib/io/ — messaggi errore I/O residui nel runtime C (`gmb_fs_error_text`)

Esteso `gmb_fs_error_text` in `gmb_fsutil.c` con kind 21..26: scrittura file, file not
found, lettura slice HTTP, aggiornamento `.env`, chiave `.env` vuota, creazione cartella
output bundle; `EnvFile`, `ImageUtils`, `HttpClientHelper.SaveToFile`, `HttpRange` e
`ProgramBundle` usano `FileSystemUtilsNative.ErrorText`, senza stringhe/interpolazioni
managed. Originali già in `deprecated/commonlib/env/`, `media/`, `http/`, `bundle/` e
`FileSystemUtilsNative.cs`. Verifica: `EnvFileCBackedTests` 1/1, `HttpUtilsCBackedTests`
3/3, `MediaCBackedTests` 2/2, `ProgramBundleCBackedTests` 8/8, `HttpClientCBackedTests`
6/6, `FileSystemUtilsCBackedTests` 8/8; build standard verdi.

## commonlib/bundle/ — righe di log ProgramBundle nel runtime C

`gmb_settingsabi_bundle_log_text` (kind 1..12, con count e fino a tre argomenti) e
`gmb_settingsabi_bundle_is_manifest` in `gmb_settings_abi.c` formattano in C tutte le righe
`[bundle] ...` e il riconoscimento del manifest; `ProgramBundleNative.LogText`/`IsManifest`
espongono le P/Invoke con free C e `ProgramBundle` rimuove interpolazioni managed,
`EndsWith` e stringhe di log. Originali già in `deprecated/commonlib/bundle/ProgramBundle.cs`
e `ProgramBundleNative.cs`. Verifica: `ProgramBundleCBackedTests` 8/8 (assert log esatti);
build standard verdi.

## commonlib/http/ — allocazione/lettura fetta HttpRange nel runtime C

`gmb_fs_read_slice_alloc` in `gmb_fsutil.c` cerca a `start`, legge fino a `count` e
alloca il buffer esatto (count<=0 → vuoto; -1 argomenti/seek; -2 file assente);
`gmb_fsabi_read_slice` in `gmb_fs_abi.c` richiama l'unica implementazione;
`FileSystemUtilsNative.ReadSliceAlloc`/`Free` e `HttpRange.ReadSlice` rimuovono
buffer/trim managed (`Array.Copy`) e copiano solo il risultato C. Originali già in
`deprecated/commonlib/http/HttpRange.cs` e `FileSystemUtilsNative.cs`. Verifica:
`HttpUtilsCBackedTests` 3/3 + `FileSystemUtilsCBackedTests` 8/8; build standard verdi.

## commonlib/io/ — conteggio byte ReadBytes/WriteBytes nel runtime C

`gmb_fs_read_bytes_count` calcola il minimo tra richiesta e disponibile (0 se non
leggibili) e `gmb_fs_write_bytes_count` applica default/limite alla lunghezza del buffer
in `gmb_fsutil.c`; `FileSystemUtilsNative.ReadBytesCount`/`WriteBytesCount` espongono le
P/Invoke e `FileReadWriteUtils.ReadBytes`/`WriteBytes` rimuovono `Math.Min` e la logica di
conteggio managed mantenendo solo stream/byte host. Originali già in
`deprecated/commonlib/io/FileReadWriteUtils.cs` e `FileSystemUtilsNative.cs`. Verifica:
`FileReadWriteCBackedTests` 8/8 (nuovo test conteggi); build standard verdi.

## commonlib/tui/ — stato residuo TuiClipperState nel runtime C

Esteso `gmb_clipmsg_t` in `gmb_screen_buffer.c` con bell/confirm/century/cursorVisible,
mouseX/Y e mouseShift/Ctrl[3] (default bell/cursore attivi) e API
`gmb_clipmsg_get/set_flag`, `get/set_int`, `get/set_mouse_mod`; `TuiPrimitivesNative`
espone le P/Invoke; `TuiClipperState` delega i campi al C (proprietà e
`Get/SetMouseShift/Ctrl`) e `TuiPrimitives.MouseAction.FromInkeyCode` legge i modificatori
dal C. Originali già in `deprecated/commonlib/tui/TuiClipperState.cs`, `TuiPrimitives.cs`,
`TuiPrimitivesNative.cs`. Verifica: `TuiPrimitivesCBackedTests` 24/24 (nuovo test stato
flag/mouse) + `ConsoleRendererCBackedTests` 4/4; build standard verdi.

## commonlib/tui/ — colori Fg/Bg e prompt TuiClipperState nel runtime C

`gmb_clipmsg_t` in `gmb_screen_buffer.c` ospita `fg`/`bg` (default bianco/nero) con
`gmb_clipmsg_get_color`/`set_color` in word impacchettata R/G/B/default; `gmb_clipmsg_prompt`
usa i colori memorizzati; `TuiPrimitivesNative` espone le P/Invoke e
`TuiClipperState.Fg`/`Bg` leggono/scrivono il C, mentre `TuiClipper.Prompt` non passa più i
colori managed. Originali già in `deprecated/commonlib/tui/TuiClipperState.cs`,
`TuiPrimitives.cs`, `TuiPrimitivesNative.cs`. Verifica: `TuiPrimitivesCBackedTests` 24/24
(default/round-trip colori e Default) + `ConsoleRendererCBackedTests` 4/4; build standard
verdi.

## commonlib/collections/ — messaggi errore delle collezioni nel runtime C

`gmb_colf_error_text` (kind 1..39, con interi/stringa parametrici) in
`gmb_collections_flat.c` centralizza i messaggi di errore di BPlusTree, BinaryHeap,
BinaryIndexedTree, Cache, CircularQueue, ConsistentHash, Graph, HyperLogLog, OrderedSet,
SparseSet, Timeline, Trie e NativeMap; `CollectionsNative.ErrorText` espone la P/Invoke con
free C e i wrapper rimuovono stringhe/interpolazioni managed mantenendo i tipi di eccezione
host. Originali già in `deprecated/commonlib/collections/` e `CollectionsNative.cs`.
Verifica: `CollectionsCBackedTests` 13/13 (assert messaggi); build standard verdi.

## commonlib/http/ — messaggi errore Archive/Http nel runtime C

`gmb_archive_error_text` in `gmb_archive.c` centralizza "Estrazione archivio fallita: ..."
(riuso in `gmb_archive_fetch` e `ArchiveFetcher.Extract`); `gmb_http_error_text` in
`gmb_http_parse.c` compone `"<outer> (<inner>)"` per `HttpClientHelper`;
`ArchiveNative.ErrorText`/`HttpProtocolNative.ErrorText` con free C e rimossi
stringhe/interpolazioni managed. Originali già in
`deprecated/commonlib/http/ArchiveFetcher.cs`, `ArchiveNative.cs`, `HttpClientHelper.cs`,
`HttpProtocolNative.cs`. Verifica: `ArchiveFetcherCBackedTests` 4/4 (nuovo errore
estrazione) + `HttpUtilsCBackedTests` 4/4 (nuovo test ErrorText) +
`HttpClientCBackedTests` 6/6; build standard verdi.

## commonlib/numerics/ — messaggi errore Numerics.Math nel runtime C

`gmb_anf_error_text`/`gmb_anf_mod_inverse_error_text` in `gmb_analysis_flat.c`
centralizzano in C i messaggi di SQR/ASIN/ACOS, decimali Trunc, liste/comparabili/clamp,
Factorial, Perm/Comb e inverso modulare (interi e BigInteger); `MathNative.ErrorText`/
`ModInverseErrorText` con free C e `Math.cs` rimuove stringhe/interpolazioni managed
mantenendo guardie e tipi di eccezione host. Originali già in
`deprecated/commonlib/numerics/Math.cs`, `MathNative.cs`. Verifica: `NumericsCBackedTests`
42/42 (assert messaggi); build standard verdi.

## commonlib/numerics/ — messaggi errore Analysis/Advanced/FFT nel runtime C

Esteso `gmb_anf_error_text` in `gmb_analysis_flat.c` (kind 13..23) con i messaggi di
dimensionalità/ACF/matrice/ANOVA/ADF/KMeans/FFT, più `gmb_anf_fft_invalid_text` per il
valore non valido con indice/re/im; `MathNative.FftInvalidText` espone la P/Invoke e
`Analysis.cs`/`Advanced.cs`/`FFT.cs` rimuovono stringhe/interpolazioni managed mantenendo
guardie e tipi di eccezione host. Originali già in `deprecated/commonlib/numerics/`.
Verifica: `NumericsCBackedTests` 42/42 (assert messaggi); build standard verdi.

## commonlib/numerics/ — messaggi errore Stats/HypothesisTests nel runtime C

Esteso `gmb_anf_error_text` in `gmb_analysis_flat.c` (kind 24..50) con i messaggi di Stats
descrittive/distribuzioni e HypothesisTests (campioni, CHI2, FISHER, SHAPIRO, lunghezze
appaiate); `Stats.cs`/`HypothesisTests.cs` rimuovono stringhe/interpolazioni managed
mantenendo guardie e tipi di eccezione host. Originali già in
`deprecated/commonlib/numerics/Stats.cs`, `HypothesisTests.cs`. Verifica:
`NumericsCBackedTests` 42/42 (assert messaggi); build standard verdi.

## commonlib/convert/ — booleani e delimitatori contenitore nel runtime C

`gmb_conv_bool_text` e `gmb_conv_delimiter` in `gmb_conv_abi.c` forniscono in C
`"True"/"False"` e `[ ] { } , :` (puntatori statici); `ConversionNative.BoolText`/`Delimiter`
espongono le P/Invoke e `ConversionUtils.CStr`/`AppendFormattedValue`/`Gfx` rimuovono le
stringhe managed di booleani e struttura dei contenitori, mantenendo la sola visita dei
grafi .NET. Originali già in `deprecated/commonlib/convert/ConversionUtils.cs` e
`ConversionNative.cs`. Verifica: `ConversionCBackedTests` 4/4 (nuovo caso dict); build
standard verdi.

## commonlib/numerics/ — messaggi errore Interpolation nel runtime C

`gmb_ipf_error_text`/`gmb_ipf_error_free` in `gmb_interp_flat.c` centralizzano in C i
messaggi di validazione (null, lunghezze, punti minimi, ordine/duplicati), tipo non
supportato e SPLEV; `InterpolationNative.ErrorText` espone la P/Invoke e
`Interpolation.cs`/`InterpolationNative.cs` rimuovono stringhe/interpolazioni managed
mantenendo guardie e tipi di eccezione host. Originali già in
`deprecated/commonlib/numerics/Interpolation.cs`, `InterpolationNative.cs`. Verifica:
`NumericsCBackedTests` 42/42 (assert messaggi); build standard verdi.

## commonlib/numerics/ — messaggi errore TimeSeries nel runtime C

`gmb_tsf_error_text`/`gmb_tsf_error_free` in `gmb_ts_flat.c` centralizzano in C i messaggi
di validazione TimeSeries/rolling, metodo non supportato (uppercase in C), errore kernel e
rifiuto input; `TimeSeriesNative.ErrorText` espone la P/Invoke e
`TimeSeries.cs`/`TimeSeriesNative.cs` rimuovono stringhe/interpolazioni/conversioni managed
mantenendo guardie e tipi di eccezione host. Originali già in
`deprecated/commonlib/numerics/TimeSeries.cs`, `TimeSeriesNative.cs`. Verifica:
`NumericsCBackedTests` 42/42 (assert messaggi); build standard verdi.

## commonlib/numerics/ — messaggi errore Matrix/SimdMatrix nel runtime C

`gmb_mxf_error_text`/`gmb_mxf_error_free` in `gmb_matrix_flat.c` (kind 1..38)
centralizzano in C i messaggi LINALG/SIMDMATRIX di kernel non disponibili,
decomposizioni, validazione forme, proprietà, serializzazione CSV/JSON e `FromFlat`;
`MatrixNativeKernels.ErrorText` espone la P/Invoke con free C e `LinAlg.cs`,
`MatrixFuncs.cs`, `MatrixScipyLinalg.cs`, `MatrixValue.cs` e `SimdMatrix*.cs`
rimuovono stringhe/interpolazioni managed mantenendo guardie e tipi di eccezione host.
Originali già in `deprecated/commonlib/numerics/`, più `SimdMatrix.Norms.cs` e
`SimdMatrix.RowsCols.cs` (da HEAD). Verifica: test mirati `NumericsCBackedTests` +
`SimdMatrixSerializationCBackedTests` + `MatrixValueDescriptorTests` +
`SimdMatrixUtilsCBackedTests` 54/54 (assert messaggi); build standard verdi.

## commonlib/ — messaggi errore ponte FileSystemUtilsNative nel runtime C

Esteso `gmb_fs_error_text` in `gmb_fsutil.c` con kind 27
(`Impossibile leggere il file: %s`) e riusati kind 21/22 per scrittura e file non trovato;
`FileSystemUtilsNative` in `ReadLines`/`ReadAllBytes`/`ReadAllText` e nelle scritture
(`WriteAllBytes`/`WriteEncodedText`/`WriteEncodedLines`/`WriteLines`) usa `ErrorText` e
rimuove stringhe/interpolazioni managed. Originale già in
`deprecated/commonlib/FileSystemUtilsNative.cs`. Verifica:
`FileReadWriteCBackedTests` + `FileSystemUtilsCBackedTests` + `LibsResolverCBackedTests`
29/29 (assert messaggi); dylib `libgmb_runtime_core` aggiornata; build standard verdi.

## commonlib/numerics/ — messaggi errore residui Analysis/Integrate/FFT/Signal/Simulation/Hypothesis nel runtime C

`gmb_anf_error_text` in `gmb_analysis_flat.c` esteso con kind 51..69 (Analysis,
Integrate/ODE, FFT, Simulation, coppia y/x); `gmb_stf_error_text` in `gmb_stats_flat.c`
(kind 1..5) e `gmb_flf_error_text` in `gmb_filter_flat.c` (kind 1..5, `what` parametrico)
con free C. `MathNative`/`HypothesisNative`/`SignalFiltersNative` espongono `ErrorText`;
`AnalysisNative.cs`, `IntegrateNative.cs`, `FftNative.cs`, `SimulationNative.cs`,
`Integrate.cs`, `HypothesisNative.cs`, `SignalFilters.cs`, `SignalFiltersNative.cs`
rimuovono stringhe/interpolazioni managed. Originali già in `deprecated/commonlib/numerics/`,
più `HypothesisNative.cs` e `SignalFiltersNative.cs` (da HEAD). Verifica: test mirati
Numerics/SciPy Integrate+FFT+Signal 64/64 verdi (assert messaggi); dylib
`gmb_analysis_flat`, `gmb_stats_flat`, `gmb_filter_flat` aggiornate; build standard verdi.

## commonlib/ — messaggi errore wrapper core (LineEditor/TUI/HTTP-BSP/Palette/Settings/ArrayUtils) nel runtime C

Helper con free C in `gmb_line_edit_abi.c`, `gmb_screen_buffer.c`, `gmb_http_parse.c`,
`gmb_color_palette.c`, `gmb_settings_abi.c`, `gmb_arrayutils_abi.c`;
`LineEditorNative`, `TuiPrimitivesNative`, `HttpProtocolNative`, `PaletteNative`,
`SettingsLoaderNative`, `ArrayUtilsNative` espongono `ErrorText`; `LineEditor.cs`,
`TuiClipperState.cs`, `BspSessionManager.cs`, `BspCompiler.cs`, `HttpOptions.cs`,
`RequestParser.cs`, `PaletteManager.cs` rimuovono stringhe/interpolazioni managed.
Originali già in `deprecated/`. Verifica: test mirati 54/54 (assert messaggi); dylib
`libgmb_runtime_core` e `libgmb_screen` aggiornate; build standard verdi.

## commonlib/libs/ — messaggi errore/log LibsResolver nel runtime C

`gmb_libs_message_text` in `gmb_libs_abi.c` (kind 1..30, argomenti stringa/interi, free
`gmb_libs_free`) centralizza in C tutti i messaggi di errore e le righe di log di
scarico/import/archivio; `LibsResolverNative.MessageText` espone P/Invoke e `LibsResolver.cs`
rimuove stringhe/interpolazioni managed (restano parsing JSON/host e
`LibsResolutionException`). Originali già in `deprecated/commonlib/libs/LibsResolver.cs` e
`LibsResolverNative.cs`. Verifica: `LibsResolverCBackedTests` 14/14 (nuovo test messaggi);
dylib `libgmb_runtime_core` aggiornata; build standard verdi.

## commonlib/ — messaggi errore wrapper gmb_gfx (EventDispatcher/ManagedWindow/PixelWindow) nel runtime C

Esteso `gmb_clipmsg_error_text` in `gmb_screen_buffer.c` con kind 2 (`ManagedWindow`),
3 (`PixelWindow`) e 4 (`EventDispatcher`); `TuiPrimitivesNative.ErrorText` li espone e
`TuiWindowManager.cs`, `GfxWindowManager.cs`, `EventDispatcher.cs` rimuovono le ultime
stringhe managed dei wrapper (helper in runtime_core/screen, senza rebuild gmb_gfx).
Originali già in `deprecated/`. Verifica: test mirati `TuiPrimitives`/`TuiWindowManager`/
`ConsoleRenderer` 46/46; dylib `libgmb_runtime_core` e `libgmb_screen` aggiornate; build
standard verdi.

## commonlib/ — policy nome 3D GmbBoot (`gmb_is_3d`) e stato KeyboardService nel runtime C

`gmb_is_3d` in `gmb_boot.c` (basename senza estensione, case-insensitive,
`gmb_3d`/`libgmb_3d`) dichiarato in `gmb_runtime.h`; `GmbBoot` carica il delegate dalla boot
lib e `Ensure3DRuntime` non duplica più `Is3D` (rimosso il metodo managed). In
`gmb_line_edit_abi.c` kind 2 `KeyboardService has been stopped.` e
`ConsoleKeyboardService` usa `LineEditorNative.ErrorText(2)`. Originali già in
`deprecated/commonlib/GmbBoot.cs` e `ConsoleKeyboardService.cs`. Verifica: test mirati 21/21;
dylib `libgmb_boot` e `libgmb_runtime_core` aggiornate; build standard verdi.

## commonlib/ — framework path e messaggi errore GmbBoot nel runtime C

`gmb_darwin_framework_path` in `gmb_boot.c` verifica nome/framework macOS con `stat` e
restituisce il path; `gmb_boot_error_text`/`gmb_boot_free` (kind 1..5) centralizzano i
messaggi di boot; `GmbBoot` carica i delegate e usa `CErrorText` per framework/module/bootstrap,
rimuovendo `File.Exists` e le interpolazioni managed relative. Restano in managed solo i
messaggi chicken-and-egg di boot non trovata/utilizzabile (prima del caricamento). Originale
già in `deprecated/commonlib/GmbBoot.cs`. Verifica: `LibsResolverCBackedTests` 15/15 (nuovo
test helper boot); dylib `libgmb_boot` aggiornata; build standard verdi.

## commonlib/bundle/ — policy righe di log ProgramBundle nel runtime C

In `gmb_settings_abi.c` nuove `gmb_settingsabi_bundle_path_logs` (nome file da path),
`gmb_settingsabi_bundle_manifest_logs` (solo brains-manifest),
`gmb_settingsabi_bundle_missing_config_logs` (log 11) e
`gmb_settingsabi_bundle_declared_missing_logs` (log 12 con kind/srcRoot), che producono
righe di log heap. `ProgramBundleNative` espone i wrapper; `ProgramBundle.cs` rimuove i
loop di decisione log (`AddCopiedLines`, foreach manifest/missing) e usa `LogLines` solo
come dispatch dell'Action host. Ripristinato in `GmbBoot.cs` il messaggio managed di
fallback bootstrap (chicken-and-egg quando boot non è caricabile). Originali già in
`deprecated/commonlib/bundle/` e `GmbBoot.cs`. Verifica: `ProgramBundleCBackedTests` +
`LibsResolverCBackedTests` 23/23; dylib `libgmb_runtime_core` aggiornata; build standard
verdi.

## commonlib/io/ — messaggio errore RECORD nel runtime C

`gmb_record_error_text`/`gmb_record_free_str` in `gmb_record.c` (kind 1
`"Bad record length"`); `RandomRecordNative.ErrorText` espone la P/Invoke e
`RandomRecordCodec.BadRecordLengthMessage` diventa proprietà che legge il messaggio C.
Rimossa anche la P/Invoke inutilizzata `ProgramBundleNative.IsManifest`. Originali già in
`deprecated/commonlib/io/RandomRecordCodec.cs`/`RandomRecordNative.cs` e
`deprecated/commonlib/bundle/ProgramBundleNative.cs`. Verifica: `RandomRecordCodecCBackedTests`
+ `ProgramBundleCBackedTests` 11/11; dylib `libgmb_runtime_core` aggiornata; build standard
verdi.

## commonlib/numerics/ — policy lunghezza minima PolyLs/RmtPrincipalAngle nel runtime C

Nuovi wrapper `gmb_anf_poly_ls_min` e `gmb_anf_rmt_principal_angle_min` in
`gmb_analysis_flat.c` che calcolano `n = min(nx, ny)` / `min(nu, nv)` e inoltrano ai kernel
C; `AnalysisNative` usa le nuove P/Invoke e rimuove gli ultimi `Math.Min` di policy
managed. Originale già in `deprecated/commonlib/numerics/AnalysisNative.cs`. Verifica:
`NumericsCBackedTests` + `NumericsPortedKernelsTests` 54/54 (nuovi casi mismatch); dylib
`libgmb_analysis_flat` aggiornata; build standard verdi.

## commonlib/numerics/ — policy lunghezza minima rolling TimeSeries nel runtime C

Nuovi wrapper `gmb_tsf_rolling_cov_min`, `gmb_tsf_rolling_corr_min` e
`gmb_tsf_rolling_regression_min` in `gmb_ts_flat.c` che calcolano `n = min(nx, ny)` e
inoltrano ai kernel C; `TimeSeriesNative` usa le nuove P/Invoke e rimuove gli ultimi
`Math.Min` di policy managed. Originale già in `deprecated/commonlib/numerics/TimeSeriesNative.cs`.
Verifica: `NumericsCBackedTests` 43/43 (nuovo caso coppie lunghezze diverse); dylib
`libgmb_ts_flat` aggiornata; build standard verdi.

## commonlib/ + numerics/ — guardia indice MinMaxIndex nel runtime C

`gmb_arr_error_text` in `gmb_arrayutils_abi.c` aggiunge kind 2
(`MinMaxIndex: indice non valido.`); `ArrayUtilsNative.MinMaxIndex` verifica l'indice
negativo del kernel e solleva `InvalidOperationException` con testo C;
`Numerics.MinInList`/`MaxInList` rimuovono `Math.Max(0, idx)` e usano direttamente
l'indice validato. Originali già in `deprecated/commonlib/ArrayUtilsNative.cs` e
`deprecated/commonlib/numerics/Math.cs`. Verifica: `ArrayUtilsCBackedTests` +
`NumericsCBackedTests` 45/45; dylib `libgmb_runtime_core` aggiornata; build standard
verdi.

## commonlib/numerics/ — intersezione CopyFromRect MatrixValue nel runtime C

Nuova `gmb_matrix_desc_intersection` in `gmb_matrix_flat.c` (min righe/colonne con clamp
>= 0); `MatrixValueNative.Intersection` espone la P/Invoke e `MatrixValue.CopyFromRect`
rimuove i due `Math.Min` managed usando le dimensioni C. Originali in
`deprecated/commonlib/numerics/MatrixValue.cs` e nuovo archivio `MatrixValueNative.cs` (da
HEAD). Verifica: `MatrixValueDescriptorTests` + `NumericsCBackedTests` 51/51 (nuovo caso
copia intersezione); dylib `libgmb_matrix_flat` aggiornata; build standard verdi.

## commonlib/screens+tui+collections/ — clamp coordinate/conteggi e capienza OrderedSet

`gmb_screen_palette_rgb_count` in `gmb_screen_config.c` calcola il clamp colori RGB
(`0..min(count, flat_len/3)`), `NativeScreenConfig.Rgb` lo usa e `NamedList` non applica più
`Math.Max`; `gmb_screen_clamp_cursor_pos` in `gmb_screen_buffer.c` clampa x/y >= 0 e
`ConsoleRenderer.PositionCursor` lo usa via P/Invoke; `OrderedSet.ToList` usa direttamente
il `Count` non negativo del kernel C. Originali già in
`deprecated/commonlib/screens/NativeScreenConfig.cs`, `tui/ConsoleRenderer.cs`,
`collections/OrderedSet.cs`. Verifica: `ScreenConfigCBackedTests` +
`ConsoleRendererCBackedTests` + `CollectionsCBackedTests` 18/18; dylib
`libgmb_runtime_core` e `libgmb_screen` aggiornate; build standard verdi.
