// FILE: StdLib.SimdMatrix.SliceConcat.cs
// ReSharper disable CheckNamespace
// Slice/concat/reshape delegati ai kernel C handle-based del runtime condiviso.

namespace CommonLib;

public partial class SimdMatrix
{
    public SimdMatrix Slice(int rowStart, int rowEnd, int colStart, int colEnd)
        => MatrixNativeKernels.TrySlice(_data, Rows, Cols, rowStart, rowEnd, colStart, colEnd,
                out var flat, out var rows, out var cols)
            ? new SimdMatrix(flat, rows, cols)
            : throw new NotSupportedException("SIMDMATRIX.SLICE: kernel C non disponibile o slice non valido (libgmb_matrix_flat).");

    public static SimdMatrix ConcatCols(SimdMatrix a, SimdMatrix b)
    {
        if (a.Rows != b.Rows) throw new ArgumentException("Row mismatch");
        return MatrixNativeKernels.TryConcat(a._data, a.Rows, a.Cols, b._data, b.Rows, b.Cols, rowsFirst: false,
                out var flat, out var rows, out var cols)
            ? new SimdMatrix(flat, rows, cols)
            : throw new NotSupportedException("SIMDMATRIX.CONCATCOLS: kernel C non disponibile (libgmb_matrix_flat).");
    }

    public static SimdMatrix ConcatRows(SimdMatrix a, SimdMatrix b)
    {
        if (a.Cols != b.Cols) throw new ArgumentException("Column mismatch");
        return MatrixNativeKernels.TryConcat(a._data, a.Rows, a.Cols, b._data, b.Rows, b.Cols, rowsFirst: true,
                out var flat, out var rows, out var cols)
            ? new SimdMatrix(flat, rows, cols)
            : throw new NotSupportedException("SIMDMATRIX.CONCATROWS: kernel C non disponibile (libgmb_matrix_flat).");
    }

    public SimdMatrix Reshape(int newRows, int newCols)
    {
        if (newRows * newCols != Rows * Cols)
            throw new ArgumentException("Total size mismatch");
        return MatrixNativeKernels.TryReshape(_data, Rows, Cols, newRows, newCols,
                out var flat, out var rows, out var cols)
            ? new SimdMatrix(flat, rows, cols)
            : throw new NotSupportedException("SIMDMATRIX.RESHAPE: kernel C non disponibile (libgmb_matrix_flat).");
    }
}
