// FILE: StdLib.SimdMatrix.Broadcasting.cs
// ReSharper disable CheckNamespace
// Broadcasting delegato ai kernel C (`gmb_matrix_add_row_vector`/`add_col_vector`).

namespace CommonLib;

public partial class SimdMatrix
{
    public SimdMatrix AddRowVector(double[] rowVec)
    {
        if (MatrixNativeKernels.CheckDimEq(Cols, rowVec.Length) != 0)
            throw new ArgumentException("Row vector wrong length");
        return MatrixNativeKernels.TryAddRowVector(_data, Rows, Cols, rowVec,
                out var flat, out var rows, out var cols)
            ? new SimdMatrix(flat, rows, cols)
            : throw new NotSupportedException("SIMDMATRIX.ADDROWVECTOR: kernel C non disponibile (libgmb_matrix_flat).");
    }

    public SimdMatrix AddColVector(double[] colVec)
    {
        if (MatrixNativeKernels.CheckDimEq(Rows, colVec.Length) != 0)
            throw new ArgumentException("Col vector wrong length");
        return MatrixNativeKernels.TryAddColVector(_data, Rows, Cols, colVec,
                out var flat, out var rows, out var cols)
            ? new SimdMatrix(flat, rows, cols)
            : throw new NotSupportedException("SIMDMATRIX.ADDCOLVECTOR: kernel C non disponibile (libgmb_matrix_flat).");
    }
}
