// FILE: Basic.DBF.NativeDbfEngine
using System.Globalization;

namespace Basic.DBF;

/// <summary>
/// Motore DBF del runtime IL/PCode sopra il motore C (`gmb_db_dbf_*`, lo stesso di VM/C e
/// C99Native). Sostituisce il motore gestito: record, indici (NTX/CDX/NDX), memo, filtri,
/// transazioni, lock, replica e operazioni su file vivono in C; qui restano SOLO le
/// conversioni valore↔testo e la mappatura delle chiamate (nessuna logica di storage).
///
/// CONDIZIONI: viaggiano come TESTO di espressione (la stessa forma di ISAM), non come
/// delegati: il motore C le valuta con `gmb_eval_filter_env`, quindi IL/PCode/VM/C/C99
/// condividono una sola semantica (COPY/APPEND/SORT/TOTAL/JOIN).
/// INDICI: per NOME (il C calcola le chiavi da solo); non esistono più handle di indice né
/// chiavi normalizzate a mano in C#.
/// </summary>
public sealed class NativeDbfEngine : IDisposable
{
    private long _h;
    private readonly string _path;
    private string? _alias;
    private bool _foundOverride;
    private int _txDepth;

    public string FilePath => _path;
    internal long Handle => _h;

    /// <summary>Compatibilità con i chiamanti storici: i filtri viaggiano come TESTO al
    /// motore C, quindi il delegato non viene invocato. Resta solo la proprietà.</summary>
    public Func<string, IReadOnlyDictionary<string, object?>, object?>? Evaluator { get; set; }

    public NativeDbfEngine(string path, string? alias = null)
    {
        if (string.IsNullOrEmpty(path)) throw new ArgumentException("path DBF vuoto", nameof(path));
        _path = path;
        _h = NativeDbf.Open(path);
        if (_h <= 0) throw new IOException($"DBF USE/OPEN fallita: {path}");
        if (!string.IsNullOrEmpty(alias)) { _alias = alias; NativeDbf.SetAlias(_h, alias!); }
    }

    /// <summary>Crea un file DBF vuoto (defs "Nome:TIPO:len[:dec]", es. "ID:N:10,NAME:C:20")
    /// e lo chiude subito. Stessa funzione del CREATE del motore C: un solo writer di header.</summary>
    public static void CreateFile(string path, string fieldDefs)
    {
        var h = NativeDbf.Create(path, fieldDefs);
        if (h <= 0) throw new IOException($"DBF CREATE fallita: {path}");
        NativeDbf.Close(h);
    }

    private void EnsureOpen()
    {
        if (_h <= 0) throw new ObjectDisposedException(nameof(NativeDbfEngine), "DBF già chiuso");
    }

    public void Dispose()
    {
        if (_h > 0) { try { NativeDbf.Close(_h); } catch { } _h = 0; }
    }

    // ── Schema ────────────────────────────────────────────────────────────────

    /// <summary>Nomi dei campi nello ORDINE del file (CSV dello schema).</summary>
    public string[] FieldNames()
    {
        EnsureOpen();
        var csv = NativeDbf.FieldsCsv(_h);
        if (csv.Length == 0) return Array.Empty<string>();
        var names = csv.Split(',');
        for (var i = 0; i < names.Length; i++) names[i] = names[i].Trim();
        return names;
    }

    public int FieldCount() { EnsureOpen(); return NativeDbf.FieldCount(_h); }

    /// <summary>Schema letto dal FILE (nome, tipo, lunghezza, decimali). Serve al driver per
    /// JOIN (file destinazione con la stessa struttura) e per il sidecar dello schema: i dati
    /// li possiede il motore C, qui non si ri-parsa l'header.</summary>
    public IReadOnlyList<(string Name, char Type, int Length, int Decimals)> GetFields()
    {
        EnsureOpen();
        var n = NativeDbf.FieldCount(_h);
        var list = new List<(string, char, int, int)>(n);
        for (var i = 0; i < n; i++)
            list.Add((NativeDbf.FieldName(_h, i), NativeDbf.FieldType(_h, i),
                      NativeDbf.FieldLength(_h, i), NativeDbf.FieldDecimals(_h, i)));
        return list;
    }
    public int RecordSize() { EnsureOpen(); return NativeDbf.RecordSize(_h); }

