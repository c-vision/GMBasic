// FILE: CommonLib.WebEncoding.cs
// Core di encoding condiviso: delega a `gmb_html_encode`/`gmb_url_encode`/`gmb_js_encode`
// del runtime C (`gmb_encoding.c`), sorgente unica con VM/C e C99Native (§0bis).

namespace CommonLib;

/// <summary>
/// Core di encoding condiviso: HTML-encode (set OWASP minimal), URL percent-encode RFC 3986
/// e JS string-encode. Le implementazioni vivono nel runtime C condiviso.
/// </summary>
public static class WebEncoding
{
    /// <summary>HTML-encode (OWASP minimal set): &amp; &lt; &gt; &quot; &#39;. Gli altri
    /// caratteri passano invariati (inclusi i non-ASCII UTF-8). Input vuoto/null → "".</summary>
    public static string CoreHtmlEncode(string value)
        => WebEncodingNative.HtmlEncode(value ?? string.Empty);

    /// <summary>URL percent-encode RFC 3986 (unreserved A-Za-z0-9-._~ conservati, %HH maiuscolo,
    /// input UTF-8) — stessa funzione di `gmb_url_encode`.</summary>
    public static string CoreUrlEncode(string value)
        => WebEncodingNative.UrlEncode(value ?? string.Empty);

    /// <summary>JS string-encode per literal a doppi apici: escape di \ " ' e controlli C0
    /// + U+2028/U+2029; non-ASCII invariati — stessa funzione di `gmb_js_encode`.</summary>
    public static string CoreJsEncode(string value)
        => WebEncodingNative.JsEncode(value ?? string.Empty);
}
