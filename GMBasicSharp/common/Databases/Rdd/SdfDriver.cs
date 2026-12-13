// FILE: Basic.Databases.Rdd.SdfDriver.cs
// Driver SDF (System Data Format - fixed-width text, Clipper standard).
// Modello managed storico: UNA riga fisica = un record (campo 0 = riga intera, padding a
// _recordLength al salvataggio). Storage/write-back nel motore C (`gmb_rdd_*`, driver SDF).

namespace Basic.Databases.Rdd;

/// <summary>Driver per file SDF (System Data Format - fixed-width).</summary>
[DatabaseDriver("SDF", Extensions = new[] { ".sdf", ".txt" })]
public class SdfDriver : NativeRddDriver
{
    private readonly int _recordLength;

    public SdfDriver() { _recordLength = 80; } // Default 80 colonne
    public SdfDriver(int recordLength) { _recordLength = recordLength; }

    public override string DriverName => "SDF";
    protected override string NativeName => "SDF";
    protected override bool IsTextDriver => true;
    protected override bool VirtualRowKey => true;
    protected override DataType AutoFieldType => new StringType(_recordLength);

    /// <summary>Il modello SDF è a riga singola: lo schema managed non guida il C.</summary>
    public override void SetFields(RddFieldInfo[] fields) => _fields = fields;

    public override Dictionary<int, object?>? GetCurrentRecord()
    {
        if (!_isOpen || _eof || _recNo <= 0) return null;
        var dict = new Dictionary<int, object?> { [0] = NativeRdd.GetField(_area, 0) };
        if (NativeRdd.Deleted(_area)) dict[-1] = true;
        return dict;
    }

    public override long Append(Dictionary<int, object?> fields)
    {
        var value = fields.TryGetValue(0, out var v) ? v?.ToString() ?? "" : "";
        if (NativeRdd.Append(_area, value) != 0) return 0;
        SyncState();
        _recNo = NativeRdd.LastRec(_area);
        _eof = false;
        return _recNo;
    }

    public override void PutCurrentRecord(Dictionary<int, object?> fields)
    {
        if (fields.TryGetValue(0, out var v))
            NativeRdd.ReplaceField(_area, 0, v?.ToString() ?? "");
        SyncState();
    }
}
