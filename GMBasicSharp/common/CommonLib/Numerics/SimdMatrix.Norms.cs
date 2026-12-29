// FILE: StdLib.SimdMatrix.Norms.cs
// ReSharper disable CheckNamespace
// Norme matriciali delegate ai kernel C del runtime condiviso (`gmb_matrix_*_norm`).

namespace CommonLib;

public partial class SimdMatrix
{
    public double FrobeniusNorm()
        => MatrixNativeKernels.TryFrobeniusNorm(_data, Rows, Cols, out var r) ? r
            : throw new NotSupportedException(MatrixNativeKernels.ErrorText(3, "FROBENIUSNORM"));

    public double OneNorm()
        => MatrixNativeKernels.TryOneNorm(_data, Rows, Cols, out var r) ? r
            : throw new NotSupportedException(MatrixNativeKernels.ErrorText(3, "ONENORM"));

    public double InfinityNorm()
        => MatrixNativeKernels.TryInfinityNorm(_data, Rows, Cols, out var r) ? r
            : throw new NotSupportedException(MatrixNativeKernels.ErrorText(3, "INFINITYNORM"));
}
