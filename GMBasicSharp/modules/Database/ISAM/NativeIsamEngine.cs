// FILE: Basic.ISAM.NativeIsamEngine
using Basic.Databases;
using System.Globalization;

namespace Basic.ISAM;

/// <summary>
/// Motore ISAM del runtime IL/PCode sopra il motore C (`gmb_db_isam_*`, lo stesso di
/// VM/C e C99Native). Sostituisce il motore gestito: record, chiavi, indici, filtri,
/// transazioni, lock, backup e replicazione vivono in C; qui restano SOLO le conversioni
/// UDT ↔ CSV e la mappatura delle chiamate (nessuna logica di storage).
/// </summary>
public sealed class NativeIsamEngine : IDisposable
{
    /// <summary>Valutatore delle espressioni di chiave. Conservato per compatibilità con
    /// l'API del vecchio motore: le chiavi le valuta il motore C (stesso gmb_expr), quindi
    /// qui non viene invocato.</summary>
    public delegate object? KeyExpressionEvaluatorCallback(Expr expression, IReadOnlyDictionary<string, object?> recordValues);

    /// <summary>Valutatore per-record dei filtri (vecchia API). Il filtro viaggia come TESTO
    /// al motore C; questo delegato resta per i chiamanti che lo costruiscono.</summary>
    public delegate bool IsamExpressionEvaluator(Expr expression, IReadOnlyDictionary<string, object?> recordValues);

    private long _h;
    private readonly string _path;
    private readonly Config.IsamSchema _schema;
    private readonly UserDefinedType? _udt;
    private int _txDepth;
    private bool? _foundOverride;

    public KeyExpressionEvaluatorCallback? Evaluator { get; set; }

    public Config.IsamSchema Schema => _schema;
    internal UserDefinedType? UdtDefinition => _udt;
    public string FilePath => _path;
    internal long Handle => _h;
    public int RecordLength => _h > 0 ? NativeIsam.RecSize(_h) : 0;

    /// <summary>Apre (o crea) il file ISAM e collega l'handle al motore C.</summary>
    public NativeIsamEngine(string path, Config.IsamSchema schema, UserDefinedType? udt,
                            string? alias = null, bool createIfMissing = true)
    {
        if (string.IsNullOrEmpty(path)) throw new ArgumentException("path ISAM vuoto", nameof(path));
        _path = path;
        _schema = schema;
        _udt = udt;

        // MEM: non è un file: lo schema non sta su disco, quindi si apre con
        // gmb_db_isam_open_schema (il motore C crea la tabella in memoria se manca).
        var isMem = IsamMemPath.IsMemPath(path);
        if (isMem)
        {
            var defMem = IsamNativeCodec.SchemaDefinition(schema);
            _h = NativeIsam.OpenSchema(path, defMem);
        }
        else
        {
            var exists = File.Exists(path);
            if (!exists && !createIfMissing)
                throw new FileNotFoundException($"File ISAM non trovato: {path}");
            if (!exists)
            {
                var def = IsamNativeCodec.SchemaDefinition(schema);
                if (NativeIsam.Create(path, def) != 0 && NativeIsam.Open(path) <= 0)
                    throw new IOException($"ISAM CREATE fallita: {path}");
            }
            _h = NativeIsam.Open(path);
        }
        if (_h <= 0) throw new IOException($"ISAM OPEN fallita: {path}");
        if (!string.IsNullOrEmpty(alias)) NativeIsam.SetAlias(_h, alias!);
    }

    /// <summary>Apre un file ESISTENTE (RDD USE / auto-detect): lo schema vero è nel file.</summary>
    public static NativeIsamEngine OpenExisting(string path, Config.IsamSchema schema, UserDefinedType? udt, string? alias = null)
        => new(path, schema, udt, alias, createIfMissing: false);

    private void EnsureOpen()
    {
        if (_h <= 0) throw new ObjectDisposedException(nameof(NativeIsamEngine), "ISAM già chiuso");
    }

    private static void Check(int rc, string what)
    {
        if (rc < 0) throw new InvalidOperationException($"ISAM {what} fallita (rc={rc})");
    }

    // ═══ record ═══════════════════════════════════════════════════════════════

