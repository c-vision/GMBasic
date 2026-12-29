// FILE: tests/GMBASIC.IlBackend.Tests/CompressionCBackedTests.cs
// Verifica CompressionUtils sul runtime C condiviso (gmb_compress_algo / gmb_zip_*).
using System.Text;
using Xunit;

namespace Basic.IlBackend.Tests;

public class CompressionCBackedTests
{
    [Fact]
    public void Codecs_RoundTrip_Via_C_Kernel()
    {
        var payload = Encoding.UTF8.GetBytes(string.Concat(Enumerable.Repeat(
            "Compression C condivisa — 0123456789 abcdefghijklmnopqrstuvwxyz\n", 80)));
        foreach (var algo in new[] { "GZIP", "DEFLATE", "BROTLI", "ZLIB", "BZIP2", "ZSTD", "LZ4", "XZ" })
        {
            var packed = CommonLib.CompressionUtils.Compress(payload, algo);
            Assert.NotEmpty(packed);
            var unpacked = CommonLib.CompressionUtils.Decompress(packed, algo);
            Assert.Equal(payload, unpacked);

            var text = " testo unicode caffè 123 ";
            var b64 = CommonLib.CompressionUtils.CompressString(text, algo);
            Assert.True(b64.Length > 0, "base64 vuoto per " + algo);
            Assert.Equal(text, CommonLib.CompressionUtils.DecompressString(b64, algo));
        }
        Assert.Equal(payload, CommonLib.CompressionUtils.Ungzip(CommonLib.CompressionUtils.Gzip(payload)));
        Assert.Equal(payload, CommonLib.CompressionUtils.Unzlib(CommonLib.CompressionUtils.Zlib(payload)));
        Assert.Equal(payload, CommonLib.CompressionUtils.Undeflate(CommonLib.CompressionUtils.Deflate(payload)));
        Assert.Equal(payload, CommonLib.CompressionUtils.Unbrotli(CommonLib.CompressionUtils.Brotli(payload)));
        Assert.Equal(payload, CommonLib.CompressionUtils.Bunzip2(CommonLib.CompressionUtils.Bzip2(payload)));
        var badAlgo = Assert.Throws<ArgumentException>(() =>
            CommonLib.CompressionUtils.Compress(payload, "NOPE"));
        Assert.Equal(
            "Algoritmo di compressione sconosciuto: 'NOPE'. Usare uno tra: GZIP,DEFLATE,BROTLI,ZLIB,BZIP2,ZSTD,LZ4,XZ.",
            badAlgo.Message);
        Assert.Throws<ArgumentException>(() => CommonLib.CompressionUtils.CompressString("x", "NOPE"));
        Assert.Equal("GZIP,DEFLATE,BROTLI,ZLIB,BZIP2,ZSTD,LZ4,XZ", CommonLib.CompressionUtils.SupportedAlgorithms);
        var lzma = CommonLib.CompressionUtils.Compress(payload, "  lzma ");
        Assert.Equal(payload, CommonLib.CompressionUtils.Decompress(lzma, "XZ"));
    }

    [Fact]
    public void Zip_Create_Extract_List_Use_C_Kernel()
    {
        var dir = Path.Combine(Path.GetTempPath(), "gmb_cmp_" + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(dir);
        try
        {
            var src = Path.Combine(dir, "src");
            Directory.CreateDirectory(Path.Combine(src, "sub"));
            File.WriteAllText(Path.Combine(src, "a.txt"), "contenuto-a");
            File.WriteAllText(Path.Combine(src, "sub", "b.txt"), "contenuto-b");
            var zip = Path.Combine(dir, "out", "arc.zip");
            var blankZip = Assert.Throws<ArgumentException>(() =>
                CommonLib.CompressionUtils.CreateZip("   ", [src]));
            Assert.Equal("Percorso ZIP mancante.", blankZip.Message);
            Assert.True(CommonLib.CompressionUtils.CreateZip(zip, ["  ", "", src]));
            Assert.True(File.Exists(zip));

            var listing = CommonLib.CompressionUtils.ListZip(zip);
            Assert.Contains("a.txt", listing);
            Assert.Contains("sub/b.txt", listing);
            Assert.Equal(2, listing.Split('\n').Length);

            var outDir = Path.Combine(dir, "extract");
            var blankDest = Assert.Throws<ArgumentException>(() =>
                CommonLib.CompressionUtils.ExtractZip(zip, "   "));
            Assert.Equal("Cartella di destinazione mancante.", blankDest.Message);
            Assert.True(CommonLib.CompressionUtils.ExtractZip(zip, outDir));
            Assert.Equal("contenuto-a", File.ReadAllText(Path.Combine(outDir, "a.txt")));
            Assert.Equal("contenuto-b", File.ReadAllText(Path.Combine(outDir, "sub", "b.txt")));

            var missingZip = Path.Combine(dir, "missing.zip");
            var missingExtract = Assert.Throws<FileNotFoundException>(() =>
                CommonLib.CompressionUtils.ExtractZip(missingZip, outDir));
            Assert.StartsWith($"Archivio ZIP non trovato: {missingZip}", missingExtract.Message);
            var missingList = Assert.Throws<FileNotFoundException>(() =>
                CommonLib.CompressionUtils.ListZip(missingZip));
            Assert.StartsWith($"Archivio ZIP non trovato: {missingZip}", missingList.Message);
        }
        finally { try { Directory.Delete(dir, true); } catch { } }
    }
}
