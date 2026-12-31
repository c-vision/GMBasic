// FILE: CommonLib.RandomRecordCodec.cs
// Codec dei RECORD di un file RANDOM (PUT/GET #n, rec, <UDT>): layout canonico packed
// little-endian e codec vivono nel runtime C condiviso (`gmb_record.c`, via
// RandomRecordNative.cs), unica sorgente anche per VM/C e C99Native. Qui resta l'associazione
// Stream → LEN (ConditionalWeakTable) e l'orchestrazione Stream di Put/Get.

using System;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;

namespace CommonLib;

public static class RandomRecordCodec
{
    public const int DefaultRecordLength = 128;

    /// <summary>Errore BASIC 59 "Bad record length": il layout dell'UDT supera LEN.</summary>
    public const int BadRecordLengthError = 59;
    public static string BadRecordLengthMessage => RandomRecordNative.ErrorText(1);

    private static readonly ConditionalWeakTable<Stream, StrongBox<int>> RecordLengths = new();

    /// <summary>Marca lo stream come file RANDOM con record da <paramref name="recordLength"/> byte
    /// (&lt;= 0 → default 128). Chiamato da OPEN … FOR RANDOM.</summary>
    public static void MarkRandom(Stream stream, long recordLength)
    {
        var len = RandomRecordNative.MarkLen(recordLength);
        RecordLengths.AddOrUpdate(stream, new StrongBox<int>(len));
    }

    public static bool IsRandom(Stream? stream) => stream is not null && RecordLengths.TryGetValue(stream, out _);

    /// <summary>Scompone il descrittore "nome:token;nome:token" in nomi e token concatenati.</summary>
    public static (string[] Names, string Tokens) ParseDescriptor(string descriptor)
    {
        if (RandomRecordNative.ParseDescriptor(descriptor, out var namesPtr, out var tokensPtr, out var count) != 0)
            return (Array.Empty<string>(), string.Empty);
        try
        {
            var names = new string[count];
            for (var i = 0; i < count; i++)
            {
                var p = Marshal.ReadIntPtr(namesPtr, i * IntPtr.Size);
                names[i] = p == IntPtr.Zero ? string.Empty : Marshal.PtrToStringUTF8(p) ?? string.Empty;
            }
            var tokens = tokensPtr == IntPtr.Zero ? string.Empty : Marshal.PtrToStringUTF8(tokensPtr) ?? string.Empty;
            return (names, tokens);
        }
        finally
        {
            RandomRecordNative.FreeDescriptor(namesPtr, count, tokensPtr);
        }
    }

    /// <summary>Larghezza in byte del layout descritto da <paramref name="tokens"/>.</summary>
    public static int RecordSize(string tokens)
        => checked((int)RandomRecordNative.RecordSize(tokens));

    private static double ToDouble(object? v) => v switch
    {
        null => 0.0,
        double d => d,
        bool b => RandomRecordNative.BoolToDouble(b ? 1 : 0),
        string s => RandomRecordNative.StringToDouble(s),
        _ => Convert.ToDouble(v, System.Globalization.CultureInfo.InvariantCulture),
    };

    /// <summary>Codifica i valori nel buffer di un record da <paramref name="recordLength"/> byte.</summary>
    public static byte[] Encode(string tokens, IReadOnlyList<object?> values, int recordLength)
    {
        var buf = new byte[recordLength];
        var n = values.Count;
        var arr = new RandomRecordNative.RecValue[n];
        var allocs = new IntPtr[n];
        try
        {
            for (var i = 0; i < n; i++)
            {
                var v = values[i];
                var d = ToDouble(v);
                arr[i].D = d;
                arr[i].I = v is long lv ? lv : (long)d;
                var text = v?.ToString() ?? string.Empty;
                if (text.Length > 0)
                {
                    allocs[i] = Marshal.StringToCoTaskMemUTF8(text);
                    arr[i].S = allocs[i];
                }
            }
            RandomRecordNative.Encode(tokens, arr, n, buf, recordLength);
        }
        finally
        {
            for (var i = 0; i < n; i++)
                if (allocs[i] != IntPtr.Zero) Marshal.FreeCoTaskMem(allocs[i]);
        }
        return buf;
    }

    /// <summary>Decodifica un record: numeri come <c>double</c> (LONG come <c>long</c>), STRING * N come <c>string</c>.</summary>
    public static object?[] Decode(string tokens, byte[] rec)
    {
        if (RandomRecordNative.Decode(tokens, rec, rec.Length, out var outPtr, out var count) != 0 || outPtr == IntPtr.Zero)
            return Array.Empty<object?>();
        try
        {
            var result = new object?[count];
            var size = Marshal.SizeOf<RandomRecordNative.RecOut>();
            for (var i = 0; i < count; i++)
            {
                var o = Marshal.PtrToStructure<RandomRecordNative.RecOut>(IntPtr.Add(outPtr, i * size));
                result[i] = o.Kind switch
                {
                    1 => o.I,
                    2 => o.S == IntPtr.Zero ? string.Empty : Marshal.PtrToStringUTF8(o.S) ?? string.Empty,
                    _ => o.D,
                };
            }
            return result;
        }
        finally
        {
            RandomRecordNative.FreeOut(outPtr, count);
        }
    }

    /// <summary>PUT: scrive il record. Ritorna 0 ok, -1 stream non RANDOM, -2 layout &gt; LEN.</summary>
    public static int Put(Stream stream, long record, string tokens, IReadOnlyList<object?> values)
    {
        if (!RecordLengths.TryGetValue(stream, out var box)) return -1;
        var recLen = box.Value;
        if (RandomRecordNative.CheckLen(tokens, recLen) != 0) return -2;
        var buf = Encode(tokens, values, recLen);
        if (RandomRecordNative.SeekOffset(record, recLen, out var offset) > 0)
            stream.Seek(offset, SeekOrigin.Begin);
        stream.Write(buf, 0, buf.Length);
        stream.Flush();
        return 0;
    }

    /// <summary>GET: legge il record. Ritorna 0 ok, -1 stream non RANDOM, -2 layout &gt; LEN.</summary>
    public static int Get(Stream stream, long record, string tokens, out object?[] values)
    {
        values = Array.Empty<object?>();
        if (!RecordLengths.TryGetValue(stream, out var box)) return -1;
        var recLen = box.Value;
        if (RandomRecordNative.CheckLen(tokens, recLen) != 0) return -2;
        if (RandomRecordNative.SeekOffset(record, recLen, out var offset) > 0)
            stream.Seek(offset, SeekOrigin.Begin);
        var buf = new byte[recLen];
        var got = 0;
        while (got < recLen)
        {
            var r = stream.Read(buf, got, recLen - got);
            if (r <= 0) break;
            got += r;
        }
        values = Decode(tokens, buf);
        return 0;
    }
}
