// FILE: Basic.SQLite.Vector.OnnxCrossEncoderReranker
//
// P/Invoke al cross-encoder ONNX del runtime C (`gmb_onnx_rerank`, libgmbonnx): encoding
// della coppia (query, document), logit/sigmoid e tokenizer WordPiece vivono in C (LLMToken).
// Il C# è solo il client del contratto IReranker — nessuna seconda implementazione (§0bis).
using System.Runtime.InteropServices;

namespace Basic.SQLite.Vector;

/// <summary>Real cross-encoder reranker — backed by the SHARED C implementation
/// (<c>gmb_onnx_rerank</c>, libgmbonnx) instead of a managed ORT copy.</summary>
/// <remarks>Default target model: cross-encoder/ms-marco-MiniLM-L-6-v2 (~90MB fp32 ONNX), but
/// any BERT-family cross-encoder exported to ONNX with a matching vocab.txt works the same way
/// (config-driven, not hardcoded).</remarks>
public sealed class OnnxCrossEncoderReranker : IReranker, IDisposable
{
    private const string Lib = "gmbonnx";
    private const int DefaultMaxSequenceLength = 256;

    private readonly string _modelPath;
    private readonly string _vocabPath;
    private readonly int _maxSequenceLength;

    static OnnxCrossEncoderReranker()
    {
        try
        {
            NativeLibrary.SetDllImportResolver(typeof(OnnxCrossEncoderReranker).Assembly,
                static (name, _, _) => CommonLib.GmbBoot.ResolveDllImport(name));
        }
        catch (InvalidOperationException) { /* un altro tipo dell'assembly ha già installato il resolver */ }
    }

    public OnnxCrossEncoderReranker(
        string modelPath,
        string modelVersion,
        string? vocabPath = null,
        int maxSequenceLength = DefaultMaxSequenceLength)
    {
        ArgumentException.ThrowIfNullOrEmpty(modelPath);
        ArgumentException.ThrowIfNullOrEmpty(modelVersion);
        if (maxSequenceLength <= 0)
            throw new ArgumentOutOfRangeException(nameof(maxSequenceLength));
        if (!File.Exists(modelPath))
            throw new FileNotFoundException("ONNX reranker model file not found.", modelPath);

        _modelPath = modelPath;
        ModelName = modelVersion;
        _maxSequenceLength = maxSequenceLength;
        _vocabPath = vocabPath ?? Path.Combine(Path.GetDirectoryName(modelPath)!, "vocab.txt");
        if (!File.Exists(_vocabPath))
            throw new FileNotFoundException("BERT vocab.txt not found.", _vocabPath);
    }

    public string ModelName { get; }

    [DllImport(Lib, EntryPoint = "gmb_onnx_rerank", CallingConvention = CallingConvention.Cdecl)]
    private static extern int COnnxRerank(
        [MarshalAs(UnmanagedType.LPUTF8Str)] string modelPath,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string vocabPath,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string query,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string document,
        int maxSequenceLength,
        out float score);

    [DllImport(Lib, EntryPoint = "gmb_onnx_last_error", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr COnnxLastError();

    private static string LastError()
    {
        try
        {
            var p = COnnxLastError();
            return p == IntPtr.Zero ? "" : Marshal.PtrToStringUTF8(p) ?? "";
        }
        catch { return ""; }
    }

    public float Score(string query, string document)
    {
        ArgumentException.ThrowIfNullOrEmpty(query);
        ArgumentNullException.ThrowIfNull(document);

        if (COnnxRerank(_modelPath, _vocabPath, query, document, _maxSequenceLength, out var score) != 0)
            throw new InvalidOperationException($"ONNX reranker fallito: {LastError()}");
        return score;
    }

    /// <summary>Nessuna risorsa managed: sessione e tokenizer vivono nel backend C (dlopen,
    /// una sola istanza per processo). Resta IDisposable per compatibilità del contratto.</summary>
    public void Dispose() { }
}
