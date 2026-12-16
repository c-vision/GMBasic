// FILE: CommonLib.Http.HttpClientHelper.cs
// Client HTTP — bridge del client condiviso del runtime C (`gmb_net_http_request_url`):
// opzioni, header/preset, auth, proxy, TLS/pin, redirect e cookie vivono in `gmb_network.c`,
// la stessa sorgente delle gambe VM/C e C99Native. Qui restano l'API pubblica CommonLib,
// `FetchResult` e il marshalling delle `HttpOptions`.

using System.Net;
using System.Runtime.InteropServices;
using System.Text;
using System.Text.Json.Nodes;

namespace CommonLib.Http;

/// <summary>Risultato di un'operazione FETCH HTTP.
/// Contiene codice di stato, corpo (stringa e byte[]), header della risposta
/// e un eventuale messaggio di errore se la richiesta è fallita.</summary>
public sealed class FetchResult
{
    /// <summary>Codice di stato HTTP (200 per OK, 404 per Not Found, ecc.). 0 se errore.</summary>
    public int StatusCode { get; init; }
    public bool IsSuccess => StatusCode >= 200 && StatusCode < 300;

    /// <summary>Corpo della risposta come stringa. Vuoto se la richiesta è fallita.</summary>
    public string Body { get; init; } = string.Empty;

    /// <summary>Corpo della risposta come byte[], per dati binari.</summary>
    public byte[] BodyBytes { get; init; } = [];

    /// <summary>Dimensione in byte del corpo (BodyBytes.Length), come dichiarato dal server
    /// quando disponibile. Parità 4 backend: il runtime C semina la chiave "ContentLength"
    /// col conteggio byte del body (gmb_http_fetchresult_seed).</summary>
    public long ContentLength => BodyBytes.Length;

    /// <summary>Header della risposta come oggetto JSON.</summary>
    public JsonObject Headers { get; init; } = new();

    /// <summary>URL effettivo della risposta finale (dopo eventuali redirect seguiti). Uguale
    /// all'URL richiesto se non ci sono stati redirect.</summary>
    public string Url { get; init; } = string.Empty;

    /// <summary>Messaggio di errore se la richiesta è fallita. Stringa vuota se OK.</summary>
    public string ErrorMessage { get; init; } = string.Empty;

    /// <summary>
    /// Salva il corpo della risposta (BodyBytes) su file a blocchi, risparmiando memoria.
    /// </summary>
    /// <param name="path">Il percorso del file di destinazione.</param>
    public void SaveToFile(string path)
    {
        System.IO.File.WriteAllBytes(path, BodyBytes ?? System.Array.Empty<byte>());
    }
}

/// <summary>
/// Client HTTP centralizzato: esegue le richieste tramite il motore condiviso C
/// (`gmb_net_http_request_url`, libcurl/OpenSSL). Con `UseCookies` mantiene il proprio
/// CookieContainer per istanza; con `CookieJar` usa il jar dedicato indicato.
/// </summary>
public sealed class HttpClientHelper
{
    private readonly CookieContainer _cookies = new();

    /// <summary>Esegue una richiesta HTTP/HTTPS asincrona.</summary>
    public async Task<FetchResult> PerformRequestAsync(
        string url, HttpOptions options, CancellationToken cancellationToken = default)
    {
        cancellationToken.ThrowIfCancellationRequested();
        try
        {
            return await Task.Run(() => PerformSync(url, options, cancellationToken),
                cancellationToken).ConfigureAwait(false);
        }
        catch (OperationCanceledException) when (cancellationToken.IsCancellationRequested)
        {
            throw;
        }
        catch (Exception ex)
        {
            var message = ex.InnerException is not null
                ? $"{ex.Message} ({ex.InnerException.Message})" : ex.Message;
            return new FetchResult { StatusCode = 0, ErrorMessage = message, Url = url };
        }
    }

