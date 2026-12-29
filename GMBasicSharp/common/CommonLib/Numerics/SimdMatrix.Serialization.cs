// FILE: StdLib.SimdMatrix.Serialization.cs
// Serializzazione/deserializzazione CSV e JSON delegata al runtime C condiviso
// (`gmb_mxf_to_csv`/`gmb_mxf_to_json`/`gmb_mxf_save_*`/`gmb_mxf_load_*_status`,
// lib `gmb_matrix_flat`): calcolo, I/O file e guardie/stati vivono nel C.
// ReSharper disable CheckNamespace
// ReSharper disable MemberCanBePrivate.Global

namespace CommonLib;

public partial class SimdMatrix
{
    /// <summary>Serializza la matrice come CSV (separatore personalizzabile, default ",").</summary>
    public string ToCsv(string separator = ",")
        => MatrixNativeKernels.ToCsv(_data, Rows, Cols, separator);

    /// <summary>Serializza la matrice come JSON (array di array).</summary>
    public string ToJson() => MatrixNativeKernels.ToJson(_data, Rows, Cols);

    /// <summary>Salva la matrice in un file CSV.</summary>
    public void SaveCsv(string path, string separator = ",")
    {
        switch (MatrixNativeKernels.SaveCsv(path, _data, Rows, Cols, separator))
        {
            case 1: throw new ArgumentException(MatrixNativeKernels.ErrorText(35), nameof(path));
            case 2: throw new IOException(MatrixNativeKernels.ErrorText(7, path));
        }
    }

    /// <summary>Salva la matrice in un file JSON.</summary>
    public void SaveJson(string path)
    {
        switch (MatrixNativeKernels.SaveJson(path, _data, Rows, Cols))
        {
            case 1: throw new ArgumentException(MatrixNativeKernels.ErrorText(36), nameof(path));
            case 2: throw new IOException(MatrixNativeKernels.ErrorText(8, path));
        }
    }

    /// <summary>Carica una matrice da un file CSV.</summary>
    public static SimdMatrix LoadCsv(string path, string separator = ",")
    {
        var status = MatrixNativeKernels.LoadCsv(path, separator, out var flat, out var rows, out var cols);
        if (status == 1) throw new FileNotFoundException(MatrixNativeKernels.ErrorText(9, path), path);
        if (status != 0) throw new InvalidOperationException(MatrixNativeKernels.ErrorText(10, path));
        return new SimdMatrix(flat, rows, cols);
    }

    /// <summary>Carica una matrice da un file JSON (formato array di array).</summary>
    /// <exception cref="InvalidOperationException">Se il file JSON non contiene una matrice valida.</exception>
    public static SimdMatrix LoadJson(string path)
    {
        var status = MatrixNativeKernels.LoadJson(path, out var flat, out var rows, out var cols);
        if (status == 1) throw new FileNotFoundException(MatrixNativeKernels.ErrorText(11, path), path);
        if (status != 0) throw new InvalidOperationException(MatrixNativeKernels.ErrorText(37));
        return new SimdMatrix(flat, rows, cols);
    }
}
