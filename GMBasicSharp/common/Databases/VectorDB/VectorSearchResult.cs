// FILE: Basic.SQLite.Vector.VectorSearchResult
namespace Basic.SQLite.Vector;

/// <summary>Single ranked chunk from vector search.</summary>
public sealed record VectorSearchResult(
    long ChunkId,
    long DocumentId,
    string SourceId,
    string Text,
    float Score,
    string ModelVersion,
    string? MetadataJson,
    string? ExplainJson = null);
