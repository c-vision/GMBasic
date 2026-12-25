// FILE: CommonLib.FileReadWriteUtils.cs

using System.Runtime.InteropServices;
using System.Text;

/* 
 * FileReadWriteUtils.cs: metodi statici per lettura e scrittura di file (ReadAllText, ReadAllBytes, ReadAllLines, Write, Append, CSV)
 * 
 * FUNZIONI:
 * - CoreReadAllText(path): legge tutto il testo da un file
 * - ReadAllBytes(fileName/file): legge tutti i byte da un file
 * - CoreReadAllLines(file/encoding): legge tutte le righe di un file
 * - CoreReadLines(fileName/file/encoding): legge righe in modo lazy
 * - CoreWriteAllBytes(fileName/file, bytes): scrive byte array su file
 * - CoreWriteAllLines(fileName/file, contents/encoding): scrive righe su file
 * - CoreWriteAllText(fileName/file, contents/encoding): scrive testo su file
 * - CoreAppendAllLines(fileName/file, contents/encoding): appende righe a file
 * - CoreAppendAllText(fileName/file, contents/encoding): appende testo a file
 * - ReadBytes(reader, bytesToRead): legge byte da BinaryReader
 * - WriteBytes(writer, buffer, bytesToWrite): scrive byte su BinaryWriter
 * - SplitCsvLine(line): suddivide una riga CSV
 */

namespace CommonLib;

/// <summary>
/// Provides static convenience methods for reading from and writing to files.
/// Wraps the <see cref="System.IO.File"/> class with overloads accepting both string paths and <see cref="FileInfo"/> objects.
/// </summary>
public static class FileReadWriteUtils
{
    /// <summary>
    /// Reads all text from a file using the default encoding (UTF-8).
    /// </summary>
    /// <param name="path">The path to the file to read.</param>
    /// <returns>The complete text contents of the file.</returns>
    /// <exception cref="FileNotFoundException">Thrown if the file does not exist.</exception>
    public static string CoreReadAllText(string path)
        => FileSystemUtilsNative.ReadAllText(path);

    /// <summary>
    /// Reads all bytes from the specified file.
    /// </summary>
    /// <param name="fileName">The path to the file to read.</param>
    /// <returns>A byte array containing the contents of the file.</returns>
    /// <exception cref="FileNotFoundException">Thrown if the file does not exist.</exception>
    public static byte[] ReadAllBytes(string fileName) => ReadAllBytes(new FileInfo(fileName));

    /// <summary>
    /// Reads all bytes from the specified file.
    /// </summary>
    /// <param name="file">The <see cref="FileInfo"/> representing the file to read.</param>
    /// <returns>A byte array containing the contents of the file.</returns>
    /// <exception cref="FileNotFoundException">Thrown if the file does not exist.</exception>
    public static byte[] ReadAllBytes(FileInfo file) => FileSystemUtilsNative.ReadAllBytes(file.FullName);

    /// <summary>
    /// Reads all lines from the specified file using the default encoding (UTF-8).
    /// </summary>
    /// <param name="fileName">The path to the file to read.</param>
    /// <returns>A string array containing all lines of the file.</returns>
    /// <exception cref="FileNotFoundException">Thrown if the file does not exist.</exception>
    public static string[] ReadAllLines(string fileName) => CoreReadAllLines(new FileInfo(fileName));

    /// <summary>
    /// Reads all lines from the specified file using the default encoding (UTF-8).
    /// </summary>
    /// <param name="file">The <see cref="FileInfo"/> representing the file to read.</param>
    /// <returns>A string array containing all lines of the file.</returns>
    /// <exception cref="FileNotFoundException">Thrown if the file does not exist.</exception>
    public static string[] CoreReadAllLines(FileInfo file) => FileSystemUtilsNative.ReadLines(file.FullName);

