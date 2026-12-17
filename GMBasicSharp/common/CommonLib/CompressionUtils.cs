// FILE: CommonLib.CompressionUtils.cs
// Wrapper della compressione e degli archivi ZIP del runtime C condiviso (`gmb_compress.c`
// via NativeCompress): unica sorgente per codec, base64 e ZIP.

namespace CommonLib;

public static class CompressionUtils
{
    /// <summary>Elenco degli algoritmi supportati (separato da virgole).</summary>
    public const string SupportedAlgorithms = "GZIP,DEFLATE,BROTLI,ZLIB,BZIP2,ZSTD,LZ4,XZ";

    private static string CanonicalAlgo(string? algorithm)
    {
        var canonical = NativeCompress.ResolveAlgo(algorithm);
        if (canonical is not null) return canonical;
        throw new ArgumentException(
            $"Algoritmo di compressione sconosciuto: '{algorithm}'. Usare uno tra: {SupportedAlgorithms}.");
    }

    private static byte[] CompressBytes(byte[] data, string algo, string name)
    {
        var input = data ?? [];
        return NativeCompress.CompressNamed(algo, input)
            ?? throw new InvalidOperationException($"Compressione fallita: {name}");
    }

    private static byte[] DecompressBytes(byte[] data, string algo, string name)
    {
        var input = data ?? [];
        return NativeCompress.DecompressNamed(algo, input)
            ?? throw new InvalidOperationException($"Decompressione fallita: {name}");
    }

    public static byte[] Gzip(byte[] data) => CompressBytes(data, "gzip", "GZIP");
    public static byte[] Ungzip(byte[] data) => DecompressBytes(data, "gzip", "GZIP");
    public static byte[] Deflate(byte[] data) => CompressBytes(data, "deflate", "DEFLATE");
    public static byte[] Undeflate(byte[] data) => DecompressBytes(data, "deflate", "DEFLATE");
    public static byte[] Brotli(byte[] data) => CompressBytes(data, "brotli", "BROTLI");
    public static byte[] Unbrotli(byte[] data) => DecompressBytes(data, "brotli", "BROTLI");
    public static byte[] Zlib(byte[] data) => CompressBytes(data, "zlib", "ZLIB");
    public static byte[] Unzlib(byte[] data) => DecompressBytes(data, "zlib", "ZLIB");
    public static byte[] Bzip2(byte[] data) => CompressBytes(data, "bzip2", "BZIP2");
    public static byte[] Bunzip2(byte[] data) => DecompressBytes(data, "bzip2", "BZIP2");

    public static byte[] Compress(byte[] data, string algorithm)
    {
        var canonical = CanonicalAlgo(algorithm);
        return CompressBytes(data, canonical, canonical);
    }

    public static byte[] Decompress(byte[] data, string algorithm)
    {
        var canonical = CanonicalAlgo(algorithm);
        return DecompressBytes(data, canonical, canonical);
    }

    /// <summary>Comprime una stringa UTF-8 e la restituisce come Base64.</summary>
    public static string CompressString(string text, string algorithm)
    {
        var canonical = CanonicalAlgo(algorithm);
        return NativeCompress.CompressB64(canonical, text ?? "");
    }

    /// <summary>Decomprime una stringa Base64 compressa e restituisce il testo UTF-8.</summary>
    public static string DecompressString(string data, string algorithm)
    {
        var canonical = CanonicalAlgo(algorithm);
        return NativeCompress.DecompressB64(canonical, data ?? "");
    }

    // ------------------------------------------------------------------
    // Archivi ZIP
    // ------------------------------------------------------------------

    /// <summary>Crea un archivio ZIP dai percorsi indicati (file o cartelle).</summary>
    public static bool CreateZip(string zipPath, IEnumerable<string> files)
    {
        if (string.IsNullOrWhiteSpace(zipPath)) throw new ArgumentException("Percorso ZIP mancante.");
        var sources = new List<string>();
        foreach (var f in files)
        {
            if (string.IsNullOrWhiteSpace(f)) continue;
            sources.Add(f);
        }
        var dir = Path.GetDirectoryName(Path.GetFullPath(zipPath));
        if (!string.IsNullOrEmpty(dir)) Directory.CreateDirectory(dir);
        if (!NativeCompress.ZipCreate(zipPath, sources.ToArray()))
            throw new IOException($"Creazione ZIP fallita: {zipPath}");
        return true;
    }

    /// <summary>Estrae un archivio ZIP in una cartella di destinazione.</summary>
    public static bool ExtractZip(string zipPath, string destDir)
    {
        if (!File.Exists(zipPath)) throw new FileNotFoundException($"Archivio ZIP non trovato: {zipPath}");
        if (string.IsNullOrWhiteSpace(destDir)) throw new ArgumentException("Cartella di destinazione mancante.");
        Directory.CreateDirectory(destDir);
        if (!NativeCompress.ZipExtract(zipPath, destDir))
            throw new IOException($"Estrazione ZIP fallita: {zipPath}");
        return true;
    }

    /// <summary>Elenca le voci di un archivio ZIP (una per riga).</summary>
    public static string ListZip(string zipPath)
    {
        if (!File.Exists(zipPath)) throw new FileNotFoundException($"Archivio ZIP non trovato: {zipPath}");
        var names = NativeCompress.ZipList(zipPath)
            ?? throw new IOException($"Lettura ZIP fallita: {zipPath}");
        return string.Join("\n", names);
    }
}
