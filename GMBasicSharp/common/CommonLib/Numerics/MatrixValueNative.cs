// FILE: CommonLib/Numerics/MatrixValueNative.cs
// Bridge P/Invoke alle regole del descrittore a valore condivise con il runtime C
// (`gmb_matrix_desc_*` in gmb_matrix_flat): continuità, view a strides, trasposizione
// e copia indipendente. Direzione unica C# → C.
using System;
using System.Runtime.InteropServices;

namespace CommonLib;

internal static class MatrixValueNative
{
    private const string Lib = "gmb_matrix_flat";

    static MatrixValueNative()
    {
        try
        {
            NativeLibrary.SetDllImportResolver(typeof(MatrixValueNative).Assembly,
                (name, _, _) => GmbBoot.ResolveDllImport(name));
        }
        catch (InvalidOperationException) { /* resolver già installato da CommonLib */ }
    }

    [DllImport(Lib, EntryPoint = "gmb_matrix_desc_fill_identity", CallingConvention = CallingConvention.Cdecl)]
    private static extern void FillIdentityRaw([In, Out] double[] storage, long rows, long cols,
        long rowStride, long colStride, long offset);

    [DllImport(Lib, EntryPoint = "gmb_matrix_desc_is_contiguous", CallingConvention = CallingConvention.Cdecl)]
    private static extern int IsContiguousRaw(long rows, long cols, long rowStride, long colStride);

    [DllImport(Lib, EntryPoint = "gmb_matrix_desc_view", CallingConvention = CallingConvention.Cdecl)]
    private static extern int ViewRaw(long rows, long cols, long rowStride, long colStride,
        long offset, long r0, long c0, long vrows, long vcols,
        out long outRows, out long outCols, out long outRowStride, out long outColStride,
        out long outOffset);

    [DllImport(Lib, EntryPoint = "gmb_matrix_desc_transpose", CallingConvention = CallingConvention.Cdecl)]
    private static extern void TransposeRaw(long rows, long cols, long rowStride, long colStride,
        long offset, out long outRows, out long outCols, out long outRowStride,
        out long outColStride, out long outOffset);

    [DllImport(Lib, EntryPoint = "gmb_matrix_desc_copy", CallingConvention = CallingConvention.Cdecl)]
    private static extern void CopyRaw([In] double[] src, long rows, long cols,
        long srcRowStride, long srcColStride, long srcOffset,
        [In, Out] double[] dst, long dstRowStride, long dstColStride, long dstOffset);

    [DllImport(Lib, EntryPoint = "gmb_matrix_desc_intersection", CallingConvention = CallingConvention.Cdecl)]
    private static extern void IntersectionRaw(long rows1, long cols1, long rows2, long cols2,
        out long outRows, out long outCols);

    internal static void FillIdentity(double[] storage, int rows, int cols,
        int rowStride, int colStride, int offset)
        => FillIdentityRaw(storage, rows, cols, rowStride, colStride, offset);

    internal static bool IsContiguous(int rows, int cols, int rowStride, int colStride)
        => IsContiguousRaw(rows, cols, rowStride, colStride) != 0;

    internal static bool TryView(int rows, int cols, int rowStride, int colStride, int offset,
        int r0, int c0, int vrows, int vcols,
        out int outRows, out int outCols, out int outRowStride, out int outColStride,
        out int outOffset)
    {
        var ok = ViewRaw(rows, cols, rowStride, colStride, offset, r0, c0, vrows, vcols,
            out var or, out var oc, out var ors, out var ocs, out var ooff) != 0;
        outRows = (int)or; outCols = (int)oc;
        outRowStride = (int)ors; outColStride = (int)ocs; outOffset = (int)ooff;
        return ok;
    }

    internal static void Transpose(int rows, int cols, int rowStride, int colStride, int offset,
        out int outRows, out int outCols, out int outRowStride, out int outColStride,
        out int outOffset)
    {
        TransposeRaw(rows, cols, rowStride, colStride, offset,
            out var or, out var oc, out var ors, out var ocs, out var ooff);
        outRows = (int)or; outCols = (int)oc;
        outRowStride = (int)ors; outColStride = (int)ocs; outOffset = (int)ooff;
    }

    internal static void Copy(double[] src, int rows, int cols, int srcRowStride, int srcColStride,
        int srcOffset, double[] dst, int dstRowStride, int dstColStride, int dstOffset)
        => CopyRaw(src, rows, cols, srcRowStride, srcColStride, srcOffset,
            dst, dstRowStride, dstColStride, dstOffset);

    internal static void Intersection(int rows1, int cols1, int rows2, int cols2,
        out int outRows, out int outCols)
    {
        IntersectionRaw(rows1, cols1, rows2, cols2, out var r, out var c);
        outRows = (int)r;
        outCols = (int)c;
    }
}
