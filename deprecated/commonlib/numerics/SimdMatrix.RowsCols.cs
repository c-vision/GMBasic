// FILE: StdLib.SimdMatrix.RowsCols.cs
// ReSharper disable CheckNamespace
// Riduzioni per riga/colonna delegate ai kernel C (`gmb_matrix_*_alloc`).

namespace CommonLib;

public partial class SimdMatrix
{
    public double[] RowSums()
        => MatrixNativeKernels.TryRowSums(_data, Rows, Cols, out var r) ? r
            : throw new NotSupportedException("SIMDMATRIX.ROWSUMS: kernel C non disponibile (libgmb_matrix_flat).");

    public double[] ColSums()
        => MatrixNativeKernels.TryColSums(_data, Rows, Cols, out var r) ? r
            : throw new NotSupportedException("SIMDMATRIX.COLSUMS: kernel C non disponibile (libgmb_matrix_flat).");

    public double[] RowMeans()
        => MatrixNativeKernels.TryRowMeans(_data, Rows, Cols, out var r) ? r
            : throw new NotSupportedException("SIMDMATRIX.ROWMEANS: kernel C non disponibile (libgmb_matrix_flat).");

    public double[] ColMeans()
        => MatrixNativeKernels.TryColMeans(_data, Rows, Cols, out var r) ? r
            : throw new NotSupportedException("SIMDMATRIX.COLMEANS: kernel C non disponibile (libgmb_matrix_flat).");

    public double[] RowVariances()
        => MatrixNativeKernels.TryRowVariances(_data, Rows, Cols, out var r) ? r
            : throw new NotSupportedException("SIMDMATRIX.ROWVARIANCES: kernel C non disponibile (libgmb_matrix_flat).");

    public double[] ColVariances()
        => MatrixNativeKernels.TryColVariances(_data, Rows, Cols, out var r) ? r
            : throw new NotSupportedException("SIMDMATRIX.COLVARIANCES: kernel C non disponibile (libgmb_matrix_flat).");
}
