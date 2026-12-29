// FILE: StdLib.SimdMatrix.RowsCols.cs
// ReSharper disable CheckNamespace
// Riduzioni per riga/colonna delegate ai kernel C (`gmb_matrix_*_alloc`).

namespace CommonLib;

public partial class SimdMatrix
{
    public double[] RowSums()
        => MatrixNativeKernels.TryRowSums(_data, Rows, Cols, out var r) ? r
            : throw new NotSupportedException(MatrixNativeKernels.ErrorText(3, "ROWSUMS"));

    public double[] ColSums()
        => MatrixNativeKernels.TryColSums(_data, Rows, Cols, out var r) ? r
            : throw new NotSupportedException(MatrixNativeKernels.ErrorText(3, "COLSUMS"));

    public double[] RowMeans()
        => MatrixNativeKernels.TryRowMeans(_data, Rows, Cols, out var r) ? r
            : throw new NotSupportedException(MatrixNativeKernels.ErrorText(3, "ROWMEANS"));

    public double[] ColMeans()
        => MatrixNativeKernels.TryColMeans(_data, Rows, Cols, out var r) ? r
            : throw new NotSupportedException(MatrixNativeKernels.ErrorText(3, "COLMEANS"));

    public double[] RowVariances()
        => MatrixNativeKernels.TryRowVariances(_data, Rows, Cols, out var r) ? r
            : throw new NotSupportedException(MatrixNativeKernels.ErrorText(3, "ROWVARIANCES"));

    public double[] ColVariances()
        => MatrixNativeKernels.TryColVariances(_data, Rows, Cols, out var r) ? r
            : throw new NotSupportedException(MatrixNativeKernels.ErrorText(3, "COLVARIANCES"));
}
