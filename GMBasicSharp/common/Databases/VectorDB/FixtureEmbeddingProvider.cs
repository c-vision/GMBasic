// FILE: Basic.SQLite.Vector.FixtureEmbeddingProvider
//
// Fixture deterministico di TEST: il vettore è calcolato dal runtime C condiviso
// (`gmb_fixture_embed`: FNV-1a sulle code-unit UTF-16 + sin + normalize L2, replica della
// vecchia implementazione managed). Qui resta solo il client del contratto IEmbeddingProvider
// (§0bis: una sola implementazione).
using System.Runtime.InteropServices;

namespace Basic.SQLite.Vector;

/// <summary>Deterministic embeddings for xUnit — no network, no model files.</summary>
public sealed class FixtureEmbeddingProvider : IEmbeddingProvider
{
    private const string Lib = "gmb_runtime_core";

    static FixtureEmbeddingProvider()
    {
        try
        {
            NativeLibrary.SetDllImportResolver(typeof(FixtureEmbeddingProvider).Assembly,
                static (name, _, _) => CommonLib.GmbBoot.ResolveDllImport(name));
        }
        catch (InvalidOperationException) { /* un altro tipo dell'assembly ha già installato il resolver */ }
    }

    public string ModelVersion { get; }

    public FixtureEmbeddingProvider(string modelVersion = "fixture-v1")
    {
        ModelVersion = modelVersion;
    }

    [DllImport(Lib, EntryPoint = "gmb_fixture_embed", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CFixtureEmbed(
        [MarshalAs(UnmanagedType.LPUTF8Str)] string text,
        int dims,
        [In, Out] float[] output);

    public float[] Embed(string text, int dimensions)
    {
        ArgumentException.ThrowIfNullOrEmpty(text);
        if (dimensions <= 0)
            throw new ArgumentOutOfRangeException(nameof(dimensions));

        var vector = new float[dimensions];
        if (CFixtureEmbed(text, dimensions, vector) != 0)
            throw new InvalidOperationException("Fixture embedding fallito (gmb_fixture_embed).");
        return vector;
    }
}
