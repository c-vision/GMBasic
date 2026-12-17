// FILE: StdLib.SimdMatrix.Utils.cs
// ReSharper disable CheckNamespace
// Max/Min/ArgMax/ArgMin/Mask/GreaterThan delegati ai kernel C; Clamp/Fill/Map restano
// operazioni elemento-per-elemento con callback managed.

namespace CommonLib;

public partial class SimdMatrix
{
    public double Max()
        => MatrixNativeKernels.TryMax(_data, Rows, Cols, out var r) ? r
            : throw new NotSupportedException("SIMDMATRIX.MAX: kernel C non disponibile (libgmb_matrix_flat).");

    public double Min()
        => MatrixNativeKernels.TryMin(_data, Rows, Cols, out var r) ? r
            : throw new NotSupportedException("SIMDMATRIX.MIN: kernel C non disponibile (libgmb_matrix_flat).");

    public (int row, int col) ArgMax()
        => MatrixNativeKernels.TryArgMax(_data, Rows, Cols, out var r, out var c) ? (r, c)
            : throw new NotSupportedException("SIMDMATRIX.ARGMAX: kernel C non disponibile (libgmb_matrix_flat).");

    public (int row, int col) ArgMin()
        => MatrixNativeKernels.TryArgMin(_data, Rows, Cols, out var r, out var c) ? (r, c)
            : throw new NotSupportedException("SIMDMATRIX.ARGMIN: kernel C non disponibile (libgmb_matrix_flat).");

    public void Clamp(double min, double max)
    {
        for (var i = 0; i < _data.Length; i++)
            _data[i] = Math.Max(min, Math.Min(max, _data[i]));
    }

    public void Fill(double value)
    {
        for (var i = 0; i < _data.Length; i++)
            _data[i] = value;
    }

    public void MapInPlace(Func<double, double> func)
    {
        for (var i = 0; i < _data.Length; i++)
            _data[i] = func(_data[i]);
    }

    public SimdMatrix Map(Func<double, double> func)
    {
        var res = new SimdMatrix(Rows, Cols);
        for (var i = 0; i < _data.Length; i++)
            res._data[i] = func(_data[i]);
        return res;
    }

    public bool[,] GreaterThan(double threshold)
    {
        if (!MatrixNativeKernels.TryMask(_data, Rows, Cols, threshold, out var mask))
            throw new NotSupportedException("SIMDMATRIX.GREATERTHAN: kernel C non disponibile (libgmb_matrix_flat).");
        var outMask = new bool[Rows, Cols];
        var k = 0;
        for (var i = 0; i < Rows; i++)
            for (var j = 0; j < Cols; j++)
                outMask[i, j] = mask[k++];
        return outMask;
    }

    public bool[] Mask(double threshold)
        => MatrixNativeKernels.TryMask(_data, Rows, Cols, threshold, out var mask) ? mask
            : throw new NotSupportedException("SIMDMATRIX.MASK: kernel C non disponibile (libgmb_matrix_flat).");
}