    /// <summary>
    /// Reads all lines from the specified file using the given encoding.
    /// </summary>
    /// <param name="file">The <see cref="FileInfo"/> representing the file to read.</param>
    /// <param name="encoding">The character encoding to use.</param>
    /// <returns>A string array containing all lines of the file.</returns>
    /// <exception cref="FileNotFoundException">Thrown if the file does not exist.</exception>
    public static string[] CoreReadAllLines(FileInfo file, Encoding encoding)
    {
        var bytes = FileSystemUtilsNative.ReadAllBytes(file.FullName);
        var kind = FileReadWriteNative.BomKind(bytes, out var bomLen);
        var enc = kind switch
        {
            1 => Encoding.UTF8,
            2 => Encoding.Unicode,
            3 => Encoding.BigEndianUnicode,
            4 => new UTF32Encoding(false, false),
            5 => new UTF32Encoding(true, false),
            _ => encoding,
        };
        var text = bomLen < bytes.Length ? enc.GetString(bytes, bomLen, bytes.Length - bomLen) : "";
        return FileReadWriteNative.SplitLinesBytes(Encoding.UTF8.GetBytes(text));
    }

    private static IEnumerable<string> ReadLinesDeferred(FileInfo file, Encoding? encoding)
    {
        var lines = encoding is null
            ? FileSystemUtilsNative.ReadLines(file.FullName)
            : CoreReadAllLines(file, encoding);
        foreach (var line in lines) yield return line;
    }

    /// <summary>
    /// Lazily reads lines from the specified file using the default encoding (UTF-8).
    /// </summary>
    /// <param name="fileName">The path to the file to read.</param>
    /// <returns>An <see cref="IEnumerable{T}"/> that yields lines one at a time.</returns>
    /// <exception cref="FileNotFoundException">Thrown if the file does not exist.</exception>
    public static IEnumerable<string> CoreReadLines(string fileName) => CoreReadLines(new FileInfo(fileName));

    /// <summary>
    /// Lazily reads lines from the specified file using the default encoding (UTF-8).
    /// </summary>
    /// <param name="file">The <see cref="FileInfo"/> representing the file to read.</param>
    /// <returns>An <see cref="IEnumerable{T}"/> that yields lines one at a time.</returns>
    /// <exception cref="FileNotFoundException">Thrown if the file does not exist.</exception>
    public static IEnumerable<string> CoreReadLines(FileInfo file) => ReadLinesDeferred(file, null);

    /// <summary>
    /// Lazily reads lines from the specified file using the given encoding.
    /// </summary>
    /// <param name="fileName">The path to the file to read.</param>
    /// <param name="encoding">The character encoding to use.</param>
    /// <returns>An <see cref="IEnumerable{T}"/> that yields lines one at a time.</returns>
    /// <exception cref="FileNotFoundException">Thrown if the file does not exist.</exception>
    public static IEnumerable<string> CoreReadLines(string fileName, Encoding encoding) =>
        CoreReadLines(new FileInfo(fileName), encoding);

    /// <summary>
    /// Lazily reads lines from the specified file using the given encoding.
    /// </summary>
    /// <param name="file">The <see cref="FileInfo"/> representing the file to read.</param>
    /// <param name="encoding">The character encoding to use.</param>
    /// <returns>An <see cref="IEnumerable{T}"/> that yields lines one at a time.</returns>
    /// <exception cref="FileNotFoundException">Thrown if the file does not exist.</exception>
    public static IEnumerable<string> CoreReadLines(FileInfo file, Encoding encoding) =>
        ReadLinesDeferred(file, encoding);

    /// <summary>
    /// Writes the specified byte array to a file, overwriting it if it exists.
    /// </summary>
    /// <param name="fileName">The path to the file to write.</param>
    /// <param name="bytes">The byte array to write.</param>
    public static void CoreWriteAllBytes(string fileName, byte[] bytes) =>
        CoreWriteAllBytes(new FileInfo(fileName), bytes);

    /// <summary>
    /// Writes the specified byte array to a file, overwriting it if it exists.
    /// </summary>
    /// <param name="file">The <see cref="FileInfo"/> representing the file to write.</param>
    /// <param name="bytes">The byte array to write.</param>
    public static void CoreWriteAllBytes(FileInfo file, byte[] bytes) => FileSystemUtilsNative.WriteAllBytes(file.FullName, bytes);

    /// <summary>
    /// Writes a collection of lines to a file using the default encoding (UTF-8), overwriting it if it exists.
    /// </summary>
    /// <param name="fileName">The path to the file to write.</param>
    /// <param name="contents">The lines to write.</param>
    public static void CoreWriteAllLines(string fileName, IEnumerable<string> contents) =>
        CoreWriteAllLines(new FileInfo(fileName), contents);

