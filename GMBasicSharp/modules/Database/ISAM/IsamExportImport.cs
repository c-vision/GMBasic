// FILE: Basic.ISAM.IsamExportImport
//
// Export/import JSON e DBF per il tooling offline. Dopo la migrazione (2026-12-10) è un
// client P/Invoke delle funzioni C esportate da libgmb_db (`IsamExportImport_*`): schema,
// record e conversioni di tipo (currency *10^4, double/single in bit IEEE, date/ticks)
// vivono nel motore C — una sola implementazione (§0bis).
using System.Runtime.InteropServices;
using Basic.Databases;

namespace Basic.ISAM;

/// <summary>Export/import JSON round-trip e DBF per tooling offline (motore C).</summary>
public static class IsamExportImport
{
    private const string Lib = "gmb_db";

    static IsamExportImport()
    {
        try
        {
            NativeLibrary.SetDllImportResolver(typeof(IsamExportImport).Assembly,
                static (name, _, _) => CommonLib.GmbBoot.ResolveDllImport(name));
        }
        catch (InvalidOperationException) { /* un altro tipo dell'assembly ha già installato il resolver */ }
    }

    [DllImport(Lib, EntryPoint = "IsamExportImport_ExportJson", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CExportJson(
        [MarshalAs(UnmanagedType.LPUTF8Str)] string sourceIsdb,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string outputJsonPath,
        IntPtr schema);

    [DllImport(Lib, EntryPoint = "IsamExportImport_ImportJson", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CImportJson(
        [MarshalAs(UnmanagedType.LPUTF8Str)] string destinationIsdb,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string inputJsonPath);

    [DllImport(Lib, EntryPoint = "IsamExportImport_ExportDbf", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CExportDbf(
        [MarshalAs(UnmanagedType.LPUTF8Str)] string sourceIsdb,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string outputDbfPath,
        IntPtr schema);

    [DllImport(Lib, EntryPoint = "IsamExportImport_ImportDbfEx", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CImportDbfEx(
        [MarshalAs(UnmanagedType.LPUTF8Str)] string sourceDbf,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string destinationIsdb,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? primaryKeyFieldName,
        int primaryKeyLength,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? typeName,
        IntPtr[]? fieldNames,
        IntPtr[]? fieldTypes,
        int fieldCount);

    /// <summary>Esporta schema ISCH + record attivi in JSON (schema letto dal motore C).</summary>
    public static void ExportJson(string sourceIsdb, string outputJsonPath, KeyExpressionEvaluatorCallback evaluator)
    {
        ArgumentException.ThrowIfNullOrWhiteSpace(sourceIsdb);
        ArgumentException.ThrowIfNullOrWhiteSpace(outputJsonPath);
        ArgumentNullException.ThrowIfNull(evaluator);
        if (!File.Exists(sourceIsdb))
            throw new FileNotFoundException("ISAM file not found.", sourceIsdb);

        var rc = CExportJson(sourceIsdb, outputJsonPath, IntPtr.Zero);
        if (rc != 0)
            throw new InvalidOperationException($"ISAM export JSON fallito (gmb_db rc={rc}): {sourceIsdb}");
    }

    /// <summary>Crea un nuovo <c>.isdb</c> da un export JSON.</summary>
    public static void ImportJson(string destinationIsdb, string inputJsonPath, KeyExpressionEvaluatorCallback evaluator)
    {
        ArgumentException.ThrowIfNullOrWhiteSpace(destinationIsdb);
        ArgumentException.ThrowIfNullOrWhiteSpace(inputJsonPath);
        ArgumentNullException.ThrowIfNull(evaluator);
        if (!File.Exists(inputJsonPath))
            throw new FileNotFoundException("JSON export not found.", inputJsonPath);
        if (File.Exists(destinationIsdb))
            throw new InvalidOperationException($"Destination already exists: {destinationIsdb}");

        var rc = CImportJson(destinationIsdb, inputJsonPath);
        if (rc != 0)
            throw new InvalidOperationException($"ISAM import JSON fallito (gmb_db rc={rc}): {inputJsonPath}");
    }

    /// <summary>Esporta i record attivi in un file DBF Visual FoxPro (schema letto dal C).</summary>
    public static void ExportDbf(string sourceIsdb, string outputDbfPath, KeyExpressionEvaluatorCallback evaluator)
    {
        ArgumentException.ThrowIfNullOrWhiteSpace(sourceIsdb);
        ArgumentException.ThrowIfNullOrWhiteSpace(outputDbfPath);
        ArgumentNullException.ThrowIfNull(evaluator);
        if (!File.Exists(sourceIsdb))
            throw new FileNotFoundException("ISAM file not found.", sourceIsdb);
        if (File.Exists(outputDbfPath))
            throw new InvalidOperationException($"Destination already exists: {outputDbfPath}");

        var rc = CExportDbf(sourceIsdb, outputDbfPath, IntPtr.Zero);
        if (rc != 0)
            throw new InvalidOperationException($"ISAM export DBF fallito (gmb_db rc={rc}): {sourceIsdb}");
    }

    /// <summary>Importa un file DBF in un nuovo <c>.isdb</c> (schema dal DBF + override del TYPE
    /// BASIC: nomi reali e tipi ISAM, così il successivo `ISAM OPEN ... OF &lt;UDT&gt;` è compatibile).</summary>
    /// <param name="typeName">Nome del TYPE BASIC (`TYPE &lt;UDT&gt;`); se null, nome del file destinazione.</param>
    /// <param name="fieldOverridesInOrder">Nome reale + short-code ISAM ("STRING"/"LONG"/…)
    /// di ogni campo del TYPE, nell'ordine di dichiarazione (stesso ordine del DBF).</param>
    public static void ImportDbf(
        string sourceDbf,
        string destinationIsdb,
        KeyExpressionEvaluatorCallback? evaluator,
        string? primaryKeyFieldName = null,
        int primaryKeyLength = 16,
        string? typeName = null,
        IReadOnlyList<(string Name, string TypeCode)>? fieldOverridesInOrder = null)
    {
        ArgumentException.ThrowIfNullOrWhiteSpace(sourceDbf);
        ArgumentException.ThrowIfNullOrWhiteSpace(destinationIsdb);
        // evaluator ignorato: le chiavi le valuta il motore C.

        if (!File.Exists(sourceDbf))
            throw new FileNotFoundException("DBF file not found.", sourceDbf);
        if (File.Exists(destinationIsdb))
            throw new InvalidOperationException($"Destination already exists: {destinationIsdb}");

        string[]? names = null, types = null;
        var count = 0;
        if (fieldOverridesInOrder is { Count: > 0 })
        {
            count = fieldOverridesInOrder.Count;
            names = new string[count];
            types = new string[count];
            for (var i = 0; i < count; i++)
            {
                names[i] = fieldOverridesInOrder[i].Name ?? "";
                types[i] = fieldOverridesInOrder[i].TypeCode ?? "";
            }
        }

        IntPtr[]? namesPtr = null, typesPtr = null;
        try
        {
            namesPtr = ToUtf8Array(names);
            typesPtr = ToUtf8Array(types);
            var rc = CImportDbfEx(sourceDbf, destinationIsdb,
                string.IsNullOrWhiteSpace(primaryKeyFieldName) ? null : primaryKeyFieldName,
                primaryKeyLength > 0 ? primaryKeyLength : 16,
                string.IsNullOrWhiteSpace(typeName) ? null : typeName,
                namesPtr, typesPtr, count);
            if (rc != 0)
                throw new InvalidOperationException($"ISAM import DBF fallito (gmb_db rc={rc}): {sourceDbf}");
        }
        finally
        {
            FreeUtf8Array(namesPtr);
            FreeUtf8Array(typesPtr);
        }

        // Il DBF letto dal motore C crea `<sorgente>.wal.xlock` (lock di processo del WAL):
        // la conversione è chiusa, si rimuove l'artefatto (parità col vecchio percorso).
        try
        {
            var xl = Path.ChangeExtension(sourceDbf, ".wal") + ".xlock";
            File.Delete(xl);
        }
        catch { /* best effort */ }
    }

    private static IntPtr[]? ToUtf8Array(IReadOnlyList<string>? values)
    {
        if (values is null || values.Count == 0) return null;
        var arr = new IntPtr[values.Count];
        for (var i = 0; i < values.Count; i++)
            arr[i] = Marshal.StringToCoTaskMemUTF8(values[i] ?? "");
        return arr;
    }

    private static void FreeUtf8Array(IntPtr[]? values)
    {
        if (values is null) return;
        foreach (var p in values)
            if (p != IntPtr.Zero) Marshal.FreeCoTaskMem(p);
    }
}
