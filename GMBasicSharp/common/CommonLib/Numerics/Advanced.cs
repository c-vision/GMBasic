// FILE: StdLib.Numerics.Advanced.cs
// ReSharper disable CheckNamespace

using MathNet.Numerics.LinearAlgebra;
// ReSharper disable InconsistentNaming

namespace CommonLib;

public static partial class Numerics
{
    /// <summary>
    /// Calcola la distanza euclidea quadratica tra due punti nello spazio n-dimensionale.
    /// Utile come metrica di similarità in algoritmi di clustering e nearest neighbor.
    /// </summary>
    /// <param name="p1">Primo punto (array di coordinate).</param>
    /// <param name="p2">Secondo punto (stessa dimensionalità di <paramref name="p1"/>).</param>
    /// <returns>Distanza quadratica Σ(p₁ᵢ − p₂ᵢ)².</returns>
    /// <exception cref="ArgumentException">Se i punti hanno dimensionalità diversa.</exception>
    /// <example>
    /// double d = Numerics.EuclideanDistanceSquared(
    ///     new[] { 1.0, 2.0 },
    ///     new[] { 4.0, 6.0 });
    /// // d = (1-4)² + (2-6)² = 9 + 16 = 25
    /// </example>
    public static double EuclideanDistanceSquared(double[] p1, double[] p2)
    {
        if (p1.Length != p2.Length)
            throw new ArgumentException("I punti devono avere la stessa dimensionalità.");
        return AnalysisNative.EuclideanDistanceSquared(p1, p2);
    }

    /// <summary>
    /// Esegue il fitting e la previsione con il modello Holt-Winters
    /// (smoothing esponenziale con trend e stagionalità).
    /// </summary>
    /// <param name="series">Serie storica di input.</param>
    /// <param name="seasonalPeriod">Lunghezza del periodo stagionale (es. 12 per dati mensili).</param>
    /// <param name="alpha">Parametro di smoothing del livello (0-1).</param>
    /// <param name="beta">Parametro di smoothing del trend (0-1).</param>
    /// <param name="gamma">Parametro di smoothing della stagionalità (0-1).</param>
    /// <param name="horizon">Numero di passi futuri da prevedere (default: 0).</param>
    /// <returns>Tupla <c>(fitted, forecast, mse)</c>: <c>fitted</c> è il fit in-sample sull'intera
    /// serie storica (lunghezza <c>series.Length</c>, zero per gli indici prima di
    /// <paramref name="seasonalPeriod"/>, dove il modello non ha ancora abbastanza storia per
    /// stimare la componente stagionale); <c>forecast</c> è un array di lunghezza
    /// <paramref name="horizon"/> con le previsioni FUTURE oltre la fine della serie; <c>mse</c>
    /// è l'errore quadratico medio sul periodo di fitting.</returns>
    /// <example>
    /// var (fitted, forecast, mse) = Numerics.HoltWintersFit(
    ///     series, seasonalPeriod: 12,
    ///     alpha: 0.5, beta: 0.1, gamma: 0.3,
    ///     horizon: 6);
    /// </example>
    public static (double[] fitted, double[] forecast, double mse) HoltWintersFit(
        double[] series, int seasonalPeriod,
        double alpha, double beta, double gamma, int horizon = 0)
    {
        if (series == null) series = Array.Empty<double>();
        return AnalysisNative.HoltWinters(series, seasonalPeriod, alpha, beta, gamma, horizon);
    }

    /// <summary>
    /// Calcola la funzione di autocorrelazione (ACF) di una serie fino a un lag massimo.
    /// </summary>
    /// <param name="series">Serie temporale di input.</param>
    /// <param name="maxLag">Numero massimo di lag da calcolare.</param>
    /// <returns>Array di coefficienti di autocorrelazione per lag 0..maxLag.</returns>
    /// <example>
    /// double[] acf = Numerics.AutoCorrelation(series, maxLag: 20);
    /// </example>
    public static double[] AutoCorrelation(double[] series, int maxLag)
    {
        if (series.Length <= 1 || maxLag < 0) return [];
        return AnalysisNative.Autocorrelation(series, Math.Min(maxLag, series.Length - 1));
    }

    /// <summary>
    /// Risolve le equazioni di Yule-Walker per stimare i coefficienti
    /// di un modello autoregressivo AR(p) a partire dall'ACF.
    /// </summary>
    /// <param name="acf">Funzione di autocorrelazione (lag 0..p).</param>
    /// <param name="p">Ordine del modello AR.</param>
    /// <returns>Array di lunghezza <paramref name="p"/> con i coefficienti AR stimati.</returns>
    /// <exception cref="ArgumentException">Se l'ACF è troppo corta per l'ordine richiesto.</exception>
    /// <exception cref="InvalidOperationException">Se il sistema di equazioni non può essere risolto.</exception>
    /// <example>
    /// double[] arCoeffs = Numerics.YuleWalker(acf, p: 2);
    /// </example>
    public static double[] YuleWalker(double[] acf, int p)
    {
        if (p == 0) return [];
        if (acf == null || acf.Length < p + 1)
            throw new ArgumentException("ACF troppo corto per l'ordine AR specificato.");

        return AnalysisNative.YuleWalker(acf, p);
    }

