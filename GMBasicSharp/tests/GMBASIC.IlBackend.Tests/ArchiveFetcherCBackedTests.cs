// FILE: tests/GMBASIC.IlBackend.Tests/ArchiveFetcherCBackedTests.cs
// Verifica ArchiveFetcher sul runtime C condiviso (gmb_archive_* + gmb_fetch_*).
using System.Formats.Tar;
using System.IO.Compression;
using System.Net;
using System.Security.Cryptography;
using System.Text;
using Xunit;

namespace Basic.IlBackend.Tests;

public class ArchiveFetcherCBackedTests
{
    [Fact]
    public void VerifySha256_Uses_C_Kernel()
    {
        var path = Path.Combine(Path.GetTempPath(), "gmb_arch_sha_" + Guid.NewGuid().ToString("N"));
        try
        {
            File.WriteAllText(path, "hello archive");
            var sha = Convert.ToHexString(SHA256.HashData(File.ReadAllBytes(path))).ToLowerInvariant();
            Assert.True(CommonLib.ArchiveFetcher.VerifySha256(path, sha));
            Assert.True(CommonLib.ArchiveFetcher.VerifySha256(path, sha.ToUpperInvariant()));
            Assert.True(CommonLib.ArchiveFetcher.VerifySha256(path, "  " + sha.ToUpperInvariant() + "  "));
            Assert.True(CommonLib.ArchiveFetcher.VerifySha256(path, ""));
            Assert.True(CommonLib.ArchiveFetcher.VerifySha256(path + ".missing", ""));
            Assert.True(CommonLib.ArchiveFetcher.VerifySha256(path, "   "));
            Assert.False(CommonLib.ArchiveFetcher.VerifySha256(path, new string('0', 64)));
            Assert.False(CommonLib.ArchiveFetcher.VerifySha256(path + ".missing", sha));
        }
        finally { try { File.Delete(path); } catch { } }
    }

