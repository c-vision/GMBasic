// FILE: Basic.Database.Native.Tests.IsamNativeEngineTests
using System.Text;
using Basic.ISAM;
using Basic.Tools.Isam;

namespace Basic.Database.Native.Tests;

/// <summary>
/// Test di accettazione del motore ISAM **C** (quello che serve IL/PCode/VM-C/C99):
/// campi di testo lunghi oltre il vecchio tetto a 255 byte, tabelle MEM: e ciclo
/// append/get completo. Sostituisce i test del marshaller gestito (E1.6/E1.7), non più
/// usato dal runtime: le garanzie sui buffer ora le dà il motore C.
/// </summary>
public sealed class IsamNativeEngineTests
{
    private static (Config.IsamSchema Schema, UserDefinedType Udt) AreaSchema()
    {
        var fields = new List<Config.IsamFieldSchema>
        {
            new("ID", new Basic.StringType(), 10),
            new("V", new Basic.StringType(), 4000),
        };
        var schema = new Config.IsamSchema("R", fields,
            new Config.IndexDefinition("ID", "ID", 10, true, false),
            new List<Config.IndexDefinition>());
        return (schema, IsamOfflineToolkit.BuildMinimalUdt(schema));
    }

    private static UdtInstance Record(UserDefinedType udt, string id, string v) =>
        new(udt, new Dictionary<int, object?>
        {
            [udt.Fields[0].SymbolId] = id,
            [udt.Fields[1].SymbolId] = v,
        });

    [Fact]
    public void LongText_Over255Bytes_RoundTripsThroughEngine()
    {
        var path = NativeDb.Tmp("isam_native_longtext.isdb");
        if (File.Exists(path)) File.Delete(path);
        var (schema, udt) = AreaSchema();
        var text = new string('x', 3000) + "-FINE";

        using (var engine = new NativeIsamEngine(path, schema, udt))
        {
            engine.Append(Record(udt, "T1", text), null);
            engine.GoTop();
            var rec = engine.GetCurrentRecord();
            Assert.NotNull(rec);
            Assert.Equal("T1", rec!.Fields[udt.Fields[0].SymbolId]?.ToString()?.Trim());
            Assert.Equal(text, rec.Fields[udt.Fields[1].SymbolId]?.ToString());
            Assert.Equal(1, engine.GetTotalRecordCount());
        }

        // Riapertura: il dato è nel file, letto dallo stesso motore C.
        using (var engine = NativeIsamEngine.OpenExisting(path, schema, udt))
        {
            engine.GoTop();
            var rec = engine.GetCurrentRecord();
            Assert.Equal(text, rec!.Fields[udt.Fields[1].SymbolId]?.ToString());
        }

        if (File.Exists(path)) File.Delete(path);
    }

    [Fact]
    public void MemBackedTable_AppendAndRead_RoundTrips()
    {
        // IsamFileHandle_Open gestisce IsamMemPath anche nel motore C: stesso percorso
        // MEM: delle gambe C, nessuna eccezione "not supported".
        var memPath = "MEM:E17ProbeTableC";
        var (schema, udt) = AreaSchema();

        using var engine = new NativeIsamEngine(memPath, schema, udt);
        engine.Append(Record(udt, "M1", "VMEM"), null);
        engine.GoTop();

        var rec = engine.GetCurrentRecord();
        Assert.NotNull(rec);
        Assert.Equal("M1", rec!.Fields[udt.Fields[0].SymbolId]?.ToString()?.Trim());
        Assert.Equal("VMEM", rec.Fields[udt.Fields[1].SymbolId]?.ToString()?.Trim());
    }

    [Fact]
    public void ShipReplicationTcp_ValidatesArgumentsBeforeNetwork()
    {
        var missing = Path.Combine(Path.GetTempPath(), $"missing_{Guid.NewGuid():N}.repl");
        Assert.Throws<FileNotFoundException>(
            () => IsamOfflineToolkit.ShipReplicationTcp(missing, "127.0.0.1", 1234));
        Assert.Throws<ArgumentOutOfRangeException>(
            () => IsamOfflineToolkit.ShipReplicationTcp("dummy.repl", "127.0.0.1", 0));
    }

    [Fact]
    public void ShipReplicationTcp_ShipsLogToLoopbackReceiver()
    {
        var log = Path.Combine(Path.GetTempPath(), $"ship_{Guid.NewGuid():N}.repl");
        File.WriteAllText(log, "APPEND\t1\t{}\nAPPEND\t2\t{}\n");

        var listener = new System.Net.Sockets.TcpListener(System.Net.IPAddress.Loopback, 0);
        listener.Start();
        var port = ((System.Net.IPEndPoint)listener.LocalEndpoint).Port;
        var received = new List<string>();
        var receiver = Task.Run(() =>
        {
            using var client = listener.AcceptTcpClient();
            using var stream = client.GetStream();
            using var reader = new StreamReader(stream, new UTF8Encoding(false));
            Assert.NotNull(reader.ReadLine());          // HELLO <offset>
            using var writer = new StreamWriter(stream, new UTF8Encoding(false)) { AutoFlush = true };
            writer.WriteLine("ACK\t0");
            string? line;
            while ((line = reader.ReadLine()) is not null)
            {
                if (line == "BYE") break;
                received.Add(line);
            }
        });

        try
        {
            var shipped = IsamOfflineToolkit.ShipReplicationTcp(log, "127.0.0.1", port);
            Assert.Equal(2, shipped);
            Assert.True(receiver.Wait(TimeSpan.FromSeconds(10)), "receiver non ha completato");
            Assert.Equal(2, received.Count);
        }
        finally
        {
            listener.Stop();
            try { File.Delete(log); } catch { /* best effort */ }
        }
    }

    [Fact]
    public void OfflineToolkit_RecoverWal_Repair_InspectPage_UseNativeEngine()
    {
        // Le tre operazioni offline erano managed (WriteAheadLog/IsamRepair/IsamPageChecksum):
        // ora chiamano le funzioni C esportate da libgmb_db. Verifica end-to-end sul file.
        var path = NativeDb.Tmp("isam_native_offline.isdb");
        if (File.Exists(path)) File.Delete(path);
        var (schema, udt) = AreaSchema();

        using (var engine = new NativeIsamEngine(path, schema, udt))
        {
            engine.Append(Record(udt, "O1", "OFFLINE"), null);
        }

        IsamOfflineToolkit.RecoverWal(path);

        var page = IsamOfflineToolkit.InspectPage(path, 0);
        Assert.Equal(0, page.PageNumber);
        Assert.Equal(4096, page.PageBytes.Length);

        IsamOfflineToolkit.Repair(path, (_, _, _) => null);

        using (var engine = NativeIsamEngine.OpenExisting(path, schema, udt))
        {
            engine.GoTop();
            var rec = engine.GetCurrentRecord();
            Assert.NotNull(rec);
            Assert.Equal("O1", rec!.Fields[udt.Fields[0].SymbolId]?.ToString()?.Trim());
        }

        if (File.Exists(path)) File.Delete(path);
    }
}
