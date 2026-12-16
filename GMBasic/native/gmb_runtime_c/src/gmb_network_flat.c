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
