// FILE: Basic.Databases.Rdd.NativeRddDriver
//
// Base dei driver RDD non-SQL: tutta la logica di storage/navigazione/ordine/SEEK è nel
// motore C condiviso (`gmb_rdd_*`); questa classe fa da adattatore verso IDatabaseDriver.
using System;
using System.Collections.Generic;
using System.Globalization;
using System.Text;

namespace Basic.Databases.Rdd;

public abstract class NativeRddDriver : BaseDriver
{
    protected static readonly CultureInfo Inv = CultureInfo.InvariantCulture;
    protected int _area;
    protected string? _orderField;
    /// <summary>Indice virtuale: nome indice → campo/espressione d'ordine.</summary>
    protected readonly Dictionary<string, string> _indexes = new(StringComparer.OrdinalIgnoreCase);

    /// <summary>Nome driver del motore C ("ARRAY"/"CSV"/"DELIM"/"SDF").</summary>
    protected abstract string NativeName { get; }

    /// <summary>True per CSV/DELIM (separatore/header configurabili).</summary>
    protected virtual bool UseNativeDelim => false;
    protected virtual string NativeSeparator => ",";
    protected virtual bool NativeHasHeader => true;

    /// <summary>I driver testo espongono i valori come STRINGHE (parità IL RddTypedValue).</summary>
    protected virtual bool IsTextDriver => false;

    protected virtual DataType AutoFieldType => new StringType(255);

    public override void Open(DbOpenInfo info)
    {
        if (_area > 0) { NativeRdd.Close(_area); _area = 0; }
        _alias = info.Alias;
        _fileName = info.FileName;
        _readOnly = false;
        _eof = _bof = true;
        _recNo = 0;

        _area = UseNativeDelim
            ? NativeRdd.UseDelim(info.FileName, info.Alias, NativeName, NativeSeparator, NativeHasHeader)
            : NativeRdd.Use(info.FileName, info.Alias, NativeName);

        if (_area <= 0)
        {
            _isOpen = false;
            return;
        }
        _isOpen = true;
        if (_fields.Length > 0)
        {
            // Schema dichiarato dal chiamante (ARRAY/COPY TO): il C parte vuoto.
            if (NativeRdd.LastRec(_area) == 0)
                NativeRdd.SetFields(_area, NamesCsv(_fields));
        }
        else
        {
            BuildFieldsFromNative();
        }
        SyncState();
    }

    public override void Close()
    {
        if (_area > 0) NativeRdd.Close(_area);
        _area = 0;
        _isOpen = false;
        _eof = _bof = true;
        _recNo = 0;
    }

    public override void SetFields(RddFieldInfo[] fields)
    {
        _fields = fields;
        if (_isOpen && _area > 0 && fields.Length > 0 && NativeRdd.LastRec(_area) == 0)
            NativeRdd.SetFields(_area, NamesCsv(fields));
    }

    private static string NamesCsv(RddFieldInfo[] fields)
        => string.Join(",", Array.ConvertAll(fields, f => f.Name));

    private void BuildFieldsFromNative()
    {
        var n = NativeRdd.FieldCount(_area);
        var fields = new RddFieldInfo[n];
        for (var i = 0; i < n; i++)
            fields[i] = new RddFieldInfo(NativeRdd.FieldName(_area, i), AutoFieldType, 0, i, i);
        _fields = fields;
    }

    protected void SyncState()
    {
        _recCount = NativeRdd.LastRec(_area);
        _eof = NativeRdd.Eof(_area);
        _bof = NativeRdd.Bof(_area);
        _found = NativeRdd.Found(_area);
        _recNo = NativeRdd.OrderPos(_area);
        if (_recNo < 0) _recNo = 0;
    }

    public override void GoTop() { NativeRdd.GoTop(_area); SyncState(); }
    public override void GoBottom() { NativeRdd.GoBottom(_area); SyncState(); }
    public override void GoTo(long n) { NativeRdd.GoPos(_area, (int)n); SyncState(); }
    public override void Skip(int count) { NativeRdd.Skip(_area, count); SyncState(); }
    public override void SkipRaw(int count) { NativeRdd.Skip(_area, count); SyncState(); }

