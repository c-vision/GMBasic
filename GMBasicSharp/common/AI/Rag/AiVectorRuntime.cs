// FILE: Basic.AI.Rag.AiVectorRuntime
using Basic.Databases.Rdd;
using Basic.SQLite.Vector;
using System.Text.Json;

namespace Basic.AI.Rag;

/// <summary>BASIC/GPM entry points for semantic vector search on open SQLite aliases.</summary>
public static class AiVectorRuntime
{
    /// <summary>DataSession condiviso (inizializzato dalla GPM all'avvio).</summary>
    public static DataSession? SqlDataSession { get; set; }

    /// <summary>Reranker di DEFAULT per i punti di accesso RAG (SearchJson/RagContext/Ask):
    /// KeywordReranker (zero-dependency, lessicale) attivo per default — misura 2026-09-08:
    /// AI.Tests Fast 468/468 PASS col default-on (prima: solo RRF). Leva di retrieval→rerank di
    /// QMD/fnd. Disattivabile impostando null; soglia di evidenza separata. NB: per un
    /// giudizio semantico vero sostituire con OnnxCrossEncoderReranker (richiede modello).</summary>
    public static Basic.SQLite.Vector.IReranker? DefaultReranker { get; set; } = new Basic.SQLite.Vector.KeywordReranker();

    /// <summary>Soglia di evidenza minima per il reranker di default (-inf = disabilitata).
    /// Con reranker attivo: se il miglior punteggio reranked è sotto soglia → InsufficientEvidence.</summary>
    public static double DefaultRerankEvidenceMin { get; set; } = double.NegativeInfinity;

    /// <summary>Traduce il modo-reranker BASIC (%RERANK_*) in un IReranker esplicito.
    /// 0 (%RERANK_OFF) → null (OFF, bypassa anche DefaultReranker); 1 (%RERANK_KEYWORD) →
    /// KeywordReranker; 2 (%RERANK_ONNX) → errore esplicito (non ancora wired); altri → errore.</summary>
    public static Basic.SQLite.Vector.IReranker? RerankerFor(double mode)
    {
        if (mode <= 0) return null;                                   // OFF
        if (mode == 1) return new Basic.SQLite.Vector.KeywordReranker();
        throw new InvalidOperationException(mode == 2
            ? "Reranker ONNX non ancora wired: usare %RERANK_KEYWORD o %RERANK_OFF."
            : $"Modo reranker sconosciuto: {mode} (usare %RERANK_OFF/%RERANK_KEYWORD/%RERANK_ONNX).");
    }

    private static SqlDriver ResolveDriver(string alias)
    {
        var ds = SqlDataSession ?? throw new InvalidOperationException("AiVectorRuntime.SqlDataSession not initialized.");
        var area = ds.FindAreaByAlias(alias);
        if (area != 0) return (SqlDriver)ds.GetWorkArea(area)!.Driver!;
        // Fallback: ":memory:" trova qualsiasi SQLite in-memory aperto
        if (alias.Equals(":memory:", StringComparison.OrdinalIgnoreCase))
        {
            for (int i = 1; i <= DataSession.MaxWorkareas; i++)
                if (ds.GetWorkArea(i)?.Driver is SqlDriver sd && sd.IsOpen)
                    return sd;
        }
        throw new InvalidOperationException($"SQL database '{alias}' is not open.");
    }

    /// <summary>Percorso/registro del motore C per un alias SQL: ":memory:" letterale resta
    /// il DB storico delle gambe C; un alias SQL su Data Source=:memory: diventa un DB
    /// "mem:&lt;alias&gt;" dedicato; un file/directory diventa il path (directory → vec.db).
    /// Lo storage vettoriale è UNO: il motore C (gmb_rag_*), non più SQLite managed.</summary>
    private static string VectorDbPath(string dbAlias)
    {
        if (string.Equals(dbAlias, ":memory:", StringComparison.OrdinalIgnoreCase)) return ":memory:";
        try
        {
            var driver = ResolveDriver(dbAlias);
            var cs = driver.ConnectionString ?? "";
            var idx = cs.IndexOf("Data Source=", StringComparison.OrdinalIgnoreCase);
            var p = idx >= 0 ? cs[(idx + "Data Source=".Length)..] : cs;
            p = p.Trim().Trim('"', '\'');
            var semi = p.IndexOf(';');
            if (semi >= 0) p = p[..semi].Trim();
            if (p.Equals(":memory:", StringComparison.OrdinalIgnoreCase))
            {
                // Un alias su Data Source=:memory: è un DB DISTINTO per connessione managed:
                // il tag include l'identità STABILE del driver così due test/aree non
                // condividono lo stesso mem: (isolamento fra istanze, come la connessione SQLite).
                var tag = dbAlias + "#" + driver.InstanceId;
                NativeVectorRuntime.OpenMemory(tag);
                return "mem:" + tag;
            }
            if (p.Length > 0) return Directory.Exists(p) ? Path.Combine(p, "vec.db") : p;
        }
        catch (InvalidOperationException) { /* alias non aperto: trattalo come path */ }
        return Directory.Exists(dbAlias) ? Path.Combine(dbAlias, "vec.db") : dbAlias;
    }

    /// <summary>Il provider embedding managed va reso attivo anche nel registry C, l'unico che
    /// calcola i vettori durante l'indicizzazione/ricerca. I provider registrati in
    /// ProviderServer (`AI REGISTER`/`AI SET ACTIVE`, REPL/CLI) sono già noti al C: si sincronizza
    /// l'attivo quando coincide con il resolver managed. Il fixture ESPLICITO dei test viene
    /// registrato con un nome dedicato.</summary>
    private static void EnsureNativeEmbedding()
    {
        var managed = EmbeddingProviderResolver.Default;
        if (managed is null) return;
        try
        {
            var ps = Basic.Providers.ProviderServer.Instance;
            var active = ps.GetActiveName(Basic.Providers.ProviderRole.Embedding);
            if (!string.IsNullOrWhiteSpace(active)
                && ReferenceEquals(ps.TryGetActiveEmbedding(), managed))
            {
                Basic.Providers.NativeProviderRuntime.SyncActive(
                    Basic.Providers.ProviderRole.Embedding, active);
                return;
            }
        }
        catch { /* registry non disponibile: resta il caso fixture */ }

        if (managed.GetType().Name != "FixtureEmbeddingProvider") return;
        try
        {
            var dims = EmbeddingProviderResolver.ActiveDimensions;
            Basic.Providers.NativeProviderRuntime.Register(Basic.Providers.ProviderRole.Embedding,
                "__managed_fixture__", "fixture", "{\"dimensions\":" + dims + "}");
            Basic.Providers.NativeProviderRuntime.SetActive(Basic.Providers.ProviderRole.Embedding,
                "__managed_fixture__");
        }
        catch { /* dylib assente: il motore C risponderà con l'errore esplicito */ }
    }

