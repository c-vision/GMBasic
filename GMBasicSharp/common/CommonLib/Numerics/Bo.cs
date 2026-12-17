// FILE: CommonLib.Numerics.Bo.cs
// Bayesian optimization, gambler's ruin, inferenza causale (parità gs_math.c).
// Le formule e BoNext vivono SOLO nel runtime C (`gmb_mv_bo_*`, `gmb_mv_gambler_*`,
// `gmb_mv_ate_*` via `gmb_analysis_flat`); nessun algoritmo managed residuo.
namespace CommonLib;

public static partial class Numerics
{
    public static double BoEi(double mu, double sd, double best, double xi)
        => BoBoostNative.BoEi(mu, sd, best, xi);

    public static double BoPi(double mu, double sd, double best, double xi)
        => BoBoostNative.BoPi(mu, sd, best, xi);

    public static double BoUcb(double mu, double sd, double kappa) => BoBoostNative.BoUcb(mu, sd, kappa);

    public static (int Index, double Value) BoNext(double[] x, double[] y, double[] cand,
        double l2, double noise, double kappa)
    {
        if (x.Length < 2 || cand.Length < 1) return (-1, double.NaN);
        return BoBoostNative.BoNext(x, y, cand, l2, noise, kappa);
    }

    public static double GamblerRuinProb(double i, double N, double p)
        => BoBoostNative.GamblerProb(i, N, p);

    public static double GamblerRuinDuration(double i, double N, double p)
        => BoBoostNative.GamblerDuration(i, N, p);

    public static double AteIpw(double[] t, double[] y, double[] ps)
    {
        var n = Math.Min(t.Length, Math.Min(y.Length, ps.Length));
        if (n < 1) return double.NaN;
        return BoBoostNative.AteIpw(t, y, ps, n);
    }

    public static double AteMatching(double[] t, double[] y, double[] ps)
    {
        var n = Math.Min(t.Length, Math.Min(y.Length, ps.Length));
        if (n < 2) return double.NaN;
        return BoBoostNative.AteMatching(t, y, ps, n);
    }
}