    [Fact]
    public void Extract_Uses_C_Kernel()
    {
        var dir = Path.Combine(Path.GetTempPath(), "gmb_arch_ext_" + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(dir);
        try
        {
            var zip = Path.Combine(dir, "a.zip");
            using (var fs = File.Create(zip))
            using (var za = new ZipArchive(fs, ZipArchiveMode.Create))
            {
                var e = za.CreateEntry("dir/a.txt", CompressionLevel.Optimal);
                using var w = new StreamWriter(e.Open(), Encoding.UTF8);
                w.Write("zip-content");
            }
            var outZip = Path.Combine(dir, "outzip");
            CommonLib.ArchiveFetcher.Extract(zip, outZip);
            Assert.Equal("zip-content", File.ReadAllText(Path.Combine(outZip, "dir", "a.txt")));

            var tgz = Path.Combine(dir, "b.tar.gz");
            using (var fs = File.Create(tgz))
            using (var gz = new GZipStream(fs, CompressionLevel.Optimal))
            using (var tw = new TarWriter(gz, TarEntryFormat.Pax))
            {
                var entry = new PaxTarEntry(TarEntryType.RegularFile, "sub/b.txt")
                {
                    DataStream = new MemoryStream(Encoding.UTF8.GetBytes("tgz-content"))
                };
                tw.WriteEntry(entry);
            }
            var outTgz = Path.Combine(dir, "outtgz");
            CommonLib.ArchiveFetcher.Extract(tgz, outTgz);
            Assert.Equal("tgz-content", File.ReadAllText(Path.Combine(outTgz, "sub", "b.txt")));

            var gzFile = Path.Combine(dir, "single.txt.gz");
            using (var fs = File.Create(gzFile))
            using (var gz = new GZipStream(fs, CompressionLevel.Optimal))
                gz.Write(Encoding.UTF8.GetBytes("gz-content"));
            var outGz = Path.Combine(dir, "outgz");
            CommonLib.ArchiveFetcher.Extract(gzFile, outGz);
            Assert.Equal("gz-content", File.ReadAllText(Path.Combine(outGz, "single.txt")));

            var plain = Path.Combine(dir, "raw.bin");
            File.WriteAllText(plain, "raw-content");
            var outPlain = Path.Combine(dir, "outplain");
            CommonLib.ArchiveFetcher.Extract(plain, outPlain);
            Assert.Equal("raw-content", File.ReadAllText(Path.Combine(outPlain, "raw.bin")));

            var missing = Path.Combine(dir, "missing.zip");
            var missingEx = Assert.Throws<IOException>(() => CommonLib.ArchiveFetcher.Extract(missing, outPlain));
            Assert.StartsWith($"Estrazione archivio fallita: {missing}", missingEx.Message);
        }
        finally { try { Directory.Delete(dir, true); } catch { } }
    }

    [Fact]
    public async Task Download_Failure_Returns_C_Error()
    {
        var probe = new System.Net.Sockets.TcpListener(IPAddress.Loopback, 0);
        probe.Start();
        var port = ((IPEndPoint)probe.LocalEndpoint).Port;
        probe.Stop();
        var dir = Path.Combine(Path.GetTempPath(), "gmb_arch_fail_" + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(dir);
        try
        {
            var dest = Path.Combine(dir, "payload.bin");
            var ex = await Assert.ThrowsAsync<HttpRequestException>(() =>
                CommonLib.ArchiveFetcher.DownloadAsync(new HttpClient(),
                    $"http://127.0.0.1:{port}/none", dest));
            Assert.False(string.IsNullOrEmpty(ex.Message));
        }
        finally { try { Directory.Delete(dir, true); } catch { } }
    }

    [Fact]
    public async Task Download_And_FetchArchive_Use_C_Fetch()
    {
        var probe = new System.Net.Sockets.TcpListener(IPAddress.Loopback, 0);
        probe.Start();
        var port = ((IPEndPoint)probe.LocalEndpoint).Port;
        probe.Stop();
        var prefix = $"http://127.0.0.1:{port}/";
        using var listener = new HttpListener();
        listener.Prefixes.Add(prefix);
        listener.Start();
        var cts = new CancellationTokenSource();
        var payload = Encoding.UTF8.GetBytes("download-payload-123");
        var zipBuf = new MemoryStream();
        using (var za = new ZipArchive(zipBuf, ZipArchiveMode.Create, leaveOpen: true))
        {
            var e = za.CreateEntry("doc.txt");
            using var w = new StreamWriter(e.Open(), Encoding.UTF8);
            w.Write("from-archive");
        }
        var zipBytes = zipBuf.ToArray();
        var zipSha = Convert.ToHexString(SHA256.HashData(zipBytes)).ToLowerInvariant();
        var tgzBuf = new MemoryStream();
        using (var gz = new GZipStream(tgzBuf, CompressionLevel.Optimal, leaveOpen: true))
        using (var tw = new TarWriter(gz, TarEntryFormat.Pax))
        {
            var e = new PaxTarEntry(TarEntryType.RegularFile, "t/b.txt")
            {
                DataStream = new MemoryStream(Encoding.UTF8.GetBytes("from-tgz"))
            };
            tw.WriteEntry(e);
        }
        var tgzBytes = tgzBuf.ToArray();
        var tgzSha = Convert.ToHexString(SHA256.HashData(tgzBytes)).ToLowerInvariant();

        var loop = Task.Run(async () =>
        {
            while (!cts.IsCancellationRequested)
            {
                HttpListenerContext ctx;
                try { ctx = await listener.GetContextAsync(); } catch { break; }
                var path = ctx.Request.Url!.AbsolutePath;
                var data = path == "/a.zip" ? zipBytes : path == "/a.tar.gz" ? tgzBytes : payload;
                ctx.Response.ContentLength64 = data.Length;
                ctx.Response.OutputStream.Write(data, 0, data.Length);
                ctx.Response.Close();
            }
        });

        var dir = Path.Combine(Path.GetTempPath(), "gmb_arch_dl_" + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(dir);
        try
        {
            var dest = Path.Combine(dir, "payload.bin");
            var progress = 0;
            await CommonLib.ArchiveFetcher.DownloadAsync(new HttpClient(), prefix + "payload", dest,
                (_, _) => Interlocked.Increment(ref progress));
            Assert.Equal("download-payload-123", File.ReadAllText(dest));
            Assert.True(progress > 0);

            var outDir = Path.Combine(dir, "out");
            var (ok, error, bytes) = await CommonLib.ArchiveFetcher.FetchArchiveAsync(
                new HttpClient(), prefix + "a.zip", outDir, zipSha);
            Assert.True(ok, error);
            Assert.Equal(zipBytes.Length, bytes);
            Assert.Equal("from-archive", File.ReadAllText(Path.Combine(outDir, "doc.txt")));

            // Fetch completo in C: sha errato → esito (false, messaggio, byte) senza estrarre.
            var badOut = Path.Combine(dir, "outbad");
            var (badOk, badError, badBytes) = await CommonLib.ArchiveFetcher.FetchArchiveAsync(
                new HttpClient(), prefix + "a.zip", badOut, new string('0', 64));
            Assert.False(badOk);
            Assert.Contains("sha256", badError);
            Assert.Equal(zipBytes.Length, badBytes);
            Assert.False(Directory.Exists(badOut));

            // Estensione .tar.gz dall'URL ed estrazione tar.gz nel fetch C.
            var outTgz = Path.Combine(dir, "outtgz");
            var (tgzOk, tgzError, tgzLen) = await CommonLib.ArchiveFetcher.FetchArchiveAsync(
                new HttpClient(), prefix + "a.tar.gz", outTgz, tgzSha);
            Assert.True(tgzOk, tgzError);
            Assert.Equal(tgzBytes.Length, tgzLen);
            Assert.Equal("from-tgz", File.ReadAllText(Path.Combine(outTgz, "t", "b.txt")));
        }
        finally
        {
            cts.Cancel();
            listener.Stop();
            listener.Close();
            try { await loop; } catch { }
            cts.Dispose();
            try { Directory.Delete(dir, true); } catch { }
        }
    }
}
