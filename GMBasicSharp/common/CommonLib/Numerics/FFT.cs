// FILE: StdLib.Numerics.FFT.cs
// ReSharper disable CheckNamespace

using System.Numerics;

namespace CommonLib;

/// <summary>
/// Fornisce funzioni per la Trasformata Veloce di Fourier (FFT) e la sua inversa (IFFT).
/// Il calcolo vive SOLO nel runtime C (`gmb_fft_matrix`/`gmb_fft_complex_matrix`, wrapper
/// `gmb_anf_*` in `gmb_analysis_flat`): una sola sorgente condivisa con VM/C e C99Native.
/// Contiene i seguenti metodi:
/// <list type="bullet">
///   <item><description><c>Fft(double[] data)</c> — FFT di un array di valori reali.</description></item>
///   <item><description><c>Fft(double[] real, double[]? imag)</c> — FFT di array reali/immaginari separati.</description></item>
///   <item><description><c>Ifft(double[] data)</c> — FFT inversa di un array di valori reali.</description></item>
///   <item><description><c>Ifft(double[] real, double[]? imag)</c> — FFT inversa di array reali/immaginari separati.</description></item>
///   <item><description><c>Fft(Complex[] complexData, bool inverse)</c> — FFT diretta o inversa su array di numeri complessi.</description></item>
///   <item><description><c>ComplexArrayToObjectMatrix</c> — Converte un array Complex in una matrice object[,].</description></item>
/// </list>
/// </summary>
public static partial class Numerics
{
    /// <summary>
    /// Esegue la Trasformata Veloce di Fourier (FFT) su un array di valori reali.
    /// Restituisce una matrice di dimensioni n×2 dove [i,0] = parte reale, [i,1] = parte immaginaria.
    /// </summary>
    /// <param name="data">Array di valori reali da trasformare.</param>
    /// <returns>Matrice object[n,2] con parte reale e immaginaria per ogni componente frequenziale.</returns>
    /// <example>var result = Numerics.Fft(new double[] {1.0, 2.0, 1.0, 0.0});</example>
    public static object[,] Fft(double[] data)
    {
        if (data.Length == 0) return new object[0, 2];
        return FlatToObjectMatrix(FftNative.Fft(data, false), data.Length);
    }

    /// <summary>
    /// Esegue la Trasformata Veloce di Fourier (FFT) su array separati di parte reale e immaginaria.
    /// </summary>
    /// <param name="real">Array della parte reale.</param>
    /// <param name="imag">Array della parte immaginaria (opzionale; se null, assume zero).</param>
    /// <returns>Matrice object[n,2] con parte reale e immaginaria per ogni componente frequenziale.</returns>
    /// <exception cref="ArgumentNullException">Se real è null.</exception>
    /// <exception cref="ArgumentException">Se gli array hanno lunghezza diversa, o contengono valori NaN/Infinity.</exception>
    /// <example>var result = Numerics.Fft(new double[] {1.0, 0.0, -1.0, 0.0}, null);</example>
    public static object[,] Fft(double[] real, double[]? imag)
    {
        if (AnalysisNative.CheckArray(real, real?.Length ?? 0, 0) != 0)
            throw new ArgumentNullException(nameof(real));
        if (real!.Length == 0)
            return new object[0, 2];
        if (imag != null && AnalysisNative.CheckSameLen(real.Length, imag.Length) != 0)
            throw new ArgumentException("Gli array real e imag devono avere la stessa lunghezza.");
        ValidateFinite(real, imag);
        return FlatToObjectMatrix(FftNative.Fft(real, imag, false), real.Length);
    }

    /// <summary>
    /// Esegue la Trasformata Veloce di Fourier inversa (IFFT) su un array di valori reali.
    /// </summary>
    /// <param name="data">Array di valori reali nel dominio della frequenza.</param>
    /// <returns>Matrice object[n,2] con parte reale e immaginaria nel dominio del tempo.</returns>
    /// <exception cref="ArgumentNullException">Se data è null.</exception>
    /// <exception cref="ArgumentException">Se l'array contiene valori NaN/Infinity.</exception>
    /// <example>var result = Numerics.Ifft(new double[] {4.0, 0.0, 0.0, 0.0});</example>
    public static object[,] Ifft(double[] data)
    {
        if (AnalysisNative.CheckArray(data, data?.Length ?? 0, 0) != 0)
            throw new ArgumentNullException(nameof(data));
        if (data!.Length == 0)
            return new object[0, 2];
        ValidateFinite(data, null);
        return FlatToObjectMatrix(FftNative.Fft(data, true), data.Length);
    }