    // ── Navigazione e stato ──────────────────────────────────────────────────

    public bool Eof => _h > 0 && NativeDbf.Eof(_h);
    public bool Bof => _h > 0 && NativeDbf.Bof(_h);
    public bool Found { get => _foundOverride || (_h > 0 && NativeDbf.Found(_h)); set => _foundOverride = value; }
    public int RecNo => _h > 0 ? NativeDbf.RecNo(_h) : 0;
    public int LastRec => _h > 0 ? NativeDbf.LastRec(_h) : 0;

    public bool IsCurrentRecordDeleted() => _h > 0 && NativeDbf.Deleted(_h);

    public void GoTop() { EnsureOpen(); NativeDbf.GoTop(_h); _foundOverride = false; }
    public void GoBottom() { EnsureOpen(); NativeDbf.GoBottom(_h); _foundOverride = false; }
    public void Go(int recno) { EnsureOpen(); NativeDbf.Go(_h, recno); _foundOverride = false; }
    /// <summary>RECSIZE: lunghezza record del file (campi sommati dal motore C).</summary>
    public int RecSize() { EnsureOpen(); return NativeDbf.RecSize(_h); }
    public void Skip(int n = 1) { EnsureOpen(); NativeDbf.Skip(_h, n); _foundOverride = false; }
    public void SetDeleted(bool on) { EnsureOpen(); NativeDbf.SetDeleted(_h, on ? 1 : 0); }
    public void SetNear(bool on) { EnsureOpen(); Check(NativeDbf.SetNear(_h, on ? 1 : 0), "SET NEAR"); }

    public void SetExact(bool on) { EnsureOpen(); NativeDbf.SetExact(_h, on ? 1 : 0); }

    // ── Lettura del record corrente ──────────────────────────────────────────

    /// <summary>Record corrente come nome→valore tipizzato. La conversione dal TESTO del campo
    /// segue il canone delle altre gambe: C stringa (trim del padding), N/F/Y numero con la
    /// scala, D data (DateTime), L bool, I intero.</summary>
    public Dictionary<string, object?>? GetCurrentRecordValues()
    {
        EnsureOpen();
        if (Eof || Bof) return null;
        var names = FieldNames();
        var dict = new Dictionary<string, object?>(names.Length, StringComparer.OrdinalIgnoreCase);
        for (var i = 0; i < names.Length; i++) dict[names[i]] = ReadField(i);
        return dict;
    }

    private object? ReadField(int idx)
    {
        /* Visual FoxPro: il campo NULL e' NIL nel linguaggio (PRINT vuoto, TYPENAME "NIL"),
         * non una stringa vuota o uno zero. */
        if (NativeDbf.FieldIsNull(_h, idx)) return null;
        var raw = NativeDbf.Field(_h, idx);
        var type = NativeDbf.FieldType(_h, idx);
        switch (char.ToUpperInvariant(type))
        {
            case 'D':
                return raw.Length >= 8
                       && DateTime.TryParseExact(raw[..8], "yyyyMMdd", CultureInfo.InvariantCulture,
                                                 DateTimeStyles.None, out var dt)
                    ? dt : null;
            case 'L':
                return raw.Length > 0 && raw[0] is 'T' or 't' or 'Y' or 'y' or '1';
            case 'I':
            case '+':
                return long.TryParse(raw.Trim(), NumberStyles.Integer, CultureInfo.InvariantCulture, out var n) ? n : 0L;
            case 'N':
            case 'F':
            case 'Y':
            case 'B':
                return decimal.TryParse(raw.Trim(), NumberStyles.Float, CultureInfo.InvariantCulture, out var dec)
                    ? dec : 0m;
            default:
                return raw.TrimEnd();
        }
    }

    // ── Scrittura ────────────────────────────────────────────────────────────

    /// <summary>Append di un record (valori nome→oggetto, nell'ORDINE del file). Passa i
    /// VALORI (non un CSV): un MEMO con virgole/apici o una stringa lunga non viene spezzato
    /// ne' troncato.</summary>
    public void AppendRecord(IReadOnlyDictionary<string, object?> values)
    {
        EnsureOpen();
        var (vals, nulls) = BuildValues(values);
        Check(NativeDbf.AppendValues(_h, vals, nulls), "APPEND");
        _foundOverride = false;
    }

