// FILE: CommonLib.Numerics.VectorMetricsNative.cs
// Metriche di distanza tra vettori: le gambe MANAGED (IL/PCodeVM) chiamano i kernel C
// `gmb_vector_*_flat` via P/Invoke (`gmb_analysis_flat`). Una sola fonte numerica condivisa
// con VM/C e C99Native; le guardie di dominio restano in `VectorMetrics.cs`.
// Se la lib manca si propaga l'eccezione del loader (nessun fallback gestito: vietato).

using System;
using System.Runtime.InteropServices;

namespace CommonLib;

internal static class VectorMetricsNative
{
    private const string Lib = "gmb_analysis_flat";

    static VectorMetricsNative()
    {
        try
        {
            NativeLibrary.SetDllImportResolver(typeof(VectorMetricsNative).Assembly,
                (name, _, _) => GmbBoot.ResolveDllImport(name));
        }
        catch (InvalidOperationException) { /* resolver già installato da un altro tipo di CommonLib */ }
    }

    [DllImport(Lib, EntryPoint = "gmb_anf_vector_manhattan", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double Manhattan(double[] a, double[] b, int n);

    [DllImport(Lib, EntryPoint = "gmb_anf_vector_chebyshev", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double Chebyshev(double[] a, double[] b, int n);

    [DllImport(Lib, EntryPoint = "gmb_anf_vector_cosine", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double Cosine(double[] a, double[] b, int n);

    [DllImport(Lib, EntryPoint = "gmb_anf_vector_minkowski", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double Minkowski(double[] a, double[] b, int n, double p);

    [DllImport(Lib, EntryPoint = "gmb_anf_vector_dot", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double Dot(double[] a, int alen, double[] b, int blen);

    [DllImport(Lib, EntryPoint = "gmb_anf_vector_norm", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double Norm(double[] a, int alen);
}
