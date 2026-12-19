// FILE: CommonLib.Numerics.FftNative.cs
// FFT: le gambe MANAGED (IL/PCodeVM) chiamano il runtime C via P/Invoke (`gmb_analysis_flat`,
// wrapper `gmb_anf_fft*` sugli stessi kernel `gmb_fft_matrix`/`gmb_fft_complex_matrix` usati da
// VM/C e C99Native). Una sola fonte numerica: stessa scala MathNet 1/sqrt(N) delle gambe C.
// Le guardie di dominio (null, lunghezze, NaN/Inf, d==0) restano nel chiamante `FFT.cs`.
// Se la lib manca si propaga l'eccezione del loader (nessun fallback gestito: vietato).

using System;
using System.Runtime.InteropServices;

namespace CommonLib;

internal static class FftNative
{
    private const string Lib = "gmb_analysis_flat";

    static FftNative()
    {
        try
        {
            NativeLibrary.SetDllImportResolver(typeof(FftNative).Assembly,
                (name, _, _) => GmbBoot.ResolveDllImport(name));
        }
        catch (InvalidOperationException) { /* resolver già installato da un altro tipo di CommonLib */ }
    }

    [DllImport(Lib, EntryPoint = "gmb_anf_fft", CallingConvention = CallingConvention.Cdecl)]
    private static extern int NativeFft(double[] x, int n, int inverse, [Out] double[] outBuf, int outCap);

    [DllImport(Lib, EntryPoint = "gmb_anf_fft_complex", CallingConvention = CallingConvention.Cdecl)]
    private static extern int NativeFftComplex(double[] re, double[]? im, int n, int inverse,
        [Out] double[] outBuf, int outCap);

    [DllImport(Lib, EntryPoint = "gmb_anf_fftfreq", CallingConvention = CallingConvention.Cdecl)]
    private static extern int NativeFftFreq(int n, double d, [Out] double[] outBuf, int outCap);

    [DllImport(Lib, EntryPoint = "gmb_anf_fftshift", CallingConvention = CallingConvention.Cdecl)]
    private static extern int NativeFftShift(double[] arr, int n, [Out] double[] outBuf, int outCap);

    [DllImport(Lib, EntryPoint = "gmb_anf_ifftshift", CallingConvention = CallingConvention.Cdecl)]
    private static extern int NativeIfftShift(double[] arr, int n, [Out] double[] outBuf, int outCap);

    [DllImport(Lib, EntryPoint = "gmb_anf_check_finite_index", CallingConvention = CallingConvention.Cdecl)]
    private static extern int NativeCheckFiniteIndex(double[] a, double[]? b, int n);

    internal static int CheckFiniteIndex(double[] a, double[]? b) => NativeCheckFiniteIndex(a, b, a.Length);

    /// <summary>FFT su segnale reale: buffer piatto n×2 (re, im).</summary>
    internal static double[] Fft(double[] data, bool inverse)
    {
        var n = data.Length;
        var flat = new double[2 * n];
        if (NativeFft(data, n, inverse ? 1 : 0, flat, flat.Length) != 1)
            throw new InvalidOperationException("FFT: il kernel C non ha prodotto il risultato.");
        return flat;
    }

    /// <summary>FFT su re/im separati: buffer piatto n×2 (re, im). `imag == null` = parte imm. zero.</summary>
    internal static double[] Fft(double[] real, double[]? imag, bool inverse)
    {
        var n = real.Length;
        var flat = new double[2 * n];
        if (NativeFftComplex(real, imag, n, inverse ? 1 : 0, flat, flat.Length) != 1)
            throw new InvalidOperationException("FFT: il kernel C non ha prodotto il risultato.");
        return flat;
    }

    internal static double[] FftFreq(int n, double d)
    {
        var res = new double[n];
        if (NativeFftFreq(n, d, res, res.Length) != n)
            throw new InvalidOperationException("FFT: il kernel C non ha prodotto fftfreq.");
        return res;
    }

    internal static double[] Shift(double[] arr, bool inverse)
    {
        var n = arr.Length;
        var res = new double[n];
        var ok = inverse
            ? NativeIfftShift(arr, n, res, res.Length)
            : NativeFftShift(arr, n, res, res.Length);
        if (ok != n)
            throw new InvalidOperationException("FFT: il kernel C non ha prodotto lo shift.");
        return res;
    }
}
