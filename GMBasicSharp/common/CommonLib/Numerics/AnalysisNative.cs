// FILE: CommonLib.Numerics.AnalysisNative.cs
// ANALISI / REGRESSIONE: le gambe MANAGED (IL/PCodeVM) chiamano il runtime C via P/Invoke.
//
// PERCHÉ. `Advanced.cs` calcolava in C# (MathNet o formule inline) le stesse grandezze che
// `gmb_math.c` calcola per VM/C e C99Native. Qui il managed chiama la lib `gmb_analysis_flat`
// (inoltro puro ai kernel): una sola fonte numerica, stessi valori sulle 4 gambe.
//
// OWNERSHIP. `gmb_anf_yule_walker`/`gmb_anf_ma_coefficients` allocano nel runtime: qui si copia e
// si libera con `free`. ERRORI. Le validazioni restano nel chiamante; lib assente →
// `DllNotFoundException` (nessun fallback al C#).

using System;
using System.Runtime.InteropServices;

namespace CommonLib;

internal static class AnalysisNative
{
    private const string Lib = "gmb_analysis_flat";

    [DllImport(Lib, EntryPoint = "gmb_anf_euclidean_distance_squared", CallingConvention = CallingConvention.Cdecl)]
    private static extern double NativeEuclideanDistanceSquared(double[] a, double[] b, int n);
    [DllImport(Lib, EntryPoint = "gmb_anf_linear_regression_min", CallingConvention = CallingConvention.Cdecl)]
    private static extern void NativeLinearRegressionMin(double[] x, int nx, double[] y, int ny,
        out double slope, out double intercept, out double r2);
    [DllImport(Lib, EntryPoint = "gmb_anf_yule_walker", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr NativeYuleWalker(double[] acf, int n, int p, out long outLen);
    [DllImport(Lib, EntryPoint = "gmb_anf_ma_coefficients", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr NativeMaCoefficients(double[] residuals, int n, int q, out long outLen);
    [DllImport(Lib, EntryPoint = "gmb_anf_min_semivariance", CallingConvention = CallingConvention.Cdecl)]
    private static extern double NativeMinSemiVariance(double[] returns, int n, double threshold);

    // ── Descrittive (Stats.cs) ─────────────────────────────────────────────────────────────
    [DllImport(Lib, EntryPoint = "gmb_anf_mean", CallingConvention = CallingConvention.Cdecl)]
    private static extern double NativeMean(double[] a, int n);
    [DllImport(Lib, EntryPoint = "gmb_anf_median", CallingConvention = CallingConvention.Cdecl)]
    private static extern double NativeMedian(double[] a, int n);
    [DllImport(Lib, EntryPoint = "gmb_anf_variance", CallingConvention = CallingConvention.Cdecl)]
    private static extern double NativeVariance(double[] a, int n);
    [DllImport(Lib, EntryPoint = "gmb_anf_stddev", CallingConvention = CallingConvention.Cdecl)]
    private static extern double NativeStdDev(double[] a, int n);
    [DllImport(Lib, EntryPoint = "gmb_anf_skewness", CallingConvention = CallingConvention.Cdecl)]
    private static extern double NativeSkewness(double[] a, int n);
    [DllImport(Lib, EntryPoint = "gmb_anf_kurtosis", CallingConvention = CallingConvention.Cdecl)]
    private static extern double NativeKurtosis(double[] a, int n);
    [DllImport(Lib, EntryPoint = "gmb_anf_correlation", CallingConvention = CallingConvention.Cdecl)]
    private static extern double NativeCorrelation(double[] x, double[] y, int n);
    [DllImport(Lib, EntryPoint = "gmb_anf_min", CallingConvention = CallingConvention.Cdecl)]
    private static extern double NativeMin(double[] a, int n);
    [DllImport(Lib, EntryPoint = "gmb_anf_max", CallingConvention = CallingConvention.Cdecl)]
    private static extern double NativeMax(double[] a, int n);
    [DllImport(Lib, EntryPoint = "gmb_anf_percentile", CallingConvention = CallingConvention.Cdecl)]
    private static extern double NativePercentile(double[] a, int n, double percent);
    [DllImport(Lib, EntryPoint = "gmb_anf_percentile_fraction", CallingConvention = CallingConvention.Cdecl)]
    private static extern double NativePercentileFraction(double[] a, int n, double fraction);
    [DllImport(Lib, EntryPoint = "gmb_anf_mad", CallingConvention = CallingConvention.Cdecl)]
    private static extern double NativeMad(double[] a, int n);

    // ── Fitting ────────────────────────────────────────────────────────────────────────────
    internal static double ChebEval(double x, double[] coef) => NativeChebEval(x, coef, coef.Length);
    internal static double PadeEval(double x, double[] a, double[] b) => NativePadeEval(x, a, a.Length, b, b.Length);
    internal static double PolyEval(double x, double[] coef) => NativePolyEval(x, coef, coef.Length - 1);
    internal static double PolyLs(double[] x, double[] y, int m, double[] coef)
        => NativePolyLsMin(x, x.Length, y, y.Length, m, coef);
    internal static (double R2, double Angle) RSquared(double[] data)
    {
        NativeRSquared(data, data.Length, out var r2, out var angle);
        return (r2, angle);
    }
    internal static double RSquaredTest(double[] data) => NativeRSquaredTest(data, data.Length);

    // ── signal/fft: spostati nel pacchetto `signal` (SIGNAL.WELCH/RFFT/IRFFT), 2026-11-23 ────

    // ── Import delle funzioni native (Fitting, signal/fft, RMT/SVM) ────────────────────────
    [DllImport(Lib, EntryPoint = "gmb_anf_cheb_eval", CallingConvention = CallingConvention.Cdecl)]
    private static extern double NativeChebEval(double x, double[] coef, int m);
    [DllImport(Lib, EntryPoint = "gmb_anf_pade_eval", CallingConvention = CallingConvention.Cdecl)]
    private static extern double NativePadeEval(double x, double[] a, int na, double[] b, int nb);
    [DllImport(Lib, EntryPoint = "gmb_anf_poly_eval", CallingConvention = CallingConvention.Cdecl)]
    private static extern double NativePolyEval(double x, double[] coef, int m);
    [DllImport(Lib, EntryPoint = "gmb_anf_poly_ls", CallingConvention = CallingConvention.Cdecl)]
    private static extern double NativePolyLs(double[] x, double[] y, int n, int m, double[] coef);
    [DllImport(Lib, EntryPoint = "gmb_anf_poly_ls_min", CallingConvention = CallingConvention.Cdecl)]
    private static extern double NativePolyLsMin(double[] x, int nx, double[] y, int ny, int m, double[] coef);
    [DllImport(Lib, EntryPoint = "gmb_anf_rsquared", CallingConvention = CallingConvention.Cdecl)]
    private static extern void NativeRSquared(double[] data, int n, out double r2, out double angle);
    [DllImport(Lib, EntryPoint = "gmb_anf_rsquared_test", CallingConvention = CallingConvention.Cdecl)]
    private static extern double NativeRSquaredTest(double[] data, int n);
    [DllImport(Lib, EntryPoint = "gmb_anf_rmt_lambda_plus", CallingConvention = CallingConvention.Cdecl)]
    private static extern double NativeRmtLambdaPlus(int n, int T, double sigma2);
    [DllImport(Lib, EntryPoint = "gmb_anf_rmt_lambda_minus", CallingConvention = CallingConvention.Cdecl)]
    private static extern double NativeRmtLambdaMinus(int n, int T, double sigma2);
    [DllImport(Lib, EntryPoint = "gmb_anf_rmt_coherence", CallingConvention = CallingConvention.Cdecl)]
    private static extern double NativeRmtCoherence(double[] v, int n);
    [DllImport(Lib, EntryPoint = "gmb_anf_rmt_spectral_norm", CallingConvention = CallingConvention.Cdecl)]
    private static extern double NativeRmtSpectralNorm(double[] a, int n);
    [DllImport(Lib, EntryPoint = "gmb_anf_rmt_davis_kahan", CallingConvention = CallingConvention.Cdecl)]
    private static extern double NativeRmtDavisKahan(double eNorm, double gap);
    [DllImport(Lib, EntryPoint = "gmb_anf_rmt_principal_angle", CallingConvention = CallingConvention.Cdecl)]
    private static extern double NativeRmtPrincipalAngle(double[] u, double[] v, int n);
    [DllImport(Lib, EntryPoint = "gmb_anf_rmt_principal_angle_min", CallingConvention = CallingConvention.Cdecl)]
    private static extern double NativeRmtPrincipalAngleMin(double[] u, int nu, double[] v, int nv);
    [DllImport(Lib, EntryPoint = "gmb_anf_rmt_tightness", CallingConvention = CallingConvention.Cdecl)]
    private static extern double NativeRmtTightness(double observed, double bound);
    [DllImport(Lib, EntryPoint = "gmb_anf_svm_fit", CallingConvention = CallingConvention.Cdecl)]
    private static extern void NativeSvmFit(double[] x, double[] y, int n, int d, int k,
        double c, int maxIter, double[] w);
    [DllImport(Lib, EntryPoint = "gmb_anf_svm_predict", CallingConvention = CallingConvention.Cdecl)]
    private static extern int NativeSvmPredict(double[] w, double[] x, int d, int k);

    [DllImport(Lib, EntryPoint = "gmb_anf_check_array", CallingConvention = CallingConvention.Cdecl)]
    private static extern int NativeCheckArray(double[]? a, int n, int minLen);
    [DllImport(Lib, EntryPoint = "gmb_anf_check_correlation", CallingConvention = CallingConvention.Cdecl)]
    private static extern int NativeCheckCorrelation(double[]? a, int na, double[]? b, int nb);
    [DllImport(Lib, EntryPoint = "gmb_anf_check_fraction", CallingConvention = CallingConvention.Cdecl)]
    private static extern int NativeCheckFraction(double fraction);
    [DllImport(Lib, EntryPoint = "gmb_anf_check_same_len", CallingConvention = CallingConvention.Cdecl)]
    private static extern int NativeCheckSameLen(int a, int b);
    [DllImport(Lib, EntryPoint = "gmb_anf_check_anova", CallingConvention = CallingConvention.Cdecl)]
    private static extern int NativeCheckAnova(int k, int[]? sizes);
    [DllImport(Lib, EntryPoint = "gmb_anf_check_zero", CallingConvention = CallingConvention.Cdecl)]
    private static extern int NativeCheckZero(double v);
    [DllImport(Lib, EntryPoint = "gmb_anf_check_interval", CallingConvention = CallingConvention.Cdecl)]
    private static extern int NativeCheckInterval(double a, double b);
    [DllImport(Lib, EntryPoint = "gmb_anf_check_pair_shape", CallingConvention = CallingConvention.Cdecl)]
    private static extern int NativeCheckPairShape(double[]? a, int na, double[]? b, int nb, int minLen);
    [DllImport(Lib, EntryPoint = "gmb_anf_check_svm", CallingConvention = CallingConvention.Cdecl)]
    private static extern int NativeCheckSvm(int n, int d, int k, double c, int maxIter);
    [DllImport(Lib, EntryPoint = "gmb_anf_check_rmt_spectral", CallingConvention = CallingConvention.Cdecl)]
    private static extern int NativeCheckRmtSpectral(int n, int len);
    [DllImport(Lib, EntryPoint = "gmb_anf_check_mv_dim", CallingConvention = CallingConvention.Cdecl)]
    private static extern int NativeCheckMvDim(int d, int locLen, int covLen);
    [DllImport(Lib, EntryPoint = "gmb_anf_check_mv_student", CallingConvention = CallingConvention.Cdecl)]
    private static extern int NativeCheckMvStudent(double nu, int d, int locLen, int covLen);

    [DllImport(Lib, EntryPoint = "gmb_anf_adf_test", CallingConvention = CallingConvention.Cdecl)]
    private static extern int NativeAdfTest(double[] y, int n, out double statistic, out double pvalue);

    [DllImport(Lib, EntryPoint = "gmb_anf_arima_nd", CallingConvention = CallingConvention.Cdecl)]
    private static extern int NativeArimaNd(int n, int d);
    [DllImport(Lib, EntryPoint = "gmb_anf_arima_fit", CallingConvention = CallingConvention.Cdecl)]
    private static extern int NativeArimaFit(double[]? y, int n, int p, int d, int q,
        double[] ar, double[] ma, out double aic, [Out] double[] fitted, int fittedCap);

    [DllImport(Lib, EntryPoint = "gmb_anf_anova", CallingConvention = CallingConvention.Cdecl)]
    private static extern int NativeAnova(double[] groups, int[] sizes, int k,
        out double f, out double p, out double ssb, out double ssw);

    [DllImport(Lib, EntryPoint = "gmb_anf_autocorrelation", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr NativeAutocorrelation(double[] x, int n, int maxLag, out long outLen);

    [DllImport(Lib, EntryPoint = "gmb_anf_subtract_row_vector", CallingConvention = CallingConvention.Cdecl)]
    private static extern int NativeSubtractRowVector(double[] matrix, int rows, int cols,
        double[] vec, double[] outFlat);

    [DllImport(Lib, EntryPoint = "gmb_anf_holt_winters", CallingConvention = CallingConvention.Cdecl)]
    private static extern int NativeHoltWinters(double[]? y, int n, double alpha, double beta,
        double gamma, int period, [Out] double[] fitted, int fittedN, out double mse,
        [Out] double[]? forecast, int horizon);

    [DllImport(Lib, EntryPoint = "gmb_anf_pca", CallingConvention = CallingConvention.Cdecl)]
    private static extern int NativePca(double[] data, int m, int n,
        [Out] double[] eigenvals, [Out] double[] eigenvecs);

    [DllImport(Lib, EntryPoint = "gmb_anf_cholesky_solve", CallingConvention = CallingConvention.Cdecl)]
    private static extern int NativeCholeskySolve(double[] a, double[] b, int n, [Out] double[] x);

    [DllImport(Lib, EntryPoint = "gmb_anf_rolling_regression_alloc", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr NativeRollingRegressionAlloc(double[] x, int nx, double[] y, int ny,
        int window, out int outLen);

    [DllImport(Lib, EntryPoint = "gmb_anf_outliers", CallingConvention = CallingConvention.Cdecl)]
    private static extern int NativeOutliers(double[] data, int n, double threshold,
        [Out] double[] outIdx, int outCap);

    [DllImport(Lib, EntryPoint = "gmb_anf_max_drawdown", CallingConvention = CallingConvention.Cdecl)]
    private static extern double NativeMaxDrawdown(double[] r, int n);

    [DllImport(Lib, EntryPoint = "gmb_anf_conditional_var", CallingConvention = CallingConvention.Cdecl)]
    private static extern double NativeConditionalVaR(double[] r, int n, double confidence);

    [DllImport(Lib, EntryPoint = "gmb_anf_check_kmeans", CallingConvention = CallingConvention.Cdecl)]
    private static extern int NativeCheckKmeans(int n, int k);
    [DllImport(Lib, EntryPoint = "gmb_anf_kmeans", CallingConvention = CallingConvention.Cdecl)]
    private static extern int NativeKMeans(double[] data, int n, int k, int maxIter,
        [Out] double[] centroids, int cap);

    [DllImport(Lib, EntryPoint = "gmb_anf_mv_gauss_logpdf", CallingConvention = CallingConvention.Cdecl)]
    private static extern double NativeMvGaussLogPdf(int d, double[] x, double[] loc, double[] cov);

    [DllImport(Lib, EntryPoint = "gmb_anf_mv_gauss_pdf", CallingConvention = CallingConvention.Cdecl)]
    private static extern double NativeMvGaussPdf(int d, double[] x, double[] loc, double[] cov);

    [DllImport(Lib, EntryPoint = "gmb_anf_mv_student_pdf", CallingConvention = CallingConvention.Cdecl)]
    private static extern double NativeMvStudentPdf(int d, double[] x, double[] loc, double[] cov, double nu);

    [DllImport(Lib, EntryPoint = "gmb_anf_copula_clayton_cdf", CallingConvention = CallingConvention.Cdecl)]
    private static extern double NativeCopulaClayton(double u, double v, double theta);

    [DllImport(Lib, EntryPoint = "gmb_anf_copula_gumbel_cdf", CallingConvention = CallingConvention.Cdecl)]
    private static extern double NativeCopulaGumbel(double u, double v, double theta);

    [DllImport(Lib, EntryPoint = "gmb_anf_copula_frank_cdf", CallingConvention = CallingConvention.Cdecl)]
    private static extern double NativeCopulaFrank(double u, double v, double theta);

    /* i buffer dei risultati sono allocati dal runtime: vanno liberati con `free` */
    [DllImport("libc", EntryPoint = "free", CallingConvention = CallingConvention.Cdecl)]
    private static extern void libc_free(IntPtr p);

    private static double[] Take(IntPtr p, long len, int kind)
    {
        try
        {
            if (len <= 0) return [];
            if (p == IntPtr.Zero)
                throw new InvalidOperationException(MathNative.ErrorText(kind));
            var outArr = new double[len];
            Marshal.Copy(p, outArr, 0, (int)len);
            return outArr;
        }
        finally
        {
            if (p != IntPtr.Zero)
            {
                try { libc_free(p); } catch { /* piattaforma senza libc: buffer perso, non fatale */ }
            }
        }
    }

    internal static double EuclideanDistanceSquared(double[] a, double[] b)
        => NativeEuclideanDistanceSquared(a, b, a.Length);

    internal static (double slope, double intercept, double rSquared) LinearRegression(double[] x, double[] y)
    {
        NativeLinearRegressionMin(x, x.Length, y, y.Length, out var slope, out var intercept, out var r2);
        return (slope, intercept, r2);
    }

    internal static double[] YuleWalker(double[] acf, int p)
        => Take(NativeYuleWalker(acf, acf.Length, p, out var len), len, 51);

    internal static double[] MaCoefficients(double[] residuals, int q)
        => Take(NativeMaCoefficients(residuals, residuals.Length, q, out var len), len, 52);

    internal static double MinSemiVariance(double[] returns, double threshold)
        => NativeMinSemiVariance(returns, returns.Length, threshold);

    // ── Descrittive (Stats.cs) ─────────────────────────────────────────────────────────────

    internal static double Mean(double[] a) => NativeMean(a, a.Length);
    internal static double Median(double[] a) => NativeMedian(a, a.Length);
    internal static double Variance(double[] a) => NativeVariance(a, a.Length);
    internal static double StdDev(double[] a) => NativeStdDev(a, a.Length);
    internal static double Skewness(double[] a) => NativeSkewness(a, a.Length);
    internal static double Kurtosis(double[] a) => NativeKurtosis(a, a.Length);
    internal static double Correlation(double[] x, double[] y) => NativeCorrelation(x, y, x.Length);
    internal static double Min(double[] a) => NativeMin(a, a.Length);
    internal static double Max(double[] a) => NativeMax(a, a.Length);
    /// <summary>`percent` è in percentuale 0..100 (il chiamante arrotonda la frazione come prima).</summary>
    internal static double PercentilePercent(double[] a, double percent) => NativePercentile(a, a.Length, percent);
    internal static double PercentileFraction(double[] a, double fraction) => NativePercentileFraction(a, a.Length, fraction);
    internal static double Mad(double[] a) => NativeMad(a, a.Length);

    // ── RMT e SVM ──────────────────────────────────────────────────────────────────────────
    internal static double RmtLambdaPlus(int n, int t, double sigma2) => NativeRmtLambdaPlus(n, t, sigma2);
    internal static double RmtLambdaMinus(int n, int t, double sigma2) => NativeRmtLambdaMinus(n, t, sigma2);
    internal static double RmtCoherence(double[] v) => NativeRmtCoherence(v, v.Length);
    internal static double RmtSpectralNorm(double[] a, int n) => NativeRmtSpectralNorm(a, n);
    internal static double RmtDavisKahan(double eNorm, double gap) => NativeRmtDavisKahan(eNorm, gap);
    internal static double RmtPrincipalAngle(double[] u, double[] v) => NativeRmtPrincipalAngleMin(u, u.Length, v, v.Length);
    internal static double RmtTightness(double observed, double bound) => NativeRmtTightness(observed, bound);

    /// <summary>Perceptron multi-classe: `w` (k·d) è preallocato dal chiamante.</summary>
    internal static int CheckArray(double[]? a, int n, int minLen) => NativeCheckArray(a, n, minLen);
    internal static int CheckCorrelation(double[]? a, int na, double[]? b, int nb)
        => NativeCheckCorrelation(a, na, b, nb);
    internal static int CheckFraction(double fraction) => NativeCheckFraction(fraction);
    internal static int CheckSameLen(int a, int b) => NativeCheckSameLen(a, b);
    internal static int CheckAnova(int k, int[]? sizes) => NativeCheckAnova(k, sizes);
    internal static int CheckZero(double v) => NativeCheckZero(v);
    internal static int CheckInterval(double a, double b) => NativeCheckInterval(a, b);
    internal static int CheckPairShape(double[]? a, int na, double[]? b, int nb, int minLen)
        => NativeCheckPairShape(a, na, b, nb, minLen);
    internal static int CheckSvm(int n, int d, int k, double c, int maxIter)
        => NativeCheckSvm(n, d, k, c, maxIter);
    internal static int CheckRmtSpectral(int n, int len) => NativeCheckRmtSpectral(n, len);
    internal static int CheckMvDim(int d, int locLen, int covLen) => NativeCheckMvDim(d, locLen, covLen);
    internal static int CheckMvStudent(double nu, int d, int locLen, int covLen)
        => NativeCheckMvStudent(nu, d, locLen, covLen);

    internal static void SvmFit(double[] xFlat, double[] y, int n, int d, int k, double c, int maxIter, double[] w)
        => NativeSvmFit(xFlat, y, n, d, k, c, maxIter, w);

    internal static int SvmPredict(double[] w, double[] x, int d, int k) => NativeSvmPredict(w, x, d, k);

    internal static (double Statistic, double PValue) AdfTest(double[] y)
    {
        if (NativeAdfTest(y, y.Length, out var stat, out var pvalue) == 0)
            throw new InvalidOperationException(MathNative.ErrorText(54));
        return (stat, pvalue);
    }

    internal static (double[] ArCoeffs, double[] MaCoeffs, double Aic, double[] Fitted) ArimaFit(
        double[]? y, int p, int d, int q)
    {
        var ar = new double[p];
        var ma = new double[q];
        var n = y?.Length ?? 0;
        var nd = NativeArimaNd(n, d);
        if (nd < 0) return (ar, ma, 0.0, Array.Empty<double>());
        var fitted = new double[nd];
        var rc = NativeArimaFit(y, n, p, d, q, ar, ma, out var aic, fitted, fitted.Length);
        if (rc != 0)
        {
            aic = 0.0;
            Array.Clear(fitted, 0, fitted.Length);
        }
        return (ar, ma, aic, fitted);
    }

    internal static (double F, double P, double SsBetween, double SsWithin) Anova(
        double[] groups, int[] sizes, int k)
    {
        if (NativeAnova(groups, sizes, k, out var f, out var p, out var ssb, out var ssw) == 0)
            throw new InvalidOperationException(MathNative.ErrorText(55));
        return (f, p, ssb, ssw);
    }

    internal static double[] Autocorrelation(double[] x, int maxLag)
        => Take(NativeAutocorrelation(x, x.Length, maxLag, out var len), len, 53);

    internal static double[] SubtractRowVector(double[] matrix, int rows, int cols, double[] vec)
    {
        var outFlat = new double[rows * cols];
        if (NativeSubtractRowVector(matrix, rows, cols, vec, outFlat) == 0)
            throw new InvalidOperationException(MathNative.ErrorText(56));
        return outFlat;
    }

    internal static (double[] Fitted, double[] Forecast, double Mse) HoltWinters(double[]? series,
        int seasonalPeriod, double alpha, double beta, double gamma, int horizon)
    {
        var n = series?.Length ?? 0;
        var fitted = new double[n];
        var forecast = horizon > 0 ? new double[horizon] : Array.Empty<double>();
        var r = NativeHoltWinters(series, n, alpha, beta, gamma, seasonalPeriod,
            fitted, fitted.Length, out var mse, horizon > 0 ? forecast : null, horizon);
        if (r == 0)
            throw new InvalidOperationException(MathNative.ErrorText(57));
        return (fitted, forecast, mse);
    }

    internal static (double[] EigenValues, double[,] EigenVectors) Pca(double[,] data)
    {
        var m = data.GetLength(0);
        var n = data.GetLength(1);
        var flat = new double[m * n];
        for (var i = 0; i < m; i++)
            for (var j = 0; j < n; j++)
                flat[i * n + j] = data[i, j];
        var eigs = new double[n];
        var vecs = new double[n * n];
        if (NativePca(flat, m, n, eigs, vecs) == 0)
            throw new InvalidOperationException(MathNative.ErrorText(58));
        var eigenvecs = new double[n, n];
        for (var i = 0; i < n; i++)
            for (var j = 0; j < n; j++)
                eigenvecs[i, j] = vecs[i * n + j];
        return (eigs, eigenvecs);
    }

    internal static double[]? CholeskySolve(double[,] a, double[] b)
    {
        var n = a.GetLength(0);
        if (n != a.GetLength(1) || n != b.Length) return null;
        var flat = new double[n * n];
        for (var i = 0; i < n; i++)
            for (var j = 0; j < n; j++)
                flat[i * n + j] = a[i, j];
        var x = new double[n];
        return NativeCholeskySolve(flat, b, n, x) != 0 ? x : null;
    }

    internal static double[] RollingRegression(double[] x, double[] y, int window)
    {
        var p = NativeRollingRegressionAlloc(x, x.Length, y, y.Length, window, out var len);
        if (len < 0)
        {
            if (p != IntPtr.Zero)
            {
                try { libc_free(p); } catch { /* piattaforma senza libc */ }
            }
            throw new InvalidOperationException(MathNative.ErrorText(59));
        }
        return Take(p, len, 59);
    }

    internal static double[] Outliers(double[] data, double threshold)
    {
        var idx = new double[data.Length];
        var cnt = NativeOutliers(data, data.Length, threshold, idx, idx.Length);
        if (cnt <= 0) return Array.Empty<double>();
        Array.Resize(ref idx, cnt);
        return idx;
    }

    internal static double MaxDrawdown(double[] r) => NativeMaxDrawdown(r, r.Length);

    internal static double ConditionalVaR(double[] r, double confidence)
        => NativeConditionalVaR(r, r.Length, confidence);

    internal static int CheckKmeans(int n, int k) => NativeCheckKmeans(n, k);

    internal static double[] KMeans(double[] data, int k, int maxIterations)
    {
        var centroids = new double[k];
        if (NativeKMeans(data, data.Length, k, maxIterations, centroids, k) == 0)
            throw new InvalidOperationException(MathNative.ErrorText(60));
        return centroids;
    }

    internal static double MvGaussLogPdf(double[] x, double[] loc, double[] cov)
        => NativeMvGaussLogPdf(x.Length, x, loc, cov);

    internal static double MvGaussPdf(double[] x, double[] loc, double[] cov)
        => NativeMvGaussPdf(x.Length, x, loc, cov);

    internal static double MvStudentPdf(double[] x, double[] loc, double[] cov, double nu)
        => NativeMvStudentPdf(x.Length, x, loc, cov, nu);

    internal static double CopulaClaytonCdf(double u, double v, double theta) => NativeCopulaClayton(u, v, theta);
    internal static double CopulaGumbelCdf(double u, double v, double theta) => NativeCopulaGumbel(u, v, theta);
    internal static double CopulaFrankCdf(double u, double v, double theta) => NativeCopulaFrank(u, v, theta);
}