    /// <summary>APPEND MANY: un solo giro nel motore C (group commit + insert indici).
    /// Ritorna i record scritti.</summary>
    public int AppendManyRecords(IReadOnlyList<Dictionary<string, object?>> records)
    {
        EnsureOpen();
        if (records.Count == 0) return 0;
        var names = FieldNames();
        var rows = new string[records.Count][];
        var nulls = new int[records.Count * names.Length];
        for (var i = 0; i < records.Count; i++)
        {
            var (vals, rowNulls) = BuildValues(records[i], names);
            rows[i] = vals;
            Array.Copy(rowNulls, 0, nulls, i * names.Length, names.Length);
        }
        var n = NativeDbf.AppendManyValues(_h, rows, names.Length, nulls);
        _foundOverride = false;
        return n;
    }

    /// <summary>Sostituisce i campi indicati del record corrente (per NOME, uno per volta:
    /// il motore C non ha un replace multiplo).</summary>
    public void PutCurrentRecord(IReadOnlyDictionary<string, object?> values)
    {
        EnsureOpen();
        foreach (var kv in values)
        {
            /* NIL -> NULL VFP (bit nel bitmap); su tabelle SENZA bitmap (non VFP) si
             * mantiene il comportamento storico: campo vuoto. Un valore esplicito azzera
             * il bit (motore C). */
            if (kv.Value is null or DBNull)
            {
                if (NativeDbf.SetNullByName(_h, kv.Key, true) != 0)
                    Check(NativeDbf.ReplaceFieldName(_h, kv.Key, ""), "REPLACE");
            }
            else
                Check(NativeDbf.ReplaceFieldName(_h, kv.Key, ToText(kv.Value)), "REPLACE");
        }
    }

    public void AppendBlank() { EnsureOpen(); Check(NativeDbf.AppendBlank(_h), "APPEND BLANK"); _foundOverride = false; }
    public void DeleteCurrent() { EnsureOpen(); Check(NativeDbf.Delete(_h), "DELETE"); }
    public void RecallCurrent() { EnsureOpen(); Check(NativeDbf.Recall(_h), "RECALL"); }
    public void Pack() { EnsureOpen(); Check(NativeDbf.Pack(_h), "PACK"); }
    public void Zap() { EnsureOpen(); Check(NativeDbf.Zap(_h), "ZAP"); }

    // ── Indici / ordine / filtro ─────────────────────────────────────────────

    public void IndexOn(string expression, string indexPath, bool unique, string? condition = null)
    {
        EnsureOpen();
        if (!string.IsNullOrEmpty(condition))
            Check(NativeDbf.IndexOnCond(_h, expression, indexPath, unique ? 1 : 0, null, condition), "INDEX ON FOR");
        else
            Check(NativeDbf.IndexOn(_h, expression, indexPath, unique ? 1 : 0), "INDEX ON");
    }

    /// <summary>LOOKUP: testo del campo `retField` nel primo record dove `searchField` è
    /// uguale a `searchVal` (scan del motore C: date/numerici come li stampa il C, MEMO
    /// completo). Stessa semantica di VM/C e C99.</summary>
    public string Lookup(string retField, string searchVal, string searchField)
    {
        EnsureOpen();
        return NativeDbf.Lookup(_h, retField, searchVal, searchField);
    }

    /// <summary>`INDEX ON <key> TAG <nome> OF <file.mdx|cdx>`: crea/sostituisce il TAG nel
    /// file compound (senza il nome del tag il motore rifiuta il file).</summary>
    public void IndexOnTag(string expression, string indexPath, bool unique, string tag,
                           string? condition = null)
    {
        EnsureOpen();
        if (string.IsNullOrEmpty(tag)) { IndexOn(expression, indexPath, unique, condition); return; }
        if (!string.IsNullOrEmpty(condition))
            Check(NativeDbf.IndexOnCond(_h, expression, indexPath, unique ? 1 : 0, tag, condition), "INDEX ON TAG FOR");
        else
            Check(NativeDbf.IndexOnTag(_h, expression, indexPath, unique ? 1 : 0, tag), "INDEX ON TAG");
    }

