// FILE: CommonLib.Http.HttpCompression.cs
// Negoziazione e applicazione di Content-Encoding (br/gzip): delega alle funzioni C
// condivise gmb_http_pick_encoding / gmb_http_ctype_is_compressible /
// gmb_http_compress_body (gmb_network.c), le stesse usate dal server VM/C e C99Native.

using System;
using System.Runtime.InteropServices;

namespace CommonLib.Http;

/// <summary>Negoziazione e applicazione di Content-Encoding (br/gzip) sulle risposte.</summary>
public static class HttpCompression
{
    /// <summary>Codifica scelta ("br" | "gzip") o null se il client non ne offre/utilizza nessuna.</summary>
    public static string? PickEncoding(string? acceptEncoding)
    {
        if (string.IsNullOrWhiteSpace(acceptEncoding)) return null;
        var ptr = HttpNative.PickEncoding(acceptEncoding);
        if (ptr == IntPtr.Zero) return null;
        return Marshal.PtrToStringUTF8(ptr);
    }

    /// <summary>Il tipo di contenuto merita compressione? (testo/JSON/SVG/JS/XML)</summary>
    public static bool IsCompressible(string? contentType)
        => !string.IsNullOrEmpty(contentType) && HttpNative.IsCompressible(contentType) != 0;

    /// <summary>Comprime con l'algoritmo indicato ("br" o "gzip").</summary>
    public static byte[] Encode(string algo, byte[] data)
    {
        var bytes = data ?? [];
        if (HttpNative.EncodeBody(algo ?? "", bytes, (ulong)bytes.Length,
                out var outPtr, out var outLen) == 0 || outPtr == IntPtr.Zero)
            return [];
        try
        {
            var result = new byte[checked((int)outLen)];
            if (result.Length > 0) Marshal.Copy(outPtr, result, 0, result.Length);
            return result;
        }
        finally { HttpNative.Free(outPtr); }
    }
}