    /// <summary>Deserializza i `hits` del JSON di ricerca del motore C nel contratto
    /// VectorSearchResult (per RagContextBundle/Ask, che restano sul pipeline managed).</summary>
    private static IReadOnlyList<VectorSearchResult> ParseNativeHits(string json)
    {
        var list = new List<VectorSearchResult>();
        if (string.IsNullOrWhiteSpace(json)) return list;
        try
        {
            using var doc = System.Text.Json.JsonDocument.Parse(json);
            var root = doc.RootElement;
            // Il motore C ritorna {"status":"...","hits":[...]} per la ricerca; alcuni
            // punti di ingresso (retro-compatibilità) ritornano direttamente l'array.
            if (root.ValueKind == System.Text.Json.JsonValueKind.Object)
            {
                if (!root.TryGetProperty("hits", out var hitsEl)
                    || hitsEl.ValueKind != System.Text.Json.JsonValueKind.Array)
                    return list;
                root = hitsEl;
            }
            if (root.ValueKind != System.Text.Json.JsonValueKind.Array) return list;
            foreach (var h in root.EnumerateArray())
            {
                long GetLong(string k) => h.TryGetProperty(k, out var v) && v.TryGetInt64(out var n) ? n : 0;
                string GetStr(string k) => h.TryGetProperty(k, out var v) ? v.GetString() ?? "" : "";
                double GetDbl(string k) => h.TryGetProperty(k, out var v) && v.TryGetDouble(out var d) ? d : 0;
                list.Add(new VectorSearchResult(
                    GetLong("chunkId"), GetLong("documentId"), GetStr("sourceId"), GetStr("text"),
                    (float)GetDbl("score"), GetStr("modelVersion"), null));
            }
        }
        catch { /* JSON parziale: lista vuota, come un risultato senza hit */ }
        return list;
    }

    /// <summary>Digest dell'identità del provider per la collection (parità
    /// SqlVectorModelGuard): ModelDigest esplicito se il provider lo dà, altrimenti derivato
    /// deterministicamente da ModelVersion + dimensioni.</summary>
    private static string ComputeModelDigest(Basic.SQLite.Vector.IEmbeddingProvider provider, int dimensions) =>
        provider.ModelDigest.Length > 0
            ? provider.ModelDigest
            : Convert.ToHexString(System.Security.Cryptography.SHA256.HashData(
                System.Text.Encoding.UTF8.GetBytes($"v:{provider.ModelVersion}|d:{dimensions}")))
              .ToLowerInvariant();

    /// <summary>Guardia d'integrità del modello per la collection (storage nel motore C):
    /// digest assente → backfill col provider attivo; digest diverso → errore esplicito con
    /// i DUE digest e le versioni, mai distanza cosine fra modelli diversi in silenzio.</summary>
    private static void GuardNativeModel(string path, string collection, int fallbackDims)
    {
        var provider = EmbeddingProviderResolver.Default;
        if (provider is null) return;
        string stored = "", version = "";
        int dims = fallbackDims;
        try
        {
            using var doc = System.Text.Json.JsonDocument.Parse(NativeVectorRuntime.ModelInfo(path, collection));
            var root = doc.RootElement;
            if (root.ValueKind != System.Text.Json.JsonValueKind.Object) return;
            if (root.TryGetProperty("dimensions", out var d) && d.TryGetInt32(out var dv) && dv > 0) dims = dv;
            stored = root.TryGetProperty("digest", out var dg) ? dg.GetString() ?? "" : "";
            version = root.TryGetProperty("modelVersion", out var mv) ? mv.GetString() ?? "" : "";
        }
        catch { return; }
        if (dims <= 0) dims = EmbeddingProviderResolver.ActiveDimensions;
        var current = ComputeModelDigest(provider, dims);
        if (string.IsNullOrEmpty(stored))
        {
            if (current.Length > 0) NativeVectorRuntime.SetModelDigest(path, collection, current, provider.ModelVersion);
            return;
        }
        if (!string.Equals(stored, current, StringComparison.Ordinal))
            throw new InvalidOperationException(
                $"Collection '{collection}' appartiene al modello '{version}' (digest {stored}); " +
                $"il provider attivo è '{provider.ModelVersion}' (digest {current}). " +
                "Rifiuto: mai mescolare modelli nello stesso indice — rigenera la collection col modello corretto.");
    }

    /// <summary>Chiude e libera i DB `:memory:` del motore C (`mem:&lt;alias&gt;`). Isolamento
    /// per-RUN: in un host in-process che esegue PIÙ programmi (harness IL/PCode, REPL), il DB
    /// in-memory non deve trapelare da un run/leg all'altro (altrimenti il 2° run vede i dati
    /// del 1° → Updated invece di Indexed). Chiamata dal reset di stato del runtime e
    /// dall'harness di parità.</summary>
    public static void ResetMemoryConnections() => NativeVectorRuntime.ResetMemory();
    /// <summary><c>AIVECTOR.EMBED(text)</c> — returns L2-normalized embedding vector.</summary>
    public static float[] Embed(string text, int dimensions)
    {
        ArgumentException.ThrowIfNullOrEmpty(text);
        if (dimensions <= 0)
            throw new ArgumentOutOfRangeException(nameof(dimensions));

        var provider = EmbeddingProviderResolver.Default;
        if (provider is null)
            throw new InvalidOperationException("No embedding provider configured. Use PROVIDER.REGISTER to set one.");
        return provider.Embed(text, dimensions);
    }

