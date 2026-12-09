// FILE: Basic.Databases.Rdd.DbfDriver.cs
using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using Basic.DBF;

namespace Basic.Databases.Rdd;

/// <summary>
/// Driver RDD del DBF. Non contiene logica di storage: delega tutto a
/// <see cref="NativeDbfEngine"/>, cioè al motore C (`gmb_db_dbf_*`) che serve anche VM/C e
/// C99Native. Qui restano la mappatura symbolId↔campo, la sincronizzazione dello stato del
/// cursore sul driver e le operazioni che lavorano sull'interfaccia RDD (UPDATE).
///
/// Condizioni (FOR/WHILE) → TESTO di espressione; indici → per NOME. Il motore C valuta le
/// condizioni e calcola le chiavi, quindi non esistono più né evaluator né key-provider.
/// </summary>
[DatabaseDriver("DBF", Extensions = new[] { ".dbf" }, Description = "dBASE / FoxPro DBF database")]
public class DbfDriver : BaseDriver
{
    internal NativeDbfEngine? _engine;

    /// <summary>Accesso al motore DBF per le operazioni avanzate (SortTo/TotalOn/CopyTo/
    /// CloneStructure/ValidateIntegrity).</summary>
    public NativeDbfEngine? Engine => _engine;

    // Le operazioni su file (COPY/CLONE) lasciano il sidecar .gms del TYPE: senza, un file
    // riaperso senza TYPE perderebbe nomi lunghi e tipi originali (stessa regola del gestito).
    private void WriteSidecar(string destination)
    {
        if (_engine == null || string.IsNullOrEmpty(destination)) return;
        var defs = new List<string>();
        foreach (var f in _engine.GetFields())
        {
            var tag = SchemaTag(f.Type);
            if (tag == 0) return; // tipo non rappresentabile in GMS1: nessun sidecar (come il writer gestito)
            defs.Add($"{f.Name.Trim()}:{tag}:{f.Length}");
        }
        if (defs.Count == 0) return;
        try
        {
            using var dest = new NativeDbfEngine(destination);
            dest.WriteSchemaSidecar("R", string.Join(",", defs));
        }
        catch { /* il sidecar è metadato: non deve far fallire la copia */ }
    }

    /// <summary>Tag GMS1 del tipo fisico DBF (tabella del sidecar di schema).</summary>
    private static int SchemaTag(char type) => char.ToUpperInvariant(type) switch
    {
        'C' or 'M' => 1,   // StringType
        'I' or '+' => 3,   // LongType
        'N' or 'B' => 4,   // DoubleType
        'D' => 5,          // DateType
        'T' or '@' => 6,   // DateTimeType
        'L' => 7,          // BitType
        'Y' => 8,          // CurrencyType
        _ => 0             // 'F' SingleType: GMS1 non lo sa codificare
    };

    public void SortTo(string destination, string[] fields, bool[] descending, string? condition = null,
                       string? whileCondition = null, int rangeKind = 0, int rangeCount = 0)
    {
        if (_engine == null) return;
        var fieldsCsv = string.Join(",", fields.Select(f => f.Trim()));
        var descCsv = string.Join(",", fields.Select((_, i) => i < descending.Length && descending[i] ? "1" : "0"));
        _engine.SortToMulti(destination, fieldsCsv, descCsv, condition, whileCondition, rangeKind, rangeCount);
    }

    /// <summary>`DBF LOCATE FOR <cond>`: scansione fisica, FOUND()/EOF() aggiornati.</summary>
    /// <summary>DBF LIST con scope: kind 1=FOR (salta), 2=WHILE (si ferma).</summary>
    public void ListCond(string fieldsCsv, string destination, bool toPrint, int kind, string? condition)
    {
        _engine?.ListCond(fieldsCsv, destination, toPrint, kind, condition);
        SyncCursorState();
    }

    /// <summary>SET UNIQUE ON|OFF: il prossimo INDEX ON crea un indice UNIQUE.</summary>
    public void SetUnique(bool on) => _engine?.SetUnique(on);
    /// <summary>SET INDEX TO: closeFirst chiude gli indici e apre `path`, poi SyncCursorState.</summary>
    public void SetIndex(string path, bool closeFirst) { _engine?.SetIndex(path, closeFirst); SyncCursorState(); }

