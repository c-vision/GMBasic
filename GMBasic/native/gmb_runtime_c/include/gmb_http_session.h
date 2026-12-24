/* ============================================================================
 * gmb_http_session.h — store sessioni HTTP condiviso (id/cookie/timeout/snapshot).
 * Sorgente unica C del ciclo di vita dietro CommonLib.Http.BspSessionManager (§0bis).
 * ============================================================================ */
#ifndef GMB_HTTP_SESSION_H
#define GMB_HTTP_SESSION_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

void* gmb_http_session_store_new(long long timeout_ms);
/* Come sopra con policy CommonLib: timeout assente -> 30 minuti (1800000 ms). */
void* gmb_http_session_store_new_with_default(long long timeout_ms, int has_timeout);
void  gmb_http_session_store_free(void* h);
int   gmb_http_session_store_count(void* h);
int   gmb_http_session_store_get(void* h, const char* session_id);
int   gmb_http_session_store_create(void* h, char* id_out, char* cookie_out);
int   gmb_http_session_store_get_or_create(void* h, const char* cookie_header,
                                           char* id_out, char* cookie_out, int* created);
int   gmb_http_session_store_destroy(void* h, const char* session_id);
int   gmb_http_session_store_cleanup(void* h);
/* Pulizia con elenco degli id rimossi (per sincronizzare la cache JsonObject managed):
 * ritorna il numero rimosso, *ids_out buffer malloc (liberare con cleanup_free). */
int   gmb_http_session_store_cleanup_removed(void* h, char*** ids_out, int* out_count);
void  gmb_http_session_store_cleanup_free(char** ids, int count);
int   gmb_http_session_store_has(void* h, const char* session_id);
int   gmb_http_session_store_load(void* h, const char* session_id, long long last_access_unix_ms);
int   gmb_http_session_store_snapshot(void* h, char*** ids_out, long long** last_ms_out, int* n_out);
void  gmb_http_session_store_snapshot_free(char** ids, long long* last_ms, int n);
/* Conversione formato persistenza BspSessionManager: DateTime.ToFileTimeUtc (100ns dal 1601)
 * ↔ unix milliseconds dello store C. */
long long gmb_http_session_filetime_to_unix_ms(long long filetime_ticks);
long long gmb_http_session_unix_ms_to_filetime(long long unix_ms);

#ifdef __cplusplus
}
#endif

#endif /* GMB_HTTP_SESSION_H */
