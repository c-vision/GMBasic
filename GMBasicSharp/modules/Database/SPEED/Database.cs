// FILE: Basic.Databases.Speed.Database.cs
// ReSharper disable InconsistentNaming
// ReSharper disable CheckNamespace

using System.Collections.Concurrent;
using System.Collections.Immutable;
using Basic.SPEED;

namespace Basic.Databases.Speed;

/// <summary>
/// Definisce la firma per un callback in grado di valutare un'espressione in formato stringa
/// all'interno di un contesto di riga specifico. Questo disaccoppia il motore
/// di query dall'implementazione specifica dell'Executor.
/// </summary>
/// <param name="expressionString">La stringa dell'espressione da valutare.</param>
/// <param name="rowContext">Il dizionario di dati che rappresenta la riga corrente, con chiavi qualificate da alias.</param>
/// <returns>Il risultato della valutazione.</returns>
public delegate object? ExpressionEvaluator(string expressionString, Dictionary<string, object?> rowContext);

/// <summary>
/// Mantiene lo stato del cursore di navigazione per una singola tabella, inclusa la posizione
/// corrente, lo stato BOF/EOF e l'indice attivo per l'ordinamento.
/// </summary>
internal class TableCursor
{
    /// <summary>
    /// L'ID della tabella a cui questo cursore si riferisce.
    /// </summary>
    public int TableId { get; }

    /// <summary>
    /// La chiave dell'indice attivo su cui è attualmente posizionato il cursore.
    /// Se l'ordine è sulla chiave primaria, questo valore coincide con <see cref="CurrentPrimaryKey"/>.
    /// </summary>
    public byte[]? CurrentIndexKey { get; private set; }

    /// <summary>
    /// La chiave primaria del record a cui punta il cursore. Questo valore identifica
    /// univocamente il record nella tabella principale, indipendentemente dall'ordine attivo.
    /// </summary>
    public byte[]? CurrentPrimaryKey { get; private set; }

    /// <summary>
    /// Il nome dell'indice attualmente utilizzato per la navigazione (l'ordine attivo).
    /// </summary>
    public string ActiveIndexName { get; set; }

    /// <summary>
    /// Il nome della chiave primaria della tabella: è l'ordine di default del cursore.
    /// </summary>
    public string PrimaryKeyName { get; }

    /// <summary>
    /// Flag che indica se il cursore è posizionato prima del primo record logico.
    /// </summary>
    public bool Bof { get; set; }

    /// <summary>
    /// Flag che indica se il cursore è posizionato dopo l'ultimo record logico.
    /// </summary>
    public bool Eof { get; set; }

    /// <summary>
    /// Inizializza una nuova istanza della classe <see cref="TableCursor"/>.
    /// </summary>
    /// <param name="tableId">L'ID della tabella associata a questo cursore.</param>
    /// <param name="primaryKeyName">Il nome della chiave primaria, usata come ordine di default.</param>
    public TableCursor(int tableId, string primaryKeyName)
    {
        TableId = tableId;
        PrimaryKeyName = primaryKeyName;
        ActiveIndexName = primaryKeyName;
        ClearPosition();
    }

    /// <summary>
    /// Imposta la posizione corrente del cursore, aggiornando sia la chiave dell'indice attivo
    /// sia la chiave primaria del record corrispondente. Resetta i flag BOF/EOF.
    /// </summary>
    /// <param name="currentIndexKey">La chiave dall'indice attivo.</param>
    /// <param name="primaryKey">La chiave primaria del record a cui puntare.</param>
    public void SetPosition(byte[] currentIndexKey, byte[] primaryKey)
    {
        CurrentIndexKey = currentIndexKey;
        CurrentPrimaryKey = primaryKey;
        Bof = false;
        Eof = false;
    }

    /// <summary>
    /// Invalida la posizione del cursore, impostando le chiavi a null.
    /// </summary>
    public void ClearPosition()
    {
        CurrentIndexKey = null;
        CurrentPrimaryKey = null;
    }
}

/// <summary>
/// Classe principale che orchestra il motore di database LSM-Tree "Speed".
/// Gestisce le operazioni di scrittura (Set/Delete), lettura (Get), le transazioni, l'esecuzione di query complesse,
/// e i processi in background come il flush delle Memtable e la compattazione.
/// </summary>
public partial class Database : IDisposable
{
    #region Constants and Fields

    /// <summary>
    /// La soglia (numero di file) che, una volta raggiunta nel Livello 0, innesca
    /// un'operazione di compattazione in background. Conservata per compatibilità:
    /// la compattazione la esegue il motore C.
    /// </summary>
    public const int CompactLevel0Threshold = 4;

