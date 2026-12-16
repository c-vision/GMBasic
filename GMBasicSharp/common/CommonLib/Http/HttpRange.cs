// FILE: CommonLib.Http.HttpRange.cs
// Range HTTP (RFC 9110 §14): il parse è delegato a gmb_http_parse_range del runtime C
// condiviso (§0bis). ReadSlice resta I/O managed (nessuna logica di protocollo duplicata).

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
        if (string.IsNullOrEmpty(header) || total <= 0) return HttpRangeKind.None;
        var rc = HttpNative.ParseRange(header, total, out start, out end);
        return rc > 0 ? HttpRangeKind.Valid
             : rc < 0 ? HttpRangeKind.Unsatisfiable
             : HttpRangeKind.None;
    }

    /// <summary>Legge solo la fetta richiesta (nessuna copia del file intero in memoria).</summary>
    public static byte[] ReadSlice(string path, long start, long count)
    {
        if (count <= 0) return [];
        var buffer = new byte[count];
        using var fs = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.Read, 64 * 1024);
        if (start > 0) fs.Seek(start, SeekOrigin.Begin);
        var read = 0;
        while (read < buffer.Length)
        {
            var n = fs.Read(buffer, read, buffer.Length - read);
            if (n <= 0) break;
            read += n;
        }
        if (read == buffer.Length) return buffer;
        var trimmed = new byte[read];
        Array.Copy(buffer, trimmed, read);
        return trimmed;
    }
}