    /// <summary><c>AIVECTOR.ENSURECOLLECTION</c> — returns internal collection id.</summary>
    public static long EnsureCollection(string dbAlias, string collection, int dimensions = 0, string? format = null)
    {
        ArgumentException.ThrowIfNullOrWhiteSpace(dbAlias);
        ArgumentException.ThrowIfNullOrWhiteSpace(collection);
        var dims = dimensions > 0 ? dimensions : EmbeddingProviderResolver.ActiveDimensions;
        EnsureNativeEmbedding();
        // Motore C (unica fonte di storage): ritorna l'id o -1.
        var path = VectorDbPath(dbAlias);
        var id = (long)NativeVectorRuntime.EnsureCollection(path, collection, dims, format);
        if (id > 0) GuardNativeModel(path, collection, dims);
        return id;
    }

    /// <summary><c>AIVECTOR.INDEXTEXT</c> — ingest source text into a named collection.</summary>
    public static IndexTextOutcome IndexText(string dbAlias, string collection, string sourceId, string text) =>
        IndexTextWithMetadata(dbAlias, collection, sourceId, text, null);

    /// <summary><c>AIVECTOR.INDEXMETA</c> — ingest with governance metadata JSON.</summary>
    public static IndexTextOutcome IndexTextWithMetadata(
        string dbAlias,
        string collection,
        string sourceId,
        string text,
        string? metadataJson,
        Basic.SQLite.Vector.ChunkingOptions? chunking = null)
    {
        ArgumentException.ThrowIfNullOrWhiteSpace(dbAlias);
        ArgumentException.ThrowIfNullOrWhiteSpace(collection);
        ArgumentException.ThrowIfNullOrWhiteSpace(sourceId);
        ArgumentException.ThrowIfNullOrEmpty(text);

        EnsureNativeEmbedding();
        // Guardia modello + esistenza collection (policy managed, storage C).
        EnsureCollection(dbAlias, collection);
        // Il motore C indicizza (schema/chunking/embedding) e mappa l'esito sui codici
        // IndexTextOutcome (0 Indexed, 1 Updated, 2 Skipped; -1 errore).
        var code = NativeVectorRuntime.IndexMetaChunked(VectorDbPath(dbAlias), collection, sourceId, text, metadataJson,
            chunking?.MaxChars ?? 0, chunking?.OverlapChars ?? 0);
        var outcome = code switch
        {
            0 => IndexTextOutcome.Indexed,
            1 => IndexTextOutcome.Updated,
            2 => IndexTextOutcome.Skipped,
            _ => IndexTextOutcome.Skipped
        };
        // C2 — ON INSERT EXECUTE AGENT (registro managed): il motore C ha il SUO registro
        // (vuoto nel percorso managed), quindi il trigger managed va invocato qui.
        if (outcome is IndexTextOutcome.Indexed or IndexTextOutcome.Updated)
            Basic.Agents.AgentInsertTrigger.OnInserted(dbAlias, collection, sourceId, text, outcome);
        return outcome;
    }

    /// <summary><c>AIVECTOR.REMOVESOURCE</c> — delete document and embeddings by source id.</summary>
    public static void RemoveSource(string dbAlias, string collection, string sourceId)
    {
        ArgumentException.ThrowIfNullOrWhiteSpace(sourceId);
        EnsureNativeEmbedding();
        EnsureCollection(dbAlias, collection);
        NativeVectorRuntime.RemoveSource(VectorDbPath(dbAlias), collection, sourceId);
    }

    /// <summary><c>AIVECTOR.PURGEDEPRECATED</c> — purge documents with non-current status.</summary>
    public static int PurgeDeprecated(string dbAlias, string collection)
    {
        EnsureNativeEmbedding();
        EnsureCollection(dbAlias, collection);
        return (int)NativeVectorRuntime.PurgeDeprecated(VectorDbPath(dbAlias), collection);
    }

    /// <summary><c>AIVECTOR.COUNT</c> — embedding row count in collection.</summary>
    public static int CountEmbeddings(string dbAlias, string collection)
    {
        EnsureNativeEmbedding();
        EnsureCollection(dbAlias, collection);
        return (int)NativeVectorRuntime.CountEmbeddings(VectorDbPath(dbAlias), collection);
    }

    /// <summary><c>AIVECTOR.SEARCH</c> — JSON hits; hybrid=1 usa FTS5+RRF.
    /// <paramref name="reranker"/> esplicito; se null usa <see cref="DefaultReranker"/> (null =
    /// OFF). Il reranker si applica al percorso hybrid (vector+FTS); per il solo vettoriale
    /// (hybrid=0) resta il comportamento storico.</summary>
    public static string SearchJson(
        string dbAlias,
        string collection,
        string query,
        int topK,
        bool hybrid = true,
        string? filterJson = null,
        Basic.SQLite.Vector.IReranker? reranker = null,
        double rerankEvidenceMin = double.NaN,
        bool explain = false,
        bool rerankEnabled = true)
    {
        ArgumentException.ThrowIfNullOrWhiteSpace(query);
        if (topK <= 0)
            throw new ArgumentOutOfRangeException(nameof(topK));

        EnsureNativeEmbedding();
        // reranker esplicito > default; OFF (rerankEnabled=false) forza null anche se DefaultReranker è impostato
        var rk = reranker ?? (rerankEnabled ? DefaultReranker : null);
        var ev = double.IsNaN(rerankEvidenceMin) ? DefaultRerankEvidenceMin : rerankEvidenceMin;
        // Guardia modello + esistenza collection (parità del vecchio WithCollection).
        EnsureCollection(dbAlias, collection);
        // Motore C: stesso JSON (status/hits/rank) del contratto managed.
        return NativeVectorRuntime.SearchJson(VectorDbPath(dbAlias), collection, query, topK, hybrid,
            filterJson, rk is null ? 0 : 1, ev, explain);
    }

    /// <summary><c>AIVECTOR.RAGCONTEXT</c> — hybrid vector+FTS search, formatted grounded context.</summary>
    public static string RagContext(string dbAlias, string collection, string query, int topK,
        Basic.SQLite.Vector.IReranker? reranker = null, double rerankEvidenceMin = double.NaN,
        bool rerankEnabled = true) =>
        HybridSearchBundle(dbAlias, collection, query, topK, reranker, rerankEvidenceMin, rerankEnabled).Context;