    public void Locate(string condition, int scopeKind = 0, int scopeCount = 0,
                       string? whileCondition = null)
    { _engine.Locate(condition, scopeKind, scopeCount, whileCondition); SyncCursorState(); }
    /// <summary>`DBF CONTINUE`: riprende l'ultimo LOCATE dal record successivo.</summary>
    public void ContinueLocate() { _engine.ContinueLocate(); SyncCursorState(); }

    public void CopyTo(string destination, string? condition = null, string? fields = null,
                       int format = 0, int delimiter = 0, bool quoted = false,
                       string? whileCondition = null, int rangeKind = 0, int rangeCount = 0)
    {
        if (_engine == null) return;
        _engine.CopyTo(destination, condition, fields, format, delimiter, quoted, whileCondition,
                       rangeKind, rangeCount);
        WriteSidecar(destination);
    }

    public void AppendFrom(string sourcePath, string? condition = null, string? fields = null,
                           int format = 0, int delimiter = 0, bool quoted = false,
                           string? whileCondition = null, int rangeKind = 0, int rangeCount = 0)
    {
        if (_engine == null) return;
        _engine.AppendFrom(sourcePath, condition, fields, format, delimiter, quoted, whileCondition,
                           rangeKind, rangeCount);
        SyncCursorState();   // aggiorna _recCount (LASTREC) dopo l'append
    }

    public void CloneStructure(string destination)
    {
        if (_engine == null) return;
        _engine.CopyStructure(destination);
        WriteSidecar(destination);
    }

    public bool Validate()
    {
        if (_engine == null) return true;
        try { return _engine.ValidateIntegrity(); } catch { return false; }
    }

    public override string DriverName => "DBF";

    public DbfDriver() { }
    public DbfDriver(NativeDbfEngine engine, string alias)
    {
        _engine = engine;
        _alias = alias;
        _fileName = engine.FilePath;
        _isOpen = true;
        SyncCursorState();
    }

    public override void Open(DbOpenInfo info)
    {
        _engine = new NativeDbfEngine(info.FileName, info.Alias);
        // `USE ... INDEX a, b`: gli indici esistenti si aprono con l'area (era il ctor del
        // motore gestito a farlo; ora lo fa il C, che rende controllante l'ultimo aperto).
        if (info.IndexPaths is { Length: > 0 })
            foreach (var ip in info.IndexPaths)
                try { _engine.OpenIndexFile(ip); } catch { }
        _alias = info.Alias;
        _fileName = info.FileName;
        _isOpen = true;
        SyncCursorState();
    }

    public override void Close() { _engine?.Dispose(); _engine = null; _isOpen = false; }

    // ═══ Navigazione ═══

    public override void GoTop()
    {
        _engine?.GoTop();
        SyncCursorState();
    }

    public override void GoBottom()
    {
        _engine?.GoBottom();
        SyncCursorState();
    }

    public override void GoTo(long n)
    {
        if (_engine == null) return;
        // GO n = posizionamento sul record FISICO n (non una ricerca per chiave).
        _engine.Go((int)n);
        SyncCursorState();
    }

    public override void Skip(int n)
    {
        _engine?.Skip(n);
        SyncCursorState();
    }

    public override void SkipRaw(int n)
    {
        _engine?.Skip(n);
        SyncCursorState();
    }

    // ═══ CRUD ═══

    public override long Append(Dictionary<int, object?> fields)
    {
        if (_engine == null) return 0;
        _engine.AppendRecord(ToNamedFields(fields));
        SyncCursorState();
        return _recNo;
    }

    public override void Delete()
    {
        _engine?.DeleteCurrent();
        SyncCursorState();
    }

    public override void Recall()
    {
        _engine?.RecallCurrent();
        SyncCursorState();
    }

    public override void Pack() { _engine?.Pack(); SyncCursorState(); }
    public override void Zap() { _engine?.Zap(); SyncCursorState(); }

    public override Dictionary<int, object?>? GetCurrentRecord()
    {
        var dict = _engine?.GetCurrentRecordValues();
        if (dict == null) return null;
        if (_fields.Length == 0) PopulateFields();
        var result = new Dictionary<int, object?>();
        foreach (var f in _fields)
        {
            if (dict.TryGetValue(f.Name, out var v))
                result[f.SymbolId] = v;
        }
        return result;
    }

    public override void PutCurrentRecord(Dictionary<int, object?> fields)
    {
        if (_engine == null) return;
        _engine.PutCurrentRecord(ToNamedFields(fields));
        SyncCursorState();
    }