    /// <summary>SET ORDER TO &lt;nome file/tag&gt; (null/"" = ordine fisico).</summary>
    public void SetActiveOrder(string? indexName)
    {
        EnsureOpen();
        if (string.IsNullOrEmpty(indexName)) { Check(NativeDbf.SetOrder(_h, 0), "SET ORDER"); return; }
        // rc > 0 = indice non trovato: il contratto del driver è FileNotFoundException
        // (comportamento storico del motore gestito, su cui il P-Code/IL distinguono
        // "ordine inesistente" da un guasto del motore).
        var rc = NativeDbf.SetOrderByName(_h, indexName!);
        if (rc > 0) throw new FileNotFoundException($"Indice non trovato: {indexName}");
        if (rc < 0) throw new InvalidOperationException($"DBF SET ORDER fallita (rc={rc})");
    }

    /// <summary>SET ORDER TO &lt;numero&gt; (0 = fisico, 1 = primario, 2+i = secondaria i).</summary>
    public void SetActiveOrderNumber(int order)
    {
        EnsureOpen();
        Check(NativeDbf.SetOrder(_h, order), "SET ORDER");
    }

    /// <summary>`SET INDEX TO <file>`: apre un indice esistente e lo rende controllante.</summary>
    public void OpenIndexFile(string indexPath) { EnsureOpen(); Check(NativeDbf.OpenIndex(_h, indexPath), "SET INDEX TO"); }

    /// <summary>CLOSE INDEX: chiude l'indice (file o tag) e lo toglie dall'area.</summary>
    public void CloseIndexFile(string name) { EnsureOpen(); NativeDbf.CloseIndex(_h, name); }

    /// <summary>Ordine attivo (0 = nessuno, 1 = primario, 2+i = secondaria i) — INDEXORD().</summary>
    public int ActiveIndexOrder => _h > 0 ? NativeDbf.GetOrder(_h) : 0;

    /// <summary>Espressione chiave dell'ordine attivo ("" se nessuno) — INDEXKEY()/CurrentKey.</summary>
    public string ActiveIndexKeyExpression => _h > 0 ? NativeDbf.IndexKeyExpression(_h) : "";

    /// <summary>Encoding del file: il motore C scrive UTF-8 (stesso canone di VM/C e C99).</summary>
    public System.Text.Encoding GetEncoding() => System.Text.Encoding.UTF8;
    public void Reindex() { EnsureOpen(); Check(NativeDbf.Reindex(_h), "REINDEX"); }

    public void Seek(object? key)
    {
        EnsureOpen();
        _foundOverride = false;
        // rc > 0 = NON TROVATO (o nessun ordine controllante): è uno stato, non un errore —
        // FOUND() lo riflette (semantica Clipper). Solo rc < 0 è un guasto del motore.
        var rc = NativeDbf.Seek(_h, ToText(key));
        if (rc < 0) throw new InvalidOperationException($"DBF SEEK fallita (rc={rc})");
    }

    /// <summary>Filtro come TESTO di espressione (null/"" = nessun filtro).</summary>
    public void SetFilterText(string? filterExpr) { EnsureOpen(); Check(NativeDbf.SetFilter(_h, filterExpr), "SET FILTER"); }
    public string? FilterText => _h > 0 ? NativeDbf.FilterText(_h) : null;

    // ── Operazioni su file ───────────────────────────────────────────────────
    //
    // COPY/SORT/TOTAL/APPEND FROM accettano la condizione come TESTO: il motore C la valuta
    // per record. COPY/SORT usano il FILTRO (stesso meccanismo di VM/C e C99, che lo
    // impostano attorno alla chiamata) — qui lo si fa in un posto solo, ripristinando il
    // filtro precedente anche in caso di eccezione.

    /* LOCATE/CONTINUE ritornano NOTFOUND quando non c'e' match: non e' un errore (lo stato
     * FOUND()/EOF() e' l'esito) → nessuna eccezione. */
    /* LIST con FOR (kind=1, salta) / WHILE (kind=2, si ferma): la distinzione la fa il
     * motore C con due testi separati (prima WHILE era un filtro). */
    public void ListCond(string fieldsCsv, string destination, bool toPrint, int kind, string? condition)
    {
        EnsureOpen();
        var forText = kind == 1 ? condition : null;
        var whileText = kind == 2 ? condition : null;
        Check(NativeDbf.ListCond(_h, fieldsCsv ?? "", destination ?? "", toPrint ? 1 : 0, forText, whileText), "LIST");
    }

