// FILE: CommonLib.Numerics.VectorMetrics.cs
// Metriche di distanza tra vettori (scipy.spatial.distance) per GMBasic.
// Il calcolo vive SOLO nel runtime C (`gmb_vector_*_flat`, wrapper `gmb_anf_vector_*` in
// `gmb_analysis_flat`): una sola sorgente condivisa con VM/C e C99Native.
// Vengono usate da IlRuntime (handle) e dal PCode (MathNet Vector<double>).

namespace CommonLib;

public static partial class Numerics
{
    /// <summary>Distanza di Manhattan (L1) = Σ|a_i − b_i|. Lunghezza diversa/null → NaN.</summary>
    public static double VectorManhattan(double[] a, double[] b)
        => VectorMetricsNative.Manhattan(a, a?.Length ?? 0, b, b?.Length ?? 0);

    /// <summary>Distanza di Chebyshev (L∞) = max_i |a_i − b_i|. Lunghezza diversa/null → NaN.</summary>
    public static double VectorChebyshev(double[] a, double[] b)
        => VectorMetricsNative.Chebyshev(a, a?.Length ?? 0, b, b?.Length ?? 0);

    /// <summary>Distanza coseno = 1 − (a·b)/(‖a‖·‖b‖). Norma nulla o lunghezza diversa → NaN.</summary>
    public static double VectorCosineDistance(double[] a, double[] b)
        => VectorMetricsNative.Cosine(a, a?.Length ?? 0, b, b?.Length ?? 0);

    /// <summary>Distanza di Minkowski = (Σ|a_i − b_i|^p)^(1/p). p &lt;= 0/NaN o lunghezza diversa → NaN.</summary>
    public static double VectorMinkowski(double[] a, double[] b, double p)
        => VectorMetricsNative.Minkowski(a, a?.Length ?? 0, b, b?.Length ?? 0, p);
}
