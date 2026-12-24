// FILE: tests/GMBASIC.IlBackend.Tests/HttpStreamCBackedTests.cs
// Verifica framing HTTP streaming e risoluzione certificato sul runtime C condiviso.
using System.Security.Cryptography;
using System.Security.Cryptography.X509Certificates;
using System.Text;
using CommonLib.Http;
using Xunit;

namespace Basic.IlBackend.Tests;

public class HttpStreamCBackedTests
{
    [Fact]
    public void ChunkedStreamSink_Uses_C_Framing()
    {
        using var ms = new MemoryStream();
        var sink = new ChunkedStreamSink(ms, keepAlive: true);
        sink.Begin(418, "text/plain", [
            new KeyValuePair<string, string>("Content-Type", "ignored"),
            new KeyValuePair<string, string>("X-Test", "abc"),
            new KeyValuePair<string, string>("Content-Length", "5")
        ]);
        var body = Encoding.ASCII.GetBytes("hello");
        sink.Write(body, 0, body.Length);
        sink.End();

        var expected = "HTTP/1.1 418 I'm a teapot\r\n" +
                       "Content-Type: text/plain\r\n" +
                       "X-Test: abc\r\n" +
                       "Transfer-Encoding: chunked\r\n" +
                       "Cache-Control: no-store\r\n" +
                       "Connection: keep-alive\r\n\r\n" +
                       "5\r\nhello\r\n0\r\n\r\n";
        Assert.Equal(expected, Encoding.ASCII.GetString(ms.ToArray()));
        Assert.True(sink.Begun);
        Assert.True(sink.Ended);
    }

    [Fact]
    public void ChunkedStreamSink_Begin_End_Idempotent_Sul_C()
    {
        using var ms = new MemoryStream();
        var sink = new ChunkedStreamSink(ms);
        sink.Begin(200, "text/plain", []);
        sink.Begin(500, "text/plain", []);
        sink.End();
        sink.End();

        Assert.True(sink.Begun);
        Assert.True(sink.Ended);
        var text = Encoding.ASCII.GetString(ms.ToArray());
        Assert.StartsWith("HTTP/1.1 200 OK\r\n", text);
        Assert.DoesNotContain("500", text);
        Assert.Equal(text.IndexOf("0\r\n\r\n", StringComparison.Ordinal),
            text.LastIndexOf("0\r\n\r\n", StringComparison.Ordinal));
        Assert.EndsWith("0\r\n\r\n", text);
    }

    [Fact]
    public void HttpServerCertificate_Uses_C_Resolver()
    {
        var dir = Path.Combine(Path.GetTempPath(), "gmb_cert_" + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(dir);
        try
        {
            using var rsa = RSA.Create(2048);
            var req = new CertificateRequest("CN=localhost", rsa, HashAlgorithmName.SHA256, RSASignaturePadding.Pkcs1);
            using var cert = req.CreateSelfSigned(DateTimeOffset.Now.AddDays(-1), DateTimeOffset.Now.AddYears(1));
            var certPem = cert.ExportCertificatePem();
            var keyPem = rsa.ExportPkcs8PrivateKeyPem();

            var combined = Path.Combine(dir, "combined.pem");
            File.WriteAllText(combined, certPem + "\n" + keyPem);
            using (var c1 = HttpServerCertificate.Load(combined, null))
                Assert.NotNull(c1);

            var splitCert = Path.Combine(dir, "split.crt");
            var splitKey = Path.Combine(dir, "split-key.pem");
            File.WriteAllText(splitCert, certPem);
            File.WriteAllText(splitKey, keyPem);
            using (var c2 = HttpServerCertificate.Load(splitCert, null))
                Assert.NotNull(c2);

            var pfx = Path.Combine(dir, "server.pfx");
            File.WriteAllBytes(pfx, cert.Export(X509ContentType.Pfx, "pw"));
            using (var c3 = HttpServerCertificate.Load(pfx, "pw"))
                Assert.NotNull(c3);

            Assert.Null(HttpServerCertificate.Load(Path.Combine(dir, "missing.pem"), null));
            Assert.Null(HttpServerCertificate.Load(null, null));
            Assert.Null(HttpServerCertificate.Load("", null));
        }
        finally
        {
            try { Directory.Delete(dir, true); } catch { }
        }
    }
}
