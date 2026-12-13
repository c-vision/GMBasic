// FILE: Basic.Database.Native.Tests.IsamExportImportTests
// Round-trip delle funzioni C esportate `IsamExportImport_*` (ora l'unico percorso):
// JSON (schema+record), DBF (tipi numerici/valuta/date) e ImportDbf con TYPE/override.
using Basic.DBF;
using Basic.ISAM;
using Basic.Tools.Isam;

namespace Basic.Database.Native.Tests;

public sealed class IsamExportImportTests
{
    private static (Config.IsamSchema Schema, UserDefinedType Udt) TypedSchema()
    {
        var fields = new List<Config.IsamFieldSchema>
        {
            new("ID", new Basic.StringType(), 10),
            new("Q", new Basic.LongType(), 0),
            new("D", new Basic.DoubleType(), 0),
            new("C", new Basic.CurrencyType(), 0),
            new("B", new Basic.BitType(), 1),
            new("DT", new Basic.DateType(), 0),
            new("TS", new Basic.DateTimeType(), 0),
        };
        var schema = new Config.IsamSchema("Typed", fields,
            new Config.IndexDefinition("ID", "ID", 10, true, false),
            new List<Config.IndexDefinition>());
        return (schema, IsamOfflineToolkit.BuildMinimalUdt(schema));
    }

    private static UdtInstance Row(UserDefinedType udt) => new(udt, new Dictionary<int, object?>
    {
        [udt.Fields[0].SymbolId] = "K1",
        [udt.Fields[1].SymbolId] = 42L,
        [udt.Fields[2].SymbolId] = 12.5d,
        [udt.Fields[3].SymbolId] = 123.45m,
        [udt.Fields[4].SymbolId] = true,
        [udt.Fields[5].SymbolId] = new DateOnly(2026, 12, 10),
        [udt.Fields[6].SymbolId] = new DateTime(2026, 12, 10, 11, 22, 33),
    });

    [Fact]
    public void ExportImportJson_RoundTripsAllTypes()
    {
        var src = NativeDb.Tmp("xi_typed_src.isdb");
        var json = NativeDb.Tmp("xi_typed.json");
        var dst = NativeDb.Tmp("xi_typed_dst.isdb");
        foreach (var f in new[] { src, json, dst }) if (File.Exists(f)) File.Delete(f);

        var (schema, udt) = TypedSchema();
        using (var engine = new NativeIsamEngine(src, schema, udt))
            engine.Append(Row(udt), null);

        IsamExportImport.ExportJson(src, json, (_, _, _) => null);
        IsamExportImport.ImportJson(dst, json, (_, _, _) => null);

        using (var engine = NativeIsamEngine.OpenExisting(dst, schema, udt))
        {
            engine.GoTop();
            var rec = engine.GetCurrentRecord();
            Assert.NotNull(rec);
            Assert.Equal("K1", rec!.Fields[udt.Fields[0].SymbolId]?.ToString()?.Trim());
            Assert.Equal(42L, Convert.ToInt64(rec.Fields[udt.Fields[1].SymbolId]));
            Assert.Equal(12.5, Convert.ToDouble(rec.Fields[udt.Fields[2].SymbolId]), 9);
            Assert.Equal(123.45m, Convert.ToDecimal(rec.Fields[udt.Fields[3].SymbolId]));
            Assert.True(Convert.ToBoolean(rec.Fields[udt.Fields[4].SymbolId]));
            Assert.Equal(new DateOnly(2026, 12, 10), (DateOnly)rec.Fields[udt.Fields[5].SymbolId]!);
            Assert.Equal(new DateTime(2026, 12, 10, 11, 22, 33),
                (DateTime)rec.Fields[udt.Fields[6].SymbolId]!);
        }

        foreach (var f in new[] { src, json, dst }) if (File.Exists(f)) File.Delete(f);
    }

    [Fact]
    public void ExportDbf_RoundTripsNumericCurrencyAndDates()
    {
        var src = NativeDb.Tmp("xi_dbf_src.isdb");
        var dbf = NativeDb.Tmp("xi_dbf_dst.dbf");
        foreach (var f in new[] { src, dbf }) if (File.Exists(f)) File.Delete(f);

        var (schema, udt) = TypedSchema();
        using (var engine = new NativeIsamEngine(src, schema, udt))
            engine.Append(Row(udt), null);

        IsamExportImport.ExportDbf(src, dbf, (_, _, _) => null);

        using var dbfEngine = new NativeDbfEngine(dbf);
        dbfEngine.GoTop();
        var values = dbfEngine.GetCurrentRecordValues();
        Assert.NotNull(values);
        Assert.Equal("K1", values!["ID"]?.ToString()?.Trim());
        Assert.Equal(42, Convert.ToInt32(values["Q"]));
        Assert.Equal(12.5, Convert.ToDouble(values["D"]), 6);
        Assert.Equal(123.45m, Convert.ToDecimal(values["C"]));
        Assert.True(Convert.ToBoolean(values["B"]));
        Assert.Equal(new DateTime(2026, 12, 10), Convert.ToDateTime(values["DT"]).Date);
        Assert.Equal("20261210112233", values["TS"]?.ToString()?.Trim());

        foreach (var f in new[] { src, dbf }) if (File.Exists(f)) File.Delete(f);
    }

    [Fact]
    public void ImportDbf_TypeNameAndOverrides_MatchTheBasicType()
    {
        var dbf = NativeDb.Tmp("xi_import_src.dbf");
        var isdb = NativeDb.Tmp("xi_import_dst.isdb");
        foreach (var f in new[] { dbf, isdb }) if (File.Exists(f)) File.Delete(f);

        NativeDbfEngine.CreateFile(dbf, "NAME:C:10,CODICE:N:4:0,DESCR:C:10");
        using (var e = new NativeDbfEngine(dbf))
        {
            e.AppendRecord(new Dictionary<string, object?>
            {
                ["NAME"] = "alice", ["CODICE"] = 7, ["DESCR"] = "nota",
            });
        }

        IsamExportImport.ImportDbf(dbf, isdb, null,
            primaryKeyFieldName: "NAME", primaryKeyLength: 10,
            typeName: "DbfTestType",
            fieldOverridesInOrder:
            [
                ("NAME", "STRING"),
                ("CODICE", "LONG"),
                ("Descrizione", "STRING"),
            ]);

        var snapshot = IsamOfflineToolkit.ReadSnapshot(isdb);
        Assert.Equal("DbfTestType", snapshot.Schema.TypeName);
        Assert.Equal("Descrizione", snapshot.Schema.Fields[2].Name);
        Assert.IsType<Basic.LongType>(snapshot.Schema.Fields[1].DataType);

        using var engine = IsamOfflineToolkit.OpenEngine(isdb);
        engine.GoTop();
        var rec = engine.GetCurrentRecord();
        Assert.NotNull(rec);
        var firstField = rec!.Definition.Fields[0];
        Assert.Equal("alice", rec.Fields[firstField.SymbolId]?.ToString()?.Trim());

        foreach (var f in new[] { dbf, isdb }) if (File.Exists(f)) File.Delete(f);
    }
}
