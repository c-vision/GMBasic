// FILE: StdLib.SimdMatrix.Broadcasting.cs
// ReSharper disable CheckNamespace
// Broadcasting delegato ai kernel C (`gmb_matrix_add_row_vector`/`add_col_vector`).

namespace CommonLib;

public partial class SimdMatrix
{
    public SimdMatrix AddRowVector(double[] rowVec)
    {
        if (MatrixNativeKernels.CheckDimEq(Cols, rowVec.Length) != 0)
            throw new ArgumentException(MatrixNativeKernels.ErrorText(28));
        return MatrixNativeKernels.TryAddRowVector(_data, Rows, Cols, rowVec,
                out var flat, out var rows, out var cols)
            ? new SimdMatrix(flat, rows, cols)
            : throw new NotSupportedException(MatrixNativeKernels.ErrorText(3, "ADDROWVECTOR"));
    }

    public SimdMatrix AddColVector(double[] colVec)
    {
        if (MatrixNativeKernels.CheckDimEq(Rows, colVec.Length) != 0)
            throw new ArgumentException(MatrixNativeKernels.ErrorText(29));
        return MatrixNativeKernels.TryAddColVector(_data, Rows, Cols, colVec,
                out var flat, out var rows, out var cols)
            ? new SimdMatrix(flat, rows, cols)
            : throw new NotSupportedException(MatrixNativeKernels.ErrorText(3, "ADDCOLVECTOR"));
    }
}
