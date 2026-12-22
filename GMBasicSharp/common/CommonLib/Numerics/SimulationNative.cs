// FILE: CommonLib.Numerics.SimulationNative.cs
// RNG deterministico (SplitMix64): le gambe MANAGED (IL/PCodeVM) usano lo stesso generatore
// del runtime C (`gmb_sim_*` via `gmb_analysis_flat`), con parità bit-exact e stato condiviso
// con VM/C e C99Native. Nessuna copia managed dello stato/sequenza.

using System;
using System.Runtime.ExceptionServices;
using System.Runtime.InteropServices;

namespace CommonLib;

internal static class SimulationNative
{
    private const string Lib = "gmb_analysis_flat";

    static SimulationNative()
    {
        try
        {
            NativeLibrary.SetDllImportResolver(typeof(SimulationNative).Assembly,
                (name, _, _) => GmbBoot.ResolveDllImport(name));
        }
        catch (InvalidOperationException) { /* resolver già installato da un altro tipo di CommonLib */ }
    }

    [DllImport(Lib, EntryPoint = "gmb_anf_sim_seed", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void Seed(ulong seed);

    [DllImport(Lib, EntryPoint = "gmb_anf_sim_uniform", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double Uniform();

    [DllImport(Lib, EntryPoint = "gmb_anf_sim_normal", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double Normal();

    [DllImport(Lib, EntryPoint = "gmb_anf_sim_exponential", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double Exponential(double rate);

    [DllImport(Lib, EntryPoint = "gmb_anf_sim_bernoulli", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double Bernoulli(double p);

    [DllImport(Lib, EntryPoint = "gmb_anf_sim_binomial", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double Binomial(double n, double p);

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate double TpeCallback(IntPtr x, IntPtr ctx);

    [DllImport(Lib, EntryPoint = "gmb_anf_sim_tpe_ready", CallingConvention = CallingConvention.Cdecl)]
    private static extern int NativeTpeReady(int hasF, int d, int hiLen, int nIter, int nInit);

    internal static bool TpeReady(bool hasF, int d, int hiLen, int nIter, int nInit)
        => NativeTpeReady(hasF ? 1 : 0, d, hiLen, nIter, nInit) != 0;

    [DllImport(Lib, EntryPoint = "gmb_anf_sim_particle_filter_ready", CallingConvention = CallingConvention.Cdecl)]
    private static extern int NativeParticleFilterReady(int t, int nParticles);

    internal static bool ParticleFilterReady(int t, int nParticles)
        => NativeParticleFilterReady(t, nParticles) != 0;

    [DllImport(Lib, EntryPoint = "gmb_anf_sim_tpe", CallingConvention = CallingConvention.Cdecl)]
    private static extern int NativeTpe(TpeCallback f, IntPtr ctx, double[] lo, double[] hi,
        int d, int nIter, int nInit, double seed, [Out] double[] outBuf, int outCap);

    [DllImport(Lib, EntryPoint = "gmb_anf_sim_particle_filter", CallingConvention = CallingConvention.Cdecl)]
    private static extern int NativeParticleFilter(double[] obs, int t, double a, double q,
        double r, int nParticles, double seed, [Out] double[] meanOut, [Out] double[] varOut, int cap);

    private sealed class ErrorBox
    {
        internal ExceptionDispatchInfo? Error;
    }

    internal static double[] Tpe(Func<double[], double> f, double[] lo, double[] hi,
        int nIter, int nInit, double seed)
    {
        var d = lo.Length;
        var box = new ErrorBox();
        TpeCallback cb = (xPtr, _) =>
        {
            try
            {
                var x = new double[d];
                Marshal.Copy(xPtr, x, 0, d);
                return f(x);
            }
            catch (Exception ex)
            {
                box.Error ??= ExceptionDispatchInfo.Capture(ex);
                return 0.0;
            }
        };
        var res = new double[d + 1];
        int got;
        try { got = NativeTpe(cb, IntPtr.Zero, lo, hi, d, nIter, nInit, seed, res, res.Length); }
        finally { GC.KeepAlive(cb); }
        box.Error?.Throw();
        if (got != res.Length)
            throw new InvalidOperationException("SIMULATION: il kernel C non ha prodotto TPE.");
        return res;
    }

    internal static (double[] Mean, double[] Variance) ParticleFilter(double[] obs, double a,
        double q, double r, int nParticles, double seed)
    {
        var t = obs.Length;
        var mean = new double[t];
        var variance = new double[t];
        var got = NativeParticleFilter(obs, t, a, q, r, nParticles, seed, mean, variance, t);
        if (got != t) return (Array.Empty<double>(), Array.Empty<double>());
        return (mean, variance);
    }
}
