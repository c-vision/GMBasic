// FILE: tests/GMBASIC.IlBackend.Tests/SessionStoreCBackedTests.cs
// Verifica il ciclo di vita sessioni HTTP sul runtime C condiviso (timeout/scadenza/destroy).
using CommonLib.Http;
using Xunit;

namespace Basic.IlBackend.Tests;

public class SessionStoreCBackedTests
{
    [Fact]
    public void SessionManager_Uses_C_Store_Lifecycle()
    {
        using var mgr = new BspSessionManager(TimeSpan.FromMilliseconds(60));
        var (id, cookie) = mgr.CreateSession();
        Assert.Equal(32, id.Length);
        Assert.StartsWith("GMBSESSION=" + id, cookie);
        Assert.Equal(1, mgr.Count);

        var data = mgr.GetSession(id);
        Assert.NotNull(data);
        data!["x"] = "1";
        var (id2, setCookie, data2) = mgr.GetOrCreate("a=1; GMBSESSION=" + id + "; b=2");
        Assert.Equal(id, id2);
        Assert.Null(setCookie);
        Assert.Same(data, data2);
        Assert.Equal("1", data2["x"]?.GetValue<string>());

        Thread.Sleep(120);
        Assert.Null(mgr.GetSession(id));
        Assert.Equal(0, mgr.Count);
    }

    [Fact]
    public void SessionManager_Destroy_And_New_Cookie()
    {
        using var mgr = new BspSessionManager();
        var (id, _) = mgr.CreateSession();
        Assert.Equal(1, mgr.Count);
        mgr.Destroy(id);
        Assert.Equal(0, mgr.Count);
        Assert.Null(mgr.GetSession(id));

        var (id2, setCookie2, data2) = mgr.GetOrCreate(null);
        Assert.NotNull(setCookie2);
        Assert.NotEqual(id, id2);
        Assert.NotNull(data2);
        Assert.Null(mgr.GetSession(""));
        mgr.Destroy("");
        mgr.Destroy(id2);
    }
}