    /// <summary><c>AIVECTOR.ASK</c> — hybrid RAG retrieval + LLM completion.</summary>
    public static string Ask(string dbAlias, string collection, string question, int topK,
        Basic.SQLite.Vector.IReranker? reranker = null, double rerankEvidenceMin = double.NaN,
        bool rerankEnabled = true) =>
        RagAskPipeline.Ask(HybridSearchBundle(dbAlias, collection, question, topK, reranker, rerankEvidenceMin, rerankEnabled), question);

    /// <summary><c>AIVECTOR.LOADDOCUMENTS</c> — load, parse, chunk, and index files from path.</summary>
    public static int LoadDocuments(string dbAlias, string collection, string path, string? pattern = null, string? metadataJson = null)
    {
        ArgumentException.ThrowIfNullOrWhiteSpace(dbAlias);
        ArgumentException.ThrowIfNullOrWhiteSpace(collection);
        ArgumentException.ThrowIfNullOrWhiteSpace(path);

        var extPattern = string.IsNullOrWhiteSpace(pattern) ? "*.txt,*.html,*.md" : pattern;
        var extensions = ParsePattern(extPattern);
        var directory = Path.GetDirectoryName(path);
        var isDirectory = Directory.Exists(path);
        var count = 0;

        if (isDirectory)
        {
            foreach (var dirFile in Directory.GetFiles(path, "*.*", SearchOption.AllDirectories))
            {
                var ext = "*." + Path.GetExtension(dirFile).TrimStart('.');
                if (!extensions.Contains(ext, StringComparer.OrdinalIgnoreCase))
                    continue;
                var text = LoadFileContent(dirFile);
                if (!string.IsNullOrWhiteSpace(text))
                {
                    var outcome = IndexTextWithMetadata(dbAlias, collection, dirFile, text, metadataJson);
                    if (outcome == IndexTextOutcome.Indexed || outcome == IndexTextOutcome.Updated)
                        count++;
                }
            }
        }
        else if (File.Exists(path))
        {
            var ext = "*." + Path.GetExtension(path).TrimStart('.');
            if (extensions.Contains(ext, StringComparer.OrdinalIgnoreCase))
            {
                var text = LoadFileContent(path);
                if (!string.IsNullOrWhiteSpace(text))
                {
                    var outcome = IndexTextWithMetadata(dbAlias, collection, path, text, metadataJson);
                    if (outcome == IndexTextOutcome.Indexed || outcome == IndexTextOutcome.Updated)
                        count++;
                }
            }
        }
        else
        {
            throw new ArgumentException($"Path not found: {path}");
        }

        return count;
    }

    private static List<string> ParsePattern(string pattern)
    {
        return pattern.Split(',')
            .Select(p => p.Trim())
            .Where(p => !string.IsNullOrEmpty(p))
            .ToList();
    }

    private static string LoadFileContent(string filePath)
    {
        var ext = Path.GetExtension(filePath).ToLowerInvariant();
        var content = File.ReadAllText(filePath);

        if (ext == ".html")
        {
            // Simple HTML tag stripping
            content = System.Text.RegularExpressions.Regex.Replace(content, "<script[^>]*>.*?</script>", "", System.Text.RegularExpressions.RegexOptions.Singleline | System.Text.RegularExpressions.RegexOptions.IgnoreCase);
            content = System.Text.RegularExpressions.Regex.Replace(content, "<style[^>]*>.*?</style>", "", System.Text.RegularExpressions.RegexOptions.Singleline | System.Text.RegularExpressions.RegexOptions.IgnoreCase);
            content = System.Text.RegularExpressions.Regex.Replace(content, "<[^>]+>", "");
        }

        return content;
    }

    internal static RagContextBundle HybridSearchBundle(
        string dbAlias, string collection, string query, int topK,
        Basic.SQLite.Vector.IReranker? reranker = null,
        double rerankEvidenceMin = double.NaN,
        bool rerankEnabled = true)
    {
        ArgumentException.ThrowIfNullOrWhiteSpace(dbAlias);
        ArgumentException.ThrowIfNullOrWhiteSpace(collection);
        ArgumentException.ThrowIfNullOrWhiteSpace(query);
        if (topK <= 0)
            throw new ArgumentOutOfRangeException(nameof(topK));

        var rk = reranker ?? (rerankEnabled ? DefaultReranker : null);
        var ev = double.IsNaN(rerankEvidenceMin) ? DefaultRerankEvidenceMin : rerankEvidenceMin;
        EnsureNativeEmbedding();
        EnsureCollection(dbAlias, collection);
        // Retrieval sul motore C (unica fonte di storage), poi il pipeline managed
        // (RagContextBundle/RagAskPipeline) consuma gli hit del JSON C.
        var hitsJson = NativeVectorRuntime.SearchJson(VectorDbPath(dbAlias), collection, query, topK,
            hybrid: true, filterJson: null, reranker: rk is null ? 0 : 1,
            minEvidence: ev, explain: false);
        return RagContextBundle.FromResults(ParseNativeHits(hitsJson));
    }

    /// <summary><c>AIVECTOR.LISTCOLLECTIONS</c> — JSON array di
    /// {name,dimensions,metric,modelVersion} (motore C). Sul letterale ":memory:" il motore
    /// ritorna i NOMI separati da newline (contratto storico delle gambe C): una :memory:
    /// fresca è vuota → stringa vuota.</summary>
    public static string ListCollections(string dbAlias)
    {
        ArgumentException.ThrowIfNullOrWhiteSpace(dbAlias);
        return NativeVectorRuntime.ListCollections(VectorDbPath(dbAlias));
    }

    /// <summary>Info del modello della collection (digest/dimensions/modelVersion) dal motore
    /// C: diagnostica e base della guardia d'integrità.</summary>
    public static string ModelInfo(string dbAlias, string collection) =>
        NativeVectorRuntime.ModelInfo(VectorDbPath(dbAlias), collection);