    /// <summary>
    /// Il percorso completo della directory radice del database Speed.
    /// </summary>
    internal string DatabasePath { get; }

    /// <summary>
    /// Vista in SOLA LETTURA del <c>manifest.json</c> scritto dal motore C: schema dei campi,
    /// indici secondari, file SST. Viene ricaricata dopo ogni modifica di schema (creazione
    /// tabella/indice), perché il manifest è di proprietà del motore C.
    /// </summary>
    internal Manifest Manifest { get; private set; }

    /// <summary>Handle di <c>gmb_db_speed_open</c> (libgmb_db). Memtable, WAL, SST, cursori e
    /// lock vivono SOLO nel motore C: è lo STESSO motore che usano VM/C e C99Native, una sola
    /// istanza per processo (§0bis), quindi comandi e funzioni FFI vedono lo stesso stato.</summary>
    private long _h;

    /// <summary>Valutatori opzionali per chiavi d'indice complesse (per tabella). Il calcolo
    /// della chiave avviene nel C; il registro resta per compatibilità dell'API.</summary>
    private readonly ConcurrentDictionary<int, ExpressionEvaluator> _indexKeyEvaluators = new();

    /// <summary>Specchio gestito del cursore C per tabella (chiave/EOF/BOF riletti dal motore).</summary>
    private readonly ConcurrentDictionary<int, TableCursor> _cursors = new();

    /// <summary>Modalità di durabilità richiesta (il valore effettivo lo tiene il motore C).</summary>
    public SpeedDurabilityMode DurabilityMode { get; set; } = SpeedDurabilityMode.Full;

    /// <summary>True fra <see cref="BeginGroupCommit"/> e <see cref="EndGroupCommit"/>.</summary>
    public bool IsGroupCommitActive { get; private set; }

    #endregion

    /// <summary>
    /// Apre (o crea) un database SPEED tramite il motore C <c>gmb_db_speed_open</c>.
    /// </summary>
    /// <param name="path">Il percorso della directory radice del database.</param>
    /// <param name="crossProcessLock">
    /// Conservato per compatibilità dell'API: il lock esclusivo cross-process (file
    /// <c>.speed.lock</c>, ref-count per percorso) lo gestisce il MOTORE C dentro
    /// <c>Database_Open</c>, quindi più handle nello stesso processo convivono.
    /// </param>
    public Database(string path, bool crossProcessLock = true)
    {
        DatabasePath = path;
        _ = crossProcessLock; /* lock: motore C (SpeedDatabaseLock_Acquire, ref-count per path) */
        Directory.CreateDirectory(DatabasePath);

        _h = NativeSpeed.Open(DatabasePath);
        if (_h < 0)
            throw new InvalidOperationException($"SPEED: apertura del database '{DatabasePath}' fallita.");

        Manifest = Manifest.Load(DatabasePath);
        NativeSpeed.SetDurability(_h, DurabilityMode == SpeedDurabilityMode.Full);
    }

    /// <summary>True se l'handle del motore C è aperto.</summary>
    internal bool IsOpen => _h > 0;

    /// <summary>
    /// Riallinea lo stato "corrente" del motore C a questa operazione: il database
    /// (con due database aperti, es. MioDb + AltroDb, le FFI devono guardare quello su
    /// cui si sta lavorando) e la TABELLA. La tabella corrente è ciò che le funzioni FFI
    /// usano quando l'alias non arriva: `SPEED.EOF(T)` è dichiarata in `speed.inc` con un
    /// parametro STRING, quindi su IL/PCode l'identificatore `T` viene valutato come
    /// variabile (stringa vuota) e `ofx_speed_eof` ricade su `gmb_db_speed_curtable`.
    /// Senza questo aggiornamento, dopo un secondo `SPEED USE` la "tabella corrente"
    /// restava l'altra e `SPEED.EOF(Cl)` leggeva il cursore sbagliato.
    /// </summary>
    private void Touch(int tableId = 0)
    {
        if (_h <= 0) return;
        NativeSpeed.MakeCurrent(_h);
        if (tableId > 0) NativeSpeed.Use(_h, tableId);
    }

    /// <summary>Handle nativo del motore C (per i servizi che devono chiamarlo direttamente).</summary>
    internal long Handle => _h;


    #region Public API (CRUD, cursori, transazioni)