    public void SetUnique(bool on) { EnsureOpen(); NativeDbf.SetUnique(_h, on ? 1 : 0); }
    public void SetIndex(string path, bool closeFirst) { EnsureOpen(); NativeDbf.SetIndex(_h, path, closeFirst ? 1 : 0); }
    public void Locate(string condition, int scopeKind = 0, int scopeCount = 0,
                       string? whileCondition = null)
    { EnsureOpen(); NativeDbf.LocateScoped(_h, condition, scopeKind, scopeCount, whileCondition); }
    public void ContinueLocate() { EnsureOpen(); NativeDbf.Continue(_h); }

    /* FOR salta / WHILE termina: entrambi i testi arrivano al motore C, che li valuta
     * per record (niente più filtro temporaneo, che non può esprimere WHILE). */
    public void CopyTo(string destPath, string? condition, string? fields = null,
                       int format = 0, int delimiter = 0, bool quoted = false,
                       string? whileCondition = null, int rangeKind = 0, int rangeCount = 0)
    {
        EnsureOpen();
        Check(NativeDbf.CopyToRanged(_h, destPath, fields, format, delimiter, quoted,
                                     condition, whileCondition, rangeKind, rangeCount),
              "COPY TO");
    }

    public void CopyStructure(string destPath) { EnsureOpen(); Check(NativeDbf.CopyStructure(_h, destPath), "COPY STRUCTURE"); }
    public void CopyStructureExtended(string destPath) { EnsureOpen(); Check(NativeDbf.CopyStructureExtended(_h, destPath), "COPY STRUCTURE EXTENDED"); }

    /// <summary>CREATE &lt;file&gt; FROM &lt;struttura estesa&gt;: crea e chiude (l'apertura la fa
    /// il chiamante, come CreateFile per CREATE FROM TYPE).</summary>
    public static void CreateFromFile(string path, string structurePath)
    {
        var h = NativeDbf.CreateFrom(path, structurePath);
        if (h <= 0) throw new IOException($"DBF CREATE FROM fallita: {path}");
        NativeDbf.Close(h);
    }

    public void SortToMulti(string destPath, string fieldsCsv, string descCsv, string? condition = null,
                            string? whileCondition = null, int rangeKind = 0, int rangeCount = 0)
    {
        EnsureOpen();
        Check(NativeDbf.SortToMultiRanged(_h, destPath, fieldsCsv, descCsv, condition, whileCondition,
                                          rangeKind, rangeCount), "SORT TO");
    }

    public void TotalOn(string destPath, string keyField, string sumFieldsCsv, string? condition,
                        string? whileCondition = null, int rangeKind = 0, int rangeCount = 0)
    {
        EnsureOpen();
        Check(NativeDbf.TotalOnRanged(_h, destPath, keyField, sumFieldsCsv, condition, whileCondition,
                                      rangeKind, rangeCount), "TOTAL ON");
    }

    /// <summary>SUM/AVERAGE/COUNT scalari (Clipper) sullo scope indicato. kind 0=SUM,
    /// 1=AVERAGE, 2=COUNT. Ritorna il valore accumulato (0 su errore).</summary>
    public double AggregateExpr(string expression, int kind, string? condition,
                                string? whileCondition = null, int rangeKind = 0, int rangeCount = 0)
    {
        EnsureOpen();
        var rc = NativeDbf.AggregateExpr(_h, expression, kind, condition, whileCondition,
                                         rangeKind, rangeCount, out var value, out _);
        return rc == 0 ? value : 0;
    }

    public void AppendFrom(string sourcePath, string? condition, string? fields = null,
                           int format = 0, int delimiter = 0, bool quoted = false,
                           string? whileCondition = null, int rangeKind = 0, int rangeCount = 0)
    {
        EnsureOpen();
        if (format == 1) { Check(NativeDbf.AppendFromSdf(_h, sourcePath), "APPEND FROM SDF"); return; }
        if (format == 2) { Check(NativeDbf.AppendFromDelimited(_h, sourcePath, delimiter, quoted), "APPEND FROM DELIMITED"); return; }
        Check(NativeDbf.AppendFromRanged(_h, sourcePath, condition, fields, whileCondition,
                                         rangeKind, rangeCount), "APPEND FROM");
    }