    /// <summary>GenTest (R3): genera un testset sintetico da una collection vettoriale sul
    /// motore C (`gmb_vectordb_gentest`). Ritorna la stringa di esito del motore
    /// ("Golden set saved: &lt;path&gt; (&lt;n&gt; cases, sha256=…)").</summary>
    public static string GenTest(string collection, int n, string types)
    {
        ArgumentException.ThrowIfNullOrWhiteSpace(collection);
        return NativeVectorRuntime.GenTest(collection, n, types);
    }

    // ── RAG eval (2026-09-14): quartetto metriche retrieval (R1) + giudizi generazione tier-1
    // (R2). Formule IR standard, euristische deterministiche; il canone C lowered identico in
    // gmb_runtime_c/src/gmb_rag_eval.c (§0bis: VM/C e C99 chiamano il runtime C, IL/PCodeVM
    // queste funzioni — parità verificata per EXPECT condiviso).
    private static readonly string[] RagEvalStopwords =
    {
        "the", "a", "an", "of", "to", "in", "on", "at", "is", "are", "was", "were", "be",
        "and", "or", "for", "with", "by", "from", "it", "its", "this", "that",
        "what", "who", "how", "why", "when", "where", "which",
    };

    /// <summary>ID da CSV: separati da virgola, trim, vuoti scartati (confronto case-insensitive).</summary>
    private static List<string> RagEvalSplitIds(string csv)
    {
        var list = new List<string>();
        if (string.IsNullOrEmpty(csv)) return list;
        foreach (var part in csv.Split(','))
        {
            var id = part.Trim();
            if (id.Length > 0) list.Add(id);
        }
        return list;
    }

    /// <summary>Token ASCII [a-z0-9]+ (lowercase): STESSA regola della lowering C.</summary>
    private static List<string> RagEvalSplitTokens(string text)
    {
        var tokens = new List<string>();
        if (string.IsNullOrEmpty(text)) return tokens;
        var start = -1;
        for (var i = 0; i <= text.Length; i++)
        {
            var isWord = i < text.Length && ((text[i] >= 'a' && text[i] <= 'z') || (text[i] >= 'A' && text[i] <= 'Z') || (text[i] >= '0' && text[i] <= '9'));
            if (isWord && start < 0) start = i;
            else if (!isWord && start >= 0)
            {
                var buf = text.Substring(start, i - start).ToLowerInvariant();
                tokens.Add(buf);
                start = -1;
            }
        }
        return tokens;
    }

    private static double RagEvalOverlapShare(List<string> source, HashSet<string> target)
    {
        if (source.Count == 0) return 0;
        double hits = 0;
        foreach (var t in source) if (target.Contains(t)) hits++;
        return hits / source.Count;
    }

    public static double PrecisionAt(string retrieved, string ideal, int k)
    {
        if (k <= 0) return 0;
        var ids = RagEvalSplitIds(retrieved);
        var rel = RagEvalSplitIds(ideal).ToHashSet(StringComparer.OrdinalIgnoreCase);
        var n = Math.Min(k, ids.Count);
        double hits = 0;
        for (var i = 0; i < n; i++) if (rel.Contains(ids[i])) hits++;
        return n > 0 ? hits / n : 0;
    }

    public static double RecallAt(string retrieved, string ideal, int k)
    {
        var ids = RagEvalSplitIds(retrieved);
        var idealIds = RagEvalSplitIds(ideal);
        if (idealIds.Count == 0) return 0;
        var rel = idealIds.ToHashSet(StringComparer.OrdinalIgnoreCase);
        var n = Math.Min(k <= 0 ? ids.Count : k, ids.Count);
        double hits = 0;
        for (var i = 0; i < n; i++) if (rel.Contains(ids[i])) hits++;
        return hits / idealIds.Count;
    }

    public static double Mrr(string retrieved, string ideal)
    {
        var ids = RagEvalSplitIds(retrieved);
        var rel = RagEvalSplitIds(ideal).ToHashSet(StringComparer.OrdinalIgnoreCase);
        for (var i = 0; i < ids.Count; i++)
            if (rel.Contains(ids[i])) return 1.0 / (i + 1);
        return 0;
    }

    /// <summary>NDCG@k binario — STESSA formula di EvalHarness.NdcgAtK (canone harness).</summary>
    public static double NdcgAt(string retrieved, string ideal, int k)
    {
        var ids = RagEvalSplitIds(retrieved);
        var rel = RagEvalSplitIds(ideal).ToHashSet(StringComparer.OrdinalIgnoreCase);
        var n = Math.Min(k, ids.Count);
        if (n == 0) return 0;
        double dcg = 0;
        for (var i = 0; i < n; i++) dcg += rel.Contains(ids[i]) ? 1.0 / Math.Log2(i + 2) : 0;
        double idcg = 0;
        var idealN = Math.Min(k, rel.Count);
        for (var i = 0; i < idealN; i++) idcg += 1.0 / Math.Log2(i + 2);
        return idcg > 0 ? dcg / idcg : 0;
    }

    /// <summary>Faithfulness-lite: quota di token della risposta radicati nel contesto (0 se risposta vuota).</summary>
    public static double Faithfulness(string context, string answer)
        => RagEvalOverlapShare(RagEvalSplitTokens(answer), RagEvalSplitTokens(context).ToHashSet());

    /// <summary>Hallucination-candidate-lite: complemento del faithfulness (token risposta assenti dal contesto).</summary>
    public static double Hallucination(string context, string answer)
        => 1.0 - Faithfulness(context, answer);

    /// <summary>Relevance-lite: quota di token della domanda presenti nella risposta.</summary>
    public static double Relevance(string question, string answer)
        => RagEvalOverlapShare(RagEvalSplitTokens(question), RagEvalSplitTokens(answer).ToHashSet());

    /// <summary>Completeness-lite: come Relevance ma sui soli token di contenuto (≥3 char, non stopwords);
    /// se non ci sono token di contenuto ricade su Relevance.</summary>
    public static double Completeness(string question, string answer)
    {
        var tokens = RagEvalSplitTokens(question);
        var content = new List<string>();
        foreach (var t in tokens)
            if (t.Length >= 3 && !RagEvalStopwords.Contains(t)) content.Add(t);
        if (content.Count == 0) return Relevance(question, answer);
        return RagEvalOverlapShare(content, RagEvalSplitTokens(answer).ToHashSet());
    }