    /// <summary>Chiude l'handle del motore C e rilascia il lock cross-process.</summary>
    public void Dispose()
    {
        if (_h > 0)
        {
            try { NativeSpeed.Close(_h); } catch { }
            _h = 0;
        }
    }

    /// <summary>Forza fsync (durabilità) su tutti i WAL attivi del motore C.</summary>
    public void FlushDurability()
    {
        if (_h > 0) NativeSpeed.FlushDurability(_h);
    }

    /// <summary>Differisce fsync come bulk-load; <see cref="EndGroupCommit"/> chiude il gruppo.</summary>
    public void BeginGroupCommit()
    {
        if (_h > 0) NativeSpeed.BeginGroupCommit(_h);
        IsGroupCommitActive = true;
    }

    /// <summary>Termina la sessione group-commit (fsync unico se la durabilità è Full).</summary>
    public void EndGroupCommit()
    {
        if (_h > 0) NativeSpeed.EndGroupCommit(_h);
        IsGroupCommitActive = false;
    }

    /// <summary>SPEED non espone transazioni utente nel motore C: BEGIN/ROLLBACK non hanno
    /// effetto, COMMIT equivale al flush della durabilità. Restano per compatibilità dell'API
    /// usata da <see cref="RefreshView"/>.</summary>
    public void BeginTransaction() { }
    public void Commit() => FlushDurability();
    public void Rollback() { }

    /// <summary>Scrittura in blocco (group-commit unico) di più coppie chiave→valore.</summary>
    public void SetMany(int tableId, IReadOnlyList<KeyValuePair<byte[], byte[]>> entries)
    {
        if (_h <= 0 || entries.Count == 0) return;
        BeginGroupCommit();
        try
        {
            foreach (var entry in entries) NativeSpeed.Set(_h, tableId, entry.Key, entry.Value);
        }
        finally { EndGroupCommit(); }
    }

    /// <summary>Scrive (o sostituisce) una coppia chiave→valore.</summary>
    public void Set(int tableId, byte[] key, byte[] value)
    {
        if (_h <= 0) throw new InvalidOperationException("SPEED: database non aperto.");
        Touch(tableId);
        NativeSpeed.Set(_h, tableId, key, value);
    }

    /// <summary>Rimuove fisicamente una coppia chiave→valore.</summary>
    public void Delete(int tableId, byte[] key)
    {
        if (_h > 0) NativeSpeed.Delete(_h, tableId, key);
    }

    /// <summary>Legge il valore associato a una chiave (null se assente).</summary>
    public byte[]? Get(int tableId, byte[] key) => _h > 0 ? NativeSpeed.Get(_h, tableId, key) : null;

    /// <summary>
    /// Snapshot (non distruttivo, indipendente dai cursori) di tutte le coppie vive della
    /// tabella. Gli intervalli <paramref name="startKey"/>/<paramref name="endKey"/> sono
    /// applicati qui (inclusivo/esclusivo) perché il motore C espone la scansione completa.
    /// </summary>
    public IEnumerable<KeyValuePair<byte[], byte[]?>> Scan(int tableId, byte[]? startKey = null, byte[]? endKey = null)
    {
        if (_h <= 0) yield break;
        foreach (var (k, v) in NativeSpeed.Scan(_h, tableId))
        {
            if (startKey is not null && k.AsSpan().SequenceCompareTo(startKey) < 0) continue;
            if (endKey is not null && k.AsSpan().SequenceCompareTo(endKey) >= 0) continue;
            yield return new KeyValuePair<byte[], byte[]?>(k, v);
        }
    }

    /// <summary>
    /// Trova-o-crea una tabella con lo schema dato. La creazione (manifest + directory) la
    /// esegue il motore C; lo schema memorizzato è quello del manifest riletto.
    /// </summary>
    public TableMetadata CreateTable(Config.SpeedSchema schema)
    {
        if (_h <= 0) throw new InvalidOperationException("SPEED: database non aperto.");
        var fieldsCsv = string.Join(",", schema.Fields.Select(f => $"{f.Name}:{NativeSpeed.TypeName(f.DataType)}:{f.Length}"));
        var id = NativeSpeed.CreateTable(_h, schema.TypeName, fieldsCsv);
        if (id <= 0)
            throw new InvalidOperationException($"SPEED: creazione della tabella '{schema.TypeName}' fallita.");
        ReloadManifest();
        if (!Manifest.TryGetTable(id, out var meta) || meta is null)
            throw new InvalidOperationException($"SPEED: tabella '{schema.TypeName}' assente dal manifest dopo la creazione.");
        return meta;
    }