    /// <summary>DBF UPDATE ON &lt;key&gt; FROM &lt;alias&gt; REPLACE …: per ogni record della
    /// DESTINAZIONE cerca nel SORGENTE il record con lo stesso valore del campo &lt;key&gt; e
    /// applica le sostituzioni. I callback ricevono (contestoDestinazione, contestoSorgente):
    /// i nomi NUDI sono campi della destinazione, `&lt;alias&gt;.&lt;campo&gt;` del sorgente.</summary>
    public static void UpdateOn(IDatabaseDriver dest, IDatabaseDriver src, string srcAlias,
        string keyField, string[] fieldNames,
        Func<IReadOnlyDictionary<string, object?>, IReadOnlyDictionary<string, object?>, object?>[] evaluators)
    {
        if (dest is null || src is null || string.IsNullOrEmpty(keyField)) return;
        int kd = dest.GetFieldIndex(keyField), ks = src.GetFieldIndex(keyField);
        if (kd < 0 || ks < 0) return;
        dest.GoTop();
        while (!dest.Eof)
        {
            var drec = dest.GetCurrentRecord();
            if (drec is not null && drec.TryGetValue(kd, out var dkv))
            {
                string dkey = KeyText(dkv);
                var srec = FindByKey(src, ks, dkey);
                if (srec is not null)
                {
                    var dctx = Ctx(dest, drec);
                    var sctx = Ctx(src, srec);
                    var updates = new Dictionary<int, object?>(drec);
                    for (int i = 0; i < fieldNames.Length && i < evaluators.Length; i++)
                    {
                        int idx = dest.GetFieldIndex(fieldNames[i]);
                        if (idx >= 0) updates[idx] = evaluators[i](dctx, sctx);
                    }
                    dest.PutCurrentRecord(updates);
                }
            }
            dest.Skip(1);
        }
    }

    /// <summary>DBF UPDATE (senza FROM): applica le sostituzioni a TUTTI i record della
    /// destinazione, valutandole sul record stesso (i nomi nudi sono campi della destinazione).</summary>
    public static void UpdateAll(IDatabaseDriver drv, string[] fieldNames,
        Func<IReadOnlyDictionary<string, object?>, object?>[] evaluators)
    {
        if (drv is null) return;
        drv.GoTop();
        while (!drv.Eof)
        {
            var rec = drv.GetCurrentRecord();
            if (rec is not null)
            {
                var ctx = Ctx(drv, rec);
                var updates = new Dictionary<int, object?>(rec);
                for (int i = 0; i < fieldNames.Length && i < evaluators.Length; i++)
                {
                    int idx = drv.GetFieldIndex(fieldNames[i]);
                    if (idx >= 0) updates[idx] = evaluators[i](ctx);
                }
                drv.PutCurrentRecord(updates);
            }
            drv.Skip(1);
        }
    }

    /// <summary>Sostituisce i riferimenti `<alias>.<campo>` con il VALORE del record sorgente
    /// (letterale) così l'espressione residua si valuta sul solo contesto della destinazione.</summary>
    public static string SubstituteQualifiedRefs(string expr, string alias,
        IReadOnlyDictionary<string, object?> src)
    {
        foreach (var kv in src)
        {
            var token = alias + "." + kv.Key;
            var lit = kv.Value switch
            {
                null => "NIL",
                bool b => b ? "TRUE" : "FALSE",
                string s => "\"" + s.Replace("\"", "\"\"") + "\"",
                IFormattable f => f.ToString(null, System.Globalization.CultureInfo.InvariantCulture) ?? "0",
                _ => "\"\""
            };
            expr = System.Text.RegularExpressions.Regex.Replace(
                expr, "(?i)" + System.Text.RegularExpressions.Regex.Escape(token) + @"\b", _ => lit);
        }
        return expr;
    }

    private static string KeyText(object? v) => v switch
    {
        null => "",
        string s => s.TrimEnd(),
        IFormattable f => f.ToString(null, System.Globalization.CultureInfo.InvariantCulture) ?? "",
        _ => v.ToString()?.TrimEnd() ?? ""
    };

    private static Dictionary<int, object?>? FindByKey(IDatabaseDriver drv, int keyIdx, string key)
    {
        drv.GoTop();
        while (!drv.Eof)
        {
            var rec = drv.GetCurrentRecord();
            if (rec is not null && rec.TryGetValue(keyIdx, out var v)
                && string.Equals(KeyText(v), key, StringComparison.OrdinalIgnoreCase))
                return rec;
            drv.Skip(1);
        }
        return null;
    }