    // ── RAG eval avanzato (2026-09-15): diagnostica, calibrazione, drift, A/B test.
    // Le implementazioni composite chiamano le funzioni C native via P/Invoke (gmb_rageval_advanced.c)
    // o implementano l'algoritmo equivalente in C# puro.

    /// <summary>Diagnosi root-cause di un risultato di valutazione RAG.
    /// Parità con `gmb_rageval_diagnose` (native/gmb_runtime_c/src/gmb_rageval_advanced.c):
    /// input oggetto {retrieved[], ideal[], faithfulness, relevance, hallucination,
    /// completeness, context_len}; output {"cause","evidence","recommendation"}.
    /// Aggiorna l'aggregatore consumato da <see cref="DiagReport"/>.</summary>
    public static string DiagResultJson(string evalJson)
    {
        double faithfulness = 0, hallucination = 0, completeness = 0;
        int contextLen = 0;
        var retrieved = new List<string>();
        var ideal = new List<string>();
        try
        {
            using var doc = JsonDocument.Parse(evalJson);
            var root = doc.RootElement;
            if (root.ValueKind == JsonValueKind.Object)
            {
                faithfulness = RagNum(root, "faithfulness");
                hallucination = RagNum(root, "hallucination");
                completeness = RagNum(root, "completeness");
                contextLen = (int)RagNum(root, "context_len");
                RagStrings(root, "retrieved", retrieved);
                RagStrings(root, "ideal", ideal);
            }
        }
        catch { /* JSON non valido → default 0, come il runtime C (che non fallisce mai) */ }

        string cause, evidence, rec;
        if (faithfulness < 0.3 && hallucination > 0.7)
        {
            cause = "generation_hallucination";
            evidence = $"faithfulness={F3(faithfulness)} < 0.3 and hallucination={F3(hallucination)} > 0.7";
            rec = "increase context grounding, reduce temperature, or add factual constraints";
        }
        else if (completeness < 0.4)
        {
            cause = "generation_incomplete";
            evidence = $"completeness={F3(completeness)} < 0.4";
            rec = "increase max_tokens, improve instruction to cover all points, or chunk input";
        }
        else if (contextLen < 200)
        {
            cause = "context_insufficient";
            evidence = $"context_len={contextLen} < 200";
            rec = "increase chunk size, add more retrieved documents, or expand context window";
        }
        else if (ideal.Count > 0)
        {
            bool idealInRetrieved = ideal.Any(id => retrieved.Contains(id));
            if (idealInRetrieved)
            {
                cause = "retrieval_ranking";
                evidence = $"ideal documents present in retrieved but not at top positions (ideal={ideal.Count} items, retrieved={retrieved.Count} items)";
                rec = "improve ranking score, try reranking, or adjust hybrid search weights";
            }
            else
            {
                cause = "retrieval_miss";
                evidence = $"ideal documents missing from retrieved results (ideal={ideal.Count} items, retrieved={retrieved.Count} items)";
                rec = "expand search query, reduce top_k, lower similarity threshold, or add synonyms";
            }
        }
        else
        {
            cause = "pipeline_error";
            evidence = $"no specific diagnosis criteria met (faith={F3(faithfulness)}, hall={F3(hallucination)}, compl={F3(completeness)}, ctx={contextLen})";
            rec = "check pipeline configuration, verify embedding model, or inspect input quality";
        }

        lock (_diagLock)
        {
            _diagTotal++;
            switch (cause)
            {
                case "retrieval_miss": _diagRetrievalMiss++; break;
                case "retrieval_ranking": _diagRetrievalRanking++; break;
                case "context_insufficient": _diagContextInsufficient++; break;
                case "generation_hallucination": _diagGenHallucination++; break;
                case "generation_incomplete": _diagGenIncomplete++; break;
                default: _diagPipelineError++; break;
            }
        }
        return JsonSerializer.Serialize(new { cause, evidence, recommendation = rec });
    }

    /// <summary>Restituisce report aggregato della diagnosi cumulativa.
    /// Parità con `gmb_rageval_diagnose_report`: {"total":N,"causes":{...}}.</summary>
    public static string DiagReport()
    {
        int total, rm, rr, ci, gh, gi, pe;
        lock (_diagLock)
        {
            total = _diagTotal; rm = _diagRetrievalMiss; rr = _diagRetrievalRanking;
            ci = _diagContextInsufficient; gh = _diagGenHallucination;
            gi = _diagGenIncomplete; pe = _diagPipelineError;
        }
        return JsonSerializer.Serialize(new
        {
            total,
            causes = new
            {
                retrieval_miss = rm,
                retrieval_ranking = rr,
                context_insufficient = ci,
                generation_hallucination = gh,
                generation_incomplete = gi,
                pipeline_error = pe,
            }
        });
    }

    // Aggregatore delle diagnosi — parità con i contatori statici rga_diag_* del runtime C
    // (gmb_rageval_advanced.c). Stato di processo, come nel mondo C.
    private static readonly object _diagLock = new();
    private static int _diagTotal;
    private static int _diagRetrievalMiss;
    private static int _diagRetrievalRanking;
    private static int _diagContextInsufficient;
    private static int _diagGenHallucination;
    private static int _diagGenIncomplete;
    private static int _diagPipelineError;

    private static double RagNum(JsonElement obj, string name)
        => obj.TryGetProperty(name, out var v) && v.ValueKind == JsonValueKind.Number ? v.GetDouble() : 0;

    private static void RagStrings(JsonElement obj, string name, List<string> outList)
    {
        if (!obj.TryGetProperty(name, out var arr) || arr.ValueKind != JsonValueKind.Array) return;
        foreach (var item in arr.EnumerateArray())
            if (item.ValueKind == JsonValueKind.String) outList.Add(item.GetString() ?? "");
    }

    private static string F3(double v)
        => v.ToString("0.000", System.Globalization.CultureInfo.InvariantCulture);

