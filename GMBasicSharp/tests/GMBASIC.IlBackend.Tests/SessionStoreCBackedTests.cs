// FILE: tests/GMBASIC.IlBackend.Tests/SessionStoreCBackedTests.cs
// Verifica il ciclo di vita sessioni HTTP sul runtime C condiviso (timeout/scadenza/destroy).
using CommonLib.Http;
using System.Reflection;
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

    [Fact]
    public void Conversion_FileTime_UnixMs_Sul_C()
    {
        var type = typeof(BspSessionManager).Assembly.GetType("CommonLib.Http.SessionStoreNative")!;
        var toMs = type.GetMethod("FileTimeToUnixMs", BindingFlags.Static | BindingFlags.NonPublic | BindingFlags.Public)!;
        var toFt = type.GetMethod("UnixMsToFileTime", BindingFlags.Static | BindingFlags.NonPublic | BindingFlags.Public)!;
        long ms = 1735689600123;
        var ftExpected = DateTimeOffset.FromUnixTimeMilliseconds(ms).UtcDateTime.ToFileTimeUtc();
        var ft = (long)toFt.Invoke(null, new object[] { ms })!;
        Assert.Equal(ftExpected, ft);
        Assert.Equal(ms, (long)toMs.Invoke(null, new object[] { ft })!);
        Assert.Equal(ms, (long)toMs.Invoke(null, new object[] { ftExpected })!);
    }

    [Fact]
    public void SessionManager_Cleanup_Removed_Prunes_Cache()
    {
        using var mgr = new BspSessionManager(TimeSpan.FromMilliseconds(40));
        var (id, _) = mgr.CreateSession();
        Assert.NotNull(mgr.GetSession(id));
        Thread.Sleep(90);

        var mi = typeof(BspSessionManager).GetMethod("CleanupExpired", BindingFlags.Instance | BindingFlags.NonPublic);
        Assert.NotNull(mi);
        mi!.Invoke(mgr, [null]);

        Assert.Equal(0, mgr.Count);
        var sessionsField = typeof(BspSessionManager).GetField("_sessions", BindingFlags.Instance | BindingFlags.NonPublic);
        var sessions = sessionsField!.GetValue(mgr);
        var count = (int)sessions!.GetType().GetProperty("Count")!.GetValue(sessions)!;
        Assert.Equal(0, count);
    }
}
