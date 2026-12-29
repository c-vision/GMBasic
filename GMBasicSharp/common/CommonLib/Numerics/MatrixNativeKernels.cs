// FILE: CommonLib.Numerics.MatrixNativeKernels.cs
// Kernel matriciali CONDIVISI con i backend C via P/Invoke (C# → C, direzione unica).
//
// PERCHÉ. SINM/TANM/ORTH erano implementati due volte: MathNet/CommonLib nel managed
// (IL/PCodeVM) e `gmb_matrix_sinm/tanm/orth` nel runtime C (VM/C e C99Native). Le due
// implementazioni differiscono di pochi ulp; quando un sample stampa 15 cifre (parity4
// confronta il testo esatto) la differenza emerge (`MatrixFunctionsSciPyParity2`).
// Qui il managed chiama la STESSA funzione delle gambe C: una sola sorgente numerica,
// risultati bit-identici sulle 4 gambe.
//
// La lib `libgmb_matrix_flat` espone un'ABI a BUFFER PIATTI (nessun handle che attraversa
// il confine → nessun doppio registry). Se la lib non è disponibile il chiamante ricade
// sull'implementazione gestita: i backend managed restano autosufficienti.

using System;
using System.Globalization;
using System.Runtime.ExceptionServices;
using System.Runtime.InteropServices;
using System.Threading;
using MathNet.Numerics.LinearAlgebra;
using MathNet.Numerics.LinearAlgebra.Double;

namespace CommonLib;

internal static class MatrixNativeKernels
{
    /// <summary>Operazioni esposte da `gmb_matrix_flat_op` (gmb_matrix_flat.h).</summary>
    internal enum Op
    {
        Sin = 1,
        Tan = 2,
        Orth = 3,
        Cos = 4,   /* matrix cosine, kernel `gmb_matrix_cosm` (2026-11-19) */
    }

    private const string Lib = "gmb_matrix_flat";

