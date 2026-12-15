// FILE: CommonLib.Numerics.Boost.cs
// Gradient boosting (parità gs_math.c): il training/predizione/score vive SOLO nel runtime C
// (`gmb_mv_boost_fit_alloc`, `gmb_mv_boost_predict`, `gmb_mv_boost_score` tramite
// `gmb_analysis_flat`). L'albero managed e la serializzazione del modello sono stati rimossi
// (archivio in `deprecated/commonlib/numerics/Boost.cs`).

namespace CommonLib;

public static partial class Numerics
{
    public static double[] BoostFit(double[][] X, double[] y, int engine, int nEst, double lr, int maxDepth)
    {
        var n = X.Length;
        var p = n > 0 ? X[0].Length : 0;
        if (n <= 1 || p <= 0 || engine < 0 || engine > 2 || nEst <= 0 || maxDepth < 1 || maxDepth > 20)
            return Array.Empty<double>();
        if (!(lr > 0.0 && lr <= 1.0)) lr = 0.1;
        var xFlat = new double[n * p];
        for (var i = 0; i < n; i++)
            for (var j = 0; j < p; j++)
                xFlat[i * p + j] = X[i][j];
        return BoBoostNative.BoostFit(xFlat, n, p, y, engine, nEst, lr, maxDepth);
    }

    public static double BoostPredict(double[] model, double[] x)
    {
        if (model.Length < 4 || x.Length < 1) return double.NaN;
        return BoBoostNative.BoostPredict(model, model.Length, x);
    }

    public static double BoostScore(double[] model, double[][] X, double[] y)
    {
        var n = X.Length;
        var p = n > 0 ? X[0].Length : 0;
        if (model.Length < 4 || n <= 0 || p <= 0) return double.NaN;
        var xFlat = new double[n * p];
        for (var i = 0; i < n; i++)
            for (var j = 0; j < p; j++)
                xFlat[i * p + j] = X[i][j];
        return BoBoostNative.BoostScore(model, model.Length, xFlat, n, p, y);
    }
}
