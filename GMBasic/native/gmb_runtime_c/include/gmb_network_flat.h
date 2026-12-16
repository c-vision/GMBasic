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

/* Helper HTTP condivisi (HttpRange/HttpCompression/HttpSecurity/FileUpload/BrowserPresets). */
int         gmb_ntf_parse_range(const char* header, int64_t total, int64_t* start, int64_t* end);
const char* gmb_ntf_pick_encoding(const char* accept_encoding);
int         gmb_ntf_is_compressible(const char* content_type);
int         gmb_ntf_encode_body(const char* algo, const void* data, uint64_t len,
                                void** out_data, uint64_t* out_len);
int         gmb_ntf_ip_allowed(const char* ip, const char* allowed, const char* blocked);
int         gmb_ntf_security_header(int idx, const char** name, const char** value);
int         gmb_ntf_preset_headers(const char* preset, const char** names, const char** values, int cap);
int         gmb_ntf_upload_allowed_extension(const char* file_name, const char* const* allowed, int count);
const char* gmb_ntf_upload_detect_type(const void* data, uint64_t len);
char*       gmb_ntf_upload_safe_name(const char* input);

#ifdef __cplusplus
}
#endif

#endif /* GMB_NETWORK_FLAT_H */
