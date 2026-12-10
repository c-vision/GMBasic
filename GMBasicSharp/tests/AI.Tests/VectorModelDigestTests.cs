// FILE: AI.Tests.VectorModelDigestTests
// Guardia d'integrità del modello per-collection (storage nel motore C, policy managed):
// un vettore scritto col modello B non può entrare (né essere letto) in una collection
// dichiarata col modello A: indexer e search RIFIUTANO con errore esplicito che mostra i due
// digest — mai distanza cosine fra modelli diversi, in silenzio. L'API verificata è quella
// pubblica `AiVectorRuntime` (il vecchio SqlVectorIndexer/Search è deprecato).
using Basic.AI.Rag;
using Basic.Databases.Rdd;
using Basic.SQLite.Vector;
using FluentAssertions;

namespace AI.Tests;

[Trait(AITestCategories.Name, AITestCategories.Fast)]
[Collection("BrainGlobals")]
public sealed class VectorModelDigestTests : IDisposable
{
    private const string Alias = "vec-model-digest";
    private readonly DataSession _ds = new();
    private readonly DataSession? _prevSession;
    private readonly IEmbeddingProvider? _prevEmbedding;
    private readonly int _prevDims;

    public VectorModelDigestTests()
    {
        _prevSession = AiVectorRuntime.SqlDataSession;
        AiVectorRuntime.SqlDataSession = _ds;
        var driver = new SqlDriver();
        driver.Open(new DbOpenInfo { FileName = "Data Source=:memory:", Alias = Alias, Driver = "SQLite" });
        _ds.RegisterDirect(_ds.AllocateArea(), driver, Alias);

        _prevEmbedding = EmbeddingProviderResolver.Default;
        _prevDims = EmbeddingProviderResolver.ActiveDimensions;
        EmbeddingProviderResolver.ActiveDimensions = 8;
        EmbeddingProviderResolver.Default = new FixtureEmbeddingProvider("model-a");
    }

    public void Dispose()
    {
        AiVectorRuntime.ResetMemoryConnections();
        AiVectorRuntime.SqlDataSession = _prevSession;
        EmbeddingProviderResolver.Default = _prevEmbedding;
        EmbeddingProviderResolver.ActiveDimensions = _prevDims;
    }

    [Fact]
    public void SameModel_IndexesAndDiscriminatesSources()
    {
        AiVectorRuntime.EnsureCollection(Alias, "docs", 8);
        AiVectorRuntime.IndexText(Alias, "docs", "s1", "hello world").Should().Be(IndexTextOutcome.Indexed);
        AiVectorRuntime.IndexText(Alias, "docs", "s2", "goodbye world").Should().Be(IndexTextOutcome.Indexed);
        AiVectorRuntime.IndexText(Alias, "docs", "s1", "hello world").Should().Be(IndexTextOutcome.Skipped);
    }

    [Fact]
    public void EnsureCollection_BackfillsDigest_OnFirstAccess()
    {
        AiVectorRuntime.EnsureCollection(Alias, "docs", 8);
        var info = AiVectorRuntime.ModelInfo(Alias, "docs");
        info.Should().Contain("\"digest\":\"");
        info.Should().NotContain("\"digest\":\"\"");
        info.Should().Contain("\"dimensions\":8");
    }

    [Fact]
    public void DifferentModel_IndexText_RejectedWithBothDigestsAndVersions()
    {
        AiVectorRuntime.EnsureCollection(Alias, "docs", 8);
        AiVectorRuntime.IndexText(Alias, "docs", "s1", "hello world").Should().Be(IndexTextOutcome.Indexed);

        EmbeddingProviderResolver.Default = new FixtureEmbeddingProvider("model-b");
        var ex = Assert.Throws<InvalidOperationException>(
            () => AiVectorRuntime.IndexText(Alias, "docs", "s2", "goodbye world"));
        ex.Message.Should().Contain("model-a");
        ex.Message.Should().Contain("model-b");
        ex.Message.Should().Contain("digest");
        ex.Message.Should().Contain("Rifiuto");

        EmbeddingProviderResolver.Default = new FixtureEmbeddingProvider("model-a");
        AiVectorRuntime.CountEmbeddings(Alias, "docs").Should().BeGreaterThan(0);
    }

    [Fact]
    public void DifferentModel_EnsureCollectionExisting_Rejected()
    {
        AiVectorRuntime.EnsureCollection(Alias, "docs", 8);
        EmbeddingProviderResolver.Default = new FixtureEmbeddingProvider("model-b");
        Assert.Throws<InvalidOperationException>(() => AiVectorRuntime.EnsureCollection(Alias, "docs", 8));
    }

    [Fact]
    public void DifferentModel_Search_Rejected_NotSilentCosine()
    {
        AiVectorRuntime.EnsureCollection(Alias, "docs", 8);
        AiVectorRuntime.IndexText(Alias, "docs", "s1", "the cat sat on the mat");

        EmbeddingProviderResolver.Default = new FixtureEmbeddingProvider("model-b");
        Assert.Throws<InvalidOperationException>(
            () => AiVectorRuntime.SearchJson(Alias, "docs", "cat", 2));
    }
}