    /// <summary>
    /// Writes a collection of lines to a file using the default encoding (UTF-8), overwriting it if it exists.
    /// </summary>
    /// <param name="file">The <see cref="FileInfo"/> representing the file to write.</param>
    /// <param name="contents">The lines to write.</param>
    public static void CoreWriteAllLines(FileInfo file, IEnumerable<string> contents) =>
        FileSystemUtilsNative.WriteLines(file.FullName, contents);

    /// <summary>
    /// Writes a collection of lines to a file using the given encoding, overwriting it if it exists.
    /// </summary>
    /// <param name="fileName">The path to the file to write.</param>
    /// <param name="contents">The lines to write.</param>
    /// <param name="encoding">The character encoding to use.</param>
    public static void CoreWriteAllLines(string fileName, IEnumerable<string> contents, Encoding encoding) =>
        CoreWriteAllLines(new FileInfo(fileName), contents, encoding);

    /// <summary>
    /// Writes a collection of lines to a file using the given encoding, overwriting it if it exists.
    /// </summary>
    /// <param name="file">The <see cref="FileInfo"/> representing the file to write.</param>
    /// <param name="contents">The lines to write.</param>
    /// <param name="encoding">The character encoding to use.</param>
    public static void CoreWriteAllLines(FileInfo file, IEnumerable<string> contents, Encoding encoding)
        => FileSystemUtilsNative.WriteAllBytes(file.FullName, EncodeLines(encoding, append: false, file, contents));

    private static bool NeedPreamble(Encoding encoding, bool append, FileInfo file)
        => encoding.GetPreamble().Length > 0
           && (!append || !FileSystemUtilsNative.FileExists(file.FullName)
               || FileSystemUtilsNative.FileSize(file.FullName) == 0);

    private static byte[] EncodeLines(Encoding encoding, bool append, FileInfo file, IEnumerable<string> contents)
    {
        var pre = NeedPreamble(encoding, append, file) ? encoding.GetPreamble() : [];
        var nl = encoding.GetBytes(Environment.NewLine);
        using var ms = new MemoryStream();
        if (pre.Length > 0) ms.Write(pre, 0, pre.Length);
        foreach (var line in contents)
        {
            var b = encoding.GetBytes(line ?? string.Empty);
            ms.Write(b, 0, b.Length);
            ms.Write(nl, 0, nl.Length);
        }
        return ms.ToArray();
    }

    /// <summary>
    /// Writes text to a file using the default encoding (UTF-8), overwriting it if it exists.
    /// </summary>
    /// <param name="fileName">The path to the file to write.</param>
    /// <param name="contents">The text to write.</param>
    public static void CoreWriteAllText(string fileName, string contents) =>
        CoreWriteAllText(new FileInfo(fileName), contents);

    /// <summary>
    /// Writes text to a file using the default encoding (UTF-8), overwriting it if it exists.
    /// </summary>
    /// <param name="file">The <see cref="FileInfo"/> representing the file to write.</param>
    /// <param name="contents">The text to write.</param>
    public static void CoreWriteAllText(FileInfo file, string contents) =>
        FileSystemUtilsNative.WriteAllText(file.FullName, contents);

    /// <summary>
    /// Writes text to a file using the given encoding, overwriting it if it exists.
    /// </summary>
    /// <param name="fileName">The path to the file to write.</param>
    /// <param name="contents">The text to write.</param>
    /// <param name="encoding">The character encoding to use.</param>
    public static void CoreWriteAllText(string fileName, string contents, Encoding encoding) =>
        CoreWriteAllText(new FileInfo(fileName), contents, encoding);

    /// <summary>
    /// Writes text to a file using the given encoding, overwriting it if it exists.
    /// </summary>
    /// <param name="file">The <see cref="FileInfo"/> representing the file to write.</param>
    /// <param name="contents">The text to write.</param>
    /// <param name="encoding">The character encoding to use.</param>
    public static void CoreWriteAllText(FileInfo file, string contents, Encoding encoding)
        => FileSystemUtilsNative.WriteAllBytes(file.FullName,
            EncodeText(encoding, append: false, file, contents));