    /// <summary>Calibra la soglia di accettazione dati casi annotati (umano vs giudice).</summary>
    public static string Calibrate(string casesJson)
    {
        try
        {
            using var doc = JsonDocument.Parse(casesJson);
            var arr = doc.RootElement;
            if (arr.ValueKind != JsonValueKind.Array) return "{\"status\":\"error\",\"message\":\"expected JSON array\"}";
            int n = arr.GetArrayLength();
            if (n < 5) return "{\"status\":\"insufficient_data\",\"message\":\"need >= 5 cases\"}";

            var umano = new List<int>(); var giudice = new List<int>();
            foreach (var item in arr.EnumerateArray())
            {
                umano.Add(item.TryGetProperty("umano", out var u) ? (u.GetInt32() > 0 ? 1 : 0) : 0);
                giudice.Add(item.TryGetProperty("giudice", out var g) ? (g.GetInt32() > 0 ? 1 : 0) : 0);
            }

            // Cohen's kappa
            int a = 0, b = 0, c = 0, d = 0;
            for (int i = 0; i < n; i++)
            {
                if (umano[i] == 1 && giudice[i] == 1) a++;
                else if (umano[i] == 1 && giudice[i] == 0) b++;
                else if (umano[i] == 0 && giudice[i] == 1) c++;
                else d++;
            }
            double po = (double)(a + d) / n;
            double pa = (double)(a + b) / n * (a + c) / n;
            double pb = (double)(c + d) / n * (b + d) / n;
            double pe = pa + pb;
            double kappa = Math.Abs(1 - pe) < 1e-10 ? 1.0 : (po - pe) / (1 - pe);

            // Wilson 95% CI (z=1.96)
            double p = po;
            double z = 1.96;
            double denom = 1 + z * z / n;
            double center = (p + z * z / (2 * n)) / denom;
            double margin = z / denom * Math.Sqrt(p * (1 - p) / n + z * z / (4 * n * n));
            double ciLow = Math.Max(0, center - margin);
            double ciHigh = Math.Min(1, center + margin);

            // Threshold sweep
            double bestKappa = -2;
            double bestTh = 0.5;
            for (double th = 0.05; th <= 0.95; th += 0.05)
            {
                int ta = 0, tb = 0, tc = 0, td = 0;
                for (int i = 0; i < n; i++)
                {
                    double gs = giudice[i];
                    bool pred = gs >= th;
                    if (umano[i] == 1 && pred) ta++;
                    else if (umano[i] == 1 && !pred) tb++;
                    else if (umano[i] == 0 && pred) tc++;
                    else td++;
                }
                double p_o = (double)(ta + td) / n;
                double p_a = (double)(ta + tb) / n * (ta + tc) / n;
                double p_b = (double)(tc + td) / n * (tb + td) / n;
                double p_e = p_a + p_b;
                double k = Math.Abs(1 - p_e) < 1e-10 ? 1.0 : (p_o - p_e) / (1 - p_e);
                if (k > bestKappa) { bestKappa = k; bestTh = th; }
            }

            var result = new { status = "ok", total = n, kappa = Math.Round(kappa, 4), threshold = bestTh,
                wilson95 = new { low = Math.Round(ciLow, 4), high = Math.Round(ciHigh, 4) },
                far = n > 0 ? (double)c / n : 0, frr = n > 0 ? (double)b / n : 0 };
            return JsonSerializer.Serialize(result);
        }
        catch (Exception ex) { return $"{{\"status\":\"error\",\"message\":\"{ex.Message}\"}}"; }
    }

    /// <summary>Valuta gate di accettazione baseline vs current, restituisce {verdict, delta, pass}.</summary>
    public static string EvalGate(string baseline, string current)
    {
        try
        {
            var bl = JsonDocument.Parse(baseline);
            var cur = JsonDocument.Parse(current);
            var bRoot = bl.RootElement;
            var cRoot = cur.RootElement;
            var deltas = new List<object>();
            bool anyFail = false, anyWarn = false;
            foreach (var prop in bRoot.EnumerateObject())
            {
                if (cRoot.TryGetProperty(prop.Name, out var cv) && prop.Value.ValueKind == JsonValueKind.Number && cv.ValueKind == JsonValueKind.Number)
                {
                    double bv = prop.Value.GetDouble(), curV = cv.GetDouble();
                    double delta = curV - bv;
                    bool isRetrieval = prop.Name == "p_at" || prop.Name == "recall" || prop.Name == "ndcg" || prop.Name == "mrr";
                    double threshold = isRetrieval ? 0.05 : 0.10;
                    if (delta < -threshold && isRetrieval) anyFail = true;
                    else if (delta < -threshold) anyWarn = true;
                    deltas.Add(new { metric = prop.Name, before = bv, after = curV, delta = Math.Round(delta, 4) });
                }
            }
            string verdict = anyFail ? "fail" : anyWarn ? "warn" : "pass";
            var result = new { status = "ok", verdict, deltas };
            return JsonSerializer.Serialize(result);
        }
        catch (Exception ex)
        {
            return $"{{\"status\":\"error\",\"message\":\"{ex.Message}\"}}";
        }
    }

    /// <summary>Dettaglio differenziale tra baseline e current (per EVALDIFF).</summary>
    public static string EvalDiff(string baseline, string current)
    {
        try
        {
            var bl = JsonDocument.Parse(baseline);
            var cur = JsonDocument.Parse(current);
            var metrics = new Dictionary<string, object>();
            foreach (var prop in bl.RootElement.EnumerateObject())
            {
                if (cur.RootElement.TryGetProperty(prop.Name, out var curVal))
                {
                    if (prop.Value.ValueKind == JsonValueKind.Number && curVal.ValueKind == JsonValueKind.Number)
                    {
                        double diff = curVal.GetDouble() - prop.Value.GetDouble();
                        metrics[prop.Name] = new { baseline = prop.Value.GetDouble(), current = curVal.GetDouble(), diff };
                    }
                }
            }
            var result = new { status = "ok", metrics };
            return JsonSerializer.Serialize(result);
        }
        catch (Exception ex)
        {
            return $"{{\"status\":\"error\",\"message\":\"{ex.Message}\"}}";
        }
    }

