// FILE: StdLib.SimdMatrix.Decomposition.cs
// ReSharper disable MemberCanBePrivate.Global
// ReSharper disable CheckNamespace
// ReSharper disable InconsistentNaming

namespace CommonLib;

using MathNet.Numerics.LinearAlgebra;
using MathNet.Numerics.LinearAlgebra.Double;

/// <summary>
/// Decomposizioni di <see cref="SimdMatrix"/> eseguite dai kernel C del runtime condiviso
/// (`gmb_matrix_lu/qr/cholesky/svd/evd` tramite <see cref="NativeDecomposition"/>): una sola
/// fonte numerica con VM/C e C99Native. Nessun algoritmo managed/MathNet di riserva.
/// </summary>
public partial class SimdMatrix
{
    private static SimdMatrix FromNativeMatrix(Matrix<double> m)
        => new(m.ToRowMajorArray(), m.RowCount, m.ColumnCount);

    private NativeDecomposition Decompose(NativeDecompKind kind, string what)
    {
        if (!MatrixNativeKernels.TryDecomposeFlat(_data, Rows, Cols, kind, out var nd))
            throw new NotSupportedException(MatrixNativeKernels.ErrorText(4, what));
        return nd;
    }

    /// <summary>
    /// Decomposizione LU (kernel C con pivot parziale).
    /// Restituisce (L,U) con L triangolare inferiore e U triangolare superiore.
    /// </summary>
    public (SimdMatrix L, SimdMatrix U) LU()
    {
        if (MatrixNativeKernels.CheckSquare(Rows, Cols) != 0)
            throw new InvalidOperationException(MatrixNativeKernels.ErrorText(34));
        var nd = Decompose(NativeDecompKind.Lu, "LU");
        if (!nd.TryMatrix("L", out var l) || !nd.TryMatrix("U", out var u))
            throw new NotSupportedException(MatrixNativeKernels.ErrorText(5, "LU", "fattori L/U assenti"));
        return (FromNativeMatrix(l), FromNativeMatrix(u));
    }

    /// <summary>Decomposizione QR tramite kernel C (Householder).</summary>
    public (SimdMatrix Q, SimdMatrix R) QR()
    {
        var nd = Decompose(NativeDecompKind.Qr, "QR");
        if (!nd.TryMatrix("Q", out var q) || !nd.TryMatrix("R", out var r))
            throw new NotSupportedException(MatrixNativeKernels.ErrorText(5, "QR", "fattori Q/R assenti"));
        return (FromNativeMatrix(q), FromNativeMatrix(r));
    }

    /// <summary>Decomposizione di Cholesky (matrici simmetriche positive definite), L tale che A = L·Lᵀ.</summary>
    public SimdMatrix Cholesky()
    {
        if (MatrixNativeKernels.CheckSquare(Rows, Cols) != 0)
            throw new InvalidOperationException(MatrixNativeKernels.ErrorText(18));
        var nd = Decompose(NativeDecompKind.Cholesky, "CHOLESKY");
        if (!nd.TryMatrix("L", out var l))
            throw new NotSupportedException(MatrixNativeKernels.ErrorText(5, "CHOLESKY", "fattore L assente"));
        return FromNativeMatrix(l);
    }

    /// <summary>SVD tramite kernel C: (U, S, Vt) con S diagonale dei valori singolari.</summary>
    public (SimdMatrix U, SimdMatrix S, SimdMatrix Vt) SVD()
    {
        var nd = Decompose(NativeDecompKind.Svd, "SVD");
        if (!nd.TryMatrix("U", out var u) || !nd.TryMatrix("S", out var s) || !nd.TryMatrix("VT", out var vt))
            throw new NotSupportedException(MatrixNativeKernels.ErrorText(5, "SVD", "fattori U/S/VT assenti"));
        return (FromNativeMatrix(u), FromNativeMatrix(s), FromNativeMatrix(vt));
    }

    /// <summary>Autovalori/autovettori tramite il kernel EVD C (matrice simmetrica).</summary>
    public (double[] eigenvalues, SimdMatrix eigenvectors) Eigen()
    {
        var nd = Decompose(NativeDecompKind.Evd, "EVD");
        if (!nd.TryVector("DREAL", out var evals) || !nd.TryMatrix("V", out var evecs))
            throw new NotSupportedException(MatrixNativeKernels.ErrorText(5, "EIGEN", "fattori DREAL/V assenti"));
        return (evals.ToArray(), FromNativeMatrix(evecs));
    }
}