    private static byte[] EncodeText(Encoding encoding, bool append, FileInfo file, string contents)
    {
        var body = encoding.GetBytes(contents ?? string.Empty);
        if (!NeedPreamble(encoding, append, file)) return body;
        var pre = encoding.GetPreamble();
        var result = new byte[pre.Length + body.Length];
        Buffer.BlockCopy(pre, 0, result, 0, pre.Length);
        Buffer.BlockCopy(body, 0, result, pre.Length, body.Length);
        return result;
    }

    /// <summary>
    /// Appends a collection of lines to a file using the default encoding (UTF-8).
    /// Creates the file if it does not exist.
    /// </summary>
    /// <param name="fileName">The path to the file.</param>
    /// <param name="contents">The lines to append.</param>
    public static void CoreAppendAllLines(string fileName, IEnumerable<string> contents) =>
        CoreAppendAllLines(new FileInfo(fileName), contents);

    /// <summary>
    /// Appends a collection of lines to a file using the default encoding (UTF-8).
    /// Creates the file if it does not exist.
    /// </summary>
    /// <param name="file">The <see cref="FileInfo"/> representing the file.</param>
    /// <param name="contents">The lines to append.</param>
    public static void CoreAppendAllLines(FileInfo file, IEnumerable<string> contents) =>
        FileSystemUtilsNative.WriteLines(file.FullName, contents, append: true);

    /// <summary>
    /// Appends a collection of lines to a file using the given encoding.
    /// Creates the file if it does not exist.
    /// </summary>
    /// <param name="fileName">The path to the file.</param>
    /// <param name="contents">The lines to append.</param>
    /// <param name="encoding">The character encoding to use.</param>
    public static void CoreAppendAllLines(string fileName, IEnumerable<string> contents, Encoding encoding) =>
        CoreAppendAllLines(new FileInfo(fileName), contents, encoding);

    /// <summary>
    /// Appends a collection of lines to a file using the given encoding.
    /// Creates the file if it does not exist.
    /// </summary>
    /// <param name="file">The <see cref="FileInfo"/> representing the file.</param>
    /// <param name="contents">The lines to append.</param>
    /// <param name="encoding">The character encoding to use.</param>
    public static void CoreAppendAllLines(FileInfo file, IEnumerable<string> contents, Encoding encoding)
        => FileSystemUtilsNative.WriteAllBytes(file.FullName, EncodeLines(encoding, append: true, file, contents), append: true);

    /// <summary>
    /// Appends text to a file using the default encoding (UTF-8).
    /// Creates the file if it does not exist.
    /// </summary>
    /// <param name="fileName">The path to the file.</param>
    /// <param name="contents">The text to append.</param>
    public static void CoreAppendAllText(string fileName, string contents) =>
        CoreAppendAllText(new FileInfo(fileName), contents);

    /// <summary>
    /// Appends text to a file using the default encoding (UTF-8).
    /// Creates the file if it does not exist.
    /// </summary>
    /// <param name="file">The <see cref="FileInfo"/> representing the file.</param>
    /// <param name="contents">The text to append.</param>
    public static void CoreAppendAllText(FileInfo file, string contents) =>
        FileSystemUtilsNative.WriteAllText(file.FullName, contents, append: true);

    /// <summary>
    /// Appends text to a file using the given encoding.
    /// Creates the file if it does not exist.
    /// </summary>
    /// <param name="fileName">The path to the file.</param>
    /// <param name="contents">The text to append.</param>
    /// <param name="encoding">The character encoding to use.</param>
    public static void CoreAppendAllText(string fileName, string contents, Encoding encoding) =>
        CoreAppendAllText(new FileInfo(fileName), contents, encoding);

    /// <summary>
    /// Appends text to a file using the given encoding.
    /// Creates the file if it does not exist.
    /// </summary>
    /// <param name="file">The <see cref="FileInfo"/> representing the file.</param>
    /// <param name="contents">The text to append.</param>
    /// <param name="encoding">The character encoding to use.</param>
    public static void CoreAppendAllText(FileInfo file, string contents, Encoding encoding)
        => FileSystemUtilsNative.WriteAllBytes(file.FullName, EncodeText(encoding, append: true, file, contents), append: true);

