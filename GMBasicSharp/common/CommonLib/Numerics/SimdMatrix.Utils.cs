// FILE: StdLib.SimdMatrix.Utils.cs
// ReSharper disable CheckNamespace
// Max/Min/ArgMax/ArgMin/Mask/GreaterThan delegati ai kernel C; Clamp/Fill/Map restano
// operazioni elemento-per-elemento con callback managed.

namespace CommonLib;

public partial class SimdMatrix
{
    public double Max()
        => MatrixNativeKernels.TryMax(_data, Rows, Cols, out var r) ? r
            : throw new NotSupportedException(MatrixNativeKernels.ErrorText(3, "MAX"));

    public double Min()
        => MatrixNativeKernels.TryMin(_data, Rows, Cols, out var r) ? r
            : throw new NotSupportedException(MatrixNativeKernels.ErrorText(3, "MIN"));

    public (int row, int col) ArgMax()
        => MatrixNativeKernels.TryArgMax(_data, Rows, Cols, out var r, out var c) ? (r, c)
            : throw new NotSupportedException(MatrixNativeKernels.ErrorText(3, "ARGMAX"));

    public (int row, int col) ArgMin()
        => MatrixNativeKernels.TryArgMin(_data, Rows, Cols, out var r, out var c) ? (r, c)
            : throw new NotSupportedException(MatrixNativeKernels.ErrorText(3, "ARGMIN"));

    public void Clamp(double min, double max) => MatrixNativeKernels.Clamp(_data, min, max);

    public void Fill(double value) => MatrixNativeKernels.Fill(_data, value);

    public void MapInPlace(Func<double, double> func) => MatrixNativeKernels.MapInPlace(_data, func);

    public SimdMatrix Map(Func<double, double> func)
    {
        var res = new SimdMatrix(Rows, Cols);
        MatrixNativeKernels.MapInto(_data, res._data, func);
        return res;
    }

    public bool[,] GreaterThan(double threshold)
    {
        if (!MatrixNativeKernels.TryMask(_data, Rows, Cols, threshold, out var mask))
            throw new NotSupportedException(MatrixNativeKernels.ErrorText(3, "GREATERTHAN"));
        var outMask = new bool[Rows, Cols];
        var k = 0;
        for (var i = 0; i < Rows; i++)
            for (var j = 0; j < Cols; j++)
                outMask[i, j] = mask[k++];
        return outMask;
    }

    public bool[] Mask(double threshold)
        => MatrixNativeKernels.TryMask(_data, Rows, Cols, threshold, out var mask) ? mask
            : throw new NotSupportedException(MatrixNativeKernels.ErrorText(3, "MASK"));
}
