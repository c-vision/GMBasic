// FILE: tests/GMBASIC.IlBackend.Tests/HttpUtilsCBackedTests.cs
// Verifica HttpRange/HttpCompression/BrowserPresets sui kernel C condivisi
// (gmb_network_flat → gmb_network.c).
using System.IO.Compression;
using Xunit;

namespace Basic.IlBackend.Tests;

public class HttpUtilsCBackedTests
{
    [Fact]
    public void HttpRange_Uses_C_Kernel()
    {
        Assert.Equal(CommonLib.Http.HttpRangeKind.Valid,
            CommonLib.Http.HttpRange.Parse("bytes=0-99", 1000, out var s, out var e));
        Assert.Equal(0, s);
        Assert.Equal(99, e);

        Assert.Equal(CommonLib.Http.HttpRangeKind.Valid,
            CommonLib.Http.HttpRange.Parse("bytes=100-", 1000, out s, out e));
        Assert.Equal(100, s);
        Assert.Equal(999, e);

        Assert.Equal(CommonLib.Http.HttpRangeKind.Valid,
            CommonLib.Http.HttpRange.Parse("bytes=-50", 1000, out s, out e));
        Assert.Equal(950, s);
        Assert.Equal(999, e);

        Assert.Equal(CommonLib.Http.HttpRangeKind.Unsatisfiable,
            CommonLib.Http.HttpRange.Parse("bytes=2000-", 1000, out s, out e));
        Assert.Equal(CommonLib.Http.HttpRangeKind.None,
            CommonLib.Http.HttpRange.Parse("bytes=0-99,200-299", 1000, out _, out _));
        Assert.Equal(CommonLib.Http.HttpRangeKind.None,
            CommonLib.Http.HttpRange.Parse(null, 1000, out _, out _));
        Assert.Equal(CommonLib.Http.HttpRangeKind.None,
            CommonLib.Http.HttpRange.Parse("", 1000, out _, out _));
        Assert.Equal(CommonLib.Http.HttpRangeKind.None,
            CommonLib.Http.HttpRange.Parse("bytes=0-10", 0, out _, out _));

        var tmp = Path.Combine(Path.GetTempPath(), "gmb_range_" + Guid.NewGuid().ToString("N"));
        try
        {
            File.WriteAllBytes(tmp, [0, 1, 2, 3, 4, 5, 6]);
            Assert.Equal(new byte[] { 2, 3, 4 }, CommonLib.Http.HttpRange.ReadSlice(tmp, 2, 3));
            Assert.Equal(new byte[] { 5, 6 }, CommonLib.Http.HttpRange.ReadSlice(tmp, 5, 10));
            Assert.Empty(CommonLib.Http.HttpRange.ReadSlice(tmp, 99, 3));
            Assert.Empty(CommonLib.Http.HttpRange.ReadSlice(tmp, 0, 0));
            var missing = tmp + ".missing";
            var missingEx = Assert.Throws<FileNotFoundException>(() =>
                CommonLib.Http.HttpRange.ReadSlice(missing, 0, 3));
            Assert.StartsWith($"Could not find file '{missing}'.", missingEx.Message);
        }
        finally { try { File.Delete(tmp); } catch { } }
    }

    [Fact]
    public void HttpCompression_Uses_C_Kernel()
    {
        Assert.Equal("br", CommonLib.Http.HttpCompression.PickEncoding("br, gzip"));
        Assert.Equal("gzip", CommonLib.Http.HttpCompression.PickEncoding("gzip, br;q=0"));
        Assert.Equal("gzip", CommonLib.Http.HttpCompression.PickEncoding("*"));
        Assert.Null(CommonLib.Http.HttpCompression.PickEncoding("gzip;q=0"));
        Assert.Null(CommonLib.Http.HttpCompression.PickEncoding("deflate"));
        Assert.Null(CommonLib.Http.HttpCompression.PickEncoding(""));
        Assert.Null(CommonLib.Http.HttpCompression.PickEncoding("   "));

        Assert.True(CommonLib.Http.HttpCompression.IsCompressible("text/html; charset=utf-8"));
        Assert.True(CommonLib.Http.HttpCompression.IsCompressible("Application/JSON"));
        Assert.False(CommonLib.Http.HttpCompression.IsCompressible("image/png"));
        Assert.False(CommonLib.Http.HttpCompression.IsCompressible(null));

        var data = System.Text.Encoding.UTF8.GetBytes(string.Concat(
            Enumerable.Repeat("hello-gmbasic-http-compression ", 200)));
        var gz = CommonLib.Http.HttpCompression.Encode("gzip", data);
        using (var ms = new MemoryStream(gz))
        using (var g = new GZipStream(ms, CompressionMode.Decompress))
        using (var outMs = new MemoryStream())
        {
            g.CopyTo(outMs);
            Assert.Equal(data, outMs.ToArray());
        }
        var br = CommonLib.Http.HttpCompression.Encode("br", data);
        using (var ms = new MemoryStream(br))
        using (var b = new BrotliStream(ms, CompressionMode.Decompress))
        using (var outMs = new MemoryStream())
        {
            b.CopyTo(outMs);
            Assert.Equal(data, outMs.ToArray());
        }
    }

    [Fact]
    public void HttpErrorText_Sul_C()
    {
        var type = typeof(CommonLib.Http.HttpRange).Assembly.GetType("CommonLib.Http.HttpProtocolNative")!;
        var method = type.GetMethod("ErrorText",
            System.Reflection.BindingFlags.Static | System.Reflection.BindingFlags.NonPublic | System.Reflection.BindingFlags.Public)!;
        Assert.Equal("outer (inner)", (string)method.Invoke(null, new object?[] { 1, "outer", "inner" })!);
        Assert.Equal("outer", (string)method.Invoke(null, new object?[] { 1, "outer", "" })!);
    }

    [Fact]
    public void BrowserPresets_Use_C_Kernel()
    {
        var chrome = CommonLib.Http.BrowserPresets.GetHeaders("chrome");
        Assert.NotEmpty(chrome);
        Assert.Equal("sec-ch-ua", chrome[0].Name);
        Assert.Contains(chrome, h => h.Name == "User-Agent" && h.Value.Contains("Chrome/"));
        Assert.Equal(12, chrome.Count);

        var firefox = CommonLib.Http.BrowserPresets.GetHeaders(" FIREFOX ");
        Assert.Equal(9, firefox.Count);
        Assert.Contains(firefox, h => h.Name == "User-Agent" && h.Value.Contains("Firefox/"));
        Assert.Empty(CommonLib.Http.BrowserPresets.GetHeaders("unknown"));
        Assert.Empty(CommonLib.Http.BrowserPresets.GetHeaders("   "));
        Assert.Empty(CommonLib.Http.BrowserPresets.GetHeaders(null));
    }
}
