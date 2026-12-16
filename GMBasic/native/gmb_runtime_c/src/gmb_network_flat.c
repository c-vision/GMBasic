/* gmb_network_flat.c — inoltro puro al client HTTP del runtime C condiviso. */
#include "gmb_network_flat.h"
#include "gmb_network.h"
#include <stdlib.h>
#include <string.h>

int gmb_ntf_request(const char* url, const gmb_ntf_options_t* o,
                    int* out_status, void** out_body, uint64_t* out_body_len,
                    char** out_error, char** out_headers, char** out_url)
{
    gmb_net_http_options_t opts;
    memset(&opts, 0, sizeof opts);
    if (o)
    {
        opts.method = o->method;
        opts.body = (const char*)o->body;
        opts.body_len = (size_t)o->body_len;
        opts.header_names = o->header_names;
        opts.header_values = o->header_values;
        opts.header_count = o->header_count;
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
        opts.max_redirects = o->max_redirects;
        opts.allow_insecure_ssl = o->allow_insecure_ssl;
        opts.browser_preset = o->browser_preset;
        opts.pinned_cert_sha256 = o->pinned_cert_sha256;
        opts.cookie_header = o->cookie_header;
    }
    char* body = NULL;
    size_t body_len = 0;
    int rc = gmb_net_http_request_url(url, o ? &opts : NULL, out_status,
                                      &body, &body_len, out_error, out_headers, out_url);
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