    public void Export(string path, int fmt) { EnsureOpen(); Check(NativeDbf.Export(_h, path, fmt), "EXPORT"); }
    public void Import(string path, int fmt) { EnsureOpen(); Check(NativeDbf.Import(_h, path, fmt), "IMPORT"); }

    /// <summary>JOIN WITH: la condizione qualificata (Alias.Campo) è testo, come su VM/C e C99.</summary>
    public static void Join(NativeDbfEngine src, NativeDbfEngine other, string destPath, string? condition,
                            string? fields = null)
    {
        ArgumentNullException.ThrowIfNull(src);
        ArgumentNullException.ThrowIfNull(other);
        src.EnsureOpen();
        other.EnsureOpen();
        Check(NativeDbf.JoinWith(src._h, other._h, destPath, condition, fields), "JOIN WITH");
    }

    private void WithTemporaryFilter(string? condition, Action action)
    {
        EnsureOpen();
        if (string.IsNullOrWhiteSpace(condition)) { action(); return; }
        var previous = NativeDbf.FilterText(_h);
        try
        {
            Check(NativeDbf.SetFilter(_h, condition), "SET FILTER (temporaneo)");
            action();
        }
        finally
        {
            try { NativeDbf.SetFilter(_h, previous ?? ""); } catch { }
        }
    }

    /// <summary>Integrità: true = valido. Il messaggio del motore è in <see cref="ValidateMessage"/>.</summary>
    public bool ValidateIntegrity() { EnsureOpen(); return NativeDbf.ValidateMessage(_h).Length == 0; }
    public string ValidateMessage => _h > 0 ? NativeDbf.ValidateMessage(_h) : "";

    // ── Transazioni / lock / durabilità / replica ────────────────────────────

    public bool HasActiveTransaction => _txDepth > 0;

    public void BeginTransaction() { EnsureOpen(); Check(NativeDbf.BeginTransaction(_h), "BEGIN TRANSACTION"); _txDepth++; }
    public void Commit() { EnsureOpen(); Check(NativeDbf.Commit(_h), "COMMIT"); if (_txDepth > 0) _txDepth--; }
    public void Rollback() { EnsureOpen(); Check(NativeDbf.Rollback(_h), "ROLLBACK"); if (_txDepth > 0) _txDepth--; }

    /// <summary>Durabilità (DBF SET DURABILITY): il C riceve la modalità per NOME.</summary>
    public DbfDurabilityMode DurabilityMode
    {
        get => _durability;
        set { _durability = value; EnsureOpen(); Check(NativeDbf.SetDurability(_h, value == DbfDurabilityMode.Full ? "FULL" : "BUFFERED"), "SET DURABILITY"); }
    }
    private DbfDurabilityMode _durability = DbfDurabilityMode.Full;

    public void SetDurability(string mode)
    {
        EnsureOpen();
        _durability = string.Equals(mode, "Full", StringComparison.OrdinalIgnoreCase)
            ? DbfDurabilityMode.Full : DbfDurabilityMode.Buffered;
        Check(NativeDbf.SetDurability(_h, _durability == DbfDurabilityMode.Full ? "FULL" : "BUFFERED"), "SET DURABILITY");
    }

    public void FlushDurability() { EnsureOpen(); Check(NativeDbf.FlushDurability(_h), "FLUSH"); }
    public void BeginGroupCommit() { EnsureOpen(); Check(NativeDbf.BeginGroupCommit(_h), "BEGIN GROUP COMMIT"); }
    public void EndGroupCommit() { EnsureOpen(); Check(NativeDbf.EndGroupCommit(_h), "END GROUP COMMIT"); }

    public bool TryLockCurrentRecord() { EnsureOpen(); return NativeDbf.RLock(_h) == 0; }
    public bool TryLockFile() { EnsureOpen(); return NativeDbf.FLock(_h) == 0; }
    public void UnlockCurrentRecord() { EnsureOpen(); NativeDbf.Unlock(_h); }
    public void UnlockFile() { EnsureOpen(); NativeDbf.UnlockAll(_h); }

