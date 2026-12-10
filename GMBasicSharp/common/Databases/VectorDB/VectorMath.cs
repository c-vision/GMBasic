// FILE: Basic.SQLite.Vector.VectorMath
namespace Basic.SQLite.Vector;

/// <summary>Float32 vector math used by the managed embedding providers (normalizzazione L2
/// dei vettori, similarità coseno). Lo storage/scoring SQ8 e le metriche di ricerca vivono nel
/// runtime C (`gmb_vecquant.c` / `gmb_rag_search.c`): qui non c'è una seconda implementazione.
/// </summary>
public static class VectorMath
{
    public static float CosineSimilarity(ReadOnlySpan<float> a, ReadOnlySpan<float> b)
    {
        var dot = 0.0;
        var na = 0.0;
        var nb = 0.0;
        for (var i = 0; i < a.Length; i++)
        {
            dot += a[i] * b[i];
            na += a[i] * a[i];
            nb += b[i] * b[i];
        }

        if (na == 0 || nb == 0) return 0f;
        return (float)(dot / (Math.Sqrt(na) * Math.Sqrt(nb)));
    }

    public static void Normalize(Span<float> vector)
    {
        var norm = 0.0;
        for (var i = 0; i < vector.Length; i++)
            norm += vector[i] * vector[i];
        if (norm == 0) return;
        var inv = 1.0 / Math.Sqrt(norm);
        for (var i = 0; i < vector.Length; i++)
            vector[i] = (float)(vector[i] * inv);
    }
}
