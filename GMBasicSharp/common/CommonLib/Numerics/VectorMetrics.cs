// FILE: CommonLib.Numerics.VectorMetrics.cs
// Metriche di distanza tra vettori (scipy.spatial.distance) per GMBasic.
// Il calcolo vive SOLO nel runtime C (`gmb_vector_*_flat`, wrapper `gmb_anf_vector_*` in
// `gmb_analysis_flat`): una sola sorgente condivisa con VM/C e C99Native.
// Vengono usate da IlRuntime (handle) e dal PCode (MathNet Vector<double>).

using System;

namespace CommonLib;

public static partial class Numerics
{
    /// <summary>Lunghezza incompatibile → NaN (convenzione GMBasic, mai eccezione).</summary>
    private static double[]? CheckPair(double[] a, double[] b)
        => a != null && b != null && a.Length == b.Length ? a : null;

    /// <summary>Distanza di Manhattan (L1) = Σ|a_i − b_i|.</summary>
    public static double VectorManhattan(double[] a, double[] b)
    {
        if (CheckPair(a, b) == null) return double.NaN;
        return VectorMetricsNative.Manhattan(a, b, a.Length);
    }

    /// <summary>Distanza di Chebyshev (L∞) = max_i |a_i − b_i|.</summary>
    public static double VectorChebyshev(double[] a, double[] b)
    {
        if (CheckPair(a, b) == null) return double.NaN;
        return VectorMetricsNative.Chebyshev(a, b, a.Length);
    }

    /// <summary>Distanza coseno = 1 − (a·b)/(‖a‖·‖b‖). Norma nulla → NaN.</summary>
    public static double VectorCosineDistance(double[] a, double[] b)
    {
        if (CheckPair(a, b) == null) return double.NaN;
        return VectorMetricsNative.Cosine(a, b, a.Length);
    }

    /// <summary>Distanza di Minkowski = (Σ|a_i − b_i|^p)^(1/p). p &lt;= 0 o lunghezza diversa → NaN.</summary>
    public static double VectorMinkowski(double[] a, double[] b, double p)
    {
        if (CheckPair(a, b) == null || double.IsNaN(p) || p <= 0) return double.NaN;
        return VectorMetricsNative.Minkowski(a, b, a.Length, p);
    }
}
