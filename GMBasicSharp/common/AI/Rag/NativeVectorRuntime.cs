// FILE: Basic.AI.Rag.NativeVectorRuntime
//
// P/Invoke diretto al motore vettoriale/RAG del runtime C CONDIVISO (`libgmb_runtime_core`).
// Dopo la rifondazione "C unico motore" il runtime C è l'unica istanza di provider/RAG del
// processo: le funzioni `AI.*` vettoriali sono FFI (`shared/include/ai.inc` → `libgmb_bsp`,
// che linka la stessa core) e i COMANDI `AI RAG …` su IL/PCode passano da qui. Prima IL/PCode
// usavano `AiVectorRuntime` (SQLite managed) e sui DB `:memory:` il comando e la funzione
// vedevano due database diversi (MiniTest `ai_rag_statement_forms`: SEARCH non trovava i
// documenti indicizzati dal comando).
//
// Direzione unica C# → C (AGENTS): se la dylib non c'è si restituiscono i valori d'errore
// documentati, mai un percorso managed alternativo.
using System.Runtime.InteropServices;

namespace Basic.AI.Rag;

public static class NativeVectorRuntime
{
    private const string Lib = "gmb_runtime_core";

    static NativeVectorRuntime()
    {
        try
        {
            NativeLibrary.SetDllImportResolver(typeof(NativeVectorRuntime).Assembly,
                (name, _, _) => CommonLib.GmbBoot.ResolveDllImport(name));
        }
        catch (InvalidOperationException) { /* un altro tipo dell'assembly ha già installato il resolver */ }
    }

    /* Le stringhe tornano malloc-ate dal runtime C: si copiano e si liberano con `free`. */
    [DllImport("libc", EntryPoint = "free", CallingConvention = CallingConvention.Cdecl)]
    private static extern void libc_free(IntPtr p);

    private static string Take(IntPtr p)
    {
        if (p == IntPtr.Zero) return "";
        try { return Marshal.PtrToStringUTF8(p) ?? ""; }
        finally { try { libc_free(p); } catch { /* piattaforma senza libc: buffer perso, non fatale */ } }
    }

