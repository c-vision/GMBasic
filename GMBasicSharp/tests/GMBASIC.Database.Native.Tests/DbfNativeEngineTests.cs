// FILE: Basic.Database.Native.Tests.DbfNativeEngineTests
using Basic.DBF;
using Basic.ISAM;
using Basic.Tools.Isam;

namespace Basic.Database.Native.Tests;

/// <summary>
/// Test della facciata DBF sul motore C (`NativeDbfEngine`) per i percorsi che i MiniTest
/// coprono solo indirettamente: apertura di un indice ESISTENTE (SET INDEX TO), chiusura
/// dell'ordine, e la conversione ISAM -> DBF (ExportDbf), che dopo la dismissione del motore
/// gestito scrive con `gmb_db_dbf_*`.
/// </summary>
public sealed class DbfNativeEngineTests
{
    [Fact]
    public void OpenIndexFile_RendeControllante_CloseIndex_TornaAlFisico()
    {
        var path = NativeDb.Tmp("openidx.dbf");
        var ntx = NativeDb.Tmp("openidx.ntx");
        NativeDbfEngine.CreateFile(path, "NAME:C:10,AGE:N:4:0");

        using (var e = new NativeDbfEngine(path))
        {
            e.AppendRecord(new Dictionary<string, object?> { ["NAME"] = "CAROL", ["AGE"] = 40 });
            e.AppendRecord(new Dictionary<string, object?> { ["NAME"] = "ALICE", ["AGE"] = 30 });
            e.AppendRecord(new Dictionary<string, object?> { ["NAME"] = "BOB", ["AGE"] = 20 });
            e.IndexOn("NAME", ntx, false);
            Assert.Equal(1, e.ActiveIndexOrder);
        }

        // Riapertura: nessun ordine attivo finché non si apre l'indice esistente.
        using (var e = new NativeDbfEngine(path))
        {
            Assert.Equal(0, e.ActiveIndexOrder);
            e.OpenIndexFile(ntx);
            Assert.Equal(1, e.ActiveIndexOrder);

            e.Seek("BOB");
            Assert.True(e.Found);
            Assert.Equal(3, e.RecNo);   // record FISICO 3, terzo in ordine alfabetico

            // CLOSE INDEX: l'indice esce dall'area e si torna all'ordine fisico.
            e.CloseIndexFile(System.IO.Path.GetFileNameWithoutExtension(ntx));
            Assert.Equal(0, e.ActiveIndexOrder);
            e.Seek("BOB");
            Assert.False(e.Found);
        }
    }

    [Fact]
    public void DriverOpen_ConIndexPaths_ApreOrdineControllante()
    {
        var path = NativeDb.Tmp("useidx.dbf");
        var ntx = NativeDb.Tmp("useidx.ntx");
        NativeDbfEngine.CreateFile(path, "NAME:C:10,AGE:N:4:0");
        using (var e = new NativeDbfEngine(path))
        {
            e.AppendRecord(new Dictionary<string, object?> { ["NAME"] = "CAROL", ["AGE"] = 40 });
            e.AppendRecord(new Dictionary<string, object?> { ["NAME"] = "ALICE", ["AGE"] = 30 });
            e.AppendRecord(new Dictionary<string, object?> { ["NAME"] = "BOB", ["AGE"] = 20 });
            e.IndexOn("NAME", ntx, false);
        }

        // `USE ... INDEX <file>`: DbOpenInfo porta gli indici e DbfDriver.Open li apre sul
        // motore C. Senza, SET ORDER/SEEK sull'indice non trovavano l'ordine.
        var drv = new Basic.Databases.Rdd.DbfDriver();
        drv.Open(new Basic.Databases.Rdd.DbOpenInfo
        {
            FileName = path,
            Alias = "IDX",
            IndexPaths = new[] { ntx },
        });
        try
        {
            Assert.Equal(1, drv.CurrentKeyNo());
            Assert.True(drv.Seek(new Basic.Databases.Rdd.DbSeekInfo { Key = "BOB" }));
            Assert.Equal(3, drv.RecNo);
        }
        finally { drv.Close(); }
    }

    [Fact]
    public void ExportDbf_DaIsam_ProduceUnDbfLeggibileDalMotoreC()
    {
        var isdb = NativeDb.Tmp("export_src.isdb");
        var dbf = NativeDb.Tmp("export_dst.dbf");

        var fields = new List<Config.IsamFieldSchema>
        {
            new("ID", new Basic.StringType(), 10),
            new("V", new Basic.StringType(), 20),
        };
        var schema = new Config.IsamSchema("R", fields,
            new Config.IndexDefinition("ID", "ID", 10, true, false),
            new List<Config.IndexDefinition>());
        var udt = IsamOfflineToolkit.BuildMinimalUdt(schema);
        UdtInstance Row(string id, string v) => new(udt, new Dictionary<int, object?>
        {
            [udt.Fields[0].SymbolId] = id,
            [udt.Fields[1].SymbolId] = v,
        });

        using (var isam = new NativeIsamEngine(isdb, schema, udt))
        {
            isam.Append(Row("A1", "alfa"), null);
            isam.Append(Row("B2", "beta"), null);
        }

        // CONVERT ISAM -> DBF: l'evaluator non serve (le chiavi le calcola il motore C).
        Basic.ISAM.IsamExportImport.ExportDbf(isdb, dbf, (_, _, _) => null);

        using var engine = new NativeDbfEngine(dbf);
        Assert.Equal(2, engine.LastRec);
        engine.GoTop();
        var first = engine.GetCurrentRecordValues();
        Assert.NotNull(first);
        Assert.Equal("A1", first!["ID"]?.ToString()?.Trim());
        Assert.Equal("alfa", first["V"]?.ToString()?.Trim());
        engine.Skip(1);
        var second = engine.GetCurrentRecordValues();
        Assert.NotNull(second);
        Assert.Equal("B2", second!["ID"]?.ToString()?.Trim());
        Assert.Equal("beta", second["V"]?.ToString()?.Trim());
    }
}
