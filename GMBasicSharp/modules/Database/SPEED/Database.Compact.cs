// FILE: Basic.Databases.Speed.Database.Compact.cs
// ReSharper disable once CheckNamespace

/* Compattazione. Nel motore C (libgmb_db) flush delle memtable e compattazione
 * delle run sono automatici e pilotati dal motore stesso; qui restano solo i
 * punti d'ingresso usati dal driver (`PACK`/`COMPACT` → `ForceCompactTable`) e
 * dal servizio, che delegano al C. */
namespace Basic.Databases.Speed;

public partial class Database
{
    /// <summary>
    /// Compatta il database (riunisce le run e recupera spazio). Il motore C compatta
    /// globalmente: il nome tabella resta per compatibilità della firma.
    /// </summary>
    public int ForceCompactTable(string tableName)
    {
        _ = tableName;
        if (_h <= 0) return 0;
        return NativeSpeed.Compact(_h);
    }
}
