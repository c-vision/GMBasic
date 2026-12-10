// FILE: Sqlite.Tests.Vector.OnnxEmbeddingProviderTests

using Basic.SQLite.Vector;
using FluentAssertions;

namespace AI.Tests;

[Trait(AITestCategories.Name, AITestCategories.Fast)]
public sealed class OnnxEmbeddingProviderTests
{
    [Fact(DisplayName = "OnnxEmbed skipped when GMBASIC_ONNX_MODEL unset")]
    public void Embed_WhenModelEnvUnset_ReturnsWithoutRunning()
    {
        var modelPath = Environment.GetEnvironmentVariable("GMBASIC_ONNX_MODEL");
        if (!string.IsNullOrWhiteSpace(modelPath))
            return; // ponytail: other agents/CI with model set — run real path below

        var act = () => new OnnxEmbeddingProvider("missing.onnx", "test-v1", 384);
        act.Should().Throw<FileNotFoundException>();
    }

    [Fact(DisplayName = "OnnxEmbed real model when GMBASIC_ONNX_MODEL set")]
    public void Embed_WhenModelEnvSet_ProducesNormalizedVector()
    {
        var modelPath = Environment.GetEnvironmentVariable("GMBASIC_ONNX_MODEL");
        if (string.IsNullOrWhiteSpace(modelPath))
            return; // ponytail: graceful skip — no model bundled in repo

        var dimsText = Environment.GetEnvironmentVariable("GMBASIC_ONNX_DIMS");
        var dimensions = int.TryParse(dimsText, out var parsed) ? parsed : 384;
        var vocabPath = Environment.GetEnvironmentVariable("GMBASIC_ONNX_VOCAB");
        var version = Environment.GetEnvironmentVariable("GMBASIC_ONNX_VERSION") ?? "onnx-test-v1";

        using var provider = string.IsNullOrWhiteSpace(vocabPath)
            ? new OnnxEmbeddingProvider(modelPath, version, dimensions)
            : new OnnxEmbeddingProvider(modelPath, version, dimensions, vocabPath);

        var vector = provider.Embed("vector cosine similarity for semantic retrieval", dimensions);

        vector.Should().HaveCount(dimensions);
        vector.Should().AllSatisfy(v => float.IsFinite(v).Should().BeTrue());
        var norm = Math.Sqrt(vector.Sum(v => v * v));
        norm.Should().BeApproximately(1f, 0.01f);
    }

    // Migrazione P/Invoke (2026-12-10): l'embedding è calcolato dal backend C (libgmbonnx).
    // Senza un modello reale si verifica che la dylib sia raggiungibile e che il C risponda
    // con un errore ESPLICITO (mai un vettore finto).
    [Fact(DisplayName = "OnnxEmbed con modello invalido: errore esplicito dal backend C")]
    public void Embed_WithInvalidModel_FailsExplicitlyFromCBackend()
    {
        if (CommonLib.GmbBoot.LibPathAny("gmbonnx") is null)
            return;   // backend opzionale non deployato: skip esplicito

        var dir = Directory.CreateTempSubdirectory("gmb-onnx-").FullName;
        try
        {
            var model = Path.Combine(dir, "model.onnx");
            var vocab = Path.Combine(dir, "vocab.txt");
            File.WriteAllText(model, "not-an-onnx-model");
            File.WriteAllText(vocab, "[PAD]\n[UNK]\n[CLS]\n[SEP]\n");

            using var provider = new OnnxEmbeddingProvider(model, "invalid-v1", 8, vocab);
            var ex = Assert.Throws<InvalidOperationException>(() => provider.Embed("hello", 8));
            ex.Message.Should().StartWith("ONNX embedding fallito");
            ex.Message.Length.Should().BeGreaterThan("ONNX embedding fallito: ".Length,
                "il messaggio deve venire da gmb_onnx_last_error (backend C)");
        }
        finally
        {
            try { Directory.Delete(dir, recursive: true); } catch { /* best effort */ }
        }
    }

    [Fact(DisplayName = "OnnxRerank con modello invalido: errore esplicito dal backend C")]
    public void Rerank_WithInvalidModel_FailsExplicitlyFromCBackend()
    {
        if (CommonLib.GmbBoot.LibPathAny("gmbonnx") is null)
            return;   // backend opzionale non deployato: skip esplicito

        var dir = Directory.CreateTempSubdirectory("gmb-onnx-rr-").FullName;
        try
        {
            var model = Path.Combine(dir, "model.onnx");
            var vocab = Path.Combine(dir, "vocab.txt");
            File.WriteAllText(model, "not-an-onnx-model");
            File.WriteAllText(vocab, "[PAD]\n[UNK]\n[CLS]\n[SEP]\n");

            using var reranker = new OnnxCrossEncoderReranker(model, "invalid-v1", vocab);
            var ex = Assert.Throws<InvalidOperationException>(() => reranker.Score("q", "d"));
            ex.Message.Should().StartWith("ONNX reranker fallito");
            ex.Message.Length.Should().BeGreaterThan("ONNX reranker fallito: ".Length);
        }
        finally
        {
            try { Directory.Delete(dir, recursive: true); } catch { /* best effort */ }
        }
    }
}
