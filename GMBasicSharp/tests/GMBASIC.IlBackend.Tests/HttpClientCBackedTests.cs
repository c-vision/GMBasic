// FILE: tests/GMBASIC.IlBackend.Tests/HttpClientCBackedTests.cs
// Verifica HttpClientHelper sul client HTTP condiviso C (gmb_network_flat →
// gmb_net_http_request_url): header, auth, body, redirect (URL effettiva), cookie jar,
// preset browser e errore di rete, contro un server locale.
using System.Net;
using System.Text;
using Xunit;

namespace Basic.IlBackend.Tests;

public class HttpClientCBackedTests
{
    private sealed class LocalServer : IDisposable
    {
        private readonly HttpListener _listener = new();
        private readonly CancellationTokenSource _cts = new();
        private readonly Task _loop;
        public string LastMethod { get; private set; } = "";
        public string LastBody { get; private set; } = "";
        public string LastAuth { get; private set; } = "";
        public string LastCookie { get; private set; } = "";
        public string LastContentType { get; private set; } = "";
        public string LastUserAgent { get; private set; } = "";
        public string LastXTest { get; private set; } = "";
        public string BaseUrl { get; }

        public LocalServer()
        {
            var probe = new System.Net.Sockets.TcpListener(IPAddress.Loopback, 0);
            probe.Start();
            var port = ((IPEndPoint)probe.LocalEndpoint).Port;
            probe.Stop();
            BaseUrl = $"http://127.0.0.1:{port}";
            _listener.Prefixes.Add(BaseUrl + "/");
            _listener.Start();
            _loop = Task.Run(HandleLoop);
        }

        private async Task HandleLoop()
        {
            while (!_cts.IsCancellationRequested)
            {
                HttpListenerContext ctx;
                try { ctx = await _listener.GetContextAsync(); }
                catch { break; }
                try
                {
                    LastMethod = ctx.Request.HttpMethod;
                    using (var reader = new StreamReader(ctx.Request.InputStream, Encoding.UTF8))
                        LastBody = reader.ReadToEnd();
                    LastAuth = ctx.Request.Headers["Authorization"] ?? "";
                    LastCookie = ctx.Request.Headers["Cookie"] ?? "";
                    LastContentType = ctx.Request.ContentType ?? "";
                    LastUserAgent = ctx.Request.Headers["User-Agent"] ?? "";
                    LastXTest = ctx.Request.Headers["X-Test"] ?? "";

                    var path = ctx.Request.Url!.AbsolutePath;
                    byte[] bytes;
                    if (path == "/redirect")
                    {
                        ctx.Response.StatusCode = 302;
                        ctx.Response.RedirectLocation = "/final";
                        bytes = Encoding.UTF8.GetBytes("redirect");
                    }
                    else if (path == "/chain1")
                    {
                        ctx.Response.StatusCode = 302;
                        ctx.Response.RedirectLocation = "/chain2";
                        bytes = Encoding.UTF8.GetBytes("chain1");
                    }
                    else if (path == "/chain2")
                    {
                        ctx.Response.StatusCode = 302;
                        ctx.Response.RedirectLocation = "/final";
                        bytes = Encoding.UTF8.GetBytes("chain2");
                    }
                    else if (path == "/cookie")
                    {
                        ctx.Response.Headers.Add("Set-Cookie", "sid=abc123; Path=/");
                        bytes = Encoding.UTF8.GetBytes("cookie-set");
                    }
                    else
                    {
                        ctx.Response.Headers["X-Resp"] = "resp-42";
                        bytes = Encoding.UTF8.GetBytes(path == "/final" ? "final-body" : "ok:" + LastBody);
                    }
                    ctx.Response.ContentLength64 = bytes.Length;
                    ctx.Response.OutputStream.Write(bytes, 0, bytes.Length);
                    ctx.Response.Close();
                }
                catch
                {
                    try { ctx.Response.Abort(); } catch { }
                }
            }
        }

        public void Dispose()
        {
            _cts.Cancel();
            try { _listener.Stop(); } catch { }
            try { _listener.Close(); } catch { }
            try { _loop.Wait(1000); } catch { }
            _cts.Dispose();
        }
    }

    [Fact]
    public async Task Get_Headers_And_Redirect_FinalUrl_Use_C_Kernel()
    {
        using var server = new LocalServer();
        var helper = new CommonLib.Http.HttpClientHelper();
        var res = await helper.PerformRequestAsync(server.BaseUrl + "/hello",
            new CommonLib.Http.HttpOptions { Method = "GET" });
        Assert.Equal(200, res.StatusCode);
        Assert.True(res.IsSuccess);
        Assert.Equal("ok:", res.Body);
        Assert.Equal("resp-42", res.Headers["X-Resp"]?.GetValue<string>());
        Assert.Equal(server.BaseUrl + "/hello", res.Url);
        Assert.Equal("", res.ErrorMessage);

        var savePath = Path.Combine(Path.GetTempPath(), "gmb_http_save_" + Guid.NewGuid().ToString("N"));
        try
        {
            res.SaveToFile(savePath);
            Assert.Equal("ok:", File.ReadAllText(savePath));
        }
        finally { try { File.Delete(savePath); } catch { } }

        var redir = await helper.PerformRequestAsync(server.BaseUrl + "/redirect",
            new CommonLib.Http.HttpOptions { Method = "GET" });
        Assert.Equal(200, redir.StatusCode);
        Assert.Equal("final-body", redir.Body);
        Assert.Equal(server.BaseUrl + "/final", redir.Url);
    }

