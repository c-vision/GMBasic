// FILE: Basic.DBF.NativeDbfEngine
using System.Globalization;

namespace Basic.DBF;

/// <summary>
/// Motore DBF del runtime IL/PCode sopra il motore C (`gmb_db_dbf_*`, lo stesso di VM/C e
/// C99Native). Sostituisce il motore gestito: record, indici (NTX/CDX/NDX), memo, filtri,
/// transazioni, lock, replica e operazioni su file vivono in C; qui restano SOLO le
/// conversioni valore↔testo e la mappatura delle chiamate (nessuna logica di storage).
///
/// STATO: prima tappa della migrazione (lifecycle + campi + navigazione + lettura record +
/// scrittura riga + indici/seek + filtri). Le operazioni che il driver usa ancora dal motore
/// gestito (COPY/SORT/TOTAL, export/import, transazioni, lock, replica) sono dichiarate qui
/// e mappate sul ponte, ma il CABLAGGIO di `DbfDriver`/PCode è il passo successivo: finché
/// non è fatto, questa classe non è referenziata dal runtime.
/// </summary>
public sealed class NativeDbfEngine : IDisposable
{
    private long _h;
    private readonly string _path;
    private string? _alias;
    private bool _foundOverride;

    public string FilePath => _path;
    internal long Handle => _h;

    /// <summary>Compatibilità con l'API del vecchio motore: i filtri viaggiano come TESTO al
    /// motore C (che li valuta con lo stesso gmb_expr di VM/C e C99), quindi il delegato non
    /// viene invocato. Resta per i chiamanti che lo impostano.</summary>
    public Func<string, IReadOnlyDictionary<string, object?>, object?>? Evaluator { get; set; }

    public NativeDbfEngine(string path, string? alias = null)
    {
        if (string.IsNullOrEmpty(path)) throw new ArgumentException("path DBF vuoto", nameof(path));
        _path = path;
        _h = NativeDbf.Open(path);
        if (_h <= 0) throw new IOException($"DBF USE/OPEN fallita: {path}");
        if (!string.IsNullOrEmpty(alias)) { _alias = alias; NativeDbf.SetAlias(_h, alias!); }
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
        return csv.Length == 0 ? Array.Empty<string>() : csv.Split(',');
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
    public bool IsCurrentRecordDeleted => _h > 0 && NativeDbf.Deleted(_h);

    public void GoTop() { EnsureOpen(); NativeDbf.GoTop(_h); _foundOverride = false; }
    public void GoBottom() { EnsureOpen(); NativeDbf.GoBottom(_h); _foundOverride = false; }
    public void Go(int recno) { EnsureOpen(); NativeDbf.Go(_h, recno); _foundOverride = false; }
    public void Skip(int n = 1) { EnsureOpen(); NativeDbf.Skip(_h, n); _foundOverride = false; }
    public void SetDeleted(bool on) { EnsureOpen(); NativeDbf.SetDeleted(_h, on ? 1 : 0); }
    public void SetExact(bool on) { EnsureOpen(); NativeDbf.SetExact(_h, on ? 1 : 0); }

    // ── Lettura del record corrente ──────────────────────────────────────────

    /// <summary>Record corrente come nome→valore tipizzato. La conversione dal TESTO del campo
    /// segue il canone delle altre gambe: C stringa (trim del padding), N/F/Y numero con la
    /// scala, D data OADate (DateTime), L bool, I intero.</summary>
    public Dictionary<string, object?>? GetCurrentRecordValues()
    {
        EnsureOpen();
        if (Eof || Bof) return null;
        var names = FieldNames();
        var dict = new Dictionary<string, object?>(names.Length, StringComparer.OrdinalIgnoreCase);
        for (var i = 0; i < names.Length; i++) dict[names[i]] = ReadField(i, names[i]);
        return dict;
    }

    private object? ReadField(int idx, string name)
    {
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
            {
                var scale = DecimalsOf(raw);
                return decimal.TryParse(raw.Trim(), NumberStyles.Float, CultureInfo.InvariantCulture, out var dec)
                    ? dec : 0m;
            }
            default:
                return raw.TrimEnd();
        }
    }

