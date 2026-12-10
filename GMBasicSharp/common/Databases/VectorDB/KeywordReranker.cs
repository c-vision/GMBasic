// FILE: Basic.SQLite.Vector.KeywordReranker
//
// Reranker lessicale deterministico (default, zero modelli/rete). Lo SCORE è calcolato dal
// runtime C condiviso (`gmb_rag_keyword_score`, la stessa funzione usata dalla ricerca ibrida
// RRF): qui è solo il client del contratto IReranker — nessuna seconda implementazione (§0bis).
using System.Runtime.InteropServices;

namespace Basic.SQLite.Vector;

/// <summary>Deterministic, zero-dependency reranker: boosts documents containing more of the
/// query's terms. No model, no network — the always-available default (bootstrap-registered,
/// same role "fixture" default plays for embedding/completion), and a reasonable fallback on
/// machines that can't or don't want to run a real cross-encoder.</summary>
/// <remarks>Lo scoring vive nel C (`gmb_rag_keyword_score`): frazione dei termini della query
/// (&gt;2 caratteri, lowercase, distinct) presenti nel documento. Upgrade path:
/// <see cref="OnnxCrossEncoderReranker"/> per giudizi di rilevanza reali.</remarks>
public sealed class KeywordReranker : IReranker
{
    private const string Lib = "gmb_runtime_core";

    static KeywordReranker()
    {
        try
        {
            NativeLibrary.SetDllImportResolver(typeof(KeywordReranker).Assembly,
                static (name, _, _) => CommonLib.GmbBoot.ResolveDllImport(name));
        }
        catch (InvalidOperationException) { /* un altro tipo dell'assembly ha già installato il resolver */ }
    }

    public string ModelName => "keyword-reranker-v1";

    [DllImport(Lib, EntryPoint = "gmb_rag_keyword_score", CallingConvention = CallingConvention.Cdecl)]
    private static extern double CKeywordScore(
        [MarshalAs(UnmanagedType.LPUTF8Str)] string query,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string document);

    public float Score(string query, string document)
    {
        ArgumentNullException.ThrowIfNull(query);
        ArgumentNullException.ThrowIfNull(document);
        return (float)CKeywordScore(query, document);
    }
}