    public override long Append(Dictionary<int, object?> fields)
    {
        if (NativeRdd.Append(_area, BuildLine(fields)) != 0) return 0;
        SyncState();
        // Append posiziona sull'ultimo record FISICO (come i driver managed), non sull'ordine.
        _recNo = NativeRdd.LastRec(_area);
        _eof = false;
        return _recNo;
    }

    public override void Delete() { NativeRdd.Delete(_area); SyncState(); }
    public override void Recall() { NativeRdd.Recall(_area); SyncState(); }
    public override void Pack() { NativeRdd.Pack(_area); SyncState(); }
    public override void Zap() { NativeRdd.Zap(_area); SyncState(); }

    public override Dictionary<int, object?>? GetCurrentRecord()
    {
        if (!_isOpen || _eof || _recNo <= 0) return null;
        var dict = new Dictionary<int, object?>(_fields.Length);
        for (var i = 0; i < _fields.Length; i++)
            dict[_fields[i].SymbolId] = ValueAt(i);
        if (NativeRdd.Deleted(_area)) dict[-1] = true;
        return dict;
    }

    public override void PutCurrentRecord(Dictionary<int, object?> fields)
    {
        for (var i = 0; i < _fields.Length; i++)
            if (fields.TryGetValue(_fields[i].SymbolId, out var v))
                NativeRdd.ReplaceField(_area, i, Format(v, _fields[i].DataType));
        SyncState();
    }

    public override void CreateIndex(DbOrderInfo info)
    {
        if (string.IsNullOrEmpty(info.Name)) return;
        var field = string.IsNullOrEmpty(info.KeyExpression) ? info.Name : info.KeyExpression;
        _indexes[info.Name] = field;
        if (_orderField == null) SetOrder(info.Name);
    }

    public override void OpenIndex(string name, string filePath)
    {
        if (!string.IsNullOrEmpty(name) && _indexes.ContainsKey(name)) SetOrder(name);
        else if (!string.IsNullOrEmpty(filePath)) SetOrder(filePath);
        else SetOrder(name);
    }

    public override void CloseIndex(string name)
    {
        var field = _indexes.TryGetValue(name, out var f) ? f : name;
        _indexes.Remove(name);
        if (_orderField != null && _orderField.Equals(field, StringComparison.OrdinalIgnoreCase))
            SetOrder("");
    }

    public override void SetOrder(string name)
    {
        if (string.IsNullOrEmpty(name))
        {
            _orderField = null;
            NativeRdd.SetOrder(_area, null);
            SyncState();
            return;
        }
        _orderField = _indexes.TryGetValue(name, out var field) ? field : name;
        NativeRdd.SetOrder(_area, _orderField);
        SyncState();
    }

    public override bool Seek(DbSeekInfo info)
    {
        if (info.Key is null) return false;
        var numeric = info.Key is double;
        var key = info.Key is string s ? s : Convert.ToString(info.Key, Inv) ?? "";
        var ok = NativeRdd.SeekManaged(_area, key, numeric);
        SyncState();
        return ok;
    }

    /// <summary>I driver testo usano la POSIZIONE (1-based) come chiave corrente.</summary>
    protected virtual bool VirtualRowKey => true;

    public override string? CurrentKey()
        => VirtualRowKey ? (_recNo > 0 ? _recNo.ToString(Inv) : null) : null;

    public override int CurrentKeyNo()
        => VirtualRowKey ? (int)_recNo : (int)_recNo - 1;

    // Lock advisory (il cell-store è locale): stessa semantica dei driver managed.
    public override bool Lock(long recordNumber) => true;
    public override void Unlock(long recordNumber) { }
    public override bool FileLock() => true;
    public override void FileUnlock() { }

