// FILE: Basic.Databases.Speed.Manifest.cs
// ReSharper disable InconsistentNaming
// ReSharper disable CheckNamespace

using System.Text.Json;

namespace Basic.Databases.Speed;

/// <summary>
/// Rappresenta i metadati di una singola tabella (o vista, o indice) all'interno del database.
/// Questa classe è immutabile e contiene tutte le informazioni necessarie per interpretare i dati della tabella.
/// </summary>
public sealed record TableMetadata
{
    /// <summary>L'identificatore numerico univoco della tabella.</summary>
    public int Id { get; init; }

    /// <summary>Il nome univoco della tabella (case-insensitive).</summary>
    public string Name { get; init; } = "";

    /// <summary>Lo schema logico della tabella, che definisce i campi e gli indici.</summary>
    public Config.SpeedSchema Schema { get; init; } = null!;

    /// <summary>Mappa livello di compattazione → file SSTable che risiedono a quel livello.</summary>
    public Dictionary<int, List<string>> SstFilesByLevel { get; init; } = [];

    /// <summary>Approximate live row count (excludes tombstones). Persisted on manifest flush.</summary>
    public long RowCount { get; set; }

    /// <summary>When false, <see cref="RowCount"/> is unknown (pre-counter manifest).</summary>
    public bool RowCountTrusted { get; set; }

    /// <summary>Recupera la lista dei nomi dei file per un livello di compattazione specifico.</summary>
    public IEnumerable<string> GetFilesForLevel(int level)
    {
        return SstFilesByLevel.TryGetValue(level, out var files) ? files : Enumerable.Empty<string>();
    }
}

/// <summary>
/// Rappresenta la struttura dati completa del file manifest.json, serializzabile da/verso JSON.
/// </summary>
internal sealed record ManifestData
{
    public ulong NextFileNumber { get; set; } = 1;

    public int NextTableId { get; set; } = 1;

    /// <summary>Il dizionario principale che mappa i nomi delle tabelle ai loro metadati.</summary>
    public Dictionary<string, TableMetadata> Tables { get; init; } = new(StringComparer.OrdinalIgnoreCase);

    /// <summary>Nomi di SSTable rimossi logicamente, in attesa di cancellazione fisica.</summary>
    public List<string> FilesToDelete { get; set; } = [];
}

/// <summary>
/// Vista READ-ONLY del manifest scritto dal motore C di SPEED: il file (schema, tabelle, SST,
/// contatori) lo possiede il C (`native/gmb_db_c/src/speed/`), qui si legge solo per restituire
/// <see cref="TableMetadata"/> ai chiamanti managed (Database/Driver/PCode). Le vecchie API di
/// scrittura managed (Save/CreateTable/compaction/garbage collection) erano senza riferimenti
/// e sono state rimosse il 2026-12-10: la scrittura è del motore C.
/// </summary>
internal sealed class Manifest
{
    private readonly string _manifestPath;
    private ManifestData _data;
    private readonly object _lock = new();

    private Manifest(string databasePath)
    {
        _manifestPath = Path.Combine(databasePath, Config.ManifestFileName);
        _data = new ManifestData();
    }

    /// <summary>Carica il manifest dal disco (scritto dal motore C).</summary>
    public static Manifest Load(string databasePath)
    {
        var manifest = new Manifest(databasePath);
        if (File.Exists(manifest._manifestPath))
        {
            var json = File.ReadAllText(manifest._manifestPath);
            manifest._data = JsonSerializer.Deserialize<ManifestData>(json) ?? new ManifestData();
        }
        return manifest;
    }

    /// <summary>Tenta di recuperare i metadati di una tabella dato il suo ID.</summary>
    public bool TryGetTable(int tableId, out TableMetadata? metadata)
    {
        lock (_lock)
        {
            metadata = _data.Tables.Values.FirstOrDefault(t => t.Id == tableId);
            return metadata != null;
        }
    }

    /// <summary>Tenta di recuperare i metadati di una tabella dato il suo nome.</summary>
    public bool TryGetTable(string name, out TableMetadata? metadata)
    {
        lock (_lock)
        {
            return _data.Tables.TryGetValue(name, out metadata);
        }
    }

    /// <summary>Returns a snapshot of all table metadata entries.</summary>
    public IReadOnlyList<TableMetadata> GetAllTables()
    {
        lock (_lock)
        {
            return _data.Tables.Values.ToList();
        }
    }
}