    private FetchResult PerformSync(string url, HttpOptions options, CancellationToken ct)
    {
        ct.ThrowIfCancellationRequested();
        var uri = new Uri(url, UriKind.Absolute);
        var cookieJar = options.CookieJar is not null
            ? options.CookieJar.Container
            : (options.UseCookies ? _cookies : null);

        var strings = new List<IntPtr>();
        IntPtr bodyPtr = IntPtr.Zero;
        IntPtr headerNamesPtr = IntPtr.Zero;
        IntPtr headerValuesPtr = IntPtr.Zero;
        var payload = options.Body switch
        {
            byte[] bytes => bytes,
            null => null,
            _ => Encoding.UTF8.GetBytes(options.Body.ToString() ?? "")
        };
        try
        {
            IntPtr AllocUtf8(string? value)
            {
                if (string.IsNullOrEmpty(value)) return IntPtr.Zero;
                var p = Marshal.StringToCoTaskMemUTF8(value);
                strings.Add(p);
                return p;
            }

            var headerNames = new List<string>();
            var headerValues = new List<string>();
            var contentType = options.Headers.ContentType;
            foreach (var kv in options.Headers.GetAll())
            {
                if (kv.Key.Equals("Content-Type", StringComparison.OrdinalIgnoreCase)) continue;
                headerNames.Add(kv.Key);
                headerValues.Add(kv.Value);
            }
            if (options.Body is not null && !string.IsNullOrEmpty(contentType))
            {
                headerNames.Add("Content-Type");
                headerValues.Add(contentType);
            }

            var count = headerNames.Count;
            if (count > 0)
            {
                headerNamesPtr = Marshal.AllocHGlobal(IntPtr.Size * count);
                headerValuesPtr = Marshal.AllocHGlobal(IntPtr.Size * count);
                for (var i = 0; i < count; i++)
                {
                    Marshal.WriteIntPtr(headerNamesPtr, i * IntPtr.Size, AllocUtf8(headerNames[i]));
                    Marshal.WriteIntPtr(headerValuesPtr, i * IntPtr.Size, AllocUtf8(headerValues[i]));
                }
            }

            if (payload is not null)
            {
                bodyPtr = Marshal.AllocHGlobal(Math.Max(1, payload.Length));
                if (payload.Length > 0) Marshal.Copy(payload, 0, bodyPtr, payload.Length);
            }

            var cookieHeader = cookieJar?.GetCookieHeader(uri);
            var native = new HttpNative.Options
            {
                Method = AllocUtf8(string.IsNullOrEmpty(options.Method) ? "GET" : options.Method),
                Body = bodyPtr,
                BodyLen = payload is null ? 0UL : (ulong)payload.Length,
                HeaderNames = headerNamesPtr,
                HeaderValues = headerValuesPtr,
                HeaderCount = count,
                TimeoutMs = options.Timeout > 0 ? options.Timeout : 30000,
                UseCookies = 0,
                Username = AllocUtf8(options.Username),
                Password = AllocUtf8(options.Password),
                BearerToken = AllocUtf8(options.BearerToken),
                ProxyUrl = AllocUtf8(options.ProxyUrl),
                ProxyUsername = AllocUtf8(options.ProxyUsername),
                ProxyPassword = AllocUtf8(options.ProxyPassword),
                ClientCertPath = AllocUtf8(options.ClientCertificatePath),
                ClientCertPassword = AllocUtf8(options.ClientCertificatePassword),
                AllowRedirects = options.AllowRedirects ? 1 : 0,
                MaxRedirects = Math.Max(1, options.MaxRedirects),
                AllowInsecureSsl = options.AllowInsecureSSL ? 1 : 0,
                BrowserPreset = AllocUtf8(options.BrowserPreset),
                PinnedCertSha256 = AllocUtf8(options.PinnedCertificateSha256),
                CookieHeader = AllocUtf8(cookieHeader),
            };

            var rc = HttpNative.Request(url, ref native, out var status, out var bodyPtrOut,
                out var bodyLen, out var errorPtr, out var headersPtr, out var urlPtr);
            try
            {
                ct.ThrowIfCancellationRequested();
                var error = errorPtr == IntPtr.Zero ? "" : Marshal.PtrToStringUTF8(errorPtr) ?? "";
                if (rc != 0)
                {
                    return new FetchResult
                    {
                        StatusCode = 0,
                        ErrorMessage = string.IsNullOrEmpty(error) ? "HTTP request failed" : error,
                        Url = url
                    };
                }

                var bodyBytes = new byte[bodyLen];
                if (bodyLen > 0 && bodyPtrOut != IntPtr.Zero)
                    Marshal.Copy(bodyPtrOut, bodyBytes, 0, checked((int)bodyLen));

                var rawHeaders = headersPtr == IntPtr.Zero ? "" : Marshal.PtrToStringUTF8(headersPtr) ?? "";
                var headers = ParseHeaders(rawHeaders);
                if (cookieJar is not null)
                {
                    var cookieUri = uri;
                    var finalUrl = urlPtr == IntPtr.Zero ? "" : Marshal.PtrToStringUTF8(urlPtr) ?? "";
                    if (!string.IsNullOrEmpty(finalUrl) && Uri.TryCreate(finalUrl, UriKind.Absolute, out var fu))
                        cookieUri = fu;
                    CaptureCookies(cookieJar, cookieUri, rawHeaders);
                }
                var effectiveUrl = urlPtr == IntPtr.Zero ? "" : Marshal.PtrToStringUTF8(urlPtr) ?? "";
                return new FetchResult
                {
                    StatusCode = status,
                    BodyBytes = bodyBytes,
                    Body = Encoding.UTF8.GetString(bodyBytes),
                    Headers = headers,
                    Url = string.IsNullOrEmpty(effectiveUrl) ? url : effectiveUrl,
                    ErrorMessage = error
                };
            }
            finally
            {
                if (bodyPtrOut != IntPtr.Zero) HttpNative.Free(bodyPtrOut);
                if (errorPtr != IntPtr.Zero) HttpNative.Free(errorPtr);
                if (headersPtr != IntPtr.Zero) HttpNative.Free(headersPtr);
                if (urlPtr != IntPtr.Zero) HttpNative.Free(urlPtr);
            }
        }
        finally
        {
            foreach (var p in strings) Marshal.FreeCoTaskMem(p);
            if (bodyPtr != IntPtr.Zero) Marshal.FreeHGlobal(bodyPtr);
            if (headerNamesPtr != IntPtr.Zero) Marshal.FreeHGlobal(headerNamesPtr);
            if (headerValuesPtr != IntPtr.Zero) Marshal.FreeHGlobal(headerValuesPtr);
        }
    }