    /// <summary>Contesto campo→valore per l'evaluator (chiavi = NOMI campo).</summary>
    private static Dictionary<string, object?> Ctx(IDatabaseDriver drv, Dictionary<int, object?> rec)
    {
        var d = new Dictionary<string, object?>(StringComparer.OrdinalIgnoreCase);
        foreach (var kv in rec)
            d[drv.Fields.FirstOrDefault(f => f.SymbolId == kv.Key)?.Name ?? kv.Key.ToString()] = kv.Value;
        return d;
    }

    /// <summary>
    /// Riposiziona questo driver (figlio) con SEEK sull'indice attivo, usando il valore
    /// corrente del campo chiave nel padre — stesso contratto di Clipper / CoreDb C.
    /// </summary>
    public override bool SyncRelation()
    {
        if (_parentRelation == null || string.IsNullOrEmpty(_relationKeyExpression) || _engine == null)
            return _found;

        object? parentValue;
        var parentFieldIndex = _parentRelation.GetFieldIndex(_relationKeyExpression);
        if (parentFieldIndex >= 0)
        {
            parentValue = _parentRelation.GetFieldValue(parentFieldIndex);
        }
        else if (Basic.Databases.KeyExpressionPCodeHook.CompileFactory?.Invoke(_relationKeyExpression) is { } compiled)
        {
            // _relationKeyExpression non è un semplice nome di campo (es. `TO STR(ID)+Suffisso`)
            // — valutata tramite la pipeline P-Code unificata contro il record CORRENTE del padre.
            parentValue = compiled(BuildFieldContext(_parentRelation));
        }
        else
        {
            _engine.Found = false;
            SyncCursorState();
            return false;
        }
        if (parentValue == null)
        {
            _engine.Found = false;
            SyncCursorState();
            return false;
        }
        return Seek(new DbSeekInfo { Key = parentValue });
    }

    /// <summary>
    /// JOIN WITH: il motore C crea il file con l'unione dei campi (collisione → suffisso "2")
    /// e appende le coppie che passano la condizione (testo, con alias qualificati).
    /// </summary>
    public static void NestedLoopJoin(DbfDriver src, DbfDriver sec, string destPath, string? condition,
                                      string? fields = null)
    {
        ArgumentNullException.ThrowIfNull(src);
        ArgumentNullException.ThrowIfNull(sec);
        ArgumentNullException.ThrowIfNull(destPath);
        if (src._engine == null || sec._engine == null) return;

        var destDir = Path.GetDirectoryName(Path.GetFullPath(destPath));
        if (!string.IsNullOrEmpty(destDir) && !Directory.Exists(destDir))
            Directory.CreateDirectory(destDir);
        if (File.Exists(destPath)) File.Delete(destPath);

        NativeDbfEngine.Join(src._engine, sec._engine, destPath, condition, fields);
    }

    // ═══ Indici ═══

    public override void CreateIndex(DbOrderInfo info)
    {
        if (_engine == null || string.IsNullOrEmpty(info.Name)) return;
        // L'espressione arriva dall'AST con i marcatori di simbolo (`Citta#-1 + Nome#-1`) e
        // a volte fra parentesi esterne: il C vuole il TESTO BASIC ("Citta + Nome") e calcola
        // lui le chiavi (eng_extract_field_key), come su VM/C e C99.
        var keyName = System.Text.RegularExpressions.Regex.Replace(info.KeyExpression ?? "", @"#-?\d+", "").Trim();
        if (keyName.Length > 2 && keyName.StartsWith("(", StringComparison.Ordinal) && keyName.EndsWith(")", StringComparison.Ordinal))
            keyName = keyName[1..^1].Trim();
        if (keyName.Length == 0) return;
        var cond = System.Text.RegularExpressions.Regex.Replace(info.Condition ?? "", @"#-?\d+", "").Trim();
        if (!string.IsNullOrEmpty(info.Tag))
            _engine.IndexOnTag(keyName, info.Name, info.Unique, info.Tag, cond);
        else
            _engine.IndexOn(keyName, info.Name, info.Unique, cond);
    }

    public override void OpenIndex(string name, string filePath)
    {
        if (_engine == null) return;
        _engine.OpenIndexFile(filePath);
        if (!string.IsNullOrEmpty(name)) _engine.SetActiveOrder(name);
    }

