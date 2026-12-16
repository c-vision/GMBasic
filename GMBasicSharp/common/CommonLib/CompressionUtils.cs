// FILE: CommonLib.CompressionUtils.cs
// Wrapper della compressione e degli archivi ZIP del runtime C condiviso (`gmb_compress.c`
// via NativeCompress): unica sorgente per codec, base64 e ZIP.

namespace CommonLib;

public static class CompressionUtils
{
    /// <summary>Elenco degli algoritmi supportati (separato da virgole).</summary>
    public const string SupportedAlgorithms = "GZIP,DEFLATE,BROTLI,ZLIB,BZIP2,ZSTD,LZ4,XZ";

    private static int AlgoCode(string? algorithm, out string canonical)
    {
        var a = (algorithm ?? "").Trim().ToUpperInvariant();
        switch (a)
        {
            case "GZIP": canonical = "gzip"; return 0;
            case "ZLIB": canonical = "zlib"; return 1;
            case "DEFLATE": canonical = "deflate"; return 2;
            case "BZIP2": canonical = "bzip2"; return 3;
            case "BROTLI": canonical = "brotli"; return 4;
            case "ZSTD": canonical = "zstd"; return 5;
            case "LZ4": canonical = "lz4"; return 6;
            case "XZ":
            case "LZMA": canonical = "xz"; return 7;
            default:
                canonical = "";
                throw new ArgumentException(
                    $"Algoritmo di compressione sconosciuto: '{algorithm}'. Usare uno tra: {SupportedAlgorithms}.");
        }
    }

    private static byte[] CompressBytes(byte[] data, int algo, string name)
    {
        var input = data ?? [];
        return NativeCompress.CompressAlgo(algo, input)
            ?? throw new InvalidOperationException($"Compressione fallita: {name}");
    }

    private static byte[] DecompressBytes(byte[] data, int algo, string name)
    {
        var input = data ?? [];
        return NativeCompress.DecompressAlgo(algo, input)
            ?? throw new InvalidOperationException($"Decompressione fallita: {name}");
    }

    public static byte[] Gzip(byte[] data) => CompressBytes(data, 0, "GZIP");
    public static byte[] Ungzip(byte[] data) => DecompressBytes(data, 0, "GZIP");
    public static byte[] Deflate(byte[] data) => CompressBytes(data, 2, "DEFLATE");
    public static byte[] Undeflate(byte[] data) => DecompressBytes(data, 2, "DEFLATE");
    public static byte[] Brotli(byte[] data) => CompressBytes(data, 4, "BROTLI");
    public static byte[] Unbrotli(byte[] data) => DecompressBytes(data, 4, "BROTLI");
    public static byte[] Zlib(byte[] data) => CompressBytes(data, 1, "ZLIB");
    public static byte[] Unzlib(byte[] data) => DecompressBytes(data, 1, "ZLIB");
    public static byte[] Bzip2(byte[] data) => CompressBytes(data, 3, "BZIP2");
    public static byte[] Bunzip2(byte[] data) => DecompressBytes(data, 3, "BZIP2");

    public static byte[] Compress(byte[] data, string algorithm)
    {
        var code = AlgoCode(algorithm, out var canonical);
        return CompressBytes(data, code, canonical);
    }

    public static byte[] Decompress(byte[] data, string algorithm)
    {
        var code = AlgoCode(algorithm, out var canonical);
        return DecompressBytes(data, code, canonical);
    }

    /// <summary>Comprime una stringa UTF-8 e la restituisce come Base64.</summary>
    public static string CompressString(string text, string algorithm)
    {
        AlgoCode(algorithm, out var canonical);
        return NativeCompress.CompressB64(canonical, text ?? "");
    }

    /// <summary>Decomprime una stringa Base64 compressa e restituisce il testo UTF-8.</summary>
    public static string DecompressString(string data, string algorithm)
    {
        AlgoCode(algorithm, out var canonical);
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