    /// <summary>
    /// Esegue la Trasformata Veloce di Fourier inversa (IFFT) su array separati di parte reale e immaginaria.
    /// </summary>
    /// <param name="real">Array della parte reale (dominio della frequenza).</param>
    /// <param name="imag">Array della parte immaginaria (opzionale; se null, assume zero).</param>
    /// <returns>Matrice object[n,2] con parte reale e immaginaria nel dominio del tempo.</returns>
    /// <exception cref="ArgumentNullException">Se real è null.</exception>
    /// <exception cref="ArgumentException">Se gli array hanno lunghezza diversa, o contengono valori NaN/Infinity.</exception>
    /// <example>var result = Numerics.Ifft(new double[] {4.0, 0.0, 0.0, 0.0}, null);</example>
    public static object[,] Ifft(double[] real, double[]? imag)
    {
        if (AnalysisNative.CheckArray(real, real?.Length ?? 0, 0) != 0)
            throw new ArgumentNullException(nameof(real));
        if (real!.Length == 0)
            return new object[0, 2];
        if (imag != null && AnalysisNative.CheckSameLen(real.Length, imag.Length) != 0)
            throw new ArgumentException("Gli array real e imag devono avere la stessa lunghezza.");
        ValidateFinite(real, imag);
        return FlatToObjectMatrix(FftNative.Fft(real, imag, true), real.Length);
    }

    /// <summary>
    /// Frequenze discrete della FFT (scipy.fft.fftfreq): per n pari
    /// [0,1,...,n/2-1,-n/2,...,-1]/(n*d); per n dispari [0,1,...,(n-1)/2,-(n-1)/2,...,-1]/(n*d).
    /// </summary>
    public static double[] FftFreq(int n, double d = 1.0)
    {
        if (n <= 0) return Array.Empty<double>();
        if (AnalysisNative.CheckZero(d) != 0) throw new ArgumentException("d non può essere 0.");
        return FftNative.FftFreq(n, d);
    }

    /// <summary>Sposta la frequenza zero al centro dello spettro (scipy.fft.fftshift =
    /// np.roll(x, n//2)).</summary>
    public static double[] FftShift(double[] arr)
    {
        switch (AnalysisNative.CheckArray(arr, arr?.Length ?? 0, 2))
        {
            case 1: throw new ArgumentNullException(nameof(arr));
            case 2: return (double[])arr!.Clone();
        }
        return FftNative.Shift(arr, false);
    }

    /// <summary>Inverso di FftShift (scipy.fft.ifftshift = np.roll(x, -(n//2))).</summary>
    public static double[] IfftShift(double[] arr)
    {
        switch (AnalysisNative.CheckArray(arr, arr?.Length ?? 0, 2))
        {
            case 1: throw new ArgumentNullException(nameof(arr));
            case 2: return (double[])arr!.Clone();
        }
        return FftNative.Shift(arr, true);
    }

    private static void ValidateFinite(double[] real, double[]? imag)
    {
        var i = FftNative.CheckFiniteIndex(real, imag);
        if (i >= 0)
        {
            var r = real[i];
            var im = imag != null ? imag[i] : 0.0;
            throw new ArgumentException($"Valore non valido in posizione {i}: ({r}, {im})");
        }
    }

    /// <summary>Converte il risultato piatto n×2 del kernel C in object[n,2] ([re, im]).</summary>
    private static object[,] FlatToObjectMatrix(double[] flat, int n)
    {
        var result = new object[n, 2];
        for (var i = 0; i < n; i++)
        {
            result[i, 0] = flat[2 * i];
            result[i, 1] = flat[2 * i + 1];
        }
        return result;
    }

    /// <summary>
    /// Esegue la Trasformata Veloce di Fourier (FFT) diretta o inversa su un array di numeri complessi.
    /// </summary>
    /// <param name="complexData">Array di numeri complessi da trasformare.</param>
    /// <param name="inverse">Se true, esegue la trasformata inversa (IFFT); altrimenti esegue la FFT diretta.</param>
    /// <returns>Matrice object[n,2] con parte reale e immaginaria del risultato.</returns>
    /// <exception cref="ArgumentNullException">Se complexData è null.</exception>
    /// <exception cref="ArgumentException">Se l'array contiene valori NaN/Infinity.</exception>
    /// <example>var data = new[] { new Complex(1,0), new Complex(0,0), new Complex(-1,0), new Complex(0,0) };
    /// var result = Numerics.Fft(data, inverse: false);</example>
    public static object[,] Fft(Complex[] complexData, bool inverse = false)
    {
        if (complexData == null)
            throw new ArgumentNullException(nameof(complexData));
        if (complexData.Length == 0)
            return new object[0, 2];
        var re = new double[complexData.Length];
        var im = new double[complexData.Length];
        for (var i = 0; i < complexData.Length; i++)
        {
            var z = complexData[i];
            re[i] = z.Real;
            im[i] = z.Imaginary;
        }
        ValidateFinite(re, im);
        return FlatToObjectMatrix(FftNative.Fft(re, im, inverse), complexData.Length);
    }
}
