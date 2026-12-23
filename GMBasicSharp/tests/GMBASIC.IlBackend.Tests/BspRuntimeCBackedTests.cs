// FILE: tests/GMBASIC.IlBackend.Tests/BspRuntimeCBackedTests.cs
// Verifica gli helper HTTP di BspRuntime sul runtime C condiviso (ETag/gzip).
using System.IO.Compression;
using CommonLib.Http;
using Xunit;

namespace Basic.IlBackend.Tests;

public class BspRuntimeCBackedTests
{
    [Fact]
    public void BspC_Resolver_Usa_GmbBoot_C()
    {
        var expected = CommonLib.GmbBoot.LibPathAny("gmb_bsp");
        if (expected is null) return; // lib BSP opzionale non presente su questa macchina
        Assert.True(BspC.Available, BspC.LoadedPath ?? "libgmb_bsp non caricata");
        Assert.Equal(expected, BspC.LoadedPath);
    }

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

    [Fact]
    public void PageCache_Freshness_With_Dependencies_Sul_C()
    {
        var dir = System.IO.Path.Combine(System.IO.Path.GetTempPath(), "gmb_bsp_cache_" + System.Guid.NewGuid().ToString("N"));
        System.IO.Directory.CreateDirectory(dir);
        try
        {
            var page = System.IO.Path.Combine(dir, "p.bsp");
            var dep = System.IO.Path.Combine(dir, "h.inc");
            System.IO.File.WriteAllText(page, "page");
            System.IO.File.WriteAllText(dep, "dep");
            var t0 = new System.DateTime(2026, 1, 2, 3, 4, 5, System.DateTimeKind.Utc);
            System.IO.File.SetLastWriteTimeUtc(page, t0);
            System.IO.File.SetLastWriteTimeUtc(dep, t0);
            BspRuntime.ClearAll();
            BspRuntime.CacheStore(page, new byte[] { 1 }, System.Array.Empty<object>(), System.Array.Empty<int>(),
                dependencies: new[] { dep, System.IO.Path.Combine(dir, "missing.inc") });
            var first = BspRuntime.CacheGet(page);
            Assert.NotNull(first);
            Assert.Equal(t0, first!.SourceModified);

            System.IO.File.SetLastWriteTimeUtc(dep, t0.AddMinutes(1));
            Assert.Null(BspRuntime.CacheGet(page));

            BspRuntime.CacheStore(page, new byte[] { 2 }, System.Array.Empty<object>(), System.Array.Empty<int>(),
                dependencies: new[] { dep });
            var second = BspRuntime.CacheGet(page);
            Assert.NotNull(second);
            Assert.Equal(t0.AddMinutes(1), second!.SourceModified);

            System.IO.File.Delete(page);
            Assert.Null(BspRuntime.CacheGet(page));
        }
        finally
        {
            try { System.IO.Directory.Delete(dir, true); } catch { }
            BspRuntime.ClearAll();
        }
    }

    [Fact]
    public void EnginePages_Use_C_Kernel()
    {
        var oldPref = BspRuntime.EnginePreference;
        try
        {
            BspRuntime.EnginePreference = BspEngine.Managed;
            BspRuntime.SetEngineCPages(" canvas.bsp, /a/b/Report.bsp ; ;  ");
            Assert.True(BspRuntime.UseCEngine("/x/canvas.bsp"));
            Assert.True(BspRuntime.UseCEngine("/x/REPORT.BSP"));
            Assert.False(BspRuntime.UseCEngine("/x/other.bsp"));
            Assert.False(BspRuntime.UseCEngine(""));
            Assert.False(BspRuntime.UseCEngine(null!));

            BspRuntime.SetEngineCPages("   ");
            Assert.False(BspRuntime.UseCEngine("/x/canvas.bsp"));
            BspRuntime.SetEngineCPages("canvas.bsp");
            BspRuntime.EnginePreference = BspEngine.C;
            Assert.True(BspRuntime.UseCEngine("/x/anything.bsp"));
        }
        finally
        {
            BspRuntime.EnginePreference = oldPref;
            BspRuntime.SetEngineCPages(null);
        }
    }

    [Fact]
    public void RenderCache_Ttl_Invalidate_Clear_Sul_C()
    {
        var old = BspRuntime.RenderCacheTtlMs;
        try
        {
            BspRuntime.ClearAll();
            BspRuntime.RenderCacheTtlMs = 0;
            BspRuntime.RenderPut("key0", new byte[] { 9 });
            Assert.Null(BspRuntime.RenderGet("key0"));

            BspRuntime.RenderCacheTtlMs = 60000;
            Assert.Null(BspRuntime.RenderGet("key0"));
            BspRuntime.RenderPut("page1?x=1", new byte[] { 1, 2 });
            Assert.Equal(new byte[] { 1, 2 }, BspRuntime.RenderGet("page1?x=1"));
            BspRuntime.RenderInvalidate("page1");
            Assert.Null(BspRuntime.RenderGet("page1?x=1"));

            BspRuntime.RenderPut("page2", new byte[] { 3 });
            Assert.Equal(new byte[] { 3 }, BspRuntime.RenderGet("page2"));
            BspRuntime.ClearAll();
            Assert.Null(BspRuntime.RenderGet("page2"));
        }
        finally
        {
            BspRuntime.RenderCacheTtlMs = old;
            BspRuntime.ClearAll();
        }
    }
}
