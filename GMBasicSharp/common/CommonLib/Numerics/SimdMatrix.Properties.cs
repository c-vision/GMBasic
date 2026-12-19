// FILE: StdLib.SimdMatrix.Properties.cs
// ReSharper disable CheckNamespace
// Proprietà con tolleranza delegate ai kernel C (`gmb_matrix_is_*_tol` in gmb_matrix_extra.c).

namespace CommonLib;

public partial class SimdMatrix
{
    public bool IsSymmetric(double tol = 1e-10)
    {
        if (MatrixNativeKernels.CheckSquare(Rows, Cols) != 0) return false;
        return MatrixNativeKernels.TryIsSymmetric(_data, Rows, Cols, tol, out var r) ? r
            : throw new NotSupportedException("SIMDMATRIX.ISSYMMETRIC: kernel C non disponibile (libgmb_matrix_flat).");
    }

    public bool IsOrthogonal(double tol = 1e-10)
    {
        if (MatrixNativeKernels.CheckSquare(Rows, Cols) != 0) return false;
        return MatrixNativeKernels.TryIsOrthogonal(_data, Rows, Cols, tol, out var r) ? r
            : throw new NotSupportedException("SIMDMATRIX.ISORTHOGONAL: kernel C non disponibile (libgmb_matrix_flat).");
    }

    public bool IsUpperTriangular(double tol = 1e-10)
    {
        if (MatrixNativeKernels.CheckSquare(Rows, Cols) != 0) return false;
        return MatrixNativeKernels.TryIsUpperTriangular(_data, Rows, Cols, tol, out var r) ? r
            : throw new NotSupportedException("SIMDMATRIX.ISUPPERTRIANGULAR: kernel C non disponibile (libgmb_matrix_flat).");
    }

    public bool IsLowerTriangular(double tol = 1e-10)
    {
        if (MatrixNativeKernels.CheckSquare(Rows, Cols) != 0) return false;
        return MatrixNativeKernels.TryIsLowerTriangular(_data, Rows, Cols, tol, out var r) ? r
            : throw new NotSupportedException("SIMDMATRIX.ISLOWERTRIANGULAR: kernel C non disponibile (libgmb_matrix_flat).");
    }
}