    // ── valore ↔ testo ──────────────────────────────────────────────────────
    protected virtual object? ValueAt(int i)
    {
        var s = NativeRdd.GetField(_area, i);
        if (IsTextDriver) return s;
        return ParseValue(s, _fields[i].DataType);
    }

    protected static object? ParseValue(string s, DataType dt) => dt switch
    {
        StringType => s,
        JsonType => s,
        BitType => s is "T" or "t" or "1" || string.Equals(s, "true", StringComparison.OrdinalIgnoreCase),
        ByteType => byte.TryParse(s, NumberStyles.Integer, Inv, out var by) ? by : 0,
        SByteType => sbyte.TryParse(s, NumberStyles.Integer, Inv, out var sb) ? sb : 0,
        IntegerType => int.TryParse(s, NumberStyles.Integer, Inv, out var i32) ? i32 : 0,
        UIntegerType => uint.TryParse(s, NumberStyles.Integer, Inv, out var u32) ? u32 : 0u,
        LongType => long.TryParse(s, NumberStyles.Integer, Inv, out var i64) ? i64 : 0L,
        ULongType => ulong.TryParse(s, NumberStyles.Integer, Inv, out var u64) ? u64 : 0UL,
        QuadType => long.TryParse(s, NumberStyles.Integer, Inv, out var q) ? q : 0L,
        UQuadType => ulong.TryParse(s, NumberStyles.Integer, Inv, out var uq) ? uq : 0UL,
        SingleType => float.TryParse(s, NumberStyles.Float, Inv, out var f) ? f : 0f,
        DoubleType => double.TryParse(s, NumberStyles.Float, Inv, out var d) ? d : 0d,
        CurrencyType => decimal.TryParse(s, NumberStyles.Number, Inv, out var m) ? m : 0m,
        DateType => DateOnly.TryParseExact(s, "yyyy-MM-dd", Inv, DateTimeStyles.None, out var dte) ? dte : default,
        DateTimeType => DateTime.TryParseExact(s, "yyyy-MM-dd HH:mm:ss", Inv, DateTimeStyles.None, out var dtt) ? dtt : default,
        TimeSpanType => TimeSpan.TryParse(s, Inv, out var ts) ? ts : TimeSpan.Zero,
        TimeType => TimeSpan.TryParse(s, Inv, out var tm) ? tm : TimeSpan.Zero,
        _ => s,
    };

    protected static string Format(object? value, DataType dt) => value switch
    {
        null => "",
        string s => s,
        bool b => b ? "T" : "F",
        DateTime d => d.ToString("yyyy-MM-dd HH:mm:ss", Inv),
        DateOnly d => d.ToString("yyyy-MM-dd", Inv),
        TimeOnly t => t.ToString("HH:mm:ss", Inv),
        TimeSpan ts => ts.ToString("c", Inv),
        double d => d.ToString("R", Inv),
        float f => f.ToString("R", Inv),
        decimal m => m.ToString(Inv),
        IFormattable f => f.ToString(null, Inv),
        _ => value.ToString() ?? "",
    };

    protected virtual string BuildLine(Dictionary<int, object?> fields)
    {
        var sep = string.IsNullOrEmpty(NativeSeparator) ? "," : NativeSeparator;
        var sb = new StringBuilder();
        for (var i = 0; i < _fields.Length; i++)
        {
            if (i > 0) sb.Append(sep);
            fields.TryGetValue(_fields[i].SymbolId, out var v);
            AppendCell(sb, Format(v, _fields[i].DataType), sep);
        }
        return sb.ToString();
    }

    protected static void AppendCell(StringBuilder sb, string value, string sep)
    {
        var needQuote = value.Length > 0 &&
                        (value.Contains('"') || value.Contains('\n') || value.Contains('\r') || value.Contains(sep));
        if (!needQuote) { sb.Append(value); return; }
        sb.Append('"');
        sb.Append(value.Replace("\"", "\"\""));
        sb.Append('"');
    }
}