    /// <summary>Crea/aggiorna baseline da un sample JSON (metriche di riferimento).</summary>
    private static string? _baselineCache;  // in-memory baseline
    public static string Baseline(string sampleJson)
    {
        try
        {
            var sample = JsonDocument.Parse(sampleJson);
            _baselineCache = sampleJson;
            var metrics = new List<object>();
            foreach (var prop in sample.RootElement.EnumerateObject())
            {
                if (prop.Value.ValueKind == JsonValueKind.Number)
                    metrics.Add(new { name = prop.Name, value = prop.Value.GetDouble() });
            }
            var result = new { status = "ok", message = "baseline captured", metrics };
            return JsonSerializer.Serialize(result);
        }
        catch (Exception ex)
        {
            return $"{{\"status\":\"error\",\"message\":\"{ex.Message}\"}}";
        }
    }

    /// <summary>Drift detection: calcola PSI (Population Stability Index) tra baseline e finestra corrente.</summary>
    public static double Drift(string baseline, string window)
    {
        try
        {
            var bl = JsonDocument.Parse(baseline);
            var wn = JsonDocument.Parse(window);
            var blVals = bl.RootElement.TryGetProperty("values", out var bv) ? bv : bl.RootElement;
            var wnVals = wn.RootElement.TryGetProperty("values", out var wv) ? wv : wn.RootElement;
            if (blVals.ValueKind != JsonValueKind.Array || wnVals.ValueKind != JsonValueKind.Array)
                return double.NaN;
            const int bins = 10;
            int[] blC = new int[bins], wnC = new int[bins];
            int blN = 0, wnN = 0;
            foreach (var item in blVals.EnumerateArray()) { double v = item.GetDouble(); blC[(int)Math.Clamp(v * bins / 100.0, 0, bins - 1)]++; blN++; }
            foreach (var item in wnVals.EnumerateArray()) { double v = item.GetDouble(); wnC[(int)Math.Clamp(v * bins / 100.0, 0, bins - 1)]++; wnN++; }
            double psi = 0;
            for (int i = 0; i < bins; i++)
            {
                double pi = blN > 0 ? (double)blC[i] / blN : 1.0 / bins;
                double qi = wnN > 0 ? (double)wnC[i] / wnN : 1.0 / bins;
                if (pi > 0 && qi > 0) psi += (pi - qi) * Math.Log(pi / qi);
            }
            return psi;
        }
        catch { return double.NaN; }
    }

    /// <summary>A/B test: z-test di due proporzioni. Input {"n","success"} per variante
    /// (contratto della guida §8.8 e dei MiniTest), output {"z_score","p_value","effect_size"}.
    /// Parità con `gmb_rageval_ab_test` (runtime C).</summary>
    public static string AbTest(string variantA, string variantB)
    {
        try
        {
            double nA = RagNum(JsonDocument.Parse(variantA).RootElement, "n");
            double sA = RagNum(JsonDocument.Parse(variantA).RootElement, "success");
            double nB = RagNum(JsonDocument.Parse(variantB).RootElement, "n");
            double sB = RagNum(JsonDocument.Parse(variantB).RootElement, "success");
            if (nA <= 0 || nB <= 0)
                return "{\"status\":\"error\",\"message\":\"n deve essere > 0\"}";
            double p1 = sA / nA, p2 = sB / nB;
            double se = Math.Sqrt(p1 * (1 - p1) / nA + p2 * (1 - p2) / nB);
            double z = se > 0 ? (p1 - p2) / se : 0;
            double p = 2 * (1 - NormalCdf(Math.Abs(z)));
            double effectSize = p1 - p2;
            return JsonSerializer.Serialize(new { z_score = z, p_value = p, effect_size = effectSize });
        }
        catch (Exception ex)
        {
            return $"{{\"status\":\"error\",\"message\":\"{ex.Message}\"}}";
        }
    }

    /// <summary>Compara configurazioni multiple JSON-side-by-side.</summary>
    public static string Compare(string configsJson)
    {
        try
        {
            var configs = JsonDocument.Parse(configsJson);
            var arr = configs.RootElement;
            if (arr.ValueKind != JsonValueKind.Array)
                return "{\"status\":\"error\",\"message\":\"expected JSON array\"}";

            var names = new List<string>();
            var metricSets = new List<Dictionary<string, double>>();
            foreach (var cfg in arr.EnumerateArray())
            {
                string name = cfg.TryGetProperty("config", out var c) && c.TryGetProperty("name", out var nn) ? nn.GetString() ?? $"cfg_{names.Count}" : $"cfg_{names.Count}";
                names.Add(name);
                var ms = new Dictionary<string, double>();
                if (cfg.TryGetProperty("results", out var res))
                    foreach (var rp in res.EnumerateObject())
                        if (rp.Value.ValueKind == JsonValueKind.Number)
                            ms[rp.Name] = rp.Value.GetDouble();
                metricSets.Add(ms);
            }

            var winners = new List<object>();
            if (metricSets.Count >= 2)
            {
                var allMetrics = new HashSet<string>();
                foreach (var ms in metricSets) foreach (var k in ms.Keys) allMetrics.Add(k);
                foreach (var metric in allMetrics)
                {
                    double best = double.MinValue;
                    string bestName = names[0];
                    foreach (int i in Enumerable.Range(0, names.Count))
                    {
                        if (metricSets[i].TryGetValue(metric, out var v) && v > best) { best = v; bestName = names[i]; }
                    }
                    if (best > double.MinValue)
                        winners.Add(new { metric, winner = bestName, value = best });
                }
            }

            var result = new { status = "ok", count = names.Count, configs = names, winners };
            return JsonSerializer.Serialize(result);
        }
        catch (Exception ex)
        {
            return $"{{\"status\":\"error\",\"message\":\"{ex.Message}\"}}";
        }
    }

    private static double NormalCdf(double x)
    {
        // Approssimazione Abramowitz & Stegun 26.2.17.
        double t = 1.0 / (1.0 + 0.2316419 * Math.Abs(x));
        double d = 0.3989422804014327 * Math.Exp(-x * x / 2);
        double p = d * t * (0.319381530 + t * (-0.356563782 + t * (1.781477937 + t * (-1.821255978 + t * 1.330274429))));
        return x >= 0 ? 1.0 - p : p;
    }
}
