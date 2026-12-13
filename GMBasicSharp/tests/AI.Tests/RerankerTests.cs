// FILE: AI.Tests.RerankerTests
using Basic.Providers;
using Basic.SQLite.Vector;
using FluentAssertions;
using Xunit;

namespace AI.Tests;

[Trait("Category", "Fast")]
public sealed class RerankerTests : IDisposable
{
    public RerankerTests() => ProviderServer.ResetForTests();

    public void Dispose() => ProviderServer.ResetForTests();

    [Fact]
    public void KeywordReranker_ScoresHigherOnMoreTermOverlap()
    {
        var reranker = new KeywordReranker();

        var high = reranker.Score("reti neurali profonde", "le reti neurali profonde sono potenti");
        var low = reranker.Score("reti neurali profonde", "il gatto dorme sul divano");

        high.Should().BeGreaterThan(low);
    }

    [Fact]
    public void KeywordReranker_EmptyQuery_ReturnsZero()
    {
        new KeywordReranker().Score("", "qualsiasi testo").Should().Be(0f);
    }

    [Fact]
    public void RerankerScoring_Rerank_OrdersByScoreDescendingAndRespectsTopK()
    {
        var results = new List<VectorSearchResult>
        {
            new(1, 1, "a", "gatto cane", 0.1f, "v1", null),
            new(2, 2, "b", "reti neurali profonde", 0.1f, "v1", null),
            new(3, 3, "c", "reti neurali", 0.1f, "v1", null),
        };

        var reranked = RerankerScoring.Rerank(new KeywordReranker(), "reti neurali profonde", results, 2);

        reranked.Should().HaveCount(2);
        reranked[0].SourceId.Should().Be("b");
        reranked[1].SourceId.Should().Be("c");
    }

    [Fact]
    public void RerankerScoring_EmptyQuery_ReturnsFirstTopKUnchanged()
    {
        var results = new List<VectorSearchResult>
        {
            new(1, 1, "a", "x", 0.9f, "v1", null),
            new(2, 2, "b", "y", 0.1f, "v1", null),
        };

        var reranked = RerankerScoring.Rerank(new KeywordReranker(), "", results, 1);

        reranked.Should().HaveCount(1);
        reranked[0].SourceId.Should().Be("a");
    }

    [Fact]
    public void ProviderFactory_CreatesKeywordReranker()
    {
        var reranker = ProviderFactory.CreateReranker(new ProviderDescriptor(
            ProviderRole.Reranker, "kw", "keyword"));
        reranker.Should().BeOfType<KeywordReranker>();
    }

    [Fact]
    public void ProviderFactory_UnsupportedRerankerKind_Throws()
    {
        var act = () => ProviderFactory.CreateReranker(new ProviderDescriptor(
            ProviderRole.Reranker, "bogus", "bogus-kind"));
        act.Should().Throw<InvalidOperationException>();
    }

    [Fact]
    public void ProviderFactory_OnnxRerankerWithoutModelConfig_Throws()
    {
        var act = () => ProviderFactory.CreateReranker(new ProviderDescriptor(
            ProviderRole.Reranker, "onnx-r", "onnx"));
        act.Should().Throw<InvalidOperationException>();
    }

    [Fact]
    public void ProviderServer_BootstrapsDefaultKeywordReranker()
    {
        var server = ProviderServer.Instance;
        server.List(ProviderRole.Reranker).Should().Contain("keyword-reranker");
        server.GetActiveReranker().Should().BeOfType<KeywordReranker>();
    }

    [Fact]
    public void ProviderServer_RegisterAndActivateCustomReranker_ParticipatesInRotationByPriority()
    {
        var server = ProviderServer.Instance;
        server.Register(ProviderRole.Reranker, "custom-reranker", "keyword");
        server.SetPriority("custom-reranker", 100);

        server.GetActiveName(ProviderRole.Reranker).Should().Be("custom-reranker");
    }

    [Fact]
    public void ProviderServer_BlockedReranker_IsSkippedByActiveSelection()
    {
        var server = ProviderServer.Instance;
        server.Register(ProviderRole.Reranker, "custom-reranker", "keyword");
        server.SetPriority("custom-reranker", 100);
        server.SetStatus("custom-reranker", ProviderStatus.Blocked);

        server.GetActiveName(ProviderRole.Reranker).Should().Be("keyword-reranker");
    }

    [Fact]
    public void ProviderServer_TestConnection_ReportsRerankerScore()
    {
        var result = ProviderServer.Instance.TestConnection(ProviderRole.Reranker, "keyword-reranker");
        result.Should().StartWith("OK");
        result.Should().Contain("reranker");
    }

}
