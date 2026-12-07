// FILE: Basic.Database.Native.Tests.Oracle.DbfOracleTests

using Basic.DBF;

namespace Basic.Database.Native.Tests.Oracle;

/// <summary>Create/append/go/skip/recno/fields sul motore C (era il test-oracolo del motore
/// gestito: la stessa verifica resta, ora sul motore che serve tutte e 4 le gambe).</summary>
public sealed class DbfOracleTests
{
    [Fact]
    public void Create_Append_GoSkip_Yields_Recno_Fields_Eof()
    {
        var path = NativeDb.Tmp("oracle.dbf");
        NativeDbfEngine.CreateFile(path, "NAME:C:20,AGE:N:8:0");

        using var engine = new NativeDbfEngine(path);
        engine.AppendRecord(new Dictionary<string, object?> { ["NAME"] = "ALICE", ["AGE"] = 30 });
        engine.AppendRecord(new Dictionary<string, object?> { ["NAME"] = "BOB", ["AGE"] = 21 });
        engine.GoTop();

        Assert.Equal(1, engine.RecNo);
        Assert.False(engine.Eof);
        Assert.Equal("ALICE", engine.GetCurrentRecordValues()!["NAME"]?.ToString()?.Trim());
        Assert.Equal("30", Convert.ToDecimal(engine.GetCurrentRecordValues()!["AGE"]).ToString("0"));

        engine.Skip(1);
        Assert.Equal(2, engine.RecNo);
        Assert.Equal("BOB", engine.GetCurrentRecordValues()!["NAME"]?.ToString()?.Trim());

        engine.Skip(1);
        Assert.True(engine.Eof);
        Assert.Equal(2, engine.LastRec);
        Assert.Equal(2, engine.GetFields().Count);
        Assert.Equal("NAME", engine.GetFields()[0].Name.Trim());
    }
}