    private static int DecimalsOf(string text)
    {
        var dot = text.IndexOf('.');
        if (dot < 0) return 0;
        var n = 0;
        for (var i = dot + 1; i < text.Length && char.IsDigit(text[i]); i++) n++;
        return n;
    }

    // ── Scrittura ────────────────────────────────────────────────────────────

    /// <summary>Append di un record (valori nome→oggetto, serializzati nello ORDINE del file).</summary>
    public void AppendRecord(IReadOnlyDictionary<string, object?> values)
    {
        EnsureOpen();
        Check(NativeDbf.Append(_h, BuildCsv(values)), "APPEND");
        _foundOverride = false;
    }

    /// <summary>Sostituisce i campi indicati del record corrente (per NOME, uno per volta:
    /// il motore C non ha un replace multiplo).</summary>
    public void PutCurrentRecord(IReadOnlyDictionary<string, object?> values)
    {
        EnsureOpen();
        foreach (var kv in values)
            Check(NativeDbf.ReplaceFieldName(_h, kv.Key, ToText(kv.Value)), "REPLACE");
    }

    public void AppendBlank() { EnsureOpen(); Check(NativeDbf.AppendBlank(_h), "APPEND BLANK"); _foundOverride = false; }
    public void DeleteCurrent() { EnsureOpen(); Check(NativeDbf.Delete(_h), "DELETE"); }
    public void RecallCurrent() { EnsureOpen(); Check(NativeDbf.Recall(_h), "RECALL"); }
    public void Pack() { EnsureOpen(); Check(NativeDbf.Pack(_h), "PACK"); }
    public void Zap() { EnsureOpen(); Check(NativeDbf.Zap(_h), "ZAP"); }

    // ── Indici / ordine / filtro ─────────────────────────────────────────────

    public void IndexOn(string expression, string indexPath, bool unique)
    {
        EnsureOpen();
        Check(NativeDbf.IndexOn(_h, expression, indexPath, unique ? 1 : 0), "INDEX ON");
    }

    public void SetActiveOrder(string? indexName) { EnsureOpen(); Check(NativeDbf.SetOrder(_h, indexName), "SET ORDER"); }

