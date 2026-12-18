// FILE: CommonLib.Numerics.Fitting.cs
// Curve fitting: le formule (Chebyshev, Padé, polinomiale, least squares, R²) vivono nel runtime
// C (`gmb_fit_*`) e qui si chiamano via P/Invoke (`gmb_analysis_flat`), come le gambe C.
namespace CommonLib;

public static partial class Numerics
{
    public static double ChebEval(double x, double[] coef)
    {
        return AnalysisNative.ChebEval(x, coef);
    }

    public static double PadeEval(double x, double[] a, double[] b)
    {
        return AnalysisNative.PadeEval(x, a, b);
    }

    public static double PolyEval(double x, double[] coef)
    {
        return AnalysisNative.PolyEval(x, coef);
    }

    public static double PolyLs(double[] x, double[] y, int m, double[] coef)
    {
        return AnalysisNative.PolyLs(x, y, m, coef);
    }

    public static (double[] Coef, double Ssq) PolyFit(double[] x, double[] y, int m)
    {
        var coef = new double[m + 1];
        var ssq = PolyLs(x, y, m, coef);
        return (coef, ssq);
    }

    public static (double R2, double Angle) RSquared(double[] data)
    {
        return AnalysisNative.RSquared(data);
    }

    public static double RSquaredTest(double[] data)
    {
        return AnalysisNative.RSquaredTest(data);
    }
}
