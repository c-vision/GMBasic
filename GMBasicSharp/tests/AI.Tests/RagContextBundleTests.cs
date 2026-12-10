// FILE: Sqlite.Tests.Vector.RagContextBundleTests
// Contratto di formattazione del context RAG (pura funzione, nessuno storage):
// il retrieval dal motore C produce VectorSearchResult, qui si verificano attribuzioni e testo.
using Basic.SQLite.Vector;
using Basic.AI.Rag;
using FluentAssertions;

namespace AI.Tests;

[Trait(AITestCategories.Name, AITestCategories.Fast)]
public sealed class RagContextBundleTests
{
    [Fact]
    public void FromResults_ContainsExpectedSourceId()
    {
        var results = new[]
        {
            new VectorSearchResult(1, 1, "doc-vec", "vector cosine similarity for semantic retrieval", 0.91f, "fixture-v1", null),
            new VectorSearchResult(2, 2, "doc-noise", "unrelated filler content", 0.21f, "fixture-v1", null),
        };

        var bundle = RagContextBundle.FromResults(results, maxSnippetChars: 240);

        bundle.Attributions.Should().NotBeEmpty();
        bundle.Attributions.Should().Contain(a => a.SourceId == "doc-vec");
        bundle.Context.Should().Contain("doc-vec");
        bundle.Context.Should().Contain("source_id=");
        bundle.Context.Should().Contain("vector cosine similarity");
    }

    [Fact]
    public void FromResults_Empty_ReturnsEmptyContext()
    {
        var bundle = RagContextBundle.FromResults([]);
        bundle.Context.Should().BeEmpty();
        bundle.Attributions.Should().BeEmpty();
    }
}