    [Fact]
    public async Task Post_Auth_Body_BrowserPreset_Use_C_Kernel()
    {
        using var server = new LocalServer();
        var helper = new CommonLib.Http.HttpClientHelper();
        var opts = new CommonLib.Http.HttpOptions
        {
            Method = "POST",
            Body = "payload-123",
            BearerToken = "tok-9",
            BrowserPreset = "chrome",
        };
        opts.Headers.ContentType = "text/plain";
        opts.Headers.SetHeader("X-Test", "v1");
        var res = await helper.PerformRequestAsync(server.BaseUrl + "/echo", opts);
        Assert.Equal(200, res.StatusCode);
        Assert.Equal("ok:payload-123", res.Body);
        Assert.Equal("POST", server.LastMethod);
        Assert.Equal("payload-123", server.LastBody);
        Assert.Equal("Bearer tok-9", server.LastAuth);
        Assert.Contains("text/plain", server.LastContentType);
        Assert.Contains("Chrome/", server.LastUserAgent);
        Assert.Equal("v1", server.LastXTest);
    }

    [Fact]
    public async Task Cookies_Use_Container_And_Capture_SetCookie()
    {
        using var server = new LocalServer();
        var helper = new CommonLib.Http.HttpClientHelper();
        var opts = new CommonLib.Http.HttpOptions { Method = "GET" };
        var first = await helper.PerformRequestAsync(server.BaseUrl + "/cookie", opts);
        Assert.Equal(200, first.StatusCode);
        Assert.Equal("cookie-set", first.Body);
        var second = await helper.PerformRequestAsync(server.BaseUrl + "/hello", opts);
        Assert.Equal(200, second.StatusCode);
        Assert.Equal("sid=abc123", server.LastCookie);

        using var otherServer = new LocalServer();
        var jar = new CommonLib.Http.CookieJar();
        var jarOpts = new CommonLib.Http.HttpOptions { Method = "GET", CookieJar = jar };
        await helper.PerformRequestAsync(otherServer.BaseUrl + "/cookie", jarOpts);
        await helper.PerformRequestAsync(otherServer.BaseUrl + "/hello", jarOpts);
        Assert.Equal("sid=abc123", otherServer.LastCookie);
        jar.Clear();
        await helper.PerformRequestAsync(otherServer.BaseUrl + "/hello", jarOpts);
        Assert.Equal("", otherServer.LastCookie);
    }

    [Fact]
    public async Task MaxRedirects_Clamp_And_ContentType_Policy_Use_C()
    {
        using var server = new LocalServer();
        var helper = new CommonLib.Http.HttpClientHelper();

        // MaxRedirects=0 -> clamp C a 1: un redirect passa, due falliscono.
        var one = await helper.PerformRequestAsync(server.BaseUrl + "/redirect",
            new CommonLib.Http.HttpOptions { Method = "GET", MaxRedirects = 0 });
        Assert.Equal(200, one.StatusCode);
        Assert.Equal("final-body", one.Body);

        var chain = await helper.PerformRequestAsync(server.BaseUrl + "/chain1",
            new CommonLib.Http.HttpOptions { Method = "GET", MaxRedirects = 0 });
        Assert.NotEqual(200, chain.StatusCode);
        Assert.NotEqual("", chain.ErrorMessage);

        // Content-Type esplicito senza body: rimosso dal C flat (nessun header inviato).
        var getOpts = new CommonLib.Http.HttpOptions { Method = "GET" };
        getOpts.Headers.ContentType = "text/plain";
        var get = await helper.PerformRequestAsync(server.BaseUrl + "/noct", getOpts);
        Assert.Equal(200, get.StatusCode);
        Assert.Equal("", server.LastContentType);

        // Con body e Content-Type non vuoto: header inviato.
        var postOpts = new CommonLib.Http.HttpOptions { Method = "POST", Body = "body" };
        postOpts.Headers.ContentType = "text/plain";
        var post = await helper.PerformRequestAsync(server.BaseUrl + "/echo", postOpts);
        Assert.Equal(200, post.StatusCode);
        Assert.Contains("text/plain", server.LastContentType);
    }

    [Fact]
    public async Task Invalid_Url_Validation_In_C()
    {
        var helper = new CommonLib.Http.HttpClientHelper();
        foreach (var bad in new[] { "", "not a url", "http://", "ftp://example.com/x",
                     "http://bad host/x", "http://example.com/a b" })
        {
            var res = await helper.PerformRequestAsync(bad, new CommonLib.Http.HttpOptions
            {
                Method = "GET", Timeout = 1000
            });
            Assert.Equal(0, res.StatusCode);
            Assert.Contains("Invalid URL", res.ErrorMessage);
        }
    }

    [Fact]
    public async Task Network_Error_Returns_Status_0()
    {
        var probe = new System.Net.Sockets.TcpListener(IPAddress.Loopback, 0);
        probe.Start();
        var port = ((IPEndPoint)probe.LocalEndpoint).Port;
        probe.Stop();
        var helper = new CommonLib.Http.HttpClientHelper();
        var res = await helper.PerformRequestAsync($"http://127.0.0.1:{port}/none",
            new CommonLib.Http.HttpOptions { Method = "GET", Timeout = 1000 });
        Assert.Equal(0, res.StatusCode);
        Assert.NotEqual("", res.ErrorMessage);
    }
}