    [DllImport(Lib, EntryPoint = "gmb_matrix_solve_lin", CallingConvention = CallingConvention.Cdecl)]
    private static extern int MatrixSolveLin(long n, double[] a, double[] b, double[] x, double tol);
    [DllImport(Lib, EntryPoint = "gmb_mxf_check_flat_len", CallingConvention = CallingConvention.Cdecl)]
    private static extern int NativeCheckFlatLen(int len, int rows, int cols);
    [DllImport(Lib, EntryPoint = "gmb_mxf_check_same_shape", CallingConvention = CallingConvention.Cdecl)]
    private static extern int NativeCheckSameShape(int r1, int c1, int r2, int c2);
    [DllImport(Lib, EntryPoint = "gmb_mxf_check_dim_eq", CallingConvention = CallingConvention.Cdecl)]
    private static extern int NativeCheckDimEq(int a, int b);
    [DllImport(Lib, EntryPoint = "gmb_mxf_check_square", CallingConvention = CallingConvention.Cdecl)]
    private static extern int NativeCheckSquare(int rows, int cols);
    [DllImport(Lib, EntryPoint = "gmb_mxf_check_reshape", CallingConvention = CallingConvention.Cdecl)]
    private static extern int NativeCheckReshape(int r1, int c1, int r2, int c2);
    [DllImport(Lib, EntryPoint = "gmb_mxf_identity", CallingConvention = CallingConvention.Cdecl)]
    private static extern void NativeIdentity(double[] data, int rows, int cols);
    [DllImport(Lib, EntryPoint = "gmb_mxf_equal_tol", CallingConvention = CallingConvention.Cdecl)]
    private static extern int NativeEqualTol(double[] a, double[] b, int len, double epsilon);
    [DllImport(Lib, EntryPoint = "gmb_mxf_swap_rows", CallingConvention = CallingConvention.Cdecl)]
    private static extern void NativeSwapRows(double[] data, int rows, int cols, int ra, int rb);
    [DllImport(Lib, EntryPoint = "gmb_mxf_swap_cols", CallingConvention = CallingConvention.Cdecl)]
    private static extern void NativeSwapCols(double[] data, int rows, int cols, int ca, int cb);
    [DllImport(Lib, EntryPoint = "gmb_mxf_to_csv", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr NativeToCsv(double[] data, int rows, int cols, [MarshalAs(UnmanagedType.LPUTF8Str)] string sep);
    [DllImport(Lib, EntryPoint = "gmb_mxf_to_json", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr NativeToJson(double[] data, int rows, int cols);
    [DllImport(Lib, EntryPoint = "gmb_mxf_save_csv", CallingConvention = CallingConvention.Cdecl)]
    private static extern int NativeSaveCsv([MarshalAs(UnmanagedType.LPUTF8Str)] string? path,
        double[] data, int rows, int cols, [MarshalAs(UnmanagedType.LPUTF8Str)] string? sep);
    [DllImport(Lib, EntryPoint = "gmb_mxf_save_json", CallingConvention = CallingConvention.Cdecl)]
    private static extern int NativeSaveJson([MarshalAs(UnmanagedType.LPUTF8Str)] string? path,
        double[] data, int rows, int cols);
    [DllImport(Lib, EntryPoint = "gmb_mxf_load_csv_status", CallingConvention = CallingConvention.Cdecl)]
    private static extern int NativeLoadCsvStatus([MarshalAs(UnmanagedType.LPUTF8Str)] string? path,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? sep, out IntPtr data, out int rows, out int cols);
    [DllImport(Lib, EntryPoint = "gmb_mxf_load_json_status", CallingConvention = CallingConvention.Cdecl)]
    private static extern int NativeLoadJsonStatus([MarshalAs(UnmanagedType.LPUTF8Str)] string? path,
        out IntPtr data, out int rows, out int cols);
    [DllImport(Lib, EntryPoint = "gmb_mxf_free", CallingConvention = CallingConvention.Cdecl)]
    private static extern void NativeSerFree(IntPtr p);
    [DllImport(Lib, EntryPoint = "gmb_mxf_error_text", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr NativeErrorText(int kind,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? a, [MarshalAs(UnmanagedType.LPUTF8Str)] string? b);
    [DllImport(Lib, EntryPoint = "gmb_mxf_error_free", CallingConvention = CallingConvention.Cdecl)]
    private static extern void NativeErrorFree(IntPtr p);

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate double MapCallback(double value, IntPtr ctx);
    [DllImport(Lib, EntryPoint = "gmb_mxf_clamp", CallingConvention = CallingConvention.Cdecl)]
    private static extern void NativeClamp(double[] data, int len, double min, double max);
    [DllImport(Lib, EntryPoint = "gmb_mxf_fill", CallingConvention = CallingConvention.Cdecl)]
    private static extern void NativeFill(double[] data, int len, double value);
    [DllImport(Lib, EntryPoint = "gmb_mxf_map_in_place", CallingConvention = CallingConvention.Cdecl)]
    private static extern void NativeMapInPlace(double[] data, int len, MapCallback fn, IntPtr ctx);
    [DllImport(Lib, EntryPoint = "gmb_mxf_map_new", CallingConvention = CallingConvention.Cdecl)]
    private static extern void NativeMapNew(double[] src, double[] dst, int len, MapCallback fn, IntPtr ctx);
    [DllImport(Lib, EntryPoint = "gmb_mxf_to_string", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr NativeToString(double[] data, int rows, int cols,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string decSep,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string negSign,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string nanSym,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string posInfSym,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string negInfSym,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string newline);

    private sealed class MapErrorBox
    {
        internal ExceptionDispatchInfo? Error;
    }

    private static MapCallback WrapMap(Func<double, double> func, MapErrorBox box)
        => (value, _) =>
        {
            if (box.Error is not null) return value;
            try { return func(value); }
            catch (Exception ex) { box.Error = ExceptionDispatchInfo.Capture(ex); return value; }
        };

    internal static void Clamp(double[] data, double min, double max)
        => NativeClamp(data, data.Length, min, max);
    internal static void Fill(double[] data, double value)
        => NativeFill(data, data.Length, value);

    internal static void MapInPlace(double[] data, Func<double, double> func)
    {
        var box = new MapErrorBox();
        var cb = WrapMap(func, box);
        try { NativeMapInPlace(data, data.Length, cb, IntPtr.Zero); }
        finally { GC.KeepAlive(cb); }
        box.Error?.Throw();
    }

    internal static void MapInto(double[] src, double[] dst, Func<double, double> func)
    {
        var box = new MapErrorBox();
        var cb = WrapMap(func, box);
        try { NativeMapNew(src, dst, src.Length, cb, IntPtr.Zero); }
        finally { GC.KeepAlive(cb); }
        box.Error?.Throw();
    }

    internal static string FormatMatrix(double[] data, int rows, int cols, CultureInfo culture)
    {
        var nf = culture.NumberFormat;
        var p = NativeToString(data, rows, cols, nf.NumberDecimalSeparator, nf.NegativeSign,
            nf.NaNSymbol, nf.PositiveInfinitySymbol, nf.NegativeInfinitySymbol, Environment.NewLine);
        if (p == IntPtr.Zero) return string.Empty;
        try { return Marshal.PtrToStringUTF8(p) ?? string.Empty; }
        finally { NativeSerFree(p); }
    }

    internal static string ErrorText(int kind, string? a = null, string? b = null)
    {
        var p = NativeErrorText(kind, a, b);
        if (p == IntPtr.Zero) return string.Empty;
        try { return Marshal.PtrToStringUTF8(p) ?? string.Empty; }
        finally { NativeErrorFree(p); }
    }

    internal static int CheckFlatLen(int len, int rows, int cols) => NativeCheckFlatLen(len, rows, cols);
    internal static int CheckSameShape(int r1, int c1, int r2, int c2) => NativeCheckSameShape(r1, c1, r2, c2);
    internal static int CheckDimEq(int a, int b) => NativeCheckDimEq(a, b);
    internal static int CheckSquare(int rows, int cols) => NativeCheckSquare(rows, cols);
    internal static int CheckReshape(int r1, int c1, int r2, int c2) => NativeCheckReshape(r1, c1, r2, c2);
    internal static void Identity(double[] flat, int rows, int cols) => NativeIdentity(flat, rows, cols);
    internal static bool EqualTol(double[] a, double[] b, double epsilon)
        => NativeEqualTol(a, b, a.Length, epsilon) != 0;
    internal static void SwapRows(double[] flat, int rows, int cols, int ra, int rb)
        => NativeSwapRows(flat, rows, cols, ra, rb);
    internal static void SwapCols(double[] flat, int rows, int cols, int ca, int cb)
        => NativeSwapCols(flat, rows, cols, ca, cb);

    internal static string ToCsv(double[] flat, int rows, int cols, string sep)
    {
        var p = NativeToCsv(flat, rows, cols, sep);
        if (p == IntPtr.Zero) return string.Empty;
        try { return Marshal.PtrToStringUTF8(p) ?? string.Empty; }
        finally { NativeSerFree(p); }
    }

    internal static string ToJson(double[] flat, int rows, int cols)
    {
        var p = NativeToJson(flat, rows, cols);
        if (p == IntPtr.Zero) return "[]";
        try { return Marshal.PtrToStringUTF8(p) ?? "[]"; }
        finally { NativeSerFree(p); }
    }

    internal static int SaveCsv(string? path, double[] flat, int rows, int cols, string? sep)
        => NativeSaveCsv(path, flat, rows, cols, sep);

    internal static int SaveJson(string? path, double[] flat, int rows, int cols)
        => NativeSaveJson(path, flat, rows, cols);

    internal static int LoadCsv(string? path, string? sep, out double[] flat, out int rows, out int cols)
    {
        flat = Array.Empty<double>(); rows = 0; cols = 0;
        var rc = NativeLoadCsvStatus(path, sep, out var p, out rows, out cols);
        if (rc != 0) return rc;
        try
        {
            if (p == IntPtr.Zero || rows <= 0 || cols <= 0) return 2;
            flat = new double[rows * cols];
            Marshal.Copy(p, flat, 0, flat.Length);
            return 0;
        }
        finally { if (p != IntPtr.Zero) NativeSerFree(p); }
    }

    internal static int LoadJson(string? path, out double[] flat, out int rows, out int cols)
    {
        flat = Array.Empty<double>(); rows = 0; cols = 0;
        var rc = NativeLoadJsonStatus(path, out var p, out rows, out cols);
        if (rc != 0) return rc;
        try
        {
            if (p == IntPtr.Zero || rows <= 0 || cols <= 0) return 2;
            flat = new double[rows * cols];
            Marshal.Copy(p, flat, 0, flat.Length);
            return 0;
        }
        finally { if (p != IntPtr.Zero) NativeSerFree(p); }
    }

    /// <summary>
    /// Risolve A·x = b (A n×n row-major) con l'UNICO solver del runtime (`gmb_solve_lin_tol`,
    /// eliminazione di Gauss a pivot parziale). `tol` è la soglia di singolarità.
    /// A e b non vengono modificati (il kernel ne fa una copia).
    /// </summary>
    internal static bool SolveLinear(double[] a, double[] b, double[] x, double tol)
        => MatrixSolveLin(x.Length, a, b, x, tol) != 0;

    [DllImport(Lib, EntryPoint = "gmb_matrix_flat_op", CallingConvention = CallingConvention.Cdecl)]
    private static extern int FlatOp(double[] a, long rows, long cols, int op,
                                     double[] outBuf, long outCap,
                                     out long outRows, out long outCols);

    /// <summary>0 = non ancora provata, 1 = disponibile, -1 = assente/non caricabile.</summary>
    private static int _state;

    private static void MarkUnavailable() => Volatile.Write(ref _state, -1);

    /// <summary>
    /// Applica il kernel nativo. Ritorna false se la libreria non c'è (fallback gestito) o se
    /// il kernel rifiuta l'input (es. SINM/TANM su matrice non quadrata).
    /// </summary>
    internal static bool TryApply(Matrix<double> a, Op op, out Matrix<double> result)
    {
        result = null!;
        if (a == null) return false;
        if (Volatile.Read(ref _state) == -1) return false;

        int rows = a.RowCount;
        int cols = a.ColumnCount;
        if (rows <= 0 || cols <= 0) return false;

        // Il kernel nativo è row-major; MathNet è column-major: si appiattisce esplicitamente.
        var flat = new double[(long)rows * cols];
        for (int i = 0; i < rows; i++)
            for (int j = 0; j < cols; j++)
                flat[(long)i * cols + j] = a[i, j];

        // ORTH può restituire n×rank (rank ≤ min(rows, cols)); SINM/TANM sono n×n.
        // La capacità rows*cols copre entrambi i casi.
        var outBuf = new double[flat.Length];
        long outRows, outCols;
        int ok;
        try
        {
            ok = FlatOp(flat, rows, cols, (int)op, outBuf, outBuf.Length, out outRows, out outCols);
            if (Volatile.Read(ref _state) == 0) Volatile.Write(ref _state, 1);
        }
        catch (DllNotFoundException) { MarkUnavailable(); return false; }
        catch (EntryPointNotFoundException) { MarkUnavailable(); return false; }
        catch (BadImageFormatException) { MarkUnavailable(); return false; }

        if (ok != 1 || outRows <= 0 || outCols <= 0) return false;
        int or = (int)outRows, oc = (int)outCols;
        if ((long)or * oc > outBuf.Length) return false;
        var m = new double[or, oc];
        for (int i = 0; i < or; i++)
            for (int j = 0; j < oc; j++)
                m[i, j] = outBuf[(long)i * oc + j];
        result = Matrix<double>.Build.DenseOfArray(m);
        return true;
    }

    // ── ABI handle-based del runtime (`gmb_matrix_*`) ────────────────────────────────────────
    // Le operazioni che non hanno una forma `flat_op` (costruttori, norme scalari, elementwise
    // via autovettori) esistono nel runtime con handle. Il managed crea l'handle, scrive i dati,
    // chiama l'operazione e rilegge: il **calcolo resta solo in C** (una sola fonte, 2026-11-19).
    [DllImport(Lib, EntryPoint = "gmb_matrix_create", CallingConvention = CallingConvention.Cdecl)]
    private static extern long MatrixCreate(int rows, int cols);
    [DllImport(Lib, EntryPoint = "gmb_matrix_set", CallingConvention = CallingConvention.Cdecl)]
    private static extern void MatrixSet(long h, int r, int c, double v);
    [DllImport(Lib, EntryPoint = "gmb_matrix_get", CallingConvention = CallingConvention.Cdecl)]
    private static extern double MatrixGet(long h, int r, int c);
    [DllImport(Lib, EntryPoint = "gmb_matrix_rows", CallingConvention = CallingConvention.Cdecl)]
    private static extern int MatrixRows(long h);
    [DllImport(Lib, EntryPoint = "gmb_matrix_cols", CallingConvention = CallingConvention.Cdecl)]
    private static extern int MatrixCols(long h);
    [DllImport(Lib, EntryPoint = "gmb_matrix_free", CallingConvention = CallingConvention.Cdecl)]
    private static extern void MatrixFree(long h);

    [DllImport(Lib, EntryPoint = "gmb_matrix_toeplitz", CallingConvention = CallingConvention.Cdecl)]
    private static extern long NativeToeplitz(double[] c, double[] r, int n, int m);
    [DllImport(Lib, EntryPoint = "gmb_matrix_hankel", CallingConvention = CallingConvention.Cdecl)]
    private static extern long NativeHankel(double[] c, double[] r, int n, int m);
    [DllImport(Lib, EntryPoint = "gmb_matrix_circulant", CallingConvention = CallingConvention.Cdecl)]
    private static extern long NativeCirculant(double[] c, int n);
    [DllImport(Lib, EntryPoint = "gmb_matrix_cond", CallingConvention = CallingConvention.Cdecl)]
    private static extern double NativeCond(long h);
    [DllImport(Lib, EntryPoint = "gmb_matrix_determinant", CallingConvention = CallingConvention.Cdecl)]
    private static extern double NativeDeterminant(long h);
    [DllImport(Lib, EntryPoint = "gmb_matrix_rank", CallingConvention = CallingConvention.Cdecl)]
    private static extern int NativeRank(long h);
    [DllImport(Lib, EntryPoint = "gmb_matrix_trace", CallingConvention = CallingConvention.Cdecl)]
    private static extern double NativeTrace(long h);
    [DllImport(Lib, EntryPoint = "gmb_matrix_norm", CallingConvention = CallingConvention.Cdecl)]
    private static extern double NativeNorm(long h);
    [DllImport(Lib, EntryPoint = "gmb_matrix_pseudo_inverse", CallingConvention = CallingConvention.Cdecl)]
    private static extern long NativePseudoInverse(long h);
    [DllImport(Lib, EntryPoint = "gmb_matrix_null_space", CallingConvention = CallingConvention.Cdecl)]
    private static extern long NativeNullSpace(long h);
    [DllImport(Lib, EntryPoint = "gmb_matrix_lu_solve", CallingConvention = CallingConvention.Cdecl)]
    private static extern long NativeLuSolve(long a, long b);
    [DllImport(Lib, EntryPoint = "gmb_matrix_kronecker", CallingConvention = CallingConvention.Cdecl)]
    private static extern long NativeKronecker(long a, long b);
    [DllImport(Lib, EntryPoint = "gmb_matrix_block_diag", CallingConvention = CallingConvention.Cdecl)]
    private static extern long NativeBlockDiag(long[] handles, int count);
    [DllImport(Lib, EntryPoint = "gmb_matrix_expm", CallingConvention = CallingConvention.Cdecl)]
    private static extern long NativeExpm(long h);
    [DllImport(Lib, EntryPoint = "gmb_matrix_sqrtm", CallingConvention = CallingConvention.Cdecl)]
    private static extern long NativeSqrtm(long h);
    [DllImport(Lib, EntryPoint = "gmb_matrix_logm", CallingConvention = CallingConvention.Cdecl)]
    private static extern long NativeLogm(long h);
    [DllImport(Lib, EntryPoint = "gmb_matrix_hessenberg", CallingConvention = CallingConvention.Cdecl)]
    private static extern long NativeHessenberg(long h);
    [DllImport(Lib, EntryPoint = "gmb_matrix_frobenius_norm", CallingConvention = CallingConvention.Cdecl)]
    private static extern double NativeFrobeniusNorm(long h);
    [DllImport(Lib, EntryPoint = "gmb_matrix_one_norm", CallingConvention = CallingConvention.Cdecl)]
    private static extern double NativeOneNorm(long h);
    [DllImport(Lib, EntryPoint = "gmb_matrix_infinity_norm", CallingConvention = CallingConvention.Cdecl)]
    private static extern double NativeInfinityNorm(long h);
    [DllImport(Lib, EntryPoint = "gmb_matrix_row_sums_alloc", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr NativeRowSums(long h, out long outn);
    [DllImport(Lib, EntryPoint = "gmb_matrix_col_sums_alloc", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr NativeColSums(long h, out long outn);
    [DllImport(Lib, EntryPoint = "gmb_matrix_row_means_alloc", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr NativeRowMeans(long h, out long outn);
    [DllImport(Lib, EntryPoint = "gmb_matrix_col_means_alloc", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr NativeColMeans(long h, out long outn);
    [DllImport(Lib, EntryPoint = "gmb_matrix_row_variances_alloc", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr NativeRowVariances(long h, out long outn);
    [DllImport(Lib, EntryPoint = "gmb_matrix_col_variances_alloc", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr NativeColVariances(long h, out long outn);
    [DllImport(Lib, EntryPoint = "gmb_matrix_slice", CallingConvention = CallingConvention.Cdecl)]
    private static extern long NativeSlice(long h, int r0, int r1, int c0, int c1);
    [DllImport(Lib, EntryPoint = "gmb_matrix_reshape", CallingConvention = CallingConvention.Cdecl)]
    private static extern long NativeReshape(long h, int newRows, int newCols);
    [DllImport(Lib, EntryPoint = "gmb_matrix_concat_rows", CallingConvention = CallingConvention.Cdecl)]
    private static extern long NativeConcatRows(long a, long b);
    [DllImport(Lib, EntryPoint = "gmb_matrix_concat_cols", CallingConvention = CallingConvention.Cdecl)]
    private static extern long NativeConcatCols(long a, long b);
    [DllImport(Lib, EntryPoint = "gmb_matrix_add_row_vector", CallingConvention = CallingConvention.Cdecl)]
    private static extern long NativeAddRowVector(long h, double[] v, int vlen);
    [DllImport(Lib, EntryPoint = "gmb_matrix_add_col_vector", CallingConvention = CallingConvention.Cdecl)]
    private static extern long NativeAddColVector(long h, double[] v, int vlen);
    [DllImport(Lib, EntryPoint = "gmb_matrix_add_new", CallingConvention = CallingConvention.Cdecl)]
    private static extern long NativeAddNew(long a, long b);
    [DllImport(Lib, EntryPoint = "gmb_matrix_sub_new", CallingConvention = CallingConvention.Cdecl)]
    private static extern long NativeSubNew(long a, long b);
    [DllImport(Lib, EntryPoint = "gmb_matrix_scale_new", CallingConvention = CallingConvention.Cdecl)]
    private static extern long NativeScaleNew(long h, double s);
    [DllImport(Lib, EntryPoint = "gmb_matrix_multiply", CallingConvention = CallingConvention.Cdecl)]
    private static extern long NativeMultiply(long a, long b);
    [DllImport(Lib, EntryPoint = "gmb_matrix_transpose", CallingConvention = CallingConvention.Cdecl)]
    private static extern long NativeTranspose(long h);
    [DllImport(Lib, EntryPoint = "gmb_matrix_inverse", CallingConvention = CallingConvention.Cdecl)]
    private static extern long NativeInverse(long h);
    [DllImport(Lib, EntryPoint = "gmb_matrix_multiply_vector_alloc", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr NativeMultiplyVectorAlloc(long h, double[] v, int vlen, out long outn);
    [DllImport(Lib, EntryPoint = "gmb_matrix_multiply_left_vector_alloc", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr NativeMultiplyLeftVectorAlloc(double[] v, int vlen, long h, out long outn);
    [DllImport(Lib, EntryPoint = "gmb_matrix_max_value", CallingConvention = CallingConvention.Cdecl)]
    private static extern double NativeMaxValue(long h);
    [DllImport(Lib, EntryPoint = "gmb_matrix_min_value", CallingConvention = CallingConvention.Cdecl)]
    private static extern double NativeMinValue(long h);
    [DllImport(Lib, EntryPoint = "gmb_matrix_argmax_alloc", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr NativeArgMaxAlloc(long h, out long outn);
    [DllImport(Lib, EntryPoint = "gmb_matrix_argmin_alloc", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr NativeArgMinAlloc(long h, out long outn);
    [DllImport(Lib, EntryPoint = "gmb_matrix_above_mask_alloc", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr NativeAboveMaskAlloc(long h, double threshold, out long outn);
    [DllImport(Lib, EntryPoint = "gmb_matrix_is_symmetric_tol", CallingConvention = CallingConvention.Cdecl)]
    private static extern int NativeIsSymmetricTol(long h, double tol);
    [DllImport(Lib, EntryPoint = "gmb_matrix_is_orthogonal_tol", CallingConvention = CallingConvention.Cdecl)]
    private static extern int NativeIsOrthogonalTol(long h, double tol);
    [DllImport(Lib, EntryPoint = "gmb_matrix_is_upper_triangular_tol", CallingConvention = CallingConvention.Cdecl)]
    private static extern int NativeIsUpperTriangularTol(long h, double tol);
    [DllImport(Lib, EntryPoint = "gmb_matrix_is_lower_triangular_tol", CallingConvention = CallingConvention.Cdecl)]
    private static extern int NativeIsLowerTriangularTol(long h, double tol);
    [DllImport(Lib, EntryPoint = "gmb_matrix_nuclear_norm", CallingConvention = CallingConvention.Cdecl)]
    private static extern double NativeNuclearNorm(long h);
    [DllImport(Lib, EntryPoint = "gmb_matrix_signm", CallingConvention = CallingConvention.Cdecl)]
    private static extern long NativeSignm(long h);
    [DllImport(Lib, EntryPoint = "gmb_matrix_fractional_power", CallingConvention = CallingConvention.Cdecl)]
    private static extern long NativeFractionalPower(long h, double p);
    /* il buffer degli angoli è malloc'd dal kernel: va liberato con `free` */
    [DllImport("libc", EntryPoint = "free", CallingConvention = CallingConvention.Cdecl)]
    private static extern void libc_free(IntPtr p);

    [DllImport(Lib, EntryPoint = "gmb_matrix_subspace_angles", CallingConvention = CallingConvention.Cdecl)]
    private static extern int NativeSubspaceAngles(long a, long b, out IntPtr outBuf);
    [DllImport(Lib, EntryPoint = "gmb_matrix_solve_triangular", CallingConvention = CallingConvention.Cdecl)]
    private static extern long NativeSolveTriangular(long a, double[] b, int nb, int lower);
    [DllImport(Lib, EntryPoint = "gmb_matrix_polar", CallingConvention = CallingConvention.Cdecl)]
    private static extern long NativePolar(long a);
    [DllImport(Lib, EntryPoint = "gmb_matrix_decomp_get_factor", CallingConvention = CallingConvention.Cdecl)]
    private static extern long NativeDecompGetFactor(long decomp, int idx);
    [DllImport(Lib, EntryPoint = "gmb_matrix_decomp_get_factor_ex", CallingConvention = CallingConvention.Cdecl)]
    private static extern long NativeDecompGetFactorEx(long decomp, int idx, out int owned);
    [DllImport(Lib, EntryPoint = "gmb_matrix_eig", CallingConvention = CallingConvention.Cdecl)]
    private static extern long NativeEig(long a);
    [DllImport(Lib, EntryPoint = "gmb_matrix_schur", CallingConvention = CallingConvention.Cdecl)]
    private static extern long NativeSchur(long a);
    [DllImport(Lib, EntryPoint = "gmb_matrix_lu", CallingConvention = CallingConvention.Cdecl)]
    private static extern long NativeLu(long a);
    [DllImport(Lib, EntryPoint = "gmb_matrix_qr", CallingConvention = CallingConvention.Cdecl)]
    private static extern long NativeQr(long a);
    [DllImport(Lib, EntryPoint = "gmb_matrix_svd", CallingConvention = CallingConvention.Cdecl)]
    private static extern long NativeSvd(long a);
    [DllImport(Lib, EntryPoint = "gmb_matrix_evd", CallingConvention = CallingConvention.Cdecl)]
    private static extern long NativeEvd(long a);
    [DllImport(Lib, EntryPoint = "gmb_matrix_cholesky", CallingConvention = CallingConvention.Cdecl)]
    private static extern long NativeCholesky(long a);
    [DllImport(Lib, EntryPoint = "gmb_matrix_decomp_get_factor_named_ex", CallingConvention = CallingConvention.Cdecl)]
    private static extern long NativeDecompGetFactorNamedEx(long decomp, string name, out int owned);
    [DllImport(Lib, EntryPoint = "gmb_matrix_decomp_free", CallingConvention = CallingConvention.Cdecl)]
    private static extern void NativeDecompFree(long decomp);

    /// <summary>Matrice gestita → handle del runtime. false se la lib non è caricabile.</summary>
    private static bool TryToNative(Matrix<double> a, out long h)
    {
        h = -1;
        if (a is null) return false;
        try
        {
            h = MatrixCreate(a.RowCount, a.ColumnCount);
            if (h <= 0) { h = -1; return false; }
            for (var i = 0; i < a.RowCount; i++)
                for (var j = 0; j < a.ColumnCount; j++)
                    MatrixSet(h, i, j, a[i, j]);
            if (Volatile.Read(ref _state) == 0) Volatile.Write(ref _state, 1);
            return true;
        }
        catch (DllNotFoundException) { MarkUnavailable(); h = -1; return false; }
        catch (EntryPointNotFoundException) { MarkUnavailable(); h = -1; return false; }
        catch (BadImageFormatException) { MarkUnavailable(); h = -1; return false; }
    }

    /// <summary>Handle del runtime → matrice gestita (poi libera l'handle).</summary>
    /// <summary>Legge un handle del runtime SENZA liberarlo (fattori posseduti da una decomposizione).</summary>
    private static Matrix<double>? ReadDense(long h)
    {
        if (h <= 0) return null;
        var rows = MatrixRows(h); var cols = MatrixCols(h);
        if (rows <= 0 || cols <= 0) return null;
        var m = new double[rows, cols];
        for (var i = 0; i < rows; i++)
            for (var j = 0; j < cols; j++)
                m[i, j] = MatrixGet(h, i, j);
        return Matrix<double>.Build.DenseOfArray(m);
    }

    private static Matrix<double>? FromNative(long h)
    {
        if (h <= 0) return null;
        try { return ReadDense(h); }
        finally { MatrixFree(h); }
    }

    private static bool TryWrapF2(Matrix<double> a, Func<long, long> op, out Matrix<double> result)
    {
        result = null!;
        if (!TryToNative(a, out var h)) return false;
        try
        {
            var outH = op(h);
            var m = FromNative(outH);
            if (m is null) return false;
            result = m;
            return true;
        }
        catch (DllNotFoundException) { MarkUnavailable(); return false; }
        catch (EntryPointNotFoundException) { MarkUnavailable(); return false; }
        catch (BadImageFormatException) { MarkUnavailable(); return false; }
        finally { MatrixFree(h); }
    }

    internal static bool TrySignm(Matrix<double> a, out Matrix<double> result)
        => TryWrapF2(a, NativeSignm, out result);

    internal static bool TryFractionalPower(Matrix<double> a, double p, out Matrix<double> result)
    {
        result = null!;
        if (!TryToNative(a, out var h)) return false;
        try
        {
            var m = FromNative(NativeFractionalPower(h, p));
            if (m is null) return false;
            result = m;
            return true;
        }
        catch (DllNotFoundException) { MarkUnavailable(); return false; }
        catch (EntryPointNotFoundException) { MarkUnavailable(); return false; }
        catch (BadImageFormatException) { MarkUnavailable(); return false; }
        finally { MatrixFree(h); }
    }

    internal static bool TryCond(Matrix<double> a, out double result)
    {
        result = 0;
        if (!TryToNative(a, out var h)) return false;
        try { result = NativeCond(h); return true; }
        catch (DllNotFoundException) { MarkUnavailable(); return false; }
        catch (EntryPointNotFoundException) { MarkUnavailable(); return false; }
        catch (BadImageFormatException) { MarkUnavailable(); return false; }
        finally { MatrixFree(h); }
    }

    internal static bool TryNuclearNorm(Matrix<double> a, out double result)
    {
        result = 0;
        if (!TryToNative(a, out var h)) return false;
        try { result = NativeNuclearNorm(h); return true; }
        catch (DllNotFoundException) { MarkUnavailable(); return false; }
        catch (EntryPointNotFoundException) { MarkUnavailable(); return false; }
        catch (BadImageFormatException) { MarkUnavailable(); return false; }
        finally { MatrixFree(h); }
    }

    private static bool TryScalar(Matrix<double> a, Func<long, double> op, out double result)
    {
        result = 0;
        if (!TryToNative(a, out var h)) return false;
        try { result = op(h); return true; }
        catch (DllNotFoundException) { MarkUnavailable(); return false; }
        catch (EntryPointNotFoundException) { MarkUnavailable(); return false; }
        catch (BadImageFormatException) { MarkUnavailable(); return false; }
        finally { MatrixFree(h); }
    }

    internal static bool TryDeterminant(Matrix<double> a, out double result)
        => TryScalar(a, NativeDeterminant, out result);

    internal static bool TryTrace(Matrix<double> a, out double result)
        => TryScalar(a, NativeTrace, out result);

    internal static bool TryNorm(Matrix<double> a, out double result)
        => TryScalar(a, NativeNorm, out result);

    internal static bool TryRank(Matrix<double> a, out int result)
    {
        result = 0;
        if (!TryToNative(a, out var h)) return false;
        try { result = NativeRank(h); return true; }
        catch (DllNotFoundException) { MarkUnavailable(); return false; }
        catch (EntryPointNotFoundException) { MarkUnavailable(); return false; }
        catch (BadImageFormatException) { MarkUnavailable(); return false; }
        finally { MatrixFree(h); }
    }

    internal static bool TryPseudoInverse(Matrix<double> a, out Matrix<double> result)
        => TryWrapF2(a, NativePseudoInverse, out result);

    internal static bool TryNullSpace(Matrix<double> a, out Matrix<double> result)
        => TryWrapF2(a, NativeNullSpace, out result);

    internal static bool TryExpm(Matrix<double> a, out Matrix<double> result)
        => TryWrapF2(a, NativeExpm, out result);

    internal static bool TrySqrtm(Matrix<double> a, out Matrix<double> result)
        => TryWrapF2(a, NativeSqrtm, out result);

    internal static bool TryLogm(Matrix<double> a, out Matrix<double> result)
        => TryWrapF2(a, NativeLogm, out result);

    internal static bool TryHessenberg(Matrix<double> a, out Matrix<double> result)
        => TryWrapF2(a, NativeHessenberg, out result);

    internal static bool TryKronecker(Matrix<double> a, Matrix<double> b, out Matrix<double> result)
    {
        result = null!;
        if (!TryToNative(a, out var ha)) return false;
        try
        {
            if (!TryToNative(b, out var hb)) return false;
            try
            {
                var m = FromNative(NativeKronecker(ha, hb));
                if (m is null) return false;
                result = m;
                return true;
            }
            finally { MatrixFree(hb); }
        }
        catch (DllNotFoundException) { MarkUnavailable(); return false; }
        catch (EntryPointNotFoundException) { MarkUnavailable(); return false; }
        catch (BadImageFormatException) { MarkUnavailable(); return false; }
        finally { MatrixFree(ha); }
    }

    internal static bool TryBlockDiag(Matrix<double>[] matrices, out Matrix<double> result)
    {
        result = null!;
        if (matrices is null || matrices.Length == 0) return false;
        var handles = new long[matrices.Length];
        var created = 0;
        try
        {
            for (var i = 0; i < matrices.Length; i++)
            {
                if (!TryToNative(matrices[i], out handles[i])) return false;
                created = i + 1;
            }
            var m = FromNative(NativeBlockDiag(handles, handles.Length));
            if (m is null) return false;
            result = m;
            return true;
        }
        catch (DllNotFoundException) { MarkUnavailable(); return false; }
        catch (EntryPointNotFoundException) { MarkUnavailable(); return false; }
        catch (BadImageFormatException) { MarkUnavailable(); return false; }
        finally
        {
            for (var i = 0; i < created; i++)
                if (handles[i] > 0) MatrixFree(handles[i]);
        }
    }

    internal static bool TryLuSolve(Matrix<double> a, Vector<double> b, out Vector<double> result)
    {
        result = null!;
        if (a is null || b is null || b.Count != a.RowCount) return false;
        if (!TryToNative(a, out var ha)) return false;
        var hb = -1L;
        try
        {
            hb = MatrixCreate(b.Count, 1);
            if (hb <= 0) return false;
            for (var i = 0; i < b.Count; i++) MatrixSet(hb, i, 0, b[i]);
            var m = FromNative(NativeLuSolve(ha, hb));
            if (m is null || m.ColumnCount < 1) return false;
            var v = new double[m.RowCount];
            for (var i = 0; i < v.Length; i++) v[i] = m[i, 0];
            result = Vector<double>.Build.DenseOfArray(v);
            return true;
        }
        catch (DllNotFoundException) { MarkUnavailable(); return false; }
        catch (EntryPointNotFoundException) { MarkUnavailable(); return false; }
        catch (BadImageFormatException) { MarkUnavailable(); return false; }
        finally
        {
            if (hb > 0) MatrixFree(hb);
            MatrixFree(ha);
        }
    }

    internal static bool TryToeplitz(double[] c, double[] r, out Matrix<double> result)
    {
        result = null!;
        try
        {
            var m = FromNative(NativeToeplitz(c, r, c.Length, r.Length));
            if (m is null) return false;
            result = m; return true;
        }
        catch (DllNotFoundException) { MarkUnavailable(); return false; }
        catch (EntryPointNotFoundException) { MarkUnavailable(); return false; }
        catch (BadImageFormatException) { MarkUnavailable(); return false; }
    }

    internal static bool TryHankel(double[] c, double[] r, out Matrix<double> result)
    {
        result = null!;
        try
        {
            var m = FromNative(NativeHankel(c, r, c.Length, r.Length));
            if (m is null) return false;
            result = m; return true;
        }
        catch (DllNotFoundException) { MarkUnavailable(); return false; }
        catch (EntryPointNotFoundException) { MarkUnavailable(); return false; }
        catch (BadImageFormatException) { MarkUnavailable(); return false; }
    }

    internal static bool TryCirculant(double[] c, out Matrix<double> result)
    {
        result = null!;
        try
        {
            var m = FromNative(NativeCirculant(c, c.Length));
            if (m is null) return false;
            result = m; return true;
        }
        catch (DllNotFoundException) { MarkUnavailable(); return false; }
        catch (EntryPointNotFoundException) { MarkUnavailable(); return false; }
        catch (BadImageFormatException) { MarkUnavailable(); return false; }
    }

    internal static bool TrySubspaceAngles(Matrix<double> a, Matrix<double> b, out double[] result)
    {
        result = [];
        if (!TryToNative(a, out var ha)) return false;
        try
        {
            if (!TryToNative(b, out var hb)) return false;
            try
            {
                /* il kernel ritorna il NUMERO di angoli (non 0) e un buffer malloc'd:
                 * va copiato e liberato (prima il `!= 0` lo trattava come errore). */
                var n = NativeSubspaceAngles(ha, hb, out var p);
                if (n <= 0 || p == IntPtr.Zero) return false;
                try
                {
                    var arr = new double[n];
                    Marshal.Copy(p, arr, 0, n);
                    result = arr;
                    return true;
                }
                finally { try { libc_free(p); } catch { /* piattaforma senza libc: buffer perso, non fatale */ } }
            }
            finally { MatrixFree(hb); }
        }
        catch (DllNotFoundException) { MarkUnavailable(); return false; }
        catch (EntryPointNotFoundException) { MarkUnavailable(); return false; }
        catch (BadImageFormatException) { MarkUnavailable(); return false; }
        finally { MatrixFree(ha); }
    }

    /// <summary>scipy.linalg.solve_triangular — sostituzione in avanti/indietro (kernel C N×1).</summary>
    internal static bool TrySolveTriangular(Matrix<double> a, double[] b, bool lower, out double[] result)
    {
        result = [];
        if (!TryToNative(a, out var h)) return false;
        try
        {
            var m = FromNative(NativeSolveTriangular(h, b, b.Length, lower ? 1 : 0));
            if (m is null) return false;
            if (m.ColumnCount == 1)
            {
                var v = new double[m.RowCount];
                for (var i = 0; i < v.Length; i++) v[i] = m[i, 0];
                result = v;
            }
            else
            {
                var v = new double[m.RowCount * m.ColumnCount];
                for (var i = 0; i < m.RowCount; i++)
                    for (var j = 0; j < m.ColumnCount; j++) v[i * m.ColumnCount + j] = m[i, j];
                result = v;
            }
            return true;
        }
        catch (DllNotFoundException) { MarkUnavailable(); return false; }
        catch (EntryPointNotFoundException) { MarkUnavailable(); return false; }
        catch (BadImageFormatException) { MarkUnavailable(); return false; }
        finally { MatrixFree(h); }
    }

    /// <summary>
    /// scipy.linalg.polar — A = U·P. Il kernel C ritorna una DECOMPOSIZIONE (tipo 5: fattori
    /// U = idx 0, P = idx 1); i fattori sono posseduti dalla decomposizione (non vanno liberati
    /// separatamente: si libera solo l'handle della decomposizione).
    /// </summary>
    internal static bool TryPolar(Matrix<double> a, out Matrix<double> u, out Matrix<double> p)
    {
        u = null!; p = null!;
        if (!TryToNative(a, out var h)) return false;
        try
        {
            var dec = NativePolar(h);
            if (dec <= 0) return false;
            try
            {
                var um = ReadDense(NativeDecompGetFactor(dec, 0));
                var pm = ReadDense(NativeDecompGetFactor(dec, 1));
                if (um is null || pm is null) return false;
                u = um; p = pm;
                return true;
            }
            finally { NativeDecompFree(dec); }
        }
        catch (DllNotFoundException) { MarkUnavailable(); return false; }
        catch (EntryPointNotFoundException) { MarkUnavailable(); return false; }
        catch (BadImageFormatException) { MarkUnavailable(); return false; }
        finally { MatrixFree(h); }
    }

    /// <summary>Fattori di EIG/SCHUR restituiti dal runtime C (matrici già materializzate).</summary>
    internal sealed class EigResult
    {
        internal double[,] T = null!;   // forma di Schur reale (quasi-triangolare)
        internal double[,] Z = null!;   // trasformazione ortogonale (T = Z^T A Z)
        internal double[] D = [];       // parti reali degli autovalori
        internal double[] E = [];       // parti immaginarie degli autovalori
        internal double[,]? VR;         // autovettori reali (null se non richiesti)
        internal double[,]? VI;         // autovettori immaginari (null se non richiesti)
    }

    /// <summary>
    /// EIG/SCHUR: forma di Schur (T, Z) + autovalori e, se richiesti, autovettori destri.
    /// Il runtime C espone due decomposizioni: `gmb_matrix_schur` (tipo 7: T, Z) e
    /// `gmb_matrix_eig` (tipo 6: DREAL, DIMAG, VRREAL, VRIMAG). I fattori DREAL/DIMAG
    /// sono handle NUOVI (vanno liberati), gli altri sono posseduti dalla decomposizione.
    /// </summary>
    internal static bool TryEig(Matrix<double> a, bool withVectors, out EigResult result)
    {
        result = null!;
        if (!TryToNative(a, out var h)) return false;
        try
        {
            var sdec = NativeSchur(h);
            if (sdec <= 0) return false;
            double[,] t;
            double[,] z;
            try
            {
                var tm = ReadDense(NativeDecompGetFactor(sdec, 0));
                var zm = ReadDense(NativeDecompGetFactor(sdec, 1));
                if (tm is null || zm is null) return false;
                t = tm.ToArray();
                z = zm.ToArray();
            }
            finally { NativeDecompFree(sdec); }

            var edec = NativeEig(h);
            if (edec <= 0) return false;
            try
            {
                var dh = NativeDecompGetFactorEx(edec, 0, out var ownedD);
                var ih = NativeDecompGetFactorEx(edec, 1, out var ownedI);
                try
                {
                    var dm = ReadDense(dh);
                    var im = ReadDense(ih);
                    if (dm is null || im is null) return false;
                    var n = dm.RowCount;
                    var d = new double[n];
                    var e = new double[n];
                    for (var i = 0; i < n; i++) { d[i] = dm[i, 0]; e[i] = im[i, 0]; }

                    double[,]? vr = null, vi = null;
                    if (withVectors)
                    {
                        var vrm = ReadDense(NativeDecompGetFactor(edec, 2));
                        var vim = ReadDense(NativeDecompGetFactor(edec, 3));
                        if (vrm is null || vim is null) return false;
                        vr = vrm.ToArray();
                        vi = vim.ToArray();
                    }

                    result = new EigResult { T = t, Z = z, D = d, E = e, VR = vr, VI = vi };
                    return true;
                }
                finally
                {
                    if (ownedD != 0 && dh > 0) MatrixFree(dh);
                    if (ownedI != 0 && ih > 0) MatrixFree(ih);
                }
            }
            finally { NativeDecompFree(edec); }
        }
        catch (DllNotFoundException) { MarkUnavailable(); return false; }
        catch (EntryPointNotFoundException) { MarkUnavailable(); return false; }
        catch (BadImageFormatException) { MarkUnavailable(); return false; }
        finally { MatrixFree(h); }
    }

    /// <summary>Legge un fattore per NOME (liberando l'handle se il kernel ne ha creato uno nuovo).</summary>
    private static bool CopyFactorMatrix(long dec, string name, NativeDecomposition nd)
    {
        var fh = NativeDecompGetFactorNamedEx(dec, name, out var owned);
        try
        {
            if (fh <= 0) return false;
            var m = ReadDense(fh);
            if (m is null) return false;
            nd.AddMatrix(name, m);
            return true;
        }
        finally { if (owned != 0 && fh > 0) MatrixFree(fh); }
    }

    /// <summary>Come <see cref="CopyFactorMatrix"/> ma per i fattori che sono VETTORI (N×1).</summary>
    private static bool CopyFactorVector(long dec, string name, NativeDecomposition nd)
    {
        var fh = NativeDecompGetFactorNamedEx(dec, name, out var owned);
        try
        {
            if (fh <= 0) return false;
            var m = ReadDense(fh);
            if (m is null) return false;
            var v = Vector<double>.Build.Dense(m.RowCount * m.ColumnCount);
            var k = 0;
            for (var i = 0; i < m.RowCount; i++)
                for (var j = 0; j < m.ColumnCount; j++) v[k++] = m[i, j];
            nd.AddVector(name, v);
            return true;
        }
        finally { if (owned != 0 && fh > 0) MatrixFree(fh); }
    }

    /// <summary>
    /// LU/QR/SVD/EVD/Cholesky con i kernel C: i fattori sono materializzati subito e
    /// l'handle della decomposizione viene rilasciato (nessun handle C resta vivo).
    /// `false` = lib non caricabile oppure decomposizione impossibile (es. Cholesky su
    /// matrice non definita positiva, che il kernel rifiuta esplicitamente).
    /// </summary>
    internal static bool TryDecompose(Matrix<double> a, NativeDecompKind kind, out NativeDecomposition result)
    {
        result = null!;
        if (!TryToNative(a, out var h)) return false;
        try
        {
            var dec = kind switch
            {
                NativeDecompKind.Lu => NativeLu(h),
                NativeDecompKind.Qr => NativeQr(h),
                NativeDecompKind.Svd => NativeSvd(h),
                NativeDecompKind.Evd => NativeEvd(h),
                _ => NativeCholesky(h)
            };
            if (dec <= 0) return false;
            try
            {
                var nd = new NativeDecomposition();
                var ok = kind switch
                {
                    NativeDecompKind.Lu => CopyFactorMatrix(dec, "L", nd) && CopyFactorMatrix(dec, "U", nd),
                    NativeDecompKind.Qr => CopyFactorMatrix(dec, "Q", nd) && CopyFactorMatrix(dec, "R", nd),
                    NativeDecompKind.Svd => CopyFactorMatrix(dec, "U", nd) && CopyFactorMatrix(dec, "S", nd)
                                            && CopyFactorMatrix(dec, "VT", nd) && CopyFactorVector(dec, "SVECTOR", nd),
                    NativeDecompKind.Evd => CopyFactorMatrix(dec, "D", nd) && CopyFactorMatrix(dec, "V", nd)
                                            && CopyFactorVector(dec, "DREAL", nd) && CopyFactorVector(dec, "DIMAG", nd),
                    _ => CopyFactorMatrix(dec, "L", nd)
                };
                if (!ok) return false;
                result = nd;
                return true;
            }
            finally { NativeDecompFree(dec); }
        }
        catch (DllNotFoundException) { MarkUnavailable(); return false; }
        catch (EntryPointNotFoundException) { MarkUnavailable(); return false; }
        catch (BadImageFormatException) { MarkUnavailable(); return false; }
        finally { MatrixFree(h); }
    }

    // ── SimdMatrix: ABI flat su handle C (niente MathNet, una sola fonte numerica) ──────────

    private static bool TryToNativeFlat(double[] flat, int rows, int cols, out long h)
    {
        h = -1;
        if (flat is null || rows <= 0 || cols <= 0 || (long)rows * cols != flat.Length) return false;
        try
        {
            h = MatrixCreate(rows, cols);
            if (h <= 0) { h = -1; return false; }
            for (var i = 0; i < rows; i++)
                for (var j = 0; j < cols; j++) MatrixSet(h, i, j, flat[i * cols + j]);
            if (Volatile.Read(ref _state) == 0) Volatile.Write(ref _state, 1);
            return true;
        }
        catch (DllNotFoundException) { MarkUnavailable(); h = -1; return false; }
        catch (EntryPointNotFoundException) { MarkUnavailable(); h = -1; return false; }
        catch (BadImageFormatException) { MarkUnavailable(); h = -1; return false; }
    }

    private static double[]? ReadFlat(long h, out int rows, out int cols)
    {
        rows = 0; cols = 0;
        if (h <= 0) return null;
        rows = MatrixRows(h); cols = MatrixCols(h);
        if (rows <= 0 || cols <= 0) return null;
        var arr = new double[rows * cols];
        var k = 0;
        for (var i = 0; i < rows; i++)
            for (var j = 0; j < cols; j++) arr[k++] = MatrixGet(h, i, j);
        return arr;
    }

    private static bool TryScalarFlat(double[] flat, int rows, int cols, Func<long, double> op, out double result)
    {
        result = 0;
        if (!TryToNativeFlat(flat, rows, cols, out var h)) return false;
        try { result = op(h); return true; }
        catch (DllNotFoundException) { MarkUnavailable(); return false; }
        catch (EntryPointNotFoundException) { MarkUnavailable(); return false; }
        catch (BadImageFormatException) { MarkUnavailable(); return false; }
        finally { MatrixFree(h); }
    }

    internal static bool TryFrobeniusNorm(double[] flat, int rows, int cols, out double result)
        => TryScalarFlat(flat, rows, cols, NativeFrobeniusNorm, out result);
    internal static bool TryOneNorm(double[] flat, int rows, int cols, out double result)
        => TryScalarFlat(flat, rows, cols, NativeOneNorm, out result);
    internal static bool TryInfinityNorm(double[] flat, int rows, int cols, out double result)
        => TryScalarFlat(flat, rows, cols, NativeInfinityNorm, out result);

    private delegate IntPtr AllocFn(long h, out long outn);

    private static bool TryAllocVector(double[] flat, int rows, int cols, AllocFn op, out double[] result)
    {
        result = [];
        if (!TryToNativeFlat(flat, rows, cols, out var h)) return false;
        try
        {
            var p = op(h, out var n);
            if (p == IntPtr.Zero || n <= 0) return false;
            try
            {
                var arr = new double[n];
                Marshal.Copy(p, arr, 0, (int)n);
                result = arr;
                return true;
            }
            finally { try { libc_free(p); } catch { /* piattaforma senza libc: buffer perso, non fatale */ } }
        }
        catch (DllNotFoundException) { MarkUnavailable(); return false; }
        catch (EntryPointNotFoundException) { MarkUnavailable(); return false; }
        catch (BadImageFormatException) { MarkUnavailable(); return false; }
        finally { MatrixFree(h); }
    }

    internal static bool TryRowSums(double[] flat, int rows, int cols, out double[] result)
        => TryAllocVector(flat, rows, cols, NativeRowSums, out result);
    internal static bool TryColSums(double[] flat, int rows, int cols, out double[] result)
        => TryAllocVector(flat, rows, cols, NativeColSums, out result);
    internal static bool TryRowMeans(double[] flat, int rows, int cols, out double[] result)
        => TryAllocVector(flat, rows, cols, NativeRowMeans, out result);
    internal static bool TryColMeans(double[] flat, int rows, int cols, out double[] result)
        => TryAllocVector(flat, rows, cols, NativeColMeans, out result);
    internal static bool TryRowVariances(double[] flat, int rows, int cols, out double[] result)
        => TryAllocVector(flat, rows, cols, NativeRowVariances, out result);
    internal static bool TryColVariances(double[] flat, int rows, int cols, out double[] result)
        => TryAllocVector(flat, rows, cols, NativeColVariances, out result);

    private delegate long TransformFn(long h);

    private static bool TryFlatTransform(double[] flat, int rows, int cols, TransformFn op,
        out double[] result, out int outRows, out int outCols)
    {
        result = []; outRows = 0; outCols = 0;
        if (!TryToNativeFlat(flat, rows, cols, out var h)) return false;
        try
        {
            var r = op(h);
            if (r <= 0) return false;
            try
            {
                var f = ReadFlat(r, out outRows, out outCols);
                if (f is null) return false;
                result = f;
                return true;
            }
            finally { MatrixFree(r); }
        }
        catch (DllNotFoundException) { MarkUnavailable(); return false; }
        catch (EntryPointNotFoundException) { MarkUnavailable(); return false; }
        catch (BadImageFormatException) { MarkUnavailable(); return false; }
        finally { MatrixFree(h); }
    }

    internal static bool TrySlice(double[] flat, int rows, int cols, int r0, int r1, int c0, int c1,
        out double[] result, out int outRows, out int outCols)
        => TryFlatTransform(flat, rows, cols, h => NativeSlice(h, r0, r1, c0, c1), out result, out outRows, out outCols);

    internal static bool TryReshape(double[] flat, int rows, int cols, int newRows, int newCols,
        out double[] result, out int outRows, out int outCols)
        => TryFlatTransform(flat, rows, cols, h => NativeReshape(h, newRows, newCols), out result, out outRows, out outCols);

    internal static bool TryAddRowVector(double[] flat, int rows, int cols, double[] v,
        out double[] result, out int outRows, out int outCols)
        => TryFlatTransform(flat, rows, cols, h => NativeAddRowVector(h, v, v.Length), out result, out outRows, out outCols);

    internal static bool TryAddColVector(double[] flat, int rows, int cols, double[] v,
        out double[] result, out int outRows, out int outCols)
        => TryFlatTransform(flat, rows, cols, h => NativeAddColVector(h, v, v.Length), out result, out outRows, out outCols);

    internal static bool TryConcat(double[] a, int ar, int ac, double[] b, int br, int bc, bool rowsFirst,
        out double[] result, out int outRows, out int outCols)
    {
        result = []; outRows = 0; outCols = 0;
        if (!TryToNativeFlat(a, ar, ac, out var ha)) return false;
        try
        {
            if (!TryToNativeFlat(b, br, bc, out var hb)) return false;
            try
            {
                var r = rowsFirst ? NativeConcatRows(ha, hb) : NativeConcatCols(ha, hb);
                if (r <= 0) return false;
                try
                {
                    var f = ReadFlat(r, out outRows, out outCols);
                    if (f is null) return false;
                    result = f;
                    return true;
                }
                finally { MatrixFree(r); }
            }
            finally { MatrixFree(hb); }
        }
        catch (DllNotFoundException) { MarkUnavailable(); return false; }
        catch (EntryPointNotFoundException) { MarkUnavailable(); return false; }
        catch (BadImageFormatException) { MarkUnavailable(); return false; }
        finally { MatrixFree(ha); }
    }

    internal static bool TryDecomposeFlat(double[] flat, int rows, int cols, NativeDecompKind kind,
        out NativeDecomposition result)
    {
        result = null!;
        if (flat is null || rows <= 0 || cols <= 0 || (long)rows * cols != flat.Length) return false;
        var arr = new double[rows, cols];
        for (var i = 0; i < rows; i++)
            for (var j = 0; j < cols; j++) arr[i, j] = flat[i * cols + j];
        return TryDecompose(DenseMatrix.Build.DenseOfArray(arr), kind, out result);
    }

    private static bool TryBinaryFlatTransform(double[] a, int ar, int ac, double[] b, int br, int bc,
        Func<long, long, long> op, out double[] result, out int outRows, out int outCols)
    {
        result = []; outRows = 0; outCols = 0;
        if (!TryToNativeFlat(a, ar, ac, out var ha)) return false;
        try
        {
            if (!TryToNativeFlat(b, br, bc, out var hb)) return false;
            try
            {
                var r = op(ha, hb);
                if (r <= 0) return false;
                try
                {
                    var f = ReadFlat(r, out outRows, out outCols);
                    if (f is null) return false;
                    result = f;
                    return true;
                }
                finally { MatrixFree(r); }
            }
            finally { MatrixFree(hb); }
        }
        catch (DllNotFoundException) { MarkUnavailable(); return false; }
        catch (EntryPointNotFoundException) { MarkUnavailable(); return false; }
        catch (BadImageFormatException) { MarkUnavailable(); return false; }
        finally { MatrixFree(ha); }
    }

    internal static bool TryAdd(double[] a, int ar, int ac, double[] b, int br, int bc,
        out double[] result, out int outRows, out int outCols)
        => TryBinaryFlatTransform(a, ar, ac, b, br, bc, NativeAddNew, out result, out outRows, out outCols);

    internal static bool TrySub(double[] a, int ar, int ac, double[] b, int br, int bc,
        out double[] result, out int outRows, out int outCols)
        => TryBinaryFlatTransform(a, ar, ac, b, br, bc, NativeSubNew, out result, out outRows, out outCols);

    internal static bool TryMultiply(double[] a, int ar, int ac, double[] b, int br, int bc,
        out double[] result, out int outRows, out int outCols)
        => TryBinaryFlatTransform(a, ar, ac, b, br, bc, NativeMultiply, out result, out outRows, out outCols);

    internal static bool TryScale(double[] flat, int rows, int cols, double scalar,
        out double[] result, out int outRows, out int outCols)
        => TryFlatTransform(flat, rows, cols, h => NativeScaleNew(h, scalar), out result, out outRows, out outCols);

    internal static bool TryTranspose(double[] flat, int rows, int cols,
        out double[] result, out int outRows, out int outCols)
        => TryFlatTransform(flat, rows, cols, NativeTranspose, out result, out outRows, out outCols);

    internal static bool TryInverse(double[] flat, int rows, int cols,
        out double[] result, out int outRows, out int outCols)
        => TryFlatTransform(flat, rows, cols, NativeInverse, out result, out outRows, out outCols);

    internal static bool TryDeterminantFlat(double[] flat, int rows, int cols, out double result)
        => TryScalarFlat(flat, rows, cols, NativeDeterminant, out result);

    private static bool TryVectorProduct(double[] flat, int rows, int cols, double[] vector, bool left,
        out double[] result)
    {
        result = [];
        if (!TryToNativeFlat(flat, rows, cols, out var h)) return false;
        try
        {
            var p = left
                ? NativeMultiplyLeftVectorAlloc(vector, vector.Length, h, out var n)
                : NativeMultiplyVectorAlloc(h, vector, vector.Length, out n);
            if (p == IntPtr.Zero || n <= 0) return false;
            try
            {
                var arr = new double[n];
                Marshal.Copy(p, arr, 0, (int)n);
                result = arr;
                return true;
            }
            finally { try { libc_free(p); } catch { /* piattaforma senza libc: buffer perso, non fatale */ } }
        }
        catch (DllNotFoundException) { MarkUnavailable(); return false; }
        catch (EntryPointNotFoundException) { MarkUnavailable(); return false; }
        catch (BadImageFormatException) { MarkUnavailable(); return false; }
        finally { MatrixFree(h); }
    }

    internal static bool TryMultiplyVector(double[] flat, int rows, int cols, double[] vector, out double[] result)
        => TryVectorProduct(flat, rows, cols, vector, left: false, out result);

    internal static bool TryMultiplyLeftVector(double[] flat, int rows, int cols, double[] vector, out double[] result)
        => TryVectorProduct(flat, rows, cols, vector, left: true, out result);

    internal static bool TryMax(double[] flat, int rows, int cols, out double result)
        => TryScalarFlat(flat, rows, cols, NativeMaxValue, out result);

    internal static bool TryMin(double[] flat, int rows, int cols, out double result)
        => TryScalarFlat(flat, rows, cols, NativeMinValue, out result);

    internal static bool TryArgMax(double[] flat, int rows, int cols, out int row, out int col)
    {
        row = col = 0;
        if (!TryAllocVector(flat, rows, cols, NativeArgMaxAlloc, out var v) || v.Length < 2) return false;
        row = (int)v[0]; col = (int)v[1];
        return true;
    }

    internal static bool TryArgMin(double[] flat, int rows, int cols, out int row, out int col)
    {
        row = col = 0;
        if (!TryAllocVector(flat, rows, cols, NativeArgMinAlloc, out var v) || v.Length < 2) return false;
        row = (int)v[0]; col = (int)v[1];
        return true;
    }

    internal static bool TryMask(double[] flat, int rows, int cols, double threshold, out bool[] result)
    {
        result = [];
        if (!TryToNativeFlat(flat, rows, cols, out var h)) return false;
        try
        {
            var p = NativeAboveMaskAlloc(h, threshold, out var n);
            if (p == IntPtr.Zero || n <= 0) return false;
            try
            {
                var bytes = new byte[n];
                Marshal.Copy(p, bytes, 0, (int)n);
                var mask = new bool[n];
                for (var i = 0; i < n; i++) mask[i] = bytes[i] != 0;
                result = mask;
                return true;
            }
            finally { try { libc_free(p); } catch { /* piattaforma senza libc: buffer perso, non fatale */ } }
        }
        catch (DllNotFoundException) { MarkUnavailable(); return false; }
        catch (EntryPointNotFoundException) { MarkUnavailable(); return false; }
        catch (BadImageFormatException) { MarkUnavailable(); return false; }
        finally { MatrixFree(h); }
    }

    private static bool TryProperty(double[] flat, int rows, int cols, double tol, Func<long, double, int> op, out bool result)
    {
        result = false;
        if (!TryToNativeFlat(flat, rows, cols, out var h)) return false;
        try { result = op(h, tol) != 0; return true; }
        catch (DllNotFoundException) { MarkUnavailable(); return false; }
        catch (EntryPointNotFoundException) { MarkUnavailable(); return false; }
        catch (BadImageFormatException) { MarkUnavailable(); return false; }
        finally { MatrixFree(h); }
    }

    internal static bool TryIsSymmetric(double[] flat, int rows, int cols, double tol, out bool result)
        => TryProperty(flat, rows, cols, tol, NativeIsSymmetricTol, out result);
    internal static bool TryIsOrthogonal(double[] flat, int rows, int cols, double tol, out bool result)
        => TryProperty(flat, rows, cols, tol, NativeIsOrthogonalTol, out result);
    internal static bool TryIsUpperTriangular(double[] flat, int rows, int cols, double tol, out bool result)
        => TryProperty(flat, rows, cols, tol, NativeIsUpperTriangularTol, out result);
    internal static bool TryIsLowerTriangular(double[] flat, int rows, int cols, double tol, out bool result)
        => TryProperty(flat, rows, cols, tol, NativeIsLowerTriangularTol, out result);

}