    /// <summary>Registra un valutatore per chiavi d'indice complesse (compatibilità API: il
    /// calcolo della chiave avviene nel motore C).</summary>
    public void SetIndexKeyEvaluator(int mainTableId, ExpressionEvaluator evaluator)
    {
        ArgumentNullException.ThrowIfNull(evaluator);
        _indexKeyEvaluators[mainTableId] = evaluator;
    }

    /// <summary>Rilegge il manifest scritto dal motore C (dopo una modifica di schema).</summary>
    private void ReloadManifest() => Manifest = Manifest.Load(DatabasePath);

    #endregion

    #region Schema Modification (Index & View Management)

    /// <summary>Rimuove un indice secondario (definizione + tabella-indice).</summary>
    public void DropIndex(int mainTableId, string indexName)
    {
        if (_h <= 0) return;
        NativeSpeed.DropIndex(_h, mainTableId, indexName);
        ReloadManifest();
    }

    /// <summary>Rimuove una vista materializzata (la sua tabella fisica).</summary>
    public void DropView(string viewName)
    {
        if (_h <= 0) return;
        NativeSpeed.DropView(_h, viewName);
        ReloadManifest();
    }

    /// <summary>
    /// Ripopola una vista: riesegue il PIANO sul motore di query C (`gmb_db_speed_select`,
    /// lo stesso che usano VM/C e C99Native) e riscrive la tabella fisica con lo stesso
    /// schema. <paramref name="planJson"/> è il piano nel formato di `gmb_speed_query.c`.
    /// </summary>
    public void RefreshView(string viewName, string planJson)
    {
        if (!Manifest.TryGetTable(viewName, out var viewMeta) || viewMeta is null)
            throw new InvalidOperationException($"Vista '{viewName}' non trovata.");

        var schema = viewMeta.Schema;
        DropView(viewName);
        var newMeta = CreateTable(schema);

        // Chiave del record di vista = PRIMO campo dello schema (convenzione SPEED, la stessa
        // dei comandi): il manifest scritto dal C dichiara `PrimaryKey` = "Id" per ogni
        // tabella, quindi non si può usare `Schema.PrimaryKey.Name` per trovare il valore.
        var keyField = schema.Fields.Count > 0 ? schema.Fields[0].Name : newMeta.Schema.PrimaryKey.Name;

        BeginGroupCommit();
        try
        {
            foreach (var row in SelectJson(planJson))
            {
                if (!row.TryGetValue(keyField, out var pkValue))
                    throw new InvalidOperationException(
                        $"La query per la vista '{viewName}' non produce un valore per la chiave '{keyField}'.");
                Set(newMeta.Id, SpeedRecordJson.KeyBytes(pkValue), SpeedRecordJson.ToBytes(row, schema));
            }
        }
        finally { EndGroupCommit(); }
    }

    #endregion

    /// <summary>
    /// Esegue un piano di query sul MOTORE C (`gmb_db_speed_select`) e restituisce le righe
    /// come dizionari nome→valore (numeri come double, stringhe senza padding).
    /// </summary>
    /// <param name="planJson">Piano nel formato di `gmb_speed_query.c`
    /// (`{from,join,joinCond,where,groupBy,having,orderBy,star,selE,selA}`).</param>
    public List<Dictionary<string, object?>> SelectJson(string planJson)
    {
        var rows = new List<Dictionary<string, object?>>();
        if (_h <= 0 || string.IsNullOrWhiteSpace(planJson)) return rows;
        Touch();
        var json = NativeSpeed.Select(_h, planJson);
        if (string.IsNullOrWhiteSpace(json)) return rows;
        try
        {
            using var doc = System.Text.Json.JsonDocument.Parse(json);
            if (doc.RootElement.ValueKind != System.Text.Json.JsonValueKind.Array) return rows;
            foreach (var element in doc.RootElement.EnumerateArray())
            {
                var row = new Dictionary<string, object?>(StringComparer.OrdinalIgnoreCase);
                foreach (var prop in element.EnumerateObject())
                    row[prop.Name] = SpeedRecordJson.FromJsonElement(prop.Value);
                rows.Add(row);
            }
        }
        catch (System.Text.Json.JsonException) { /* piano/risposta illeggibile: nessuna riga */ }
        return rows;
    }

    #region Navigazione e Cursori

