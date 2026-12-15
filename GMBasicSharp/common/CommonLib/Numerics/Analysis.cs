// FILE: CommonLib.Numerics.Analysis.cs
// ReSharper disable CheckNamespace

namespace CommonLib;

public static partial class Numerics
{
    /// <summary>
    /// Test di Dickey-Fuller Aumentato (ADF) per la stazionarietà di una serie temporale.
    /// Regressione OLS: Δy_t = α + γ·y_{t-1} + δ·Δy_{t-1} + ε_t (un lag di aumento fisso).
    /// H0: la serie ha una radice unitaria (non stazionaria). Uno statistic molto negativo e un
    /// p-value basso rigettano H0 (la serie è stazionaria).
    /// </summary>
    /// <param name="series">Serie temporale di input (almeno 5 punti).</param>
    /// <returns>Tupla <c>(statistic, pValue)</c> — lo statistic t di γ e il p-value approssimato
    /// (interpolazione sui valori critici di MacKinnon 1994, caso "costante, nessun trend").</returns>
    /// <example>var (stat, p) = Numerics.AdfTest(series);</example>
    public static (double statistic, double pValue) AdfTest(double[] series)
    {
        var n = series.Length;
        if (n < 5) throw new ArgumentException("Serie troppo corta per il test ADF (minimo 5 punti).");
        var rows = n - 2;
        if (rows < 4) throw new ArgumentException("Serie troppo corta per il test ADF aumentato.");
        return AnalysisNative.AdfTest(series);
    }

    /// <summary>
    /// Clustering K-Means (algoritmo di Lloyd) su dati monodimensionali.
    /// </summary>
    /// <param name="data">Punti da raggruppare.</param>
    /// <param name="k">Numero di cluster desiderati.</param>
    /// <param name="maxIterations">Limite di iterazioni (default 100).</param>
    /// <param name="seed">Seme per l'inizializzazione casuale dei centroidi (opzionale,
    /// per riproducibilità nei test).</param>
    /// <returns>I <paramref name="k"/> centroidi finali, ordinati in modo crescente (solo per
    /// leggibilità/riproducibilità dell'output — l'algoritmo stesso non impone un ordine).</returns>
    /// <example>var centroids = Numerics.KMeansCluster(data, 2);</example>
    public static double[] KMeansCluster(double[] data, int k, int maxIterations = 100, int? seed = null)
    {
        if (k <= 0) throw new ArgumentException("k deve essere positivo.");
        if (data.Length < k) throw new ArgumentException("Numero di punti insufficiente per k cluster.");

        var rng = seed.HasValue ? new Random(seed.Value) : new Random();
        var centroids = Enumerable.Range(0, data.Length).OrderBy(_ => rng.Next()).Take(k)
            .Select(i => data[i]).ToArray();

        var assignments = new int[data.Length];
        for (var iter = 0; iter < maxIterations; iter++)
        {
            var changed = false;
            for (var i = 0; i < data.Length; i++)
            {
                var best = 0;
                var bestDist = Math.Abs(data[i] - centroids[0]);
                for (var c = 1; c < k; c++)
                {
                    var dist = Math.Abs(data[i] - centroids[c]);
                    if (dist >= bestDist) continue;
                    bestDist = dist;
                    best = c;
                }
                if (assignments[i] == best) continue;
                assignments[i] = best;
                changed = true;
            }

            var sums = new double[k];
            var counts = new int[k];
            for (var i = 0; i < data.Length; i++)
            {
                sums[assignments[i]] += data[i];
                counts[assignments[i]]++;
            }
            for (var c = 0; c < k; c++)
                if (counts[c] > 0) centroids[c] = sums[c] / counts[c];

            if (!changed) break;
        }

        Array.Sort(centroids);
        return centroids;
    }

    /// <summary>
    /// Fitting di un modello ARIMA(p,d,q) tramite il metodo in due passi di Hannan-Rissanen.
    /// Il calcolo vive nel kernel C condiviso `gmb_arima_fit` (stessa algebra, parità bit-exact
    /// con VM/C e C99Native).
    /// </summary>
    /// <param name="series">Serie temporale di input.</param>
    /// <param name="p">Ordine autoregressivo (AR).</param>
    /// <param name="d">Ordine di differenziazione (I).</param>
    /// <param name="q">Ordine media mobile (MA).</param>
    /// <returns>Tupla <c>(arCoeffs, maCoeffs, aic, fitted)</c>.</returns>
    /// <example>var (ar, ma, aic, fitted) = Numerics.ArimaFit(series, 1, 1, 1);</example>
    public static (double[] arCoeffs, double[] maCoeffs, double aic, double[] fitted) ArimaFit(
        double[] series, int p, int d, int q)
    {
        if (series == null) series = Array.Empty<double>();
        var nd = series.Length;
        for (var k = 0; k < d; k++)
        {
            if (nd < 2)
                return (new double[p], new double[q], 0.0, new double[0]);
            nd--;
        }
        return AnalysisNative.ArimaFit(series, p, d, q, nd);
    }
}
