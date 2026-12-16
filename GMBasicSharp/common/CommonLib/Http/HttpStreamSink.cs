// FILE: CommonLib.Http.HttpStreamSink.cs
// Framing HTTP in streaming (status line, header chunked, prefissi chunk): la logica di
// protocollo vive nel runtime C condiviso (`gmb_http_build_chunked_head`/`gmb_http_format_chunk_prefix`/
// `gmb_http_reason_phrase`). Qui resta solo il trasporto verso lo Stream del chiamante.

using System.Collections.Generic;
using System.IO;
using System.Runtime.InteropServices;
using System.Text;

namespace CommonLib.Http;

/// <summary>
/// Trasporto di una risposta in streaming. Lo stato (Begin/End una volta sola) è gestito qui,
/// così ogni trasporto scrive solo i propri byte.
/// </summary>
public abstract class HttpStreamSink
{
    private int _begun;
    private int _ended;

    /// <summary>True dopo il primo <see cref="Begin"/> (la risposta è già partita: header inviati).</summary>
    public bool Begun => System.Threading.Volatile.Read(ref _begun) != 0;

    /// <summary>True dopo <see cref="End"/> (framing chiuso).</summary>
    public bool Ended => System.Threading.Volatile.Read(ref _ended) != 0;

    /// <summary>Header di framing: li decide il trasporto, replicarli rompe il protocollo.</summary>
    protected static bool IsFramingHeader(string name)
        => HttpProtocolNative.IsFramingHeader(name) != 0;

    public void Begin(int status, string contentType, IReadOnlyList<KeyValuePair<string, string>> headers)
    {
        if (System.Threading.Interlocked.Exchange(ref _begun, 1) != 0) return;
        try { BeginCore(status, contentType, headers); }
        catch { /* client andato durante l'header: lo streaming resta "iniziato" (niente retry) */ }
    }

    public void Write(byte[] data, int offset, int count)
    {
        if (count <= 0) return;
        try { WriteCore(data, offset, count); }
        catch { /* client andato: le scritture successive sono no-op lato socket */ }
    }

    public void End()
    {
        if (System.Threading.Interlocked.Exchange(ref _ended, 1) != 0) return;
        try { EndCore(); }
        catch { }
    }

    protected abstract void BeginCore(int status, string contentType, IReadOnlyList<KeyValuePair<string, string>> headers);
    protected abstract void WriteCore(byte[] data, int offset, int count);
    protected abstract void EndCore();

    /// <summary>Frase di stato per la status-line (sorgente unica C).</summary>
    protected static string ReasonPhrase(int status)
    {
        var p = HttpProtocolNative.ReasonPhrase(status);
        return p == IntPtr.Zero ? "OK" : Marshal.PtrToStringUTF8(p) ?? "OK";
    }
}

/// <summary>
/// Streaming su un flusso HTTP/1.1 GREZZO (socket del server PCode, SslStream del server TLS):
/// il framing chunked è generato dal runtime C condiviso e scritto sullo Stream dal sink.
/// </summary>
public sealed class ChunkedStreamSink : HttpStreamSink
{
    private readonly Stream _stream;
    private readonly bool _keepAlive;
    private readonly object _lock = new();

    public ChunkedStreamSink(Stream stream, bool keepAlive = false)
    {
        _stream = stream;
        _keepAlive = keepAlive;
    }

    protected override void BeginCore(int status, string contentType, IReadOnlyList<KeyValuePair<string, string>> headers)
    {
        var count = headers?.Count ?? 0;
        var names = new IntPtr[count];
        var values = new IntPtr[count];
        var ptrs = new List<IntPtr>(count * 2);
        IntPtr headPtr = IntPtr.Zero;
        try
        {
            for (var i = 0; i < count; i++)
            {
                names[i] = Marshal.StringToCoTaskMemUTF8(headers![i].Key ?? "");
                values[i] = Marshal.StringToCoTaskMemUTF8(headers[i].Value ?? "");
                ptrs.Add(names[i]);
                ptrs.Add(values[i]);
            }
            headPtr = HttpProtocolNative.BuildChunkedHead(status, contentType ?? "",
                names, values, count, _keepAlive ? 1 : 0);
            if (headPtr == IntPtr.Zero) return;
            var text = Marshal.PtrToStringUTF8(headPtr) ?? string.Empty;
            var head = Encoding.ASCII.GetBytes(text);
            lock (_lock)
            {
                _stream.Write(head, 0, head.Length);
                _stream.Flush();
            }
        }
        finally
        {
            if (headPtr != IntPtr.Zero) HttpProtocolNative.WireFree(headPtr);
            foreach (var p in ptrs) Marshal.FreeCoTaskMem(p);
        }
    }

    protected override void WriteCore(byte[] data, int offset, int count)
    {
        var hdr = new byte[32];
        var n = HttpProtocolNative.FormatChunkPrefix((nuint)count, hdr, (nuint)hdr.Length);
        if (n <= 0) return;
        lock (_lock)
        {
            _stream.Write(hdr, 0, n);
            _stream.Write(data, offset, count);
            _stream.Write([(byte)'\r', (byte)'\n'], 0, 2);
            _stream.Flush();
        }
    }

    protected override void EndCore()
    {
        var end = new byte[32];
        var n = HttpProtocolNative.FormatChunkPrefix(0, end, (nuint)end.Length);
        if (n <= 0) return;
        lock (_lock)
        {
            _stream.Write(end, 0, n);
            _stream.Write([(byte)'\r', (byte)'\n'], 0, 2);
            _stream.Flush();
        }
    }
}

/// <summary>
/// Sink "ambient" del thread che esegue il DISPATCH di una richiesta.
/// </summary>
public static class HttpStreamAmbient
{
    [System.ThreadStatic] private static HttpStreamSink? _current;

    /// <summary>Trasporto corrente del thread (null fuori da un dispatch HTTP).</summary>
    public static HttpStreamSink? Current => _current;

    /// <summary>Rende <paramref name="sink"/> il trasporto corrente del thread fino al Dispose.</summary>
    public static System.IDisposable Use(HttpStreamSink? sink)
    {
        var prev = _current;
        _current = sink;
        return new Scope(prev);
    }

    private sealed class Scope : System.IDisposable
    {
        private readonly HttpStreamSink? _prev;
        public Scope(HttpStreamSink? prev) => _prev = prev;
        public void Dispose() => _current = _prev;
    }
}
