// FILE: StdLib.Numerics.LinAlg.cs
// Algebra lineare (determinante, rango, pseudoinversa, spazio nullo, norme, Kronecker,
// block-diag, solve) delegata ai kernel C `gmb_matrix_*`/`gmb_vector_*_flat` del runtime
// condiviso. Nessun fallback gestito: una sola fonte numerica con VM/C e C99Native.
// L'implementazione MathNet originale è archiviata in
// `deprecated/commonlib/numerics/LinAlg.cs`.

using MathNet.Numerics.LinearAlgebra;
using MathNet.Numerics.LinearAlgebra.Double;

namespace CommonLib;

public static partial class Numerics
{
    /// <summary>
    /// Calcola il determinante di una matrice quadrata.
    /// </summary>
    public static double MatrixDeterminant(Matrix<double> m)
    {
        if (AnalysisNative.CheckSameLen(m.RowCount, m.ColumnCount) != 0)
            throw new ArgumentException("Il determinante richiede una matrice quadrata.");
        return MatrixNativeKernels.TryDeterminant(m, out var r) ? r
            : throw new NotSupportedException("LINALG.DETERMINANT: kernel C `gmb_matrix_determinant` non disponibile (libgmb_matrix_flat).");
    }

    /// <summary>
    /// Calcola il prodotto scalare (dot product) tra due vettori.
    /// </summary>
    public static double VectorDotProduct(Vector<double> v1, Vector<double> v2)
    {
        if (AnalysisNative.CheckSameLen(v1.Count, v2.Count) != 0)
            throw new ArgumentException("Dimensioni vettore incompatibili.");
        return VectorMetricsNative.Dot(v1.ToArray(), v1.Count, v2.ToArray(), v2.Count);
    }

    /// <summary>
    /// Calcola la norma euclidea (L2) di un vettore.
    /// </summary>
    public static double VectorNorm(Vector<double> v) => VectorMetricsNative.Norm(v.ToArray(), v.Count);

    /// <summary>
    /// Calcola la matrice pseudoinversa (Moore-Penrose) tramite SVD.
    /// </summary>
    public static Matrix<double> PseudoInverse(Matrix<double> m)
        => MatrixNativeKernels.TryPseudoInverse(m, out var r) ? r
            : throw new NotSupportedException("LINALG.PINVERSE: kernel C `gmb_matrix_pseudo_inverse` non disponibile (libgmb_matrix_flat).");

    /// <summary>
    /// Calcola il rank (rango) di una matrice tramite SVD.
    /// </summary>
    public static int MatrixRank(Matrix<double> m)
        => MatrixNativeKernels.TryRank(m, out var r) ? r
            : throw new NotSupportedException("LINALG.RANK: kernel C `gmb_matrix_rank` non disponibile (libgmb_matrix_flat).");

    /// <summary>
    /// Risolve il problema dei minimi quadrati Ax = b.
    /// </summary>
    public static Vector<double> Lstsq(Matrix<double> A, Vector<double> b)
        => MatrixNativeKernels.TryLuSolve(A, b, out var r) ? r
            : throw new NotSupportedException("LINALG.LSTSQ: kernel C `gmb_matrix_lu_solve` non disponibile o sistema non risolvibile (libgmb_matrix_flat).");

    /// <summary>
    /// Calcola la traccia di una matrice (somma degli elementi sulla diagonale principale).
    /// </summary>
    public static double MatrixTrace(Matrix<double> m)
    {
        if (AnalysisNative.CheckSameLen(m.RowCount, m.ColumnCount) != 0)
            throw new ArgumentException("Matrix must be square");
        return MatrixNativeKernels.TryTrace(m, out var r) ? r
            : throw new NotSupportedException("LINALG.TRACE: kernel C `gmb_matrix_trace` non disponibile (libgmb_matrix_flat).");
    }

    /// <summary>
    /// Calcola il prodotto di Kronecker tra due matrici.
    /// </summary>
    public static Matrix<double> Kronecker(Matrix<double> a, Matrix<double> b)
        => MatrixNativeKernels.TryKronecker(a, b, out var r) ? r
            : throw new NotSupportedException("LINALG.KRONECKER: kernel C `gmb_matrix_kronecker` non disponibile (libgmb_matrix_flat).");

    /// <summary>
    /// Costruisce una matrice diagonale a blocchi da una sequenza di matrici.
    /// </summary>
    public static Matrix<double> BlockDiag(params Matrix<double>[] matrices)
    {
        if (matrices.Length == 0)
            return new DenseMatrix(0, 0);
        return MatrixNativeKernels.TryBlockDiag(matrices, out var r) ? r
            : throw new NotSupportedException("LINALG.BLOCKDIAG: kernel C `gmb_matrix_block_diag` non disponibile (libgmb_matrix_flat).");
    }

    /// <summary>
    /// Calcola lo spazio nullo (null space) di una matrice tramite SVD.
    /// </summary>
    public static Matrix<double> NullSpace(Matrix<double> m)
        => MatrixNativeKernels.TryNullSpace(m, out var r) ? r
            : throw new NotSupportedException("LINALG.NULLSPACE: kernel C `gmb_matrix_null_space` non disponibile (libgmb_matrix_flat).");

    /// <summary>
    /// Calcola la norma di una matrice (L2 norm = massimo valore singolare).
    /// </summary>
    public static double MatrixNorm(Matrix<double> m)
        => MatrixNativeKernels.TryNorm(m, out var r) ? r
            : throw new NotSupportedException("LINALG.NORM: kernel C `gmb_matrix_norm` non disponibile (libgmb_matrix_flat).");

    /// <summary>
    /// Risolve un sistema lineare Ax = b usando la decomposizione LU.
    /// </summary>
    public static Vector<double> LuSolve(Matrix<double> A, Vector<double> b)
        => MatrixNativeKernels.TryLuSolve(A, b, out var r) ? r
            : throw new NotSupportedException("LINALG.SOLVE: kernel C `gmb_matrix_lu_solve` non disponibile o sistema non risolvibile (libgmb_matrix_flat).");
}
