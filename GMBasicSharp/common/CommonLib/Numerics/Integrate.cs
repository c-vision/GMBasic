// FILE: StdLib.Numerics.Integrate.cs
// ReSharper disable CheckNamespace

namespace CommonLib;

/// <summary>
/// Quadratura numerica e solutore di ODE con parità ai nuclei scipy.integrate
/// (quad, trapezoid, cumulative_trapezoid) e scipy.integrate.solve_ivp.
/// Il calcolo vive SOLO nel runtime C (`gmb_quad_gk_tol`/`gmb_simpson_ctx`/`gmb_trapezoid`/
/// `gmb_cumtrapezoid`/`gmb_solve_ode_ctx`/`gmb_solve_ivp_rk45` via `gmb_analysis_flat`);
/// qui restano le guardie di dominio (null, lunghezze, NaN, casi banali).
/// </summary>
public static partial class Numerics
{
    /// <summary>
    /// Integrale definito adattivo con regola Gauss-Kronrod 15/7 (come scipy.quad):
    /// stima e stima dell'errore, suddivisione ricorsiva fino a <paramref name="tol"/>
    /// o profondità massima. Adatto a integrandi lisci su intervalli finiti.
    /// </summary>
    public static double IntegrateQuad(Func<double, double> f, double a, double b, double tol = 1e-12)
    {
        if (f == null) throw new ArgumentNullException(nameof(f));
        switch (AnalysisNative.CheckInterval(a, b))
        {
            case 1: return double.NaN;
            case 2: return 0.0;
        }
        return IntegrateNative.Quad(f, a, b, tol);
    }

    /// <summary>Stima dell'errore (per diagnostica).</summary>
    public static double IntegrateQuadError(Func<double, double> f, double a, double b, double tol = 1e-12)
    {
        if (f == null) return 0.0;
        if (AnalysisNative.CheckInterval(a, b) == 2) return 0.0;
        return IntegrateNative.QuadError(f, a, b, tol);
    }

    /// <summary>
    /// Integrale definito con la regola di Simpson composita su n pannelli pari.
    /// (scipy: quad/romberg come riferimento; Simpson è la regola classica a pannelli pari.)
    /// </summary>
    public static double IntegrateSimpson(Func<double, double> f, double a, double b, int n = 256)
    {
        if (f == null) throw new ArgumentNullException(nameof(f));
        switch (AnalysisNative.CheckInterval(a, b))
        {
            case 1: return double.NaN;
            case 2: return 0.0;
        }
        return IntegrateNative.Simpson(f, a, b, n);
    }

    /// <summary>
    /// Integrale trapezoidale di una funzione campionata (scipy.integrate.trapezoid):
    /// y campioni e relative ascisse x (stessa lunghezza).
    /// </summary>
    public static double IntegrateTrapezoid(double[] y, double[] x)
    {
        switch (AnalysisNative.CheckPairShape(y, y?.Length ?? 0, x, x?.Length ?? 0, 2))
        {
            case 1: throw new ArgumentNullException();
            case 2: throw new ArgumentException("y e x devono avere la stessa lunghezza.");
            case 3: return 0.0;
        }
        return IntegrateNative.Trapezoid(y, x, y.Length);
    }

    /// <summary>
    /// Integrale trapezoidale cumulativo (scipy.integrate.cumulative_trapezoid):
    /// restituisce n-1 valori (default scipy initial=None).
    /// </summary>
    public static double[] IntegrateCumulativeTrapezoid(double[] y, double[] x)
    {
        switch (AnalysisNative.CheckPairShape(y, y?.Length ?? 0, x, x?.Length ?? 0, 2))
        {
            case 1: throw new ArgumentNullException();
            case 2: throw new ArgumentException("y e x devono avere la stessa lunghezza.");
            case 3: return Array.Empty<double>();
        }
        return IntegrateNative.CumulativeTrapezoid(y, x);
    }

    /// <summary>
    /// Solutore ODE del primo ordine dy/dt = f(t, y) con Runge-Kutta a 4 stadi a passo
    /// fisso (scipy.integrate.solve_ivp per problemi non stiff). Restituisce y(t) sugli
    /// n+1 punti uniformi da t0 a t1.
    /// </summary>
    public static double[] SolveOde(Func<double, double, double> f, double y0, double t0, double t1, int steps)
    {
        if (f == null) throw new ArgumentNullException(nameof(f));
        if (steps < 1) steps = 1;
        if (t0 == t1) return new[] { y0 };
        return IntegrateNative.SolveOde(f, y0, t0, t1, steps);
    }

    /// <summary>scipy.integrate.solve_ivp (method RK45) — ODE adattiva Dormand-Prince.
    /// Ritorna la traiettoria come matrice [n+1, ydim+1]: colonna 0 = t, colonne 1..ydim = y.</summary>
    public static double[,] SolveIvpk45(Func<double, double[], double[]> f, double[] y0, double t0, double t1,
        double rtol = 1e-6, double atol = 1e-9)
        => IntegrateNative.SolveIvp(f, y0, t0, t1, rtol, atol);
}
