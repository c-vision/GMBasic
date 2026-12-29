// FILE: CommonLib.Http.HttpRange.cs
// Range HTTP (RFC 9110 §14): parse e lettura della fetta delegati al runtime C
// condiviso (`gmb_http_parse_range` / `gmb_fsabi_read_slice`, §0bis).

using System;
using System.IO;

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

    /// <summary>Legge solo la fetta richiesta (I/O e clamp nel runtime C, nessuna copia del file intero).</summary>
    public static byte[] ReadSlice(string path, long start, long count)
    {
        if (count <= 0) return [];
        var buffer = new byte[checked((int)count)];
        var n = FileSystemUtilsNative.ReadSlice(path, start, count, buffer);
        if (n < 0)
        {
            if (n == -2) throw new FileNotFoundException(FileSystemUtilsNative.ErrorText(22, path), path);
            throw new IOException(FileSystemUtilsNative.ErrorText(23, path));
        }
        if (n == buffer.Length) return buffer;
        var trimmed = new byte[checked((int)n)];
        Array.Copy(buffer, trimmed, trimmed.Length);
        return trimmed;
    }
}
