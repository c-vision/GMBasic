// FILE: CommonLib.Numerics.MatrixFuncs.cs
// Funzioni matriciali scipy.linalg per GMBasic: il calcolo vive SOLO nei kernel C del runtime
// (`gmb_matrix_expm/kron/sqrtm/logm/hessenberg`, tramite `MatrixNativeKernels` e la lib
// `gmb_matrix_flat`). Nessun fallback gestito: una sola fonte numerica condivisa con VM/C e
// C99Native. L'implementazione MathNet originale è archiviata in
// `deprecated/commonlib/numerics/MatrixFuncs.cs`.

using MathNet.Numerics.LinearAlgebra;
using MathNet.Numerics.LinearAlgebra.Double;

namespace CommonLib;

public static partial class Numerics
{
    /// <summary>Esponenziale di matrice (scipy.linalg.expm).</summary>
    public static Matrix<double> MatrixExp(Matrix<double> a)
    {
        if (AnalysisNative.CheckSameLen(a.RowCount, a.ColumnCount) != 0)
            throw new ArgumentException("expm richiede una matrice quadrata.", nameof(a));
        if (a.RowCount == 0) return new DenseMatrix(0, 0);
        return MatrixNativeKernels.TryExpm(a, out var r) ? r
            : throw new NotSupportedException("LINALG.EXPM: kernel C `gmb_matrix_expm` non disponibile (libgmb_matrix_flat).");
    }

    /// <summary>Prodotto di Kronecker A⊗B (numpy.kron).</summary>
    public static Matrix<double> MatrixKron(Matrix<double> a, Matrix<double> b)
        => MatrixNativeKernels.TryKronecker(a, b, out var r) ? r
            : throw new NotSupportedException("LINALG.KRONECKER: kernel C `gmb_matrix_kronecker` non disponibile (libgmb_matrix_flat).");

    /// <summary>Radice quadrata di matrice (scipy.linalg.sqrtm): A = V·D·V⁻¹ con D la diag
    /// degli autovalori (reali), sqrtm = V·√D·V⁻¹. Valida per autovalori reali ≥ 0.</summary>
    public static Matrix<double> MatrixSqrt(Matrix<double> a)
    {
        if (AnalysisNative.CheckSameLen(a.RowCount, a.ColumnCount) != 0)
            throw new ArgumentException("sqrtm richiede una matrice quadrata.", nameof(a));
        return MatrixNativeKernels.TrySqrtm(a, out var r) ? r
            : throw new NotSupportedException("LINALG.SQRTM: kernel C `gmb_matrix_sqrtm` non disponibile (libgmb_matrix_flat).");
    }

    /// <summary>Logaritmo di matrice (scipy.linalg.logm): logm = V·log(D)·V⁻¹ con D la diag
    /// degli autovalori (reali > 0).</summary>
    public static Matrix<double> MatrixLogm(Matrix<double> a)
    {
        if (AnalysisNative.CheckSameLen(a.RowCount, a.ColumnCount) != 0)
            throw new ArgumentException("logm richiede una matrice quadrata.", nameof(a));
        return MatrixNativeKernels.TryLogm(a, out var r) ? r
            : throw new NotSupportedException("LINALG.LOGM: kernel C `gmb_matrix_logm` non disponibile (libgmb_matrix_flat).");
    }

    /// <summary>Forma di Hessenberg superiore (scipy.linalg.hessenberg): H = Q·Hh·Qᵀ con
    /// Householder. Zeri sotto la sottodiagonale.</summary>
    public static Matrix<double> MatrixHessenberg(Matrix<double> a)
    {
        if (AnalysisNative.CheckSameLen(a.RowCount, a.ColumnCount) != 0)
            throw new ArgumentException("hessenberg richiede una matrice quadrata.", nameof(a));
        return MatrixNativeKernels.TryHessenberg(a, out var r) ? r
            : throw new NotSupportedException("LINALG.HESSENBERG: kernel C `gmb_matrix_hessenberg` non disponibile (libgmb_matrix_flat).");
    }
}
