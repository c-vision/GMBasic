/* gmb_network_flat.h — ABI piatta del client HTTP del runtime C per i backend managed.
 * Inoltro puro a gmb_net_http_request_url (gmb_network.c, libcurl/OpenSSL). */
#ifndef GMB_NETWORK_FLAT_H
#define GMB_NETWORK_FLAT_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    const char* method;
    const void* body;
    uint64_t body_len;
    const char* const* header_names;
    const char* const* header_values;
    int32_t header_count;
    int64_t timeout_ms;
    int32_t use_cookies;
    const char* username;
    const char* password;
    const char* bearer_token;
    const char* proxy_url;
    const char* proxy_username;
    const char* proxy_password;
    const char* client_cert_path;
    const char* client_cert_password;
    int32_t allow_redirects;
    int32_t max_redirects;
    int32_t allow_insecure_ssl;
    const char* browser_preset;
    const char* pinned_cert_sha256;
    const char* cookie_header;
} gmb_ntf_options_t;

int  gmb_ntf_request(const char* url, const gmb_ntf_options_t* o,
                     int* out_status, void** out_body, uint64_t* out_body_len,
                     char** out_error, char** out_headers, char** out_url);
void gmb_ntf_free(void* p);

#ifdef __cplusplus
}
#endif

#endif /* GMB_NETWORK_FLAT_H */
