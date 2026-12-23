/* gmb_network_flat.c — inoltro puro al client HTTP del runtime C condiviso. */
#include "gmb_network_flat.h"
#include "gmb_network.h"
#include <stdlib.h>
#include <string.h>

/* Confronto ASCII case-insensitive dei nomi header (stessa regola di HttpHeaders:
 * dictionary case-insensitive; evita dipendenze da strcasecmp su Windows). */
static int ntf_header_ieq(const char* a, const char* b)
{
    if (!a || !b) return 0;
    for (; *a && *b; a++, b++)
    {
        unsigned char ca = (unsigned char)*a, cb = (unsigned char)*b;
        if (ca >= 'A' && ca <= 'Z') ca = (unsigned char)(ca + 32);
        if (cb >= 'A' && cb <= 'Z') cb = (unsigned char)(cb + 32);
        if (ca != cb) return 0;
    }
    return *a == '\0' && *b == '\0';
}

/* URL absolute per il client HTTP comune: http:// o https://, host non vuoto, niente
 * spazi/controlli. Prima la validazione era il `new Uri(url, UriKind.Absolute)` managed. */
static int ntf_url_ok(const char* url)
{
    if (!url || !*url) return 0;
    int https;
    if (strncmp(url, "http://", 7) == 0) https = 0;
    else if (strncmp(url, "https://", 8) == 0) https = 1;
    else return 0;
    const char* host = url + (https ? 8 : 7);
    if (!*host || *host == '/') return 0;
    for (const unsigned char* p = (const unsigned char*)url; *p; p++)
        if (*p <= 0x20 || *p == 0x7f) return 0;
    return 1;
}

int gmb_ntf_request(const char* url, const gmb_ntf_options_t* o,
                    int* out_status, void** out_body, uint64_t* out_body_len,
                    char** out_error, char** out_headers, char** out_url)
{
    if (!ntf_url_ok(url))
    {
        if (out_status) *out_status = 0;
        if (out_body) *out_body = NULL;
        if (out_body_len) *out_body_len = 0;
        if (out_error) *out_error = strdup("Invalid URL: absolute http:// or https:// required");
        if (out_headers) *out_headers = NULL;
        if (out_url) *out_url = NULL;
        return -1;
    }
    gmb_net_http_options_t opts;
    memset(&opts, 0, sizeof opts);
    const char* const* hnames = o ? o->header_names : NULL;
    const char* const* hvalues = o ? o->header_values : NULL;
    int hcount = o ? o->header_count : 0;
    const char** filtered_names = NULL;
    const char** filtered_values = NULL;
    if (o)
    {
        opts.method = o->method;
        opts.body = (const char*)o->body;
        opts.body_len = (size_t)o->body_len;
        opts.timeout_ms = (long)o->timeout_ms;
        opts.use_cookies = o->use_cookies;
        opts.username = o->username;
        opts.password = o->password;
        opts.bearer_token = o->bearer_token;
        opts.proxy_url = o->proxy_url;
        opts.proxy_username = o->proxy_username;
        opts.proxy_password = o->proxy_password;
        opts.client_cert_path = o->client_cert_path;
        opts.client_cert_password = o->client_cert_password;
        opts.allow_redirects = o->allow_redirects;
        /* CommonLib HttpOptions.MaxRedirects: clamp >=1 (la richiesta segue almeno un redirect,
         * anche con 0/negativo). Resta qui nell'ABI flat: il core C mantiene il default 10. */
        opts.max_redirects = o->max_redirects < 1 ? 1 : o->max_redirects;
        opts.allow_insecure_ssl = o->allow_insecure_ssl;
        opts.browser_preset = o->browser_preset;
        opts.pinned_cert_sha256 = o->pinned_cert_sha256;
        opts.cookie_header = o->cookie_header;

        /* Policy Content-Type del client CommonLib (prima in HttpClientHelper):
         * l'header esplicito viene rimosso dalla posizione originale e riaggiunto in coda
         * SOLO se c'e' un body (o->body non null) e il valore non e' vuoto. */
        if (hcount > 0 && hnames && hvalues)
        {
            const char* content_type = NULL;
            int has_ct = 0;
            for (int i = 0; i < hcount; i++)
            {
                if (hnames[i] && ntf_header_ieq(hnames[i], "Content-Type"))
                {
                    content_type = hvalues[i];
                    has_ct = 1;
                    break;
                }
            }
            if (has_ct)
            {
                filtered_names = (const char**)malloc((size_t)(hcount + 1) * sizeof(*filtered_names));
                filtered_values = (const char**)malloc((size_t)(hcount + 1) * sizeof(*filtered_values));
                if (filtered_names && filtered_values)
                {
                    int n = 0;
                    for (int i = 0; i < hcount; i++)
                    {
                        if (hnames[i] && ntf_header_ieq(hnames[i], "Content-Type")) continue;
                        filtered_names[n] = hnames[i];
                        filtered_values[n] = hvalues[i];
                        n++;
                    }
                    if (o->body && content_type && *content_type)
                    {
                        filtered_names[n] = "Content-Type";
                        filtered_values[n] = content_type;
                        n++;
                    }
                    hnames = filtered_names;
                    hvalues = filtered_values;
                    hcount = n;
                }
                else
                {
                    free(filtered_names);
                    free(filtered_values);
                    filtered_names = NULL;
                    filtered_values = NULL;
                }
            }
        }
    }
    opts.header_names = (const char**)hnames;
    opts.header_values = (const char**)hvalues;
    opts.header_count = hcount;

    char* body = NULL;
    size_t body_len = 0;
    int rc = gmb_net_http_request_url(url, o ? &opts : NULL, out_status,
                                      &body, &body_len, out_error, out_headers, out_url);
    /* Garanzie del client CommonLib: su errore c'e' sempre un messaggio; su successo
     * c'e' sempre l'URL finale (fallback all'URL richiesto se il core non lo compila). */
    if (out_error && rc != 0 && (!*out_error || !**out_error))
    {
        if (*out_error) free(*out_error);
        *out_error = strdup("HTTP request failed");
    }
    if (out_url && rc == 0 && (!*out_url || !**out_url))
    {
        if (*out_url) free(*out_url);
        *out_url = strdup(url ? url : "");
    }
    free(filtered_names);
    free(filtered_values);
    if (out_body) *out_body = body; else free(body);
    if (out_body_len) *out_body_len = (uint64_t)body_len;
    return rc;
}

