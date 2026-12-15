// FILE: StdLib.SimdMatrix.Norms.cs
// ReSharper disable CheckNamespace
// Norme matriciali delegate ai kernel C del runtime condiviso (`gmb_matrix_*_norm`).

namespace CommonLib;

public partial class SimdMatrix
{
    public double FrobeniusNorm()
        => MatrixNativeKernels.TryFrobeniusNorm(_data, Rows, Cols, out var r) ? r
            : throw new NotSupportedException("SIMDMATRIX.FROBENIUSNORM: kernel C non disponibile (libgmb_matrix_flat).");

    public double OneNorm()
        => MatrixNativeKernels.TryOneNorm(_data, Rows, Cols, out var r) ? r
            : throw new NotSupportedException("SIMDMATRIX.ONENORM: kernel C non disponibile (libgmb_matrix_flat).");

    public double InfinityNorm()
        => MatrixNativeKernels.TryInfinityNorm(_data, Rows, Cols, out var r) ? r
            : throw new NotSupportedException("SIMDMATRIX.INFINITYNORM: kernel C non disponibile (libgmb_matrix_flat).");
}