    private static JsonObject ParseHeaders(string raw)
    {
        var headers = new JsonObject();
        var grouped = new Dictionary<string, List<string>>(StringComparer.OrdinalIgnoreCase);
        var order = new List<string>();
        foreach (var line in raw.Split('\n'))
        {
            var l = line.TrimEnd('\r');
            if (l.Length == 0) continue;
            var colon = l.IndexOf(':');
            if (colon <= 0) continue;
            var name = l[..colon].Trim();
            var value = l[(colon + 1)..].Trim();
            if (!grouped.TryGetValue(name, out var values))
            {
                values = [];
                grouped[name] = values;
                order.Add(name);
            }
            values.Add(value);
        }
        foreach (var name in order)
            headers[name] = string.Join(", ", grouped[name]);
        return headers;
    }

    private static void CaptureCookies(CookieContainer jar, Uri uri, string raw)
    {
        foreach (var line in raw.Split('\n'))
        {
            var l = line.TrimEnd('\r');
            if (l.Length == 0) continue;
            var colon = l.IndexOf(':');
            if (colon <= 0) continue;
            var name = l[..colon].Trim();
            if (!name.Equals("Set-Cookie", StringComparison.OrdinalIgnoreCase)) continue;
            var value = l[(colon + 1)..].Trim();
            if (value.Length == 0) continue;
            try { jar.SetCookies(uri, value); } catch { /* malformed Set-Cookie: ignora */ }
        }
    }
}