    private string BuildCsv(IReadOnlyDictionary<int, object?> values)
    {
        if (_udt is null) throw new InvalidOperationException("ISAM senza definizione UDT: impossibile serializzare il record");
        var sb = new System.Text.StringBuilder();
        for (var i = 0; i < _udt.Fields.Length; i++)
        {
            var tf = _udt.Fields[i];
            if (i > 0) sb.Append(',');
            sb.Append(IsamNativeCodec.ToCsv(values.TryGetValue(tf.SymbolId, out var v) ? v : null, tf.DataType));
        }
        return sb.ToString();
    }

    public void Append(UdtInstance udtInstance, KeyExpressionEvaluatorCallback? evaluator)
    {
        EnsureOpen();
        Check(NativeIsam.Insert(_h, BuildCsv(udtInstance.Fields)), "APPEND");
    }

    public int AppendMany(IReadOnlyList<UdtInstance> records, KeyExpressionEvaluatorCallback? evaluator)
    {
        EnsureOpen();
        if (records.Count == 0) return 0;
        var lines = new List<string>(records.Count);
        foreach (var r in records) lines.Add(BuildCsv(r.Fields));
        // appendmany separa i record con '\n': se un valore contiene un newline (campo
        // testo) si ricade sugli insert singoli, altrimenti si spezzerebbe il record.
        if (lines.Any(l => l.Contains('\n')))
        {
            var n = 0;
            foreach (var l in lines) { Check(NativeIsam.Insert(_h, l), "APPEND"); n++; }
            return n;
        }
        var rc = NativeIsam.AppendMany(_h, string.Join("\n", lines));
        Check(rc, "APPENDMANY");
        return rc > 0 ? rc : records.Count;
    }

    public void Put(UdtInstance newUdtInstance, KeyExpressionEvaluatorCallback? evaluator)
    {
        EnsureOpen();
        Check(NativeIsam.Put(_h, BuildCsv(newUdtInstance.Fields)), "PUT");
    }

    public UdtInstance? GetCurrentRecord()
    {
        EnsureOpen();
        if (_udt is null) return null;
        var fields = new Dictionary<int, object?>(_udt.Fields.Length);
        for (var i = 0; i < _udt.Fields.Length; i++)
        {
            var tf = _udt.Fields[i];
            fields[tf.SymbolId] = IsamNativeCodec.FromText(NativeIsam.ReadField(_h, i), tf.DataType);
        }
        return new UdtInstance(_udt, fields);
    }

    public void DeleteCurrent(KeyExpressionEvaluatorCallback? evaluator)
    {
        EnsureOpen();
        Check(NativeIsam.Delete(_h), "DELETE");
        // Come il motore C (e xBase): il cursore resta sul record, RECALL lo riattiva.
        _foundOverride = null;
    }

    public void RecallCurrent(KeyExpressionEvaluatorCallback? evaluator)
    {
        EnsureOpen();
        Check(NativeIsam.Recall(_h), "RECALL");
        _foundOverride = null;
    }

    public void Pack(KeyExpressionEvaluatorCallback? evaluator)
    {
        EnsureOpen();
        Check(NativeIsam.Pack(_h), "PACK");
        _foundOverride = null;
    }

    public void Reindex(KeyExpressionEvaluatorCallback? evaluator)
    {
        EnsureOpen();
        Check(NativeIsam.Reindex(_h), "REINDEX");
        _foundOverride = null;
    }

    public void Repair(KeyExpressionEvaluatorCallback? evaluator)
    {
        EnsureOpen();
        Check(NativeIsam.Repair(_h), "REPAIR");
        _foundOverride = null;
    }

    public void Zap()
    {
        EnsureOpen();
        Check(NativeIsam.Zap(_h), "ZAP");
        _foundOverride = null;
    }

    /// <summary>CONVERT DBF → ISAM: copia i record dal DBF (letto dal motore C) con lo
    /// schema del file corrente (per posizione, come VM/C e C99). Prima la copia gestita
    /// scriveva la CURRENCY con la scala .NET (2) mentre il motore C la legge a scala 4:
    /// 12.34 tornava 0.1234.</summary>
    public void ImportDbf(string dbfPath)
    {
        EnsureOpen();
        Check(NativeIsam.ImportDbf(_h, dbfPath), "IMPORT DBF");
        _foundOverride = null;
    }

    /// <summary>Esporta l'area in CSV (format 0) o JSON (format 1) — motore C.</summary>
    public void Export(string path, int format)
    {
        EnsureOpen();
        Check(NativeIsam.ExportArea(_h, path, format), "EXPORT");
    }

