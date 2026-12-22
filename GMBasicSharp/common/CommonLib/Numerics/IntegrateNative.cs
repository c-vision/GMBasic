// FILE: CommonLib.Numerics.IntegrateNative.cs
// Quadratura numerica e ODE: le gambe MANAGED (IL/PCodeVM) chiamano i kernel del runtime C
// (`gmb_quad_gk_tol`, `gmb_quad_gk_error`, `gmb_simpson_ctx`, `gmb_trapezoid`,
// `gmb_cumtrapezoid`, `gmb_solve_ode_ctx`, `gmb_solve_ivp_rk45`) via `gmb_analysis_flat`.
// I callback sono delegati C# passati al C (direzione C#→C, sincrona, stessa thread): se
// l'integrando solleva, l'eccezione viene catturata e rilanciata dopo il ritorno dal kernel.

using System;
using System.Runtime.ExceptionServices;
using System.Runtime.InteropServices;

namespace CommonLib;

internal static class IntegrateNative
{
    private const string Lib = "gmb_analysis_flat";

    static IntegrateNative()
    {
        try
        {
            NativeLibrary.SetDllImportResolver(typeof(IntegrateNative).Assembly,
                (name, _, _) => GmbBoot.ResolveDllImport(name));
        }
        catch (InvalidOperationException) { /* resolver già installato da un altro tipo di CommonLib */ }
    }

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate double UnaryCallback(double x, IntPtr ctx);

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate double Ode1Callback(double t, double y, IntPtr ctx);

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate void OdeVecCallback(double t, IntPtr y, int yd, IntPtr dydt, IntPtr ctx);

    [DllImport(Lib, EntryPoint = "gmb_anf_quad", CallingConvention = CallingConvention.Cdecl)]
    private static extern double NativeQuad(UnaryCallback f, IntPtr ctx, double a, double b, double tol);

    [DllImport(Lib, EntryPoint = "gmb_anf_quad_error", CallingConvention = CallingConvention.Cdecl)]
    private static extern double NativeQuadError(UnaryCallback f, IntPtr ctx, double a, double b, double tol);

    [DllImport(Lib, EntryPoint = "gmb_anf_simpson", CallingConvention = CallingConvention.Cdecl)]
    private static extern double NativeSimpson(UnaryCallback f, IntPtr ctx, double a, double b, int n);

    [DllImport(Lib, EntryPoint = "gmb_anf_trapezoid", CallingConvention = CallingConvention.Cdecl)]
    private static extern double NativeTrapezoid(double[] y, double[] x, int n);

    [DllImport(Lib, EntryPoint = "gmb_anf_cumtrapezoid", CallingConvention = CallingConvention.Cdecl)]
    private static extern int NativeCumTrapezoid(double[] y, double[] x, int n,
        [Out] double[] outBuf, int outCap);

