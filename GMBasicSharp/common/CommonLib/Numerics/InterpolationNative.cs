// FILE: CommonLib.Numerics.InterpolationNative.cs
// INTERPOLAZIONI: le gambe MANAGED (IL/PCodeVM) chiamano il runtime C via P/Invoke.
//
// PERCHÉ. `Interpolation.cs` calcolava in C# (MathNet per linear/akima/pchip, barycentric per
// polynomial, sistema denso not-a-knot per la spline) le stesse interpolazioni che `gmb_math.c`
// implementa per VM/C e C99Native. Qui il managed chiama la lib `gmb_interp_flat` (inoltro puro
// ai kernel): una sola fonte numerica, stessi valori sulle 4 gambe.
//
// ERRORI. Le validazioni (ordinate crescenti, niente duplicati, lunghezze) restano nel chiamante;
// lib assente → `DllNotFoundException` (nessun fallback al C#).

using System.Runtime.InteropServices;

namespace CommonLib;

internal static class InterpolationNative
{
    private const string Lib = "gmb_interp_flat";

    [DllImport(Lib, EntryPoint = "gmb_ipf_linear", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double Linear(double[] x, double[] y, int n, double targetX);
    [DllImport(Lib, EntryPoint = "gmb_ipf_step", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double Step(double[] x, double[] y, int n, double targetX);
    [DllImport(Lib, EntryPoint = "gmb_ipf_polynomial", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double Polynomial(double[] x, double[] y, int n, double targetX);
    [DllImport(Lib, EntryPoint = "gmb_ipf_akima", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double Akima(double[] x, double[] y, int n, double targetX);
    [DllImport(Lib, EntryPoint = "gmb_ipf_pchip", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double Pchip(double[] x, double[] y, int n, double targetX);
    [DllImport(Lib, EntryPoint = "gmb_ipf_cubic_spline", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double CubicSpline(double[] x, double[] y, int n, double targetX);
    [DllImport(Lib, EntryPoint = "gmb_ipf_validate", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int Validate(double[]? x, double[]? y, int nx, int ny, int minCount, int checkOrder);
    [DllImport(Lib, EntryPoint = "gmb_ipf_clamp_bounds", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int ClampBounds(double[] x, double[] y, int n, double targetX, out double value);
    [DllImport(Lib, EntryPoint = "gmb_ipf_generic", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double Generic(double[]? x, double[]? y, int nx, int ny, double targetX,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? type, int clamp, out int status, out int minCount);
    [DllImport(Lib, EntryPoint = "gmb_ipf_splev", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr NativeSplev(double[] spline, int slen, double[] xq, int nq, out long outn);
    [DllImport(Lib, EntryPoint = "gmb_ipf_error_text", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr p_error_text(int kind, long a,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? type);
    [DllImport(Lib, EntryPoint = "gmb_ipf_error_free", CallingConvention = CallingConvention.Cdecl)]
    private static extern void error_free(IntPtr p);
    [DllImport("libc", EntryPoint = "free", CallingConvention = CallingConvention.Cdecl)]
    private static extern void libc_free(IntPtr p);

    /// <summary>SPLEV: valuta la spline (array combinato [n, x..., coeff...]) sui punti xq.</summary>
    internal static double[] Splev(double[] spline, double[] xq)
    {
        var p = NativeSplev(spline, spline.Length, xq, xq.Length, out var n);
        try
        {
            if (p == IntPtr.Zero) throw new InvalidOperationException(ErrorText(8));
            if (n <= 0) return [];
            var res = new double[n];
            Marshal.Copy(p, res, 0, (int)n);
            return res;
        }
        finally { if (p != IntPtr.Zero) { try { libc_free(p); } catch { } } }
    }

    internal static string ErrorText(int kind, long a = 0, string? type = null)
    {
        var p = p_error_text(kind, a, type);
        if (p == IntPtr.Zero) return string.Empty;
        try { return Marshal.PtrToStringUTF8(p) ?? string.Empty; }
        finally { error_free(p); }
    }
}