    // ── embedding ────────────────────────────────────────────────────────────
    [DllImport(Lib, EntryPoint = "gmb_aiv_embed", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr CEmbed([MarshalAs(UnmanagedType.LPUTF8Str)] string text, int dims, out long n);

    /// <summary>Embedding come lista di SINGLE (contratto `AI.EMBED`).</summary>
    public static float[] Embed(string text, int dims)
    {
        long n = 0;
        var p = CEmbed(text ?? "", dims, out n);
        if (p == IntPtr.Zero || n <= 0) return Array.Empty<float>();
        var outp = new float[n];
        try
        {
            var d = new double[n];
            Marshal.Copy(p, d, 0, (int)n);
            for (var i = 0; i < n; i++) outp[i] = (float)d[i];
        }
        finally { try { libc_free(p); } catch { } }
        return outp;
    }

    // ── DB :memory: con nome (alias SQL managed su Data Source=:memory:) ─────
    [DllImport(Lib, EntryPoint = "gmb_rag_open_memory", CallingConvention = CallingConvention.Cdecl)]
    private static extern long COpenMemory([MarshalAs(UnmanagedType.LPUTF8Str)] string tag);

    public static long OpenMemory(string tag)
    {
        try { return COpenMemory(tag); }
        catch { return 0; }
    }

    [DllImport(Lib, EntryPoint = "gmb_rag_reset_memory", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CResetMemory();

    public static int ResetMemory()
    {
        try { return CResetMemory(); }
        catch { return 0; }
    }

    [DllImport(Lib, EntryPoint = "gmb_rag_model_info", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr CModelInfo(
        [MarshalAs(UnmanagedType.LPUTF8Str)] string db, [MarshalAs(UnmanagedType.LPUTF8Str)] string coll);

    public static string ModelInfo(string db, string coll)
    {
        try { return Take(CModelInfo(db, coll)); }
        catch { return "{}"; }
    }

    [DllImport(Lib, EntryPoint = "gmb_rag_set_model_digest", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CSetModelDigest(
        [MarshalAs(UnmanagedType.LPUTF8Str)] string db, [MarshalAs(UnmanagedType.LPUTF8Str)] string coll,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string digest,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string modelVersion);

    public static int SetModelDigest(string db, string coll, string digest, string modelVersion)
    {
        try { return CSetModelDigest(db, coll, digest, modelVersion); }
        catch { return 0; }
    }

    // ── collezioni / indicizzazione ──────────────────────────────────────────
    [DllImport(Lib, EntryPoint = "gmb_aiv_ensure_collection_fmt", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CEnsureCollection(
        [MarshalAs(UnmanagedType.LPUTF8Str)] string db, [MarshalAs(UnmanagedType.LPUTF8Str)] string coll,
        int dims, [MarshalAs(UnmanagedType.LPUTF8Str)] string? format);

    public static double EnsureCollection(string db, string coll, int dims = 0, string? format = null)
    {
        try { return CEnsureCollection(db, coll, dims, string.IsNullOrEmpty(format) ? null : format); }
        catch { return -1.0; }
    }

    [DllImport(Lib, EntryPoint = "gmb_aiv_index_source", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CIndexSource(
        [MarshalAs(UnmanagedType.LPUTF8Str)] string db, [MarshalAs(UnmanagedType.LPUTF8Str)] string coll,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string sourceId, [MarshalAs(UnmanagedType.LPUTF8Str)] string text);

    public static long IndexText(string db, string coll, string sourceId, string text)
    {
        try { return CIndexSource(db, coll, sourceId, text); }
        catch { return -1; }
    }

    [DllImport(Lib, EntryPoint = "gmb_aiv_index_meta", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CIndexMeta(
        [MarshalAs(UnmanagedType.LPUTF8Str)] string db, [MarshalAs(UnmanagedType.LPUTF8Str)] string coll,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string sourceId, [MarshalAs(UnmanagedType.LPUTF8Str)] string text,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? metadata);

    public static long IndexMeta(string db, string coll, string sourceId, string text, string? metadata)
    {
        try
        {
            return string.IsNullOrEmpty(metadata)
                ? CIndexSource(db, coll, sourceId, text)
                : CIndexMeta(db, coll, sourceId, text, metadata);
        }
        catch { return -1; }
    }

    [DllImport(Lib, EntryPoint = "gmb_rag_index_source", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CIndexChunked(
        [MarshalAs(UnmanagedType.LPUTF8Str)] string db, [MarshalAs(UnmanagedType.LPUTF8Str)] string coll,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string sourceId, [MarshalAs(UnmanagedType.LPUTF8Str)] string text,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? metadata, int maxChars, int overlap);

    /// <summary>Indicizza con chunking esplicito (managed API: RagIndexService/AiVectorRuntime).
    /// Ritorna i codici IndexTextOutcome (0 Indexed, 1 Updated, 2 Skipped, -1 errore). Non passa
    /// da `gmb_aiv_index_meta` per non duplicare il trigger agente C: nel percorso managed il
    /// trigger è quello managed (AgentInsertTrigger).</summary>
    public static long IndexMetaChunked(string db, string coll, string sourceId, string text,
        string? metadata, int maxChars, int overlap)
    {
        try
        {
            var r = CIndexChunked(db, coll, sourceId, text,
                string.IsNullOrEmpty(metadata) ? null : metadata, maxChars, overlap);
            if (r > 0) return r == 1 ? 0 : 1;   // Indexed / Updated
            if (r == 0) return 2;               // Skipped
            return -1;
        }
        catch { return -1; }
    }

    [DllImport(Lib, EntryPoint = "gmb_aiv_remove_source", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CRemoveSource(
        [MarshalAs(UnmanagedType.LPUTF8Str)] string db, [MarshalAs(UnmanagedType.LPUTF8Str)] string coll,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string sourceId);

    public static double RemoveSource(string db, string coll, string sourceId)
    {
        try { return CRemoveSource(db, coll, sourceId); }
        catch { return -1.0; }
    }

    [DllImport(Lib, EntryPoint = "gmb_aiv_purge_deprecated", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CPurgeDeprecated(
        [MarshalAs(UnmanagedType.LPUTF8Str)] string db, [MarshalAs(UnmanagedType.LPUTF8Str)] string coll);

    public static double PurgeDeprecated(string db, string coll)
    {
        try { return CPurgeDeprecated(db, coll); }
        catch { return 0.0; }
    }

    [DllImport(Lib, EntryPoint = "gmb_aiv_count", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CCount(
        [MarshalAs(UnmanagedType.LPUTF8Str)] string db, [MarshalAs(UnmanagedType.LPUTF8Str)] string coll);

    public static long CountEmbeddings(string db, string coll)
    {
        try { return CCount(db, coll); }
        catch { return 0; }
    }

    [DllImport(Lib, EntryPoint = "gmb_aiv_list_collections", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr CListCollections([MarshalAs(UnmanagedType.LPUTF8Str)] string db);

    public static string ListCollections(string db)
    {
        try { return Take(CListCollections(db)); }
        catch { return "[]"; }
    }

    [DllImport(Lib, EntryPoint = "gmb_aiv_load_documents", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CLoadDocuments(
        [MarshalAs(UnmanagedType.LPUTF8Str)] string db, [MarshalAs(UnmanagedType.LPUTF8Str)] string coll,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string path, [MarshalAs(UnmanagedType.LPUTF8Str)] string pattern);

    public static double LoadDocuments(string db, string coll, string path, string? pattern = null, string? metadataJson = null)
    {
        try { return CLoadDocuments(db, coll, path, pattern ?? ""); }
        catch { return -1.0; }
    }

    // ── ricerca / RAG ────────────────────────────────────────────────────────
    [DllImport(Lib, EntryPoint = "gmb_rag_search_sel", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr CSearch(
        [MarshalAs(UnmanagedType.LPUTF8Str)] string db, [MarshalAs(UnmanagedType.LPUTF8Str)] string coll,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string query, int topk, int hybrid,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? filterJson, int rerank,
        double minEvidence, int explain);

    public static string SearchJson(string db, string coll, string query, int topK, bool hybrid,
        string? filterJson, double reranker = 1, double minEvidence = double.NaN, bool explain = false)
    {
        try
        {
            return Take(CSearch(db, coll, query, topK, hybrid ? 1 : 0,
                string.IsNullOrEmpty(filterJson) ? null : filterJson,
                (int)reranker, minEvidence, explain ? 1 : 0));
        }
        catch { return "[]"; }
    }

    [DllImport(Lib, EntryPoint = "gmb_rag_context_sel", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr CRagContext(
        [MarshalAs(UnmanagedType.LPUTF8Str)] string db, [MarshalAs(UnmanagedType.LPUTF8Str)] string coll,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string query, int topk, int rerank, double minEvidence);

    public static string RagContext(string db, string coll, string query, int topK,
        double reranker = 1, double minEvidence = double.NaN)
    {
        try { return Take(CRagContext(db, coll, query, topK, (int)reranker, minEvidence)); }
        catch { return ""; }
    }

    [DllImport(Lib, EntryPoint = "gmb_rag_ask_sel", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr CAsk(
        [MarshalAs(UnmanagedType.LPUTF8Str)] string db, [MarshalAs(UnmanagedType.LPUTF8Str)] string coll,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string question, int topk, int rerank, double minEvidence);

    public static string Ask(string db, string coll, string question, int topK,
        double reranker = 1, double minEvidence = double.NaN)
    {
        try { return Take(CAsk(db, coll, question, topK, (int)reranker, minEvidence)); }
        catch { return ""; }
    }

    [DllImport(Lib, EntryPoint = "gmb_ai_rerank", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr CRerank(
        [MarshalAs(UnmanagedType.LPUTF8Str)] string query,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string jsonResults, int topK);

    public static string Rerank(string query, string jsonResults, int topK)
    {
        try { return Take(CRerank(query ?? "", jsonResults ?? "", topK <= 0 ? 5 : topK)); }
        catch { return jsonResults ?? ""; }
    }

    [DllImport(Lib, EntryPoint = "gmb_vectordb_gentest", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr CGenTest(
        [MarshalAs(UnmanagedType.LPUTF8Str)] string db, [MarshalAs(UnmanagedType.LPUTF8Str)] string coll,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string nStr, [MarshalAs(UnmanagedType.LPUTF8Str)] string types);

    public static string GenTest(string collection, int count, string types)
    {
        try { return Take(CGenTest(collection, collection, count.ToString(), types ?? "")); }
        catch (Exception ex) { return $"ERROR: {ex.Message}"; }
    }
}