    [DllImport(Lib, EntryPoint = "gmb_anf_solve_ode_alloc", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr NativeSolveOdeAlloc(Ode1Callback f, IntPtr ctx, double y0, double t0,
        double t1, int steps, out int outLen);

    [DllImport(Lib, EntryPoint = "gmb_anf_solve_ivp", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr NativeSolveIvp(OdeVecCallback f, IntPtr ctx, double[] y0, int yd,
        double t0, double t1, double rtol, double atol, out int outRows);

    [DllImport("libc", EntryPoint = "free", CallingConvention = CallingConvention.Cdecl)]
    private static extern void libc_free(IntPtr p);

    private sealed class ErrorBox
    {
        internal ExceptionDispatchInfo? Error;
    }

    private static UnaryCallback WrapUnary(Func<double, double> f, ErrorBox box)
        => (x, _) =>
        {
            try { return f(x); }
            catch (Exception ex)
            {
                box.Error ??= ExceptionDispatchInfo.Capture(ex);
                return 0.0;
            }
        };

    internal static double Quad(Func<double, double> f, double a, double b, double tol)
    {
        var box = new ErrorBox();
        var cb = WrapUnary(f, box);
        double r;
        try { r = NativeQuad(cb, IntPtr.Zero, a, b, tol); }
        finally { GC.KeepAlive(cb); }
        box.Error?.Throw();
        return r;
    }

    internal static double QuadError(Func<double, double> f, double a, double b, double tol)
    {
        var box = new ErrorBox();
        var cb = WrapUnary(f, box);
        double r;
        try { r = NativeQuadError(cb, IntPtr.Zero, a, b, tol); }
        finally { GC.KeepAlive(cb); }
        box.Error?.Throw();
        return r;
    }

    internal static double Simpson(Func<double, double> f, double a, double b, int n)
    {
        var box = new ErrorBox();
        var cb = WrapUnary(f, box);
        double r;
        try { r = NativeSimpson(cb, IntPtr.Zero, a, b, n); }
        finally { GC.KeepAlive(cb); }
        box.Error?.Throw();
        return r;
    }

    internal static double Trapezoid(double[] y, double[] x, int n) => NativeTrapezoid(y, x, n);

    internal static double[] CumulativeTrapezoid(double[] y, double[] x)
    {
        var n = y.Length;
        var res = new double[n - 1];
        if (NativeCumTrapezoid(y, x, n, res, res.Length) != res.Length)
            throw new InvalidOperationException("INTEGRATE: il kernel C non ha prodotto il trapezoid cumulativo.");
        return res;
    }

    internal static double[] SolveOde(Func<double, double, double> f, double y0, double t0, double t1, int steps)
    {
        var box = new ErrorBox();
        Ode1Callback cb = (t, y, _) =>
        {
            try { return f(t, y); }
            catch (Exception ex)
            {
                box.Error ??= ExceptionDispatchInfo.Capture(ex);
                return 0.0;
            }
        };
        IntPtr p;
        int len;
        try { p = NativeSolveOdeAlloc(cb, IntPtr.Zero, y0, t0, t1, steps, out len); }
        finally { GC.KeepAlive(cb); }
        try
        {
            box.Error?.Throw();
            if (p == IntPtr.Zero || len <= 0)
                throw new InvalidOperationException("INTEGRATE: il kernel C non ha prodotto la soluzione ODE.");
            var res = new double[len];
            Marshal.Copy(p, res, 0, len);
            return res;
        }
        finally
        {
            if (p != IntPtr.Zero)
            {
                try { libc_free(p); } catch { /* piattaforma senza libc: buffer perso, non fatale */ }
            }
        }
    }

    internal static double[,] SolveIvp(Func<double, double[], double[]> f, double[] y0,
        double t0, double t1, double rtol, double atol)
    {
        var yd = y0.Length;
        if (yd <= 0) return new double[,] { { t0 } };
        var box = new ErrorBox();
        OdeVecCallback cb = (t, yPtr, n, dydtPtr, _) =>
        {
            try
            {
                var y = new double[n];
                Marshal.Copy(yPtr, y, 0, n);
                var d = f(t, y);
                if (d == null || d.Length < n)
                    throw new InvalidOperationException("ODE: il callback ha restituito meno di yd derivate.");
                Marshal.Copy(d, 0, dydtPtr, n);
            }
            catch (Exception ex)
            {
                box.Error ??= ExceptionDispatchInfo.Capture(ex);
                var zeros = new double[n];
                Marshal.Copy(zeros, 0, dydtPtr, n);
            }
        };
        IntPtr p;
        int rows;
        try { p = NativeSolveIvp(cb, IntPtr.Zero, y0, yd, t0, t1, rtol, atol, out rows); }
        finally { GC.KeepAlive(cb); }
        try
        {
            if (p == IntPtr.Zero || rows <= 0)
            {
                box.Error?.Throw();
                throw new InvalidOperationException("INTEGRATE: il kernel C non ha prodotto la traiettoria ODE.");
            }
            var cols = yd + 1;
            var flat = new double[rows * cols];
            Marshal.Copy(p, flat, 0, flat.Length);
            var res = new double[rows, cols];
            for (var r = 0; r < rows; r++)
                for (var c = 0; c < cols; c++)
                    res[r, c] = flat[r * cols + c];
            box.Error?.Throw();
            return res;
        }
        finally
        {
            if (p != IntPtr.Zero)
            {
                try { libc_free(p); } catch { /* piattaforma senza libc: buffer perso, non fatale */ }
            }
        }
    }
}
