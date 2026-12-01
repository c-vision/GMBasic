/* gmb_http_ffi.c — adattatori FFI per il namespace HTTP (client).
 *
 * PERCHÉ. Le funzioni client HTTP erano builtin: IL/PCode usavano
 * `CommonLib.Http` (HttpClient managed), VM/C e C99Native il motore C
 * (`gmb_net_http_request`). Qui GET/POST/PUT/DELETE e SAFEFILENAME diventano un
 * modulo FFI (`shared/include/http.inc`) con UNA sola implementazione (C) per le
 * 4 gambe (§0bis). Restano builtin `HTTP.FETCH` (ritorna FetchResult),
 * `HTTP.SESSIONCREATE` (stato sessione del server managed) e
 * `HTTP.DETECTCONTENTTYPE` (parametro ANY).
 *
 * DOVE VIVE. `libgmb_bsp` (linka la core condivisa, che contiene
 * `gmb_network.c` e `gmb_encoding.c`). Stringhe = buffer per-thread.
 */
#include "gmb_runtime.h"
#include "gmb_network.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#if defined(_MSC_VER)
#define GMB_HTTP_TLS __declspec(thread)
#else
#define GMB_HTTP_TLS __thread
#endif

static GMB_HTTP_TLS char* g_http_buf;
static GMB_HTTP_TLS size_t g_http_cap;

/* Copia una stringa malloc-ata nel buffer TLS (NUL-terminato) e libera l'originale. */
static const char* http_ret(char* s)
{
    size_t n = s ? strlen(s) : 0;
    if (n + 1 > g_http_cap)
    {
        char* nb = (char*)realloc(g_http_buf, n + 1);
        if (!nb) { free(s); return ""; }
        g_http_buf = nb;
        g_http_cap = n + 1;
    }
    if (n) memcpy(g_http_buf, s, n);
    g_http_buf[n] = 0;
    free(s);
    return g_http_buf;
}

const char* ofx_http_get(const char* url)
{
    return http_ret(gmb_net_http_get(url ? url : ""));
}

const char* ofx_http_body(const char* method, const char* url,
                          const char* body, const char* content_type)
{
    return http_ret(gmb_net_http_body_ct(method ? method : "GET",
                                         url ? url : "",
                                         body ? body : "",
                                         content_type ? content_type : ""));
}

const char* ofx_http_safe_filename(const char* name)
{
    return http_ret(gmb_upload_safe_name(name ? name : ""));
}
