// FILE: CommonLib/Collections/HyperLogLog.cs
// HyperLogLog — wrapper managed del kernel condiviso C `gmb_hll.c` (`gmb_hll.h`).
// Lo stato (registri, nnz, stima, serializzazione, xxHash64) vive solo nel runtime C;
// qui restano l'API pubblica CommonLib e il marshalling dei payload canonici.

using System;
using System.Text;

namespace CommonLib.Collections;

public sealed class HyperLogLog
{
    public const int DefaultPrecision = 14;
    public const int MinPrecision = 4;
    public const int MaxPrecision = 18;
    public const int HashId = 1;
    private const string SerialMagic = "GMBHLL1";
    private const int SerialHeaderLen = 9;

    private IntPtr _handle;

    public HyperLogLog(int p = DefaultPrecision)
    {
        if (p < MinPrecision) p = MinPrecision;
        if (p > MaxPrecision) p = MaxPrecision;
        _handle = CollectionsNative.HllNew(p);
        if (_handle == IntPtr.Zero)
            throw new InvalidOperationException("HLL: il runtime C non ha allocato lo sketch.");
    }

    ~HyperLogLog()
    {
        var h = _handle;
        _handle = IntPtr.Zero;
        if (h != IntPtr.Zero) CollectionsNative.HllFree(h);
    }

    public int Precision() => CollectionsNative.HllPrecision(_handle);

    public double Error() => CollectionsNative.HllError(_handle);

    public void Clear() => CollectionsNative.HllClear(_handle);

    public void Add(object? value) => AddHash(HashVal(value));

    public void AddHash(ulong hash) => CollectionsNative.HllAddHash(_handle, hash);

    public double Count() => CollectionsNative.HllCount(_handle);

    public void Merge(HyperLogLog other)
    {
        if (other is null) return;
        var p = Precision();
        var otherP = other.Precision();
        if (otherP != p)
            throw new ArgumentException(
                $"HLL.Merge: precisioni diverse ({p} vs {otherP}). Servono sketch con lo stesso p.");
        if (CollectionsNative.HllMerge(_handle, other._handle) != 0)
            throw new ArgumentException("HLL.Merge: unione rifiutata dal runtime C.");
    }

    /// <summary>Serializzazione binaria (una 'char' per byte, Latin-1) — stesso formato del C.</summary>
    public string Serialize()
    {
        var m = 1 << Precision();
        var buf = new byte[SerialHeaderLen + m];
        var len = CollectionsNative.HllSerialize(_handle, buf, (nuint)buf.Length);
        if (len < 0 || len > buf.Length)
            throw new InvalidOperationException("HLL.Serialize: serializzazione rifiutata dal runtime C.");
        var chars = new char[len];
        for (var i = 0; i < len; i++) chars[i] = (char)buf[i];
        return new string(chars);
    }

    /// <summary>Ricostruisce lo sketch da <see cref="Serialize"/> (formato non valido → throw).</summary>
    public void Load(string data)
    {
        if (data is null || data.Length < SerialHeaderLen)
            throw new ArgumentException("HLL.Load: dati troppo corti o non validi.");
        if (string.CompareOrdinal(data, 0, SerialMagic, 0, SerialMagic.Length) != 0)
            throw new ArgumentException("HLL.Load: magic non valido.");
        var p = (int)data[SerialMagic.Length];
        if (data[SerialMagic.Length + 1] != (char)HashId)
            throw new ArgumentException("HLL.Load: hash id diverso (formato incompatibile).");
        var m = 1 << Precision();
        if (p < MinPrecision || p > MaxPrecision || p != Precision())
            throw new ArgumentException($"HLL.Load: precisione {p} diversa da quella dello sketch ({Precision()}).");
        if (data.Length < SerialHeaderLen + m)
            throw new ArgumentException("HLL.Load: registri mancanti.");
        var bytes = new byte[SerialHeaderLen + m];
        for (var i = 0; i < bytes.Length; i++) bytes[i] = (byte)data[i];
        var next = CollectionsNative.HllDeserialize(bytes, (nuint)bytes.Length);
        if (next == IntPtr.Zero)
            throw new ArgumentException("HLL.Load: dati troppo corti o non validi.");
        var old = _handle;
        _handle = next;
        if (old != IntPtr.Zero) CollectionsNative.HllFree(old);
    }

    // ---- Contratto di hashing (identico a gmb_hll.c, calcolato nel runtime C) ----
    public static ulong HashVal(object? value)
    {
        switch (value)
        {
            case null:
                return CollectionsNative.HllHashNil();
            case bool b:
                return CollectionsNative.HllHashBool(b ? 1 : 0);
            case string s:
            {
                var bytes = Encoding.UTF8.GetBytes(s);
                return CollectionsNative.HllHashString(bytes, (nuint)bytes.Length);
            }
            case sbyte or byte or short or ushort or int or uint or long or ulong or float or double or decimal:
                return CollectionsNative.HllHashDouble(Convert.ToDouble(value));
            default:
            {
                var json = System.Text.Json.JsonSerializer.Serialize(value);
                var bytes = Encoding.UTF8.GetBytes(json);
                return CollectionsNative.HllHashOther(bytes, (nuint)bytes.Length);
            }
        }
    }

    public static ulong HashBytes(byte[] data)
        => CollectionsNative.HllHashBytes(data, (nuint)data.Length);
}
