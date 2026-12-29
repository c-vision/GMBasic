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
    [DllImport(Lib, EntryPoint = "gmb_anf_check_nonneg", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int CheckNonNeg(double v);
    [DllImport(Lib, EntryPoint = "gmb_anf_check_unit_range", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int CheckUnitRange(double v);
    [DllImport(Lib, EntryPoint = "gmb_anf_check_factorial", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int CheckFactorial(int n);
    [DllImport(Lib, EntryPoint = "gmb_anf_check_perm_comb", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int CheckPermComb(int n, int k);
    [DllImport(Lib, EntryPoint = "gmb_anf_is_numeric", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int IsNumeric([MarshalAs(UnmanagedType.LPUTF8Str)] string? s);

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

    [DllImport(Lib, EntryPoint = "gmb_anf_add", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double Add(double a, double b);
    [DllImport(Lib, EntryPoint = "gmb_anf_sub", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double Sub(double a, double b);
    [DllImport(Lib, EntryPoint = "gmb_anf_mul", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double Mul(double a, double b);
    [DllImport(Lib, EntryPoint = "gmb_anf_div", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double Div(double a, double b);
    [DllImport(Lib, EntryPoint = "gmb_anf_mod", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double Mod(double a, double b);
    [DllImport(Lib, EntryPoint = "gmb_anf_pow", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double Pow(double a, double b);
    [DllImport(Lib, EntryPoint = "gmb_anf_neg", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double Neg(double a);
    [DllImport(Lib, EntryPoint = "gmb_anf_cmp", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int Compare(double a, double b);
    [DllImport(Lib, EntryPoint = "gmb_anf_is_zero", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int IsZero(double v);
    [DllImport(Lib, EntryPoint = "gmb_anf_clamp_scalar", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double ClampScalar(double v, double lo, double hi);
    [DllImport(Lib, EntryPoint = "gmb_anf_floor_i", CallingConvention = CallingConvention.Cdecl)]
    internal static extern long Floor(double v);
    [DllImport(Lib, EntryPoint = "gmb_anf_ceiling_i", CallingConvention = CallingConvention.Cdecl)]
    internal static extern long Ceiling(double v);
    [DllImport(Lib, EntryPoint = "gmb_anf_round_i", CallingConvention = CallingConvention.Cdecl)]
    internal static extern long Round(double v);
    [DllImport(Lib, EntryPoint = "gmb_anf_truncate_i", CallingConvention = CallingConvention.Cdecl)]
    internal static extern long Truncate(double v);
    [DllImport(Lib, EntryPoint = "gmb_anf_abs", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double Abs(double v);
    [DllImport(Lib, EntryPoint = "gmb_anf_sqrt", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double Sqrt(double v);
    [DllImport(Lib, EntryPoint = "gmb_anf_sin", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double Sin(double v);
    [DllImport(Lib, EntryPoint = "gmb_anf_cos", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double Cos(double v);
    [DllImport(Lib, EntryPoint = "gmb_anf_tan", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double Tan(double v);
    [DllImport(Lib, EntryPoint = "gmb_anf_atan2", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double Atan2(double y, double x);
    [DllImport(Lib, EntryPoint = "gmb_anf_asin", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double Asin(double v);
    [DllImport(Lib, EntryPoint = "gmb_anf_acos", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double Acos(double v);
    [DllImport(Lib, EntryPoint = "gmb_anf_log", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double Log(double v);
    [DllImport(Lib, EntryPoint = "gmb_anf_log10", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double Log10(double v);
    [DllImport(Lib, EntryPoint = "gmb_anf_exp", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double Exp(double v);
    [DllImport(Lib, EntryPoint = "gmb_anf_min_scalar", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double MinScalar(double a, double b);
    [DllImport(Lib, EntryPoint = "gmb_anf_max_scalar", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double MaxScalar(double a, double b);
    [DllImport(Lib, EntryPoint = "gmb_anf_deg2rad", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double DegreesToRadians(double deg);
    [DllImport(Lib, EntryPoint = "gmb_anf_rad2deg", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double RadiansToDegrees(double rad);
    [DllImport(Lib, EntryPoint = "gmb_anf_gcd_ll", CallingConvention = CallingConvention.Cdecl)]
    internal static extern long Gcd(long a, long b);
    [DllImport(Lib, EntryPoint = "gmb_anf_lcm_ll", CallingConvention = CallingConvention.Cdecl)]
    internal static extern long Lcm(long a, long b);
    [DllImport(Lib, EntryPoint = "gmb_anf_mod_mul_inverse", CallingConvention = CallingConvention.Cdecl)]
    internal static extern long ModMulInverse(long a, long n, out int ok);
    [DllImport(Lib, EntryPoint = "gmb_anf_sum_d", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double Sum(double[] values, int n);
    [DllImport(Lib, EntryPoint = "gmb_anf_average_d", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double Average(double[] values, int n);
    [DllImport(Lib, EntryPoint = "gmb_anf_factorial_ld", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double FactorialDouble(long n);
    [DllImport(Lib, EntryPoint = "gmb_anf_error_text", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr p_error_text(int kind, long a, long b);
    [DllImport(Lib, EntryPoint = "gmb_anf_error_free", CallingConvention = CallingConvention.Cdecl)]
    private static extern void p_error_free(IntPtr p);
    [DllImport(Lib, EntryPoint = "gmb_anf_mod_inverse_error_text", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr p_mod_inverse_error_text(
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? a, [MarshalAs(UnmanagedType.LPUTF8Str)] string? n);
    [DllImport(Lib, EntryPoint = "gmb_anf_fft_invalid_text", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr p_fft_invalid_text(int index, double re, double im);

    internal static string ErrorText(int kind, long a = 0, long b = 0)
    {
        var p = p_error_text(kind, a, b);
        if (p == IntPtr.Zero) return string.Empty;
        try { return Marshal.PtrToStringUTF8(p) ?? string.Empty; }
        finally { p_error_free(p); }
    }

    internal static string ModInverseErrorText(string a, string n)
    {
        var p = p_mod_inverse_error_text(a, n);
        if (p == IntPtr.Zero) return string.Empty;
        try { return Marshal.PtrToStringUTF8(p) ?? string.Empty; }
        finally { p_error_free(p); }
    }

    internal static string FftInvalidText(int index, double re, double im)
    {
        var p = p_fft_invalid_text(index, re, im);
        if (p == IntPtr.Zero) return string.Empty;
        try { return Marshal.PtrToStringUTF8(p) ?? string.Empty; }
        finally { p_error_free(p); }
    }
}
