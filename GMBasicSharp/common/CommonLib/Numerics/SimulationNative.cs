// FILE: CommonLib.Numerics.SimulationNative.cs
// RNG deterministico (SplitMix64): le gambe MANAGED (IL/PCodeVM) usano lo stesso generatore
// del runtime C (`gmb_sim_*` via `gmb_analysis_flat`), con parità bit-exact e stato condiviso
// con VM/C e C99Native. Nessuna copia managed dello stato/sequenza.

using System;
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
}