    /// <summary>Imposta l'indice attivo per la navigazione su una tabella.</summary>
    public bool SetOrder(int tableId, string indexName)
    {
        if (_h <= 0) return false;
        Touch(tableId);
        var cursor = GetCursor(tableId);
        cursor.ActiveIndexName = string.IsNullOrEmpty(indexName) ? cursor.PrimaryKeyName : indexName;
        return NativeSpeed.SetOrder(_h, tableId, indexName) == 0;
    }

    /// <summary>Posiziona il cursore sul primo record, secondo l'ordine attivo.</summary>
    public bool GoTop(int tableId)
    {
        if (_h <= 0) return false;
        Touch(tableId);
        return NativeSpeed.GoTop(_h, tableId) == 0;
    }

    /// <summary>Posiziona il cursore sull'ultimo record, secondo l'ordine attivo.</summary>
    public bool GoBottom(int tableId)
    {
        if (_h <= 0) return false;
        Touch(tableId);
        return NativeSpeed.GoBottom(_h, tableId) == 0;
    }

    /// <summary>Muove il cursore di <paramref name="recordCount"/> posizioni (negativo = indietro).</summary>
    public bool Skip(int tableId, int recordCount = 1)
    {
        if (_h <= 0 || recordCount == 0) return false;
        Touch(tableId);
        return NativeSpeed.Skip(_h, tableId, recordCount) == 0;
    }

    /// <summary>Imposta (o rimuove, con espressione vuota) il filtro di navigazione: il
    /// predicato è valutato dal MOTORE C durante GO/SKIP, quindi è lo stesso su tutte le
    /// gambe (prima IL/PCode filtravano nel driver gestito e VM/C/C99 nel C).</summary>
    public void SetFilter(string? filterExpression, int tableId = 0)
    {
        if (_h <= 0) return;
        Touch(tableId);
        NativeSpeed.SetFilter(_h, filterExpression);
    }

    /// <summary>True se il cursore della tabella è oltre l'ultimo record (stato del MOTORE C).</summary>
    public bool Eof(int tableId)
    {
        if (_h <= 0) return true;
        Touch(tableId);
        return NativeSpeed.Eof(_h, tableId) != 0;
    }

    /// <summary>True se il cursore della tabella è prima del primo record (stato del MOTORE C).</summary>
    public bool Bof(int tableId)
    {
        if (_h <= 0) return true;
        Touch(tableId);
        return NativeSpeed.Bof(_h, tableId) != 0;
    }

    /// <summary>Record alla posizione corrente del cursore (null se nessuna posizione valida).</summary>
    public byte[]? GetCurrent(int tableId)
    {
        if (_h <= 0) return null;
        Touch(tableId);
        return NativeSpeed.GetCurrent(_h, tableId);
    }

    /// <summary>Cerca un record per chiave (primaria o dell'indice attivo) e vi posiziona il cursore.</summary>
    public bool Seek(int tableId, byte[] keyToSeek, string? indexName)
    {
        if (_h <= 0 || keyToSeek.Length == 0) return false;
        Touch(tableId);
        var cursor = GetCursor(tableId);
        var target = string.IsNullOrEmpty(indexName) ? cursor.ActiveIndexName : indexName;
        return NativeSpeed.Seek(_h, tableId, keyToSeek, target) == 0;
    }

    #endregion


    #region Metodi Helper

    /// <summary>
    /// Restituisce il cursore (specchio gestito) di una tabella, rileggendo dal motore C
    /// posizione corrente, EOF e BOF: il cursore vero vive nel C.
    /// </summary>
    internal TableCursor GetCursor(int tableId)
    {
        var cursor = _cursors.GetOrAdd(tableId, id =>
        {
            var pkName = Manifest.TryGetTable(id, out var meta) && meta is not null
                ? meta.Schema.PrimaryKey.Name
                : "ID";
            return new TableCursor(id, pkName);
        });
        RefreshCursor(cursor);
        return cursor;
    }

    /// <summary>Rilegge dal motore C lo stato del cursore (chiavi, EOF, BOF).</summary>
    private void RefreshCursor(TableCursor cursor)
    {
        if (_h <= 0) return;
        var primaryKey = NativeSpeed.GetCurrentKey(_h, cursor.TableId);
        if (primaryKey is null || primaryKey.Length == 0) cursor.ClearPosition();
        else cursor.SetPosition(NativeSpeed.GetCurrentIndexKey(_h, cursor.TableId) ?? primaryKey, primaryKey);
        cursor.Bof = NativeSpeed.Bof(_h, cursor.TableId) != 0;
        cursor.Eof = NativeSpeed.Eof(_h, cursor.TableId) != 0;
    }

    #endregion
}
