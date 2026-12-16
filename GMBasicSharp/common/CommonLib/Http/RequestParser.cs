// FILE: CommonLib.Http.RequestParser.cs
// Wrapper del parser HTTP/1.1 incrementale del runtime C condiviso (`gmb_http_parse.c`).
// La macchina a stati (request line, header, body, keep-alive) vive nel C (§0bis).

using System.Buffers;
using System.Runtime.InteropServices;
using System.Text;
using System.Text.Json.Nodes;

namespace CommonLib.Http;

/// <summary>Stati del parser HTTP durante l'analisi incrementale di una richiesta.</summary>
public enum ParsingState
{
    /// <summary>In attesa della request line (es. "GET /path HTTP/1.1").</summary>
    RequestLine,
    /// <summary>In attesa degli header HTTP (fino al CRLF doppio).</summary>
    Headers,
    /// <summary>In attesa del corpo (in base al Content-Length).</summary>
    Body,
    /// <summary>Richiesta completamente parsata e pronta.</summary>
    Complete,
    /// <summary>Richiesta malformata — parser in stato di errore.</summary>
    Invalid
}

/// <summary>
/// Parser HTTP/1.1 incrementale: delega al kernel C condiviso
/// (`gmb_http_parser_*`). Supporta request line, header e body con Content-Length.
/// </summary>
public sealed class HttpRequestParser : IDisposable
{
    private IntPtr _handle;

    public HttpRequestParser()
    {
        _handle = HttpProtocolNative.ParserNew();
        if (_handle == IntPtr.Zero)
            throw new InvalidOperationException("HTTP parser: allocazione del parser C fallita");
    }

    ~HttpRequestParser() => Dispose(false);

    /// <summary>Stato corrente del parser nella macchina a stati.</summary>
    public ParsingState State
    {
        get
        {
            if (_handle == IntPtr.Zero) return ParsingState.Invalid;
            return FromC(HttpProtocolNative.ParserState(_handle));
        }
    }

    /// <summary>Fornisce un buffer di byte al parser per l'analisi incrementale.</summary>
    public bool Parse(ref ReadOnlySequence<byte> buffer)
    {
        if (_handle == IntPtr.Zero) return false;
        var lenLong = buffer.Length;
        if (lenLong <= 0) return State == ParsingState.Complete;
        if (lenLong > int.MaxValue) throw new InvalidOperationException("HTTP parser: buffer troppo grande");
        var len = (int)lenLong;
        var data = new byte[len];
        buffer.CopyTo(data);
        var rc = HttpProtocolNative.ParserFeed(_handle, data, (nuint)len, out var consumed);
        if (consumed > 0) buffer = buffer.Slice((long)consumed);
        if (rc < 0) return false;
        return rc == 1;
    }

    /// <summary>Ottiene la richiesta parsata e resetta lo stato per la prossima richiesta (keep-alive).</summary>
    public HttpRequest GetCompletedRequest()
    {
        if (_handle == IntPtr.Zero) return new HttpRequest();
        if (HttpProtocolNative.ParserTake(_handle, out var parsed) == 0) return new HttpRequest();
        try
        {
            var query = new JsonObject();
            for (var i = 0; i < parsed.QueryCount; i++)
            {
                var k = ReadString(parsed.QueryKeys, i);
                var v = ReadString(parsed.QueryVals, i);
                query[k] = v;
            }
            var headers = new JsonObject();
            for (var i = 0; i < parsed.HeaderCount; i++)
            {
                var k = ReadString(parsed.HeaderNames, i);
                var v = ReadString(parsed.HeaderValues, i);
                headers[k] = v;
            }
            var bodyBytes = new byte[checked((int)parsed.BodyLen)];
            if (bodyBytes.Length > 0 && parsed.Body != IntPtr.Zero)
                Marshal.Copy(parsed.Body, bodyBytes, 0, bodyBytes.Length);
            return new HttpRequest
            {
                Method = StringOf(parsed.Method),
                Path = StringOf(parsed.Path),
                Query = query,
                QueryString = StringOf(parsed.QueryString),
                Headers = headers,
                BodyBytes = bodyBytes,
                Body = Encoding.UTF8.GetString(bodyBytes)
            };
        }
        finally
        {
            HttpProtocolNative.ParsedRequestFree(ref parsed);
        }
    }

    /// <summary>Resetta il parser per gestire una nuova richiesta (keep-alive HTTP).</summary>
    public void Reset()
    {
        if (_handle == IntPtr.Zero) return;
        HttpProtocolNative.ParserReset(_handle);
    }

    public void Dispose()
    {
        Dispose(true);
        GC.SuppressFinalize(this);
    }

    private void Dispose(bool disposing)
    {
        var h = _handle;
        _handle = IntPtr.Zero;
        if (h != IntPtr.Zero) HttpProtocolNative.ParserFree(h);
    }

    private static string StringOf(IntPtr p)
        => p == IntPtr.Zero ? string.Empty : Marshal.PtrToStringUTF8(p) ?? string.Empty;

    private static string ReadString(IntPtr array, int index)
    {
        if (array == IntPtr.Zero) return string.Empty;
        return StringOf(Marshal.ReadIntPtr(array, index * IntPtr.Size));
    }

    private static ParsingState FromC(int state) => state switch
    {
        0 => ParsingState.RequestLine,
        1 => ParsingState.Headers,
        2 => ParsingState.Body,
        3 => ParsingState.Complete,
        4 => ParsingState.Invalid,
        _ => ParsingState.Invalid,
    };
}