    /// <summary>Importa (APPEND) CSV (0) o JSON (1) nell'area aperta — motore C.</summary>
    public void Import(string path, int format)
    {
        EnsureOpen();
        Check(NativeIsam.ImportArea(_h, path, format), "IMPORT");
    }

    // ═══ navigazione ══════════════════════════════════════════════════════════

    public void Go(Config.CursorMoveOperation operation)
    {
        EnsureOpen();
        switch (operation)
        {
            case Config.CursorMoveOperation.Bottom: Check(NativeIsam.GoBottom(_h), "GO BOTTOM"); break;
            default: Check(NativeIsam.GoTop(_h), "GO TOP"); break;
        }
        _foundOverride = null;
    }

    public void GoTop() { EnsureOpen(); Check(NativeIsam.GoTop(_h), "GO TOP"); _foundOverride = null; }
    public void GoBottom() { EnsureOpen(); Check(NativeIsam.GoBottom(_h), "GO BOTTOM"); _foundOverride = null; }

    /// <summary>GOTO n fisico (record number), come <c>gmb_db_isam_go</c> di VM/C/C99.
    /// Non è l'ordine dell'indice attivo: dopo SORT TO/COPY TO è l'unico modo per leggere
    /// l'ordine fisico del file di destinazione.</summary>
    public void GoToRecord(long recno)
    {
        EnsureOpen();
        Check(NativeIsam.Go(_h, (int)recno), "GOTO");
        _foundOverride = null;
    }

    public void Skip(int direction = 1)
    {
        EnsureOpen();
        if (direction == 0) return;
        Check(NativeIsam.Skip(_h, direction), "SKIP");
        _foundOverride = null;
    }

    public bool IsEof() => _h > 0 && NativeIsam.Eof(_h) != 0;
    public bool IsBof() => _h > 0 && NativeIsam.Bof(_h) != 0;
    public bool WasFound() => _foundOverride ?? (_h > 0 && NativeIsam.Found(_h) != 0);
    public bool IsDeleted() => _h > 0 && NativeIsam.Deleted(_h) != 0;
    public void SetFoundFlag(bool found) => _foundOverride = found;
    public long GetCurrentRecordNumber() => _h > 0 ? NativeIsam.Recno(_h) : 0;
    public long GetTotalRecordCount() => _h > 0 ? NativeIsam.Count(_h) : 0;
    public void InvalidateCursor() { _foundOverride = null; }
    public void InvalidateCache() { }

    // ═══ seek / indici ════════════════════════════════════════════════════════

    /// <summary>SEEK: il motore C ri-encoda il testo con la STESSA regola dell'insert
    /// (numeri sortable, testi UTF-8 maiuscolo), quindi si passa il valore, non i byte.</summary>
    public void Seek(object? key)
    {
        EnsureOpen();
        Check(NativeIsam.Seek(_h, IsamNativeCodec.KeyText(key)), "SEEK");
        _foundOverride = null;
    }

    public string ActiveIndexName()
    {
        if (_h <= 0) return _schema.PrimaryKey.Name;
        var order = NativeIsam.GetOrder(_h);
        if (order <= 1) return _schema.PrimaryKey.Name;
        var idx = order - 2;
        return idx < _schema.SecondaryKeys.Count ? _schema.SecondaryKeys[idx].Name : _schema.PrimaryKey.Name;
    }

    public void SetActiveOrder(string indexName)
    {
        EnsureOpen();
        Check(NativeIsam.SetOrder(_h, indexName), "SET ORDER");
        _foundOverride = null;
    }

    public bool HasActiveOrder => true;

    public Task CreateIndexAsync(string indexName, string keyExpression, int keyLength, bool isUnsafe,
                                 KeyExpressionEvaluatorCallback? evaluator)
    {
        EnsureOpen();
        Check(NativeIsam.CreateIndex(_h, indexName, keyExpression, keyLength), "CREATE INDEX");
        _foundOverride = null;
        return Task.CompletedTask;
    }

    public Task DropIndexAsync(string indexName)
    {
        EnsureOpen();
        Check(NativeIsam.DropIndex(_h, indexName), "DROP INDEX");
        _foundOverride = null;
        return Task.CompletedTask;
    }

    // ═══ filtri ═══════════════════════════════════════════════════════════════

    /// <summary>Testo del filtro (BASIC): il motore C lo ri-parsa per record, con pushdown
    /// sugli indici. La sintassi `'...'` è accettata dal valutatore C.</summary>
    public void SetFilterText(string? filterExpr)
    {
        EnsureOpen();
        Check(NativeIsam.SetFilter(_h, filterExpr), "SET FILTER");
        _foundOverride = null;
    }