    /// <summary>`SET INDEX TO <file>`: apre un indice esistente e lo aggiunge all'area.</summary>
    public void OpenIndexFile(string indexPath) { EnsureOpen(); Check(NativeDbf.OpenIndex(_h, indexPath), "SET INDEX TO"); }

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
        Check(NativeDbf.Seek(_h, ToText(key)), "SEEK");
    }

    /// <summary>Filtro come TESTO di espressione (null/"" = nessun filtro).</summary>
    public void SetFilterText(string? filterExpr) { EnsureOpen(); Check(NativeDbf.SetFilter(_h, filterExpr), "SET FILTER"); }
    public string? FilterText => _h > 0 ? NativeDbf.FilterText(_h) : null;

    // ── Operazioni su file (mappatura diretta del ponte) ─────────────────────

    public void CopyTo(string destPath) { EnsureOpen(); Check(NativeDbf.CopyTo(_h, destPath), "COPY TO"); }
    public void CopyStructure(string destPath) { EnsureOpen(); Check(NativeDbf.CopyStructure(_h, destPath), "COPY STRUCTURE"); }
    public void SortToMulti(string destPath, string fieldsCsv, string descCsv)
        { EnsureOpen(); Check(NativeDbf.SortToMulti(_h, destPath, fieldsCsv, descCsv), "SORT TO"); }
    public void TotalOn(string destPath, string keyField, string sumFieldsCsv, string? condition)
        { EnsureOpen(); Check(NativeDbf.TotalOnCond(_h, destPath, keyField, sumFieldsCsv, condition), "TOTAL ON"); }
    public void AppendFrom(string sourcePath, string? condition)
        { EnsureOpen(); Check(NativeDbf.AppendFromCond(_h, sourcePath, condition), "APPEND FROM"); }
    public void Export(string path, int fmt) { EnsureOpen(); Check(NativeDbf.Export(_h, path, fmt), "EXPORT"); }
    public void Import(string path, int fmt) { EnsureOpen(); Check(NativeDbf.Import(_h, path, fmt), "IMPORT"); }

    /// <summary>Integrità: true = valido. Il messaggio del motore è in <see cref="ValidateMessage"/>.</summary>
    public bool ValidateIntegrity() { EnsureOpen(); return NativeDbf.ValidateMessage(_h).Length == 0; }
    public string ValidateMessage => _h > 0 ? NativeDbf.ValidateMessage(_h) : "";

    // ── Transazioni / lock / durabilità / replica ────────────────────────────

    public bool HasActiveTransaction => _txDepth > 0;
    private int _txDepth;

    public void BeginTransaction() { EnsureOpen(); Check(NativeDbf.BeginTransaction(_h), "BEGIN TRANSACTION"); _txDepth++; }
    public void Commit() { EnsureOpen(); Check(NativeDbf.Commit(_h), "COMMIT"); if (_txDepth > 0) _txDepth--; }
    public void Rollback() { EnsureOpen(); Check(NativeDbf.Rollback(_h), "ROLLBACK"); if (_txDepth > 0) _txDepth--; }

    public void SetDurability(int mode) { EnsureOpen(); Check(NativeDbf.SetDurability(_h, mode), "SET DURABILITY"); }
    public void FlushDurability() { EnsureOpen(); Check(NativeDbf.FlushDurability(_h), "FLUSH"); }
    public void BeginGroupCommit() { EnsureOpen(); Check(NativeDbf.BeginGroupCommit(_h), "BEGIN GROUP COMMIT"); }
    public void EndGroupCommit() { EnsureOpen(); Check(NativeDbf.EndGroupCommit(_h), "END GROUP COMMIT"); }

    public bool TryLockCurrentRecord() { EnsureOpen(); return NativeDbf.RLock(_h) == 0; }
    public bool TryLockFile() { EnsureOpen(); return NativeDbf.FLock(_h) == 0; }
    public void UnlockCurrentRecord() { EnsureOpen(); NativeDbf.Unlock(_h); }
    public void UnlockFile() { EnsureOpen(); NativeDbf.UnlockAll(_h); }

    /// <summary>Lunghezza fisica del file in byte (-1 su errore).</summary>
    public long GetFileLength() => _h > 0 ? NativeDbf.FileLength(_h) : -1;

    /// <summary>Scrive il sidecar di schema (.gms, GMS1) del TYPE: `defs` = "Nome:tag:len,..."
    /// (tag = DataType BASIC, lo stesso di MapDataTypeTag).</summary>
    public void WriteSchemaSidecar(string typeName, string defs)
        { EnsureOpen(); Check(NativeDbf.WriteSchemaSidecar(_h, typeName, defs), "SCHEMA SIDECAR"); }

    public string? SetReplication(string? logPath) { EnsureOpen(); return NativeDbf.SetReplication(_h, logPath) == 0 ? logPath : null; }
    public int ApplyReplication(string replLogPath) { EnsureOpen(); return NativeDbf.ApplyReplication(_h, replLogPath); }
    public int FollowReplication(string? replLogPath, string? checkpointPath)
        { EnsureOpen(); return NativeDbf.FollowReplication(_h, replLogPath, checkpointPath); }
    public int ReplicationShipTcp(string host, int port) { EnsureOpen(); return NativeDbf.ReplicationShip(_h, host, port); }
    public int ReplicationRecvTcp(int port) { EnsureOpen(); return NativeDbf.ReplicationRecv(_h, port); }

    // ── Marshalling valori ↔ testo (canone del motore C) ─────────────────────

    private string BuildCsv(IReadOnlyDictionary<string, object?> values)
    {
        var names = FieldNames();
        var parts = new string[names.Length];
        for (var i = 0; i < names.Length; i++)
        {
            object? v = null;
            if (values.TryGetValue(names[i], out var direct)) v = direct;
            else foreach (var kv in values)
                if (string.Equals(kv.Key, names[i], StringComparison.OrdinalIgnoreCase)) { v = kv.Value; break; }
            parts[i] = ToText(v);
        }
        return string.Join(",", parts);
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