void gmb_ntf_free(void* p) { free(p); }

int gmb_ntf_parse_range(const char* header, int64_t total, int64_t* start, int64_t* end)
{
    long long s = start ? *start : 0, e = end ? *end : 0;
    int rc = gmb_http_parse_range(header, (long long)total, &s, &e);
    if (start) *start = (int64_t)s;
    if (end) *end = (int64_t)e;
    return rc;
}

const char* gmb_ntf_pick_encoding(const char* accept_encoding)
{
    return gmb_http_pick_encoding(accept_encoding);
}

int gmb_ntf_is_compressible(const char* content_type)
{
    return gmb_http_ctype_is_compressible(content_type);
}

int gmb_ntf_encode_body(const char* algo, const void* data, uint64_t len,
                        void** out_data, uint64_t* out_len)
{
    size_t n = 0;
    unsigned char* p = gmb_http_compress_body(algo, (const unsigned char*)data,
                                              (size_t)len, &n);
    if (out_data) *out_data = p; else free(p);
    if (out_len) *out_len = (uint64_t)n;
    return p ? 1 : 0;
}

int gmb_ntf_ip_allowed(const char* ip, const char* allowed, const char* blocked)
{
    return gmb_http_ip_allowed(ip, allowed, blocked);
}

int gmb_ntf_security_header(int idx, const char** name, const char** value)
{
    return gmb_http_security_header(idx, name, value);
}

int gmb_ntf_preset_headers(const char* preset, const char** names, const char** values, int cap)
{
    return gmb_net_preset_headers(preset, names, values, cap);
}

int gmb_ntf_upload_allowed_extension(const char* file_name, const char* const* allowed, int count)
{
    return gmb_upload_allowed_extension(file_name, allowed, count);
}

const char* gmb_ntf_upload_detect_type(const void* data, uint64_t len)
{
    return gmb_upload_detect_type((const uint8_t*)data, (size_t)len);
}

char* gmb_ntf_upload_safe_name(const char* input)
{
    return gmb_upload_safe_name(input);
}