    /// <summary>Lunghezza fisica del file in byte (-1 su errore).</summary>
    public long GetFileLength() => _h > 0 ? NativeDbf.FileLength(_h) : -1;

    /// <summary>Data di ultimo aggiornamento dell'header — DBF.LUPDATE().</summary>
    public DateTime? GetLastUpdate()
    {
        if (_h <= 0) return null;
        var s = NativeDbf.LastUpdate(_h);
        return DateTime.TryParseExact(s, "yyyy-MM-dd", CultureInfo.InvariantCulture,
                                      DateTimeStyles.None, out var dt) ? dt : null;
    }

    /// <summary>Scrive il sidecar di schema (.gms, GMS1) del TYPE: `defs` = "Nome:tag:len,..."
    /// (tag = DataType BASIC, lo stesso di MapDataTypeTag).</summary>
    public void WriteSchemaSidecar(string typeName, string defs)
        { EnsureOpen(); Check(NativeDbf.WriteSchemaSidecar(_h, typeName, defs), "SCHEMA SIDECAR"); }

    public string? SetReplication(string? logPath) { EnsureOpen(); return NativeDbf.SetReplication(_h, logPath) == 0 ? logPath : null; }
    public int ApplyReplication(string replLogPath) { EnsureOpen(); return NativeDbf.ApplyReplication(_h, replLogPath); }
    public int FollowReplication(string? replLogPath) { EnsureOpen(); return NativeDbf.FollowReplication(_h, replLogPath, null); }
    public int FollowReplication(string? replLogPath, string? checkpointPath)
        { EnsureOpen(); return NativeDbf.FollowReplication(_h, replLogPath, checkpointPath); }
    public int ReplicationShipTcp(string host, int port) { EnsureOpen(); return NativeDbf.ReplicationShip(_h, host, port); }
    public int ReplicationRecvTcp(int port) { EnsureOpen(); return NativeDbf.ReplicationRecv(_h, port); }

    // ── Marshalling valori ↔ testo (canone del motore C) ─────────────────────

    private (string[] Values, int[] Nulls) BuildValues(IReadOnlyDictionary<string, object?> values)
        => BuildValues(values, FieldNames());

    private static (string[] Values, int[] Nulls) BuildValues(
        IReadOnlyDictionary<string, object?> values, string[] names)
    {
        var parts = new string[names.Length];
        var nulls = new int[names.Length];
        for (var i = 0; i < names.Length; i++)
        {
            object? v = null;
            if (values.TryGetValue(names[i], out var direct)) v = direct;
            else foreach (var kv in values)
                if (string.Equals(kv.Key, names[i], StringComparison.OrdinalIgnoreCase)) { v = kv.Value; break; }
            if (v is null or DBNull) { nulls[i] = 1; parts[i] = ""; }
            else parts[i] = ToText(v);
        }
        return (parts, nulls);
    }

    /// <summary>Valore → testo come lo scrive `vm_dict_to_csv` sul VM/C: data ISO
    /// ("yyyy-MM-dd HH:mm:ss", il writer C la riordina in YYYYMMDD), valuta decimale con la
    /// sua scala, bool "1"/"0", numeri invarianti, stringhe non quotate (il CSV del motore
    /// DBF non usa quote: i campi sono a larghezza fissa).</summary>
    private static string ToText(object? v) => v switch
    {
        null => "",
        bool b => b ? "1" : "0",
        DateTime dt => dt.ToString("yyyy-MM-dd HH:mm:ss", CultureInfo.InvariantCulture),
        DateOnly d => d.ToString("yyyy-MM-dd", CultureInfo.InvariantCulture),
        TimeOnly t => t.ToString("HH:mm:ss", CultureInfo.InvariantCulture),
        TimeSpan ts => ts.ToString("c", CultureInfo.InvariantCulture),
        decimal m => m.ToString(CultureInfo.InvariantCulture),
        double d => d.ToString("G15", CultureInfo.InvariantCulture),
        float f => f.ToString(CultureInfo.InvariantCulture),
        IFormattable fo => fo.ToString(null, CultureInfo.InvariantCulture) ?? "",
        _ => v.ToString() ?? ""
    };

    private static void Check(int rc, string op)
    {
        if (rc != 0) throw new InvalidOperationException($"DBF {op} fallita (rc={rc})");
    }
}
