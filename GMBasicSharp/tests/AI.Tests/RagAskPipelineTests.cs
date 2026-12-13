// FILE: Sqlite.Tests.Vector.RagAskPipelineTests
// Contratto di RagAskPipeline (pura funzione: bundle + completer): il retrieval dal motore C
// produce VectorSearchResult, qui si verifica la risposta LLM e la sentinella di evidenza.
using Basic.SQLite.Vector;
using Basic.AI.Rag;
using FluentAssertions;

namespace AI.Tests;

[Trait("Category", "Fast")]
public sealed class RagAskPipelineTests
{
    public RagAskPipelineTests()
    {
        LlmCompleterResolver.Default = new FixtureLlmCompleter();
    }

    [Fact]
    public void Ask_ReturnsSnippetFromTopHit_OnIndexedCorpus()
    {
        var bundle = RagContextBundle.FromResults(
        [
            new VectorSearchResult(1, 1, "doc-1",
                "Vector databases enable semantic retrieval over unstructured knowledge bases.",
                0.92f, "fixture-v1", null),
        ]);

        var answer = RagAskPipeline.Ask(bundle, "What enables semantic retrieval?");

        answer.Should().Contain("semantic retrieval");
        answer.Should().Contain("What enables semantic retrieval?");
    }

    [Fact]
    public void Ask_EmptyCorpus_ReturnsInsufficientMessage()
    {
        var bundle = RagContextBundle.FromResults([]);
        var answer = RagAskPipeline.Ask(bundle, "anything");
        answer.Should().Contain("insufficient evidence");
    }

    [Fact]
    public void VectorSettings_TryLoadFromFile_ReturnsNullWhenMissing()
    {
        VectorSettings.TryLoadFromFile(Path.Combine(Path.GetTempPath(), $"no-settings-{Guid.NewGuid():N}.json"))
            .Should().BeNull();
    }
}
