// FILE: Basic.SQLite.Vector.OnnxEmbeddingProvider
//
// P/Invoke al backend embedding ONNX del runtime C (`libgmbonnx`: ONNX Runtime C API via
// dlopen + tokenizer WordPiece di LLMToken, stessa sorgente dell'engine RAG). Dopo la
// "C unico motore" (§0bis) il C# NON calcola più l'embedding con una seconda implementazione:
// questa classe fa da client (contratto IEmbeddingProvider) e inoltra al C.
//
// Direzione unica C# → C (AGENTS): se la dylib manca l'errore è esplicito (mai vettore finto).
using System.Runtime.InteropServices;

namespace Basic.SQLite.Vector;

/// <summary>ONNX Runtime embedding provider for sentence-transformer style models — backed by
/// the SHARED C implementation (`gmb_onnx_embed`, libgmbonnx) instead of a managed ORT copy.</summary>
/// <remarks>Mean pooling over last_hidden_state (or already-pooled output) and L2 normalization
/// are those of the C backend (port 1:1 della vecchia implementazione managed).</remarks>
public sealed class OnnxEmbeddingProvider : IEmbeddingProvider, IDisposable
{
    private const string Lib = "gmbonnx";
    private const int DefaultMaxSequenceLength = 128;

    private readonly string _modelPath;
    private readonly string _vocabPath;
    private readonly int _dimensions;
    private readonly int _maxSequenceLength;

    static OnnxEmbeddingProvider()
    {
        try
        {
            NativeLibrary.SetDllImportResolver(typeof(OnnxEmbeddingProvider).Assembly,
                static (name, _, _) => CommonLib.GmbBoot.ResolveDllImport(name));
        }
        catch (InvalidOperationException) { /* un altro tipo dell'assembly ha già installato il resolver */ }
    }

    public OnnxEmbeddingProvider(
        string modelPath,
        string modelVersion,
        int dimensions,
        string? vocabPath = null,
        int maxSequenceLength = DefaultMaxSequenceLength)
    {
        ArgumentException.ThrowIfNullOrEmpty(modelPath);
        ArgumentException.ThrowIfNullOrEmpty(modelVersion);
        if (dimensions <= 0)
            throw new ArgumentOutOfRangeException(nameof(dimensions));
        if (maxSequenceLength <= 0)
            throw new ArgumentOutOfRangeException(nameof(maxSequenceLength));
        if (!File.Exists(modelPath))
            throw new FileNotFoundException("ONNX model file not found.", modelPath);

        _modelPath = modelPath;
        ModelVersion = modelVersion;
        _dimensions = dimensions;
        _maxSequenceLength = maxSequenceLength;
        _vocabPath = vocabPath ?? Path.Combine(Path.GetDirectoryName(modelPath)!, "vocab.txt");
        if (!File.Exists(_vocabPath))
            throw new FileNotFoundException("BERT vocab.txt not found.", _vocabPath);
    }

    public string ModelVersion { get; }

    [DllImport(Lib, EntryPoint = "gmb_onnx_embed", CallingConvention = CallingConvention.Cdecl)]
    private static extern int COnnxEmbed(
        [MarshalAs(UnmanagedType.LPUTF8Str)] string modelPath,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string vocabPath,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string text,
        int dimensions,
        int maxSequenceLength,
        [In, Out] float[] output);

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

    public float[] Embed(string text, int dimensions)
    {
        ArgumentException.ThrowIfNullOrEmpty(text);
        if (dimensions != _dimensions)
            throw new ArgumentException($"Expected {_dimensions} dimensions, got {dimensions}.");

        var vector = new float[dimensions];
        if (COnnxEmbed(_modelPath, _vocabPath, text, dimensions, _maxSequenceLength, vector) != 0)
            throw new InvalidOperationException($"ONNX embedding fallito: {LastError()}");
        return vector;
    }

    /// <summary>Nessuna risorsa managed: sessione e tokenizer vivono nel backend C (dlopen,
    /// una sola istanza per processo). Resta IDisposable per compatibilità del contratto.</summary>
    public void Dispose() { }
}
