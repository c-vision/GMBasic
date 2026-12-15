// FILE: CommonLib.Numerics.MathNative.cs
// Funzioni matematiche scalari: le gambe MANAGED (IL/PCodeVM) chiamano i kernel del runtime
// C (`gmb_sqr`, `gmb_fix`, `gmb_fact`, `gmb_perm`, `gmb_comb`, `gmb_hypot`, `gmb_dist2d/3d`,
// `gmb_polarx/y`, `gmb_angle2d`) via `gmb_analysis_flat`. Una sola fonte numerica condivisa
// con VM/C e C99Native; le guardie di dominio (Sqr negativo, Perm/Comb, overflow di Factorial)
// restano in `Math.cs`.

using System;
using System.Runtime.InteropServices;

namespace CommonLib;

internal static class MathNative
{
    private const string Lib = "gmb_analysis_flat";

    static MathNative()
    {
        try
        {
            NativeLibrary.SetDllImportResolver(typeof(MathNative).Assembly,
                (name, _, _) => GmbBoot.ResolveDllImport(name));
        }
        catch (InvalidOperationException) { /* resolver già installato da un altro tipo di CommonLib */ }
    }

    [DllImport(Lib, EntryPoint = "gmb_anf_sqr", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double Sqr(double v);

    [DllImport(Lib, EntryPoint = "gmb_anf_fix", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double Fix(double v);

    [DllImport(Lib, EntryPoint = "gmb_anf_fact", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double Fact(double v);

    [DllImport(Lib, EntryPoint = "gmb_anf_perm", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double Perm(double n, double k);

    [DllImport(Lib, EntryPoint = "gmb_anf_comb", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double Comb(double n, double k);

    [DllImport(Lib, EntryPoint = "gmb_anf_hypot", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double Hypot(double x, double y);

    [DllImport(Lib, EntryPoint = "gmb_anf_dist2d", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double Dist2d(double x1, double y1, double x2, double y2);

    [DllImport(Lib, EntryPoint = "gmb_anf_dist3d", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double Dist3d(double x1, double y1, double z1, double x2, double y2, double z2);

    [DllImport(Lib, EntryPoint = "gmb_anf_polarx", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double PolarX(double radius, double angleDegrees);

    [DllImport(Lib, EntryPoint = "gmb_anf_polary", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double PolarY(double radius, double angleDegrees);

    [DllImport(Lib, EntryPoint = "gmb_anf_angle2d", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double Angle2d(double x1, double y1, double x2, double y2);
}