    public void SetFilter(IsamExpressionEvaluator? evaluator, Expr? filterExpression)
    {
        // L'AST è già il testo della condizione (ExprPlain.FilterText è la stessa
        // unparsatura usata dagli emitter C): il motore C ri-parsa quello.
        SetFilterText(filterExpression is null ? null : ExprPlain.FilterText(filterExpression));
    }

    public string ActiveFilter() => "";

    // ═══ transazioni ══════════════════════════════════════════════════════════

    public bool HasActiveTransaction => _txDepth > 0;

    public void BeginTransaction(Basic.Databases.IsolationLevel level = Basic.Databases.IsolationLevel.ReadCommitted)
    {
        EnsureOpen();
        Check(NativeIsam.BeginTransaction(_h), "BEGIN TRANSACTION");
        _txDepth++;
    }

    public void Commit()
    {
        EnsureOpen();
        Check(NativeIsam.Commit(_h), "COMMIT");
        if (_txDepth > 0) _txDepth--;
    }

    public void Rollback()
    {
        EnsureOpen();
        Check(NativeIsam.Rollback(_h), "ROLLBACK");
        _txDepth = 0;
    }

    // ═══ lock ═════════════════════════════════════════════════════════════════

    public bool TryLockCurrentRecord()
    {
        EnsureOpen();
        return NativeIsam.Lock(_h) == 0;
    }

    public void LockCurrentRecord() => TryLockCurrentRecord();
    public void UnlockCurrentRecord() { if (_h > 0) NativeIsam.Unlock(_h); }
    /// <summary>Il motore C tiene UN lock record per handle (bloccare un altro record
    /// rilascia il precedente): "rilascia tutti" = rilascia quello corrente.</summary>
    public void ReleaseAllRecordLocks() => UnlockCurrentRecord();
    public bool TryLockFile() => _h > 0 && NativeIsam.Flock(_h) == 0;
    public void LockFile() => TryLockFile();
    public void UnlockFile() { if (_h > 0) NativeIsam.Funlock(_h); }

    // ═══ validazione / manutenzione / copie ══════════════════════════════════

    public (bool IsValid, string Message) ValidateIntegrity()
    {
        if (_h <= 0) return (false, "ISAM non aperto");
        var json = NativeIsam.IntegrityJson(_h);
        var valid = json.Contains("\"valid\":true", StringComparison.Ordinal);
        var msg = ExtractJsonString(json, "message");
        return (valid, msg);
    }

    private static string ExtractJsonString(string json, string key)
    {
        var k = "\"" + key + "\":\"";
        var at = json.IndexOf(k, StringComparison.Ordinal);
        if (at < 0) return "";
        at += k.Length;
        var sb = new System.Text.StringBuilder();
        for (var i = at; i < json.Length; i++)
        {
            if (json[i] == '\\' && i + 1 < json.Length) { sb.Append(json[++i]); continue; }
            if (json[i] == '"') break;
            sb.Append(json[i]);
        }
        return sb.ToString();
    }

    public void Backup(string backupFilePath)
    {
        EnsureOpen();
        // `ISAM BACKUP ... TO <file>` = snapshot in UN FILE (come SnapshotManager del motore
        // gestito): gmb_db_isam_backup è la copia incrementale in una cartella.
        Check(NativeIsam.Snapshot(_h, backupFilePath), "BACKUP");
    }

    public string GetWalLogSummary() => _h > 0 ? NativeIsam.LogSummary(_h) : "";

    /// <summary>JSON d'ispezione (header + schema) prodotto dal motore C: la stessa forma
    /// usata da VM/C e C99 (`gmb_db_isam_info_str`).</summary>
    public string InfoJson() => _h > 0 ? NativeIsam.InfoJson(_h) : "{}";

    public void CopyTo(string destinationFilePath, Expr? forConditionAst,
                       IsamExpressionEvaluator? evaluator, KeyExpressionEvaluatorCallback? keyEvaluator)
    {
        EnsureOpen();
        var cond = forConditionAst is null ? null : ExprPlain.FilterText(forConditionAst);
        Check(NativeIsam.CopyTo(_h, destinationFilePath, cond), "COPY TO");
    }

