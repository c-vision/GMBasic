// FILE: CommonLib.Numerics.BoBoostNative.cs
// Bayesian optimization / gambler's ruin / causal inference e gradient boosting: le gambe
// MANAGED (IL/PCodeVM) chiamano i kernel del runtime C via `gmb_analysis_flat`. Una sola
// sorgente numerica condivisa con VM/C e C99Native; BoostFit copia il modello malloc'd dal
// runtime e lo libera con `free`.

using System;
using System.Runtime.InteropServices;

namespace CommonLib;

internal static class BoBoostNative
{
    private const string Lib = "gmb_analysis_flat";

    static BoBoostNative()
    {
        try
        {
            NativeLibrary.SetDllImportResolver(typeof(BoBoostNative).Assembly,
                (name, _, _) => GmbBoot.ResolveDllImport(name));
        }
        catch (InvalidOperationException) { /* resolver già installato da un altro tipo di CommonLib */ }
    }

    [DllImport(Lib, EntryPoint = "gmb_anf_bo_ei", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double BoEi(double mu, double sd, double best, double xi);

    [DllImport(Lib, EntryPoint = "gmb_anf_bo_pi", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double BoPi(double mu, double sd, double best, double xi);

    [DllImport(Lib, EntryPoint = "gmb_anf_bo_ucb", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double BoUcb(double mu, double sd, double kappa);

    [DllImport(Lib, EntryPoint = "gmb_anf_gambler_prob", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double GamblerProb(double i, double n, double p);

    [DllImport(Lib, EntryPoint = "gmb_anf_gambler_duration", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double GamblerDuration(double i, double n, double p);

    [DllImport(Lib, EntryPoint = "gmb_anf_ate_ipw_min", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double AteIpw(double[] t, int nt, double[] y, int ny, double[] ps, int np);

    [DllImport(Lib, EntryPoint = "gmb_anf_ate_matching_min", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double AteMatching(double[] t, int nt, double[] y, int ny, double[] ps, int np);

    [DllImport(Lib, EntryPoint = "gmb_anf_boost_fit", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr NativeBoostFit(double[] xFlat, int n, int p, double[] y,
        int engine, int nEst, double lr, int maxDepth, out long outLen);

    [DllImport(Lib, EntryPoint = "gmb_anf_boost_predict", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double BoostPredict(double[] model, int mlen, double[] x);

    [DllImport(Lib, EntryPoint = "gmb_anf_boost_predict_n", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double BoostPredictN(double[] model, int mlen, double[] x, int xlen);

    [DllImport(Lib, EntryPoint = "gmb_anf_boost_score", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double BoostScore(double[] model, int mlen, double[] xFlat, int n, int p, double[] y);

    [DllImport(Lib, EntryPoint = "gmb_anf_bo_next", CallingConvention = CallingConvention.Cdecl)]
    private static extern int NativeBoNext(double[] x, double[] y, int n, double[] cand, int m,
        double l2, double noise, double kappa, out double outIndex, out double outValue);

    internal static (int Index, double Value) BoNext(double[] x, double[] y, double[] cand,
        double l2, double noise, double kappa)
    {
        var ok = NativeBoNext(x, y, x.Length, cand, cand.Length, l2, noise, kappa,
            out var index, out var value);
        return ok != 0 ? ((int)index, value) : (-1, double.NaN);
    }

    [DllImport("libc", EntryPoint = "free", CallingConvention = CallingConvention.Cdecl)]
    private static extern void libc_free(IntPtr p);

    internal static double[] BoostFit(double[] xFlat, int n, int p, double[] y,
        int engine, int nEst, double lr, int maxDepth)
    {
        var ptr = NativeBoostFit(xFlat, n, p, y, engine, nEst, lr, maxDepth, out var len);
        if (ptr == IntPtr.Zero || len <= 0) return Array.Empty<double>();
        try
        {
            var model = new double[len];
            Marshal.Copy(ptr, model, 0, (int)len);
            return model;
        }
        finally
        {
            try { libc_free(ptr); } catch { /* piattaforma senza libc: buffer perso, non fatale */ }
        }
    }
}
