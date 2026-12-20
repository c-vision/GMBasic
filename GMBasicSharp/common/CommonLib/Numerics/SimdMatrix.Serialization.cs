// FILE: StdLib.SimdMatrix.Serialization.cs
// Serializzazione/deserializzazione CSV e JSON delegata al runtime C condiviso
// (`gmb_mxf_to_csv`/`gmb_mxf_to_json`/`gmb_mxf_load_csv`/`gmb_mxf_load_json`,
// lib `gmb_matrix_flat`); qui restano solo API e I/O file host.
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
    public void SaveCsv(string path, string separator = ",") =>
        File.WriteAllText(path, ToCsv(separator));

    /// <summary>Salva la matrice in un file JSON.</summary>
    public void SaveJson(string path) =>
        File.WriteAllText(path, ToJson());

    /// <summary>Carica una matrice da un file CSV.</summary>
    public static SimdMatrix LoadCsv(string path, string separator = ",")
    {
        if (!FileSystemUtilsNative.FileExists(path)) throw new FileNotFoundException($"File CSV non trovato: {path}", path);
        if (!MatrixNativeKernels.TryLoadCsv(path, separator, out var flat, out var rows, out var cols))
            throw new InvalidOperationException($"Il file CSV non contiene una matrice valida: {path}");
        return new SimdMatrix(flat, rows, cols);
    }

    /// <summary>Carica una matrice da un file JSON (formato array di array).</summary>
    /// <exception cref="InvalidOperationException">Se il file JSON non contiene una matrice valida.</exception>
    public static SimdMatrix LoadJson(string path)
    {
        if (!FileSystemUtilsNative.FileExists(path)) throw new FileNotFoundException($"File JSON non trovato: {path}", path);
        if (!MatrixNativeKernels.TryLoadJson(path, out var flat, out var rows, out var cols))
            throw new InvalidOperationException("Il file JSON non contiene una matrice valida.");
        return new SimdMatrix(flat, rows, cols);
    }
}