    public void SortTo(string destinationFilePath, IReadOnlyList<(string FieldName, bool Descending)> sortFields,
                       Expr? forConditionAst, IsamExpressionEvaluator? evaluator,
                       KeyExpressionEvaluatorCallback? keyEvaluator)
    {
        EnsureOpen();
        if (sortFields.Count == 0) throw new InvalidOperationException("SORT TO: almeno un campo di ordinamento");
        var fields = string.Join(",", sortFields.Select(f => CleanFieldName(f.FieldName)));
        var dirs = string.Join(",", sortFields.Select(f => f.Descending ? "1" : "0"));
        var cond = forConditionAst is null ? null : ExprPlain.FilterText(forConditionAst);
        Check(NativeIsam.SortToMulti(_h, destinationFilePath, fields, dirs, cond), "SORT TO");
    }

    /// <summary>Sort con nomi/flag già testuali (PCode: li mette sullo stack il compilatore).</summary>
    public void SortToText(string destinationFilePath, IReadOnlyList<string> fieldNames,
                           IReadOnlyList<bool> descending, string? forCondition)
    {
        EnsureOpen();
        if (fieldNames.Count == 0) return;
        var fields = string.Join(",", fieldNames.Select(CleanFieldName));
        var dirs = string.Join(",", Enumerable.Range(0, fieldNames.Count)
            .Select(i => i < descending.Count && descending[i] ? "1" : "0"));
        Check(NativeIsam.SortToMulti(_h, destinationFilePath, fields, dirs, forCondition), "SORT TO");
    }

    /// <summary>I nomi arrivano dall'AST con il suffisso `#SymbolId` (Expr.ToString): il motore
    /// C risolve per NOME campo, quindi si tiene solo la parte prima di '#'.</summary>
    private static string CleanFieldName(string n)
    {
        var at = n.IndexOf('#');
        return at > 0 ? n[..at] : n;
    }

    public void JoinWith(NativeIsamEngine secondary, string destinationFilePath, Expr conditionAst,
                         IsamExpressionEvaluator? evaluator, KeyExpressionEvaluatorCallback? keyEvaluator,
                         string? secondaryAlias = null)
    {
        EnsureOpen(); secondary.EnsureOpen();
        // gmb_db_isam_join_with vuole i DUE campi di join; la condizione è `A.campo = B.campo`.
        var (left, right) = ExtractJoinFields(conditionAst);
        Check(NativeIsam.JoinWith(_h, secondary._h, destinationFilePath, left, right), "JOIN");
    }

    private static (string Left, string Right) ExtractJoinFields(Expr condition)
    {
        if (condition is BinaryExpr b && b.Op.Lexeme == "=")
        {
            var l = ExprPlain.RelationKeyName(b.Left) ?? "";
            var r = ExprPlain.RelationKeyName(b.Right) ?? "";
            if (l.Length > 0 && r.Length > 0) return (l, r);
        }
        // Forma non riconosciuta: meglio un errore esplicito che un join muto.
        throw new InvalidOperationException($"JOIN ISAM: condizione non riconosciuta: {condition}");
    }

    // ═══ replicazione / durabilità ════════════════════════════════════════════

    public string? SetReplication(string? logPath)
    {
        EnsureOpen();
        return logPath is null ? null : NativeIsam.SetReplicationStr(_h, logPath);
    }

    public int ApplyReplication(string replLogPath)
    {
        EnsureOpen();
        return NativeIsam.ApplyReplication(_h, replLogPath);
    }

    public int FollowReplication(string? replLogPath = null, string? checkpointPath = null)
    {
        EnsureOpen();
        return NativeIsam.FollowReplication(_h, replLogPath ?? _path + ".repl", checkpointPath);
    }

    /// <summary>Primario: spedisce le righe pendenti del log al ricevitore TCP
    /// (gmb_db_isam_replication_ship).</summary>
    public int ReplicationShipTcp(string host, int port, string? replLogPath = null, string? shipCheckpointPath = null)
    {
        EnsureOpen();
        return NativeIsam.ReplicationShip(_h, host, port);
    }

    /// <summary>Secondario: riceve in TCP e applica (gmb_db_isam_replication_recv).</summary>
    public int ReplicationRecvTcp(int port, string? checkpointPath = null)
    {
        EnsureOpen();
        return NativeIsam.ReplicationRecv(_h, port);
    }

    public void FlushDurability()
    {
        if (_h > 0) NativeIsam.FlushDurability(_h);
    }

    public void Dispose()
    {
        if (_h > 0)
        {
            try { NativeIsam.Close(_h); } catch { }
            _h = 0;
        }
    }
}
