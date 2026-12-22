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
            case 1: throw new ArgumentException("Percorso CSV mancante.", nameof(path));
            case 2: throw new IOException($"Salvataggio CSV fallito: {path}");
        }
    }

    /// <summary>Salva la matrice in un file JSON.</summary>
    public void SaveJson(string path)
    {
        switch (MatrixNativeKernels.SaveJson(path, _data, Rows, Cols))
        {
            case 1: throw new ArgumentException("Percorso JSON mancante.", nameof(path));
            case 2: throw new IOException($"Salvataggio JSON fallito: {path}");
        }
    }

    /// <summary>Carica una matrice da un file CSV.</summary>
    public static SimdMatrix LoadCsv(string path, string separator = ",")
    {
        var status = MatrixNativeKernels.LoadCsv(path, separator, out var flat, out var rows, out var cols);
        if (status == 1) throw new FileNotFoundException($"File CSV non trovato: {path}", path);
        if (status != 0) throw new InvalidOperationException($"Il file CSV non contiene una matrice valida: {path}");
        return new SimdMatrix(flat, rows, cols);
    }

    /// <summary>Carica una matrice da un file JSON (formato array di array).</summary>
    /// <exception cref="InvalidOperationException">Se il file JSON non contiene una matrice valida.</exception>
    public static SimdMatrix LoadJson(string path)
    {
        var status = MatrixNativeKernels.LoadJson(path, out var flat, out var rows, out var cols);
        if (status == 1) throw new FileNotFoundException($"File JSON non trovato: {path}", path);
        if (status != 0) throw new InvalidOperationException("Il file JSON non contiene una matrice valida.");
        return new SimdMatrix(flat, rows, cols);
    }
}
