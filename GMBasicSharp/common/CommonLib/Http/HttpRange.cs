// FILE: CommonLib.Http.HttpRange.cs
// Range HTTP (RFC 9110 §14): parse e lettura della fetta delegati al runtime C
// condiviso (`gmb_http_parse_range` / `gmb_fs_read_slice_alloc`, §0bis).

using System;
using System.IO;
using System.Runtime.InteropServices;

namespace CommonLib.Http;

/// <summary>Esito del parse di un header <c>Range</c>.</summary>
public enum HttpRangeKind
{
    /// <summary>Nessun range utilizzabile (header assente, malformato o multi-range): corpo intero, 200.</summary>
    None,
    /// <summary>Range valido: <c>start..end</c> inclusivi, già clampati dentro il file.</summary>
    Valid,
    /// <summary>Non soddisfacibile: <c>start &gt;= total</c> → 416 con <c>Content-Range: bytes */total</c>.</summary>
    Unsatisfiable,
}

/// <summary>
/// Parse di <c>Range: bytes=…</c> e lettura della fetta. Stesse regole del runtime C
/// (<c>gmb_http_parse_range</c>): sono supportate le tre forme reali usate dai client
/// (<c>0-99</c>, <c>100-</c>, <c>-50</c>), il multi-range è rifiutato (corpo intero) e uno start
/// oltre la fine è "non soddisfacibile".
/// </summary>
public static class HttpRange
{
    public static HttpRangeKind Parse(string? header, long total, out long start, out long end)
    {
        start = 0;
        end = 0;
        var rc = HttpNative.ParseRange(header, total, out start, out end);
        return rc > 0 ? HttpRangeKind.Valid
             : rc < 0 ? HttpRangeKind.Unsatisfiable
             : HttpRangeKind.None;
    }

    /// <summary>Legge solo la fetta richiesta (I/O, allocazione e clamp nel runtime C).</summary>
    public static byte[] ReadSlice(string path, long start, long count)
    {
        var n = FileSystemUtilsNative.ReadSliceAlloc(path, start, count, out var ptr, out var len);
        if (n < 0)
        {
            if (ptr != IntPtr.Zero) FileSystemUtilsNative.Free(ptr);
            if (n == -2) throw new FileNotFoundException(FileSystemUtilsNative.ErrorText(22, path), path);
            throw new IOException(FileSystemUtilsNative.ErrorText(23, path));
        }
        try
        {
            var size = checked((int)len);
            if (size == 0 || ptr == IntPtr.Zero) return [];
            var result = new byte[size];
            Marshal.Copy(ptr, result, 0, size);
            return result;
        }
        finally { if (ptr != IntPtr.Zero) FileSystemUtilsNative.Free(ptr); }
    }
}
