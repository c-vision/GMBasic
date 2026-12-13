// FILE: Basic.Databases.Rdd.ArrayDriver.cs
// ArrayDriver — database in memoria (XSharp ARRAY RDD).
// Il cell-store (righe, ordine, SEEK, delete/pack) è nel motore C (`gmb_rdd_*`, driver
// ARRAY); questa classe è l'adattatore IDatabaseDriver e conserva i valori tipizzati
// tramite il DataType dei campi (formato testo canonico nel C).

namespace Basic.Databases.Rdd;

[DatabaseDriver("ARRAY", Extensions = new[] { ":memory:" }, Description = "In-memory database (ARRAY RDD)")]
public class ArrayDriver : NativeRddDriver
{
    public override string DriverName => "ARRAY";
    protected override string NativeName => "ARRAY";
    protected override bool IsTextDriver => false;
    protected override bool VirtualRowKey => false;

    public ArrayDriver() { _isOpen = true; _alias = "ARRAY"; Open(new DbOpenInfo { FileName = ":memory:", Alias = "ARRAY", Driver = "ARRAY" }); }
    public ArrayDriver(string alias) { _isOpen = true; _alias = alias; Open(new DbOpenInfo { FileName = ":memory:", Alias = alias, Driver = "ARRAY" }); }

    public override object? Info(int infoType, object? param) => infoType switch
    {
        1 => _recNo,
        2 => _recCount,
        3 => _fields.Length,
        4 => _alias,
        5 => ":memory:",
        6 => _isOpen,
        _ => null
    };
}
