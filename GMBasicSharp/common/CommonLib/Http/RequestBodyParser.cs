// FILE: CommonLib.Http.RequestBodyParser.cs
// Wrapper dei body parser HTTP del runtime C condiviso (`gmb_http_parse.c`):
// form-urlencoded e multipart/form-data (file con lunghezza binaria esplicita).

using System.Runtime.InteropServices;
using System.Text;

namespace CommonLib.Http;

/// <summary>
/// Parsing del corpo di richieste HTTP (application/x-www-form-urlencoded e
/// multipart/form-data). Le implementazioni vivono nel runtime C condiviso.
/// </summary>
public static class RequestBodyParser
{
    /// <summary>Parsa dati form URL-encoded dal corpo di una richiesta (es. "name=John&amp;age=30").</summary>
    public static Dictionary<string, string> ParseFormData(string body)
    {
        var result = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
        if (string.IsNullOrEmpty(body)) return result;
        if (HttpProtocolNative.FormParseBody(body, out var keysPtr, out var valsPtr, out var n) != 0)
            return result;
        try
        {
            for (var i = 0; i < n; i++)
            {
                var k = ReadString(keysPtr, i);
                var v = ReadString(valsPtr, i);
                result[k] = v;
            }
        }
        finally { HttpProtocolNative.FormFree(keysPtr, valsPtr, n); }
        return result;
    }

    /// <summary>
    /// Core UNICO di parsing del form body: gate sul Content-Type
    /// application/x-www-form-urlencoded e valori SEMPRE stringa.
    /// </summary>
    public static Dictionary<string, object?> ParseFormDictionary(string? contentType, string? body)
    {
        var result = new Dictionary<string, object?>(StringComparer.OrdinalIgnoreCase);
        if (string.IsNullOrEmpty(contentType)) return result;
        if (HttpProtocolNative.FormParse(body ?? "", contentType, out var keysPtr, out var valsPtr, out var n) != 0)
            return result;
        try
        {
            for (var i = 0; i < n; i++)
                result[ReadString(keysPtr, i)] = ReadString(valsPtr, i);
        }
        finally { HttpProtocolNative.FormFree(keysPtr, valsPtr, n); }
        return result;
    }

    /// <summary>Parsa una richiesta multipart/form-data. Null se il Content-Type non è multipart.</summary>
    public static HttpPostedData? ParseMultipartData(HttpRequest request)
    {
        if (!request.Headers.TryGetPropertyValue("Content-Type", out var contentTypeNode))
            return null;
        var contentType = contentTypeNode?.GetValue<string>() ?? string.Empty;

        var body = request.BodyBytes ?? [];
        var rc = HttpProtocolNative.MultipartParseBin(body, (nuint)body.Length, contentType,
            out var fnPtr, out var fvPtr, out var fvlPtr, out var nf,
            out var flnPtr, out var ffnPtr, out var ftPtr,
            out var fdPtr, out var fdlPtr, out var nfl);
        if (rc != 0) return null;
        try
        {
            var fields = new List<FormField>(nf);
            for (var i = 0; i < nf; i++)
            {
                var name = ReadString(fnPtr, i);
                var value = ReadBytesString(fvPtr, fvlPtr, i);
                fields.Add(new FormField(name, value));
            }
            var files = new List<FileField>(nfl);
            for (var i = 0; i < nfl; i++)
            {
                var name = ReadString(flnPtr, i);
                var fileName = ReadString(ffnPtr, i);
                var fileType = ReadString(ftPtr, i);
                var len = ReadLength(fdlPtr, i);
                var bytes = new byte[checked((int)len)];
                if (bytes.Length > 0)
                {
                    var ptr = Marshal.ReadIntPtr(fdPtr, i * IntPtr.Size);
                    if (ptr != IntPtr.Zero) Marshal.Copy(ptr, bytes, 0, bytes.Length);
                }
                files.Add(new FileField(name, fileName, fileType, bytes));
            }
            return new HttpPostedData(fields, files);
        }
        finally
        {
            HttpProtocolNative.MultipartFreeBin(fnPtr, fvPtr, fvlPtr, nf,
                flnPtr, ffnPtr, ftPtr, fdPtr, fdlPtr, nfl);
        }
    }

    private static string ReadString(IntPtr array, int index)
    {
        if (array == IntPtr.Zero) return string.Empty;
        var p = Marshal.ReadIntPtr(array, index * IntPtr.Size);
        return p == IntPtr.Zero ? string.Empty : Marshal.PtrToStringUTF8(p) ?? string.Empty;
    }

    private static ulong ReadLength(IntPtr array, int index)
    {
        if (array == IntPtr.Zero) return 0;
        return (ulong)Marshal.ReadIntPtr(array, index * IntPtr.Size).ToInt64();
    }

    private static string ReadBytesString(IntPtr dataArray, IntPtr lenArray, int index)
    {
        var len = ReadLength(lenArray, index);
        if (len == 0) return string.Empty;
        if (dataArray == IntPtr.Zero) return string.Empty;
        var p = Marshal.ReadIntPtr(dataArray, index * IntPtr.Size);
        if (p == IntPtr.Zero) return string.Empty;
        var bytes = new byte[checked((int)len)];
        Marshal.Copy(p, bytes, 0, bytes.Length);
        return Encoding.UTF8.GetString(bytes);
    }
}