    public override void CloseIndex(string name) { _engine?.CloseIndexFile(name); }

    public override void SetOrder(string name) => _engine?.SetActiveOrder(name);

    public override bool Seek(DbSeekInfo info)
    {
        if (_engine == null || info.Key == null) return false;
        _engine.Seek(info.Key);
        SyncCursorState();
        return _found;
    }

    public override string? CurrentKey() => _engine?.ActiveIndexKeyExpression;
    public override int CurrentKeyNo() => _engine?.ActiveIndexOrder ?? 0;

    // ═══ Lock ═══

    public override bool Lock(long rec) => _engine?.TryLockCurrentRecord() ?? false;
    public override void Unlock(long rec) { _engine?.UnlockCurrentRecord(); }
    public override bool FileLock() => _engine?.TryLockFile() ?? false;
    public override void FileUnlock() { _engine?.UnlockFile(); }

    // ═══ Filtri ═══

    /// <summary>Testo del filtro attivo (vuoto se nessuno): è il valore che DBF.DBFILTER() deve
    /// restituire. Il filtro va ANCHE nel motore (che lo valuta in Skip/EOF).</summary>
    public string FilterText => _filterExpression;

    public override void SetFilter(string? expression)
    {
        _filterExpression = expression ?? "";
        try { _engine?.SetFilterText(expression); } catch { }
        base.SetFilter(expression);
    }

    public override void SetDeleted(bool on) { _deleted = on; _engine?.SetDeleted(on); }

    // ═══ Info ═══

    public override object? Info(int infoType, object? param) => infoType switch
    {
        1 => _recNo,          // DBI_RECNO
        2 => _recCount,       // DBI_RECCOUNT
        3 => _fields.Length,  // DBI_FCOUNT
        4 => _alias,          // DBI_ALIAS
        5 => _fileName,       // DBI_FILENAME
        6 => _isOpen,         // DBI_ISOPEN
        _ => null
    };

    // ═══ Helpers ═══

    /// <summary>Aggiorna Eof/Bof/Found/RecNo/RecCount dal motore. Pubblico perché il P-Code
    /// naviga il motore direttamente (DBF_SKIP/GO/SEEK), bypassando Skip/GoTop.</summary>
    public void SyncCursorState()
    {
        if (_engine == null) return;
        _eof = _engine.Eof;
        _bof = _engine.Bof;
        _found = _engine.Found;
        _recNo = _engine.RecNo;
        _recCount = _engine.LastRec;
        if (_fields.Length == 0) PopulateFields();
    }

    private void PopulateFields()
    {
        if (_engine == null) return;
        var src = _engine.GetFields();
        var list = new RddFieldInfo[src.Count];
        var offset = 0;
        for (var i = 0; i < src.Count; i++)
        {
            var f = src[i];
            list[i] = new RddFieldInfo(f.Name.Trim(), MapDbfType(f.Type, f.Length), f.Length, offset, i);
            offset += f.Length;
        }
        _fields = list;
    }

    private Dictionary<string, object?> ToNamedFields(Dictionary<int, object?> fields)
    {
        if (_fields.Length == 0) PopulateFields();
        var named = new Dictionary<string, object?>(StringComparer.OrdinalIgnoreCase);
        foreach (var kv in fields)
        {
            var name = NameForSymbol(kv.Key);
            if (name != null) named[name] = kv.Value;
        }
        return named;
    }

    private string? NameForSymbol(int symbolId)
    {
        for (var i = 0; i < _fields.Length; i++)
            if (_fields[i].SymbolId == symbolId) return _fields[i].Name;
        return symbolId >= 0 && symbolId < _fields.Length ? _fields[symbolId].Name : null;
    }

    /// <summary>Tipo logico BASIC del campo fisico DBF (stessa tabella di MapDbfType del
    /// motore gestito: C→stringa, N→double, F→single, I→long, L→bit, D→data, T→datetime,
    /// B→double, Y→valuta).</summary>
    private static DataType MapDbfType(char type, int length) => char.ToUpperInvariant(type) switch
    {
        'C' => new StringType(length),
        'N' => new DoubleType(),
        'F' => new SingleType(),
        'I' or '+' => new LongType(),
        'L' => new BitType(),
        'D' => new DateType(),
        'T' or '@' => new DateTimeType(),
        'B' => new DoubleType(),
        'Y' => new CurrencyType(),
        _ => new StringType(length)
    };
}
