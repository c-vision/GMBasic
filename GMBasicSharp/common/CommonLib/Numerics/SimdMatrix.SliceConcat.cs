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
            : throw new NotSupportedException(MatrixNativeKernels.ErrorText(6));

    public static SimdMatrix ConcatCols(SimdMatrix a, SimdMatrix b)
    {
        if (MatrixNativeKernels.CheckDimEq(a.Rows, b.Rows) != 0)
            throw new ArgumentException(MatrixNativeKernels.ErrorText(30));
        return MatrixNativeKernels.TryConcat(a._data, a.Rows, a.Cols, b._data, b.Rows, b.Cols, rowsFirst: false,
                out var flat, out var rows, out var cols)
            ? new SimdMatrix(flat, rows, cols)
            : throw new NotSupportedException(MatrixNativeKernels.ErrorText(3, "CONCATCOLS"));
    }

    public static SimdMatrix ConcatRows(SimdMatrix a, SimdMatrix b)
    {
        if (MatrixNativeKernels.CheckDimEq(a.Cols, b.Cols) != 0)
            throw new ArgumentException(MatrixNativeKernels.ErrorText(31));
        return MatrixNativeKernels.TryConcat(a._data, a.Rows, a.Cols, b._data, b.Rows, b.Cols, rowsFirst: true,
                out var flat, out var rows, out var cols)
            ? new SimdMatrix(flat, rows, cols)
            : throw new NotSupportedException(MatrixNativeKernels.ErrorText(3, "CONCATROWS"));
    }

    public SimdMatrix Reshape(int newRows, int newCols)
    {
        if (MatrixNativeKernels.CheckReshape(Rows, Cols, newRows, newCols) != 0)
            throw new ArgumentException(MatrixNativeKernels.ErrorText(32));
        return MatrixNativeKernels.TryReshape(_data, Rows, Cols, newRows, newCols,
                out var flat, out var rows, out var cols)
            ? new SimdMatrix(flat, rows, cols)
            : throw new NotSupportedException(MatrixNativeKernels.ErrorText(3, "RESHAPE"));
    }
}
