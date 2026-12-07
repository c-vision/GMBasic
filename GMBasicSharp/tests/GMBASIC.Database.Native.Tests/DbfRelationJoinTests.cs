// FILE: Basic.Database.Native.Tests.DbfRelationJoinTests
using Basic.Databases;
using Basic.Databases.Rdd;
using Basic.DBF;

namespace Basic.Database.Native.Tests;

/// <summary>
/// SET RELATION + JOIN WITH sul driver RDD, sopra il motore C (lo stesso che serve
/// IL/PCode/VM-C/C99): il test è quindi anche il gate del cablaggio del driver.
/// </summary>
public sealed class DbfRelationJoinTests
{
    [Fact]
    public void SetRelation_Skip_Repositions_Child_And_Join_Emits_Matches()
    {
        var custPath = NativeDb.Tmp("rel_cust.dbf");
        var ordPath = NativeDb.Tmp("rel_ord.dbf");
        var ntxPath = NativeDb.Tmp("rel_ord.ntx");
        var joinPath = NativeDb.Tmp("rel_join.dbf");

        NativeDbfEngine.CreateFile(custPath, "ID:C:10,NAME:C:10");
        NativeDbfEngine.CreateFile(ordPath, "CID:C:10,ITEM:C:10");

        using var custEngine = new NativeDbfEngine(custPath);
        using var ordEngine = new NativeDbfEngine(ordPath);
        custEngine.AppendRecord(new Dictionary<string, object?> { ["ID"] = "A", ["NAME"] = "ALICE" });
        custEngine.AppendRecord(new Dictionary<string, object?> { ["ID"] = "B", ["NAME"] = "BOB" });
        ordEngine.AppendRecord(new Dictionary<string, object?> { ["CID"] = "A", ["ITEM"] = "X" });
        ordEngine.AppendRecord(new Dictionary<string, object?> { ["CID"] = "A", ["ITEM"] = "Y" });
        ordEngine.AppendRecord(new Dictionary<string, object?> { ["CID"] = "B", ["ITEM"] = "Z" });

        var parent = new DbfDriver(custEngine, "CUST");
        var child = new DbfDriver(ordEngine, "ORD");
        child.CreateIndex(new DbOrderInfo { Name = ntxPath, KeyExpression = "CID", KeyLength = 10 });

        Assert.True(parent.FieldCount >= 2);
        Assert.Equal(0, parent.GetFieldIndex("ID"));

        child.SetRelation(parent, "ID");
        parent.GoTop();
        Assert.True(child.SyncRelation());
        Assert.True(child.Found);
        Assert.Equal("X", child.GetFieldValue(1)?.ToString()?.Trim());

        parent.Skip(1);
        Assert.True(child.SyncRelation());
        Assert.True(child.Found);
        Assert.Equal("Z", child.GetFieldValue(1)?.ToString()?.Trim());

        // La condizione è TESTO, valutata dal motore C (alias qualificati compresi).
        DbfDriver.NestedLoopJoin(parent, child, joinPath, "ID = CID");

        using var joined = new NativeDbfEngine(joinPath);
        Assert.Equal(3, joined.LastRec);
    }
}