    /// <summary>Legge fino a bytesToRead byte da un BinaryReader, gestendo fine file.</summary>
    public static byte[] ReadBytes(BinaryReader reader, int bytesToRead)
    {
        if (bytesToRead <= 0) return [];
        var bytesAvailable = reader.BaseStream.Length - reader.BaseStream.Position;
        if (bytesAvailable <= 0) return [];
        var actualBytesToRead = (int)Math.Min(bytesToRead, bytesAvailable);
        return reader.ReadBytes(actualBytesToRead);
    }

    /// <summary>Scrive byte in un BinaryWriter da un buffer (byte[] o sbyte[]).</summary>
    public static int WriteBytes(BinaryWriter writer, object buffer, int? bytesToWrite = null)
    {
        byte[] bytes;
        if (buffer is sbyte[] sbyteArray)
            bytes = (byte[])(Array)sbyteArray;
        else if (buffer is byte[] byteArray)
            bytes = byteArray;
        else
            return 0;
        var count = bytesToWrite ?? bytes.Length;
        count = Math.Min(count, bytes.Length);
        if (count > 0) writer.Write(bytes, 0, count);
        return count;
    }

    /// <summary>Suddivide una riga CSV gestendo virgolette e doppie virgolette di escape
    /// (parsing nel runtime C: `gmb_ini_split_csv_line`).</summary>
    public static string[] SplitCsvLine(string line)
    {
        var ptr = FileReadWriteNative.SplitCsvLine(line, out var count);
        if (ptr == IntPtr.Zero || count <= 0)
        {
            FileReadWriteNative.FreeFields(ptr, count > 0 ? count : 0);
            return [];
        }
        try
        {
            var result = new string[count];
            for (var i = 0; i < count; i++)
            {
                var p = Marshal.ReadIntPtr(ptr, i * IntPtr.Size);
                result[i] = p == IntPtr.Zero ? string.Empty : Marshal.PtrToStringUTF8(p) ?? string.Empty;
            }
            return result;
        }
        finally { FileReadWriteNative.FreeFields(ptr, count); }
    }
    private static int _lastFileError = 0;
    public static int FileError { get => _lastFileError; set => _lastFileError = value; }
    /// <summary>[LEGACY] Non esiste, in CommonLib, un registro degli handle aperti: questo
    /// helper ritorna sempre 1 ed è quindi INUTILIZZABILE per FREEFILE. L'implementazione
    /// corretta è <see cref="IlBackend.IlRuntime.FreeFile"/> (primo numero di file libero),
    /// ed è quella usata dal builtin PCode. Non usare in codice nuovo.</summary>
    [Obsolete("Usare IlRuntime.FreeFile(): questo helper ritorna sempre 1 (nessun registro handle).")]
    public static int FreeFile()
    {
        return 1;
    }
    public static string ReadValue(string file, string section, string key, string defaultValue = "") {
        try {
            var p = FileReadWriteNative.ReadValue(file, section, key, defaultValue, out var status);
            _lastFileError = status;
            if (p == IntPtr.Zero) return defaultValue;
            try { return Marshal.PtrToStringUTF8(p) ?? defaultValue; }
            finally { FileReadWriteNative.Free(p); }
        } catch { _lastFileError = 1; return defaultValue; }
    }
    public static string[] ReadSection(string file, string section) {
        try {
            var lines = FileReadWriteNative.ReadSection(file, section, out var count, out var status);
            try {
                var result = new string[count];
                for (var i = 0; i < count; i++) {
                    var p = Marshal.ReadIntPtr(lines, i * IntPtr.Size);
                    result[i] = p == IntPtr.Zero ? string.Empty : Marshal.PtrToStringUTF8(p) ?? string.Empty;
                }
                _lastFileError = status;
                return result;
            } finally { FileReadWriteNative.FreeSection(lines, count); }
        } catch { _lastFileError = 1; return Array.Empty<string>(); }
    }

