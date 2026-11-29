// FILE: Basic.Database.Native.Tests.Oracle.SpeedLedgerOracleTests

using System.Text;
using Basic.Databases.Speed;

namespace Basic.Database.Native.Tests.Oracle;

public sealed class SpeedLedgerOracleTests
{
    [Fact]
    public void Speed_SetGetDelete_Roundtrip()
    {
        var dir = NativeDb.Tmp("speed_cs");
        Directory.CreateDirectory(dir);
        using var db = new global::Basic.Databases.Speed.Database(dir, crossProcessLock: false);
        var key = Encoding.UTF8.GetBytes("k1");
        var val = Encoding.UTF8.GetBytes("hello");
        db.Set(1, key, val);
        Assert.Equal(val, db.Get(1, key));
        db.Delete(1, key);
        Assert.Null(db.Get(1, key));
    }

    [Fact]
    public void Ledger_AddTransaction_Writes_Journal_Header()
    {
        NativeDb.EnsureLoaded();
        var path = NativeDb.Tmp("book.dat");
        var h = NativeDb.LedgerOpen(path);
        Assert.True(h > 0, NativeDb.ReadErr());
        var id = NativeDb.LedgerAddCsv(h, "2026-08-20", "seed", "Cash,Equity", "100,-100");
        Assert.Equal(1, id);
        NativeDb.AssertOk(NativeDb.LedgerClose(h));
        var text = File.ReadAllText(path, Encoding.UTF8);
        Assert.Contains("2026-08-20 seed", text);
        Assert.Contains("Cash", text);
        Assert.Contains("Equity", text);
    }
}
