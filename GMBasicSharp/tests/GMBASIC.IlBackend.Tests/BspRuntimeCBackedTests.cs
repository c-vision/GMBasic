// FILE: tests/GMBASIC.IlBackend.Tests/BspRuntimeCBackedTests.cs
// Verifica gli helper HTTP di BspRuntime sul runtime C condiviso (ETag/gzip).
using System.IO.Compression;
using CommonLib.Http;
using Xunit;

namespace Basic.IlBackend.Tests;

public class BspRuntimeCBackedTests
{
    [Fact]
    public void Etag_And_Gzip_Use_C_Kernel()
    {
        var body = System.Text.Encoding.UTF8.GetBytes("hello");
        var etag = BspRuntime.ComputeETag(body);
        Assert.Equal("W/\"a430d84680aabd0b\"", etag);
        Assert.True(BspRuntime.ETagMatches("\"other\", " + etag + " ", etag));
        Assert.False(BspRuntime.ETagMatches(etag.ToUpperInvariant(), etag));
        Assert.False(BspRuntime.ETagMatches("  ", etag));
        Assert.False(BspRuntime.ETagMatches(null, etag));

        Assert.True(BspRuntime.AcceptsGzip("gzip, deflate"));
        Assert.True(BspRuntime.AcceptsGzip("br, GZIP;q=0.5"));
        Assert.False(BspRuntime.AcceptsGzip("br"));
        Assert.False(BspRuntime.AcceptsGzip("  "));
        Assert.False(BspRuntime.AcceptsGzip(null));

        var packed = BspRuntime.Gzip(body);
        using var ms = new MemoryStream(packed);
        using var gz = new GZipStream(ms, CompressionMode.Decompress);
        using var outMs = new MemoryStream();
        gz.CopyTo(outMs);
        Assert.Equal(body, outMs.ToArray());
    }
}