    /// <summary>READSECTION come OGGETTO sezione (parità canone VM/C): ritorna un
    /// Dictionary&lt;string,object?&gt; chiave→valore della sezione (formato JSON/JSONC o INI).
    /// Parsing, coercizione e mapping bool→-1/0 vivono nel runtime C
    /// (`gmb_ini_abi_section_object_entries`); qui solo la costruzione della mappa managed.</summary>
    public static System.Collections.Generic.Dictionary<string, object?> ReadSectionObject(string file, string section) {
        var result = new System.Collections.Generic.Dictionary<string, object?>(StringComparer.OrdinalIgnoreCase);
        try {
            if (FileReadWriteNative.SectionObjectEntries(file, section, out var entries, out var count, out var status) == 0)
            {
                _lastFileError = status == 0 ? 1 : status;
                return result;
            }
            try
            {
                var size = Marshal.SizeOf<FileReadWriteNative.IniEntry>();
                for (var i = 0; i < count; i++)
                {
                    var e = Marshal.PtrToStructure<FileReadWriteNative.IniEntry>(
                        IntPtr.Add(entries, i * size));
                    var key = e.Key == IntPtr.Zero ? string.Empty
                        : Marshal.PtrToStringUTF8(e.Key) ?? string.Empty;
                    object? value = e.Kind switch
                    {
                        1 => e.I,
                        2 => e.D,
                        3 => e.S == IntPtr.Zero ? string.Empty : Marshal.PtrToStringUTF8(e.S) ?? string.Empty,
                        4 => e.I != 0 ? -1.0 : 0.0,
                        _ => null,
                    };
                    result[key] = value;
                }
            }
            finally { FileReadWriteNative.FreeEntries(entries, count); }
            _lastFileError = 0;
        } catch { _lastFileError = 1; }
        return result;
    }

    /// <summary>Scrive (o aggiorna) la coppia key=value nel file di configurazione, in formato
    /// INI compatibile con <see cref="ReadValue"/>: righe `[section]` e `key=value`. Se il file
    /// non esiste lo crea; se la chiave esiste già nella sezione la aggiorna in-place.</summary>
    public static void WriteValue(string file, string section, string key, string value) {
        try {
            FileReadWriteNative.WriteValue(file, section, key, value);
            _lastFileError = 0;
        } catch { _lastFileError = 1; }
    }

    /// <summary>Scrive (o aggiorna) una sezione intera nel file di configurazione, sostituendo
    /// tutte le chiavi presenti nella sezione con quelle del dizionario dato. Compatibile con
    /// <see cref="ReadSection"/>. Se la sezione non esiste la crea; se esiste, rimuove le vecchie
    /// righe della sezione prima di scrivere le nuove.</summary>
    public static void WriteSection(string file, string section, System.Collections.Generic.IDictionary<string, object?> values) {
        try {
            var n = values?.Count ?? 0;
            var keys = new IntPtr[n];
            var vals = new IntPtr[n];
            var keyBuf = n > 0 ? Marshal.AllocHGlobal(IntPtr.Size * n) : IntPtr.Zero;
            var valBuf = n > 0 ? Marshal.AllocHGlobal(IntPtr.Size * n) : IntPtr.Zero;
            try {
                var i = 0;
                if (values != null) foreach (var kv in values) {
                    keys[i] = Marshal.StringToCoTaskMemUTF8(kv.Key ?? "");
                    vals[i] = Marshal.StringToCoTaskMemUTF8(kv.Value?.ToString() ?? "");
                    Marshal.WriteIntPtr(keyBuf, i * IntPtr.Size, keys[i]);
                    Marshal.WriteIntPtr(valBuf, i * IntPtr.Size, vals[i]);
                    i++;
                }
                FileReadWriteNative.WriteSection(file, section, keyBuf, valBuf, n);
            } finally {
                for (var i = 0; i < n; i++) {
                    if (keys[i] != IntPtr.Zero) Marshal.FreeCoTaskMem(keys[i]);
                    if (vals[i] != IntPtr.Zero) Marshal.FreeCoTaskMem(vals[i]);
                }
                if (keyBuf != IntPtr.Zero) Marshal.FreeHGlobal(keyBuf);
                if (valBuf != IntPtr.Zero) Marshal.FreeHGlobal(valBuf);
            }
            _lastFileError = 0;
        } catch { _lastFileError = 1; }
    }

}