    /// <summary>
    /// Stima i coefficienti di un modello a media mobile MA(q) a partire
    /// dall'autocorrelazione dei residui.
    /// </summary>
    /// <param name="residuals">Array dei residui del modello.</param>
    /// <param name="q">Ordine del modello MA.</param>
    /// <returns>Array di lunghezza <paramref name="q"/> con i coefficienti MA stimati.</returns>
    /// <example>
    /// double[] maCoeffs = Numerics.MaCoefficients(residuals, q: 2);
    /// </example>
    public static double[] MaCoefficients(double[] residuals, int q)
    {
        if (q == 0 || residuals.Length <= q) return [];
        return AnalysisNative.MaCoefficients(residuals, q);
    }

    /// <summary>
    /// Sottrae un vettore riga da ogni riga di una matrice.
    /// Operazione equivalente a centrare i dati sottraendo la media.
    /// </summary>
    /// <param name="matrix">Matrice di input <c>m × n</c>.</param>
    /// <param name="rowVector">Vettore riga di lunghezza <c>n</c> da sottrarre.</param>
    /// <returns>Nuova matrice con lo stesso numero di righe e colonne, dove ogni riga è stata ridotta di <paramref name="rowVector"/>.</returns>
    /// <exception cref="ArgumentException">Se il numero di colonne della matrice non corrisponde alla lunghezza del vettore.</exception>
    /// <example>
    /// var centered = Numerics.SubtractRowVector(dataMatrix, meanVector);
    /// </example>
    public static Matrix<double> SubtractRowVector(Matrix<double> matrix, Vector<double> rowVector)
    {
        if (matrix.ColumnCount != rowVector.Count)
        {
            throw new ArgumentException(
                "Il numero di colonne della matrice deve corrispondere alla lunghezza del vettore da sottrarre.");
        }
        var rows = matrix.RowCount;
        var cols = matrix.ColumnCount;
        var flat = new double[rows * cols];
        for (var r = 0; r < rows; r++)
            for (var c = 0; c < cols; c++)
                flat[r * cols + c] = matrix[r, c];
        var vec = new double[cols];
        for (var c = 0; c < cols; c++) vec[c] = rowVector[c];
        var outFlat = AnalysisNative.SubtractRowVector(flat, rows, cols, vec);
        var result = Matrix<double>.Build.Dense(rows, cols);
        for (var r = 0; r < rows; r++)
            for (var c = 0; c < cols; c++)
                result[r, c] = outFlat[r * cols + c];
        return result;
    }


    // ── Portfolio / Risk ──
    public static double MaxDrawdown(double[] returns) => AnalysisNative.MaxDrawdown(returns);

    public static double MaxReturn(double[] returns) => returns.Length > 0 ? AnalysisNative.Max(returns) : 0;

    public static double MinSemiVariance(double[] returns, double threshold = 0)
    {
        return AnalysisNative.MinSemiVariance(returns, threshold);
    }

    // ── Outliers (Z-score method, indici come gmb_ts_outliers) ──
    public static double[] Outliers(double[] data, double threshold = 3.0)
        => AnalysisNative.Outliers(data, threshold);

    // ── Linear Regression ──
    public static (double slope, double intercept, double rSquared) LinearRegression(double[] x, double[] y)
    {
        int n = Math.Min(x.Length, y.Length);
        return AnalysisNative.LinearRegression(x, y, n);
    }

    // ── Rolling Regression ──
    public static double[] RollingRegression(double[] x, double[] y, int window)
        => AnalysisNative.RollingRegression(x, y, window);

    // ── PCA (kernel C condiviso `gmb_analysis_pca`, dimensione arbitraria) ──
    public static (double[] eigenvalues, double[,] eigenvectors) PCA(double[,] data)
        => AnalysisNative.Pca(data);

    // ── ANOVA (one-way) ──
    public static (double fStat, double pValue, double ssBetween, double ssWithin) Anova(double[][] groups)
    {
        ArgumentNullException.ThrowIfNull(groups);
        if (groups.Length < 2 || Array.Exists(groups, static group => group is null || group.Length == 0))
            throw new ArgumentException("ANOVA richiede almeno due gruppi non vuoti.", nameof(groups));

        var groupCount = groups.Length;
        var sampleCount = groups.Sum(static group => group.Length);
        if (sampleCount <= groupCount)
            throw new ArgumentException("ANOVA richiede almeno un grado di libertà interno ai gruppi.", nameof(groups));

        var flat = new List<double>(sampleCount);
        var sizes = new int[groupCount];
        for (var gi = 0; gi < groupCount; gi++)
        {
            var group = groups[gi];
            sizes[gi] = group.Length;
            flat.AddRange(group);
        }
        var (fStatistic, pValue, ssBetween, ssWithin) =
            AnalysisNative.Anova(flat.ToArray(), sizes, groupCount);
        if (ssWithin == 0d && ssBetween == 0d)
            return (double.NaN, double.NaN, 0d, 0d);
        if (ssWithin == 0d)
            return (double.PositiveInfinity, 1d, ssBetween, ssWithin);
        return (fStatistic, pValue, ssBetween, ssWithin);
    }


    // ── Cholesky Decomposition & Solve ──
    /// <summary>
    /// Risolve Ax = b con A simmetrica definita positiva usando decomposizione di Cholesky.
    /// </summary>
    public static double[]? CholeskySolve(double[,] A, double[] b)
        => AnalysisNative.CholeskySolve(A, b);

    // ── Conditional Value at Risk ──
    /// <summary>Calcola il Conditional VaR (Expected Shortfall).</summary>
    public static double ConditionalVaR(double[] returns, double confidence = 0.95)
        => AnalysisNative.ConditionalVaR(returns, confidence);
}
