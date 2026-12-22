/* ============================================================================
 * gmb_bsp_cache_abi.h — cache di resa BSP (TTL, invalidazione per prefisso) in C
 * condiviso per CommonLib.Http.BspRuntime.
 * ============================================================================ */
#ifndef GMB_BSP_CACHE_ABI_H
#define GMB_BSP_CACHE_ABI_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

int  gmb_bsp_rc_put(const char* key, const unsigned char* data, size_t len);
/* Come put ma non memorizza nulla se ttl_ms <= 0 (cache disattivata). */
int  gmb_bsp_rc_put_ttl(const char* key, const unsigned char* data, size_t len, int ttl_ms);
int  gmb_bsp_rc_get(const char* key, int ttl_ms, unsigned char** out_data, size_t* out_len);
void gmb_bsp_rc_invalidate(const char* prefix);
void gmb_bsp_rc_clear(void);
void gmb_bsp_rc_free(void* p);
int  gmb_bsp_rc_page_fresh(const char* path, long long source_ticks,
                           const char* const* deps, int ndeps);
long long gmb_bsp_rc_source_ticks(const char* path, const char* const* deps, int ndeps,
                                  long long fallback_ticks);
/* Come sopra ma il fallback e' l'ora UTC corrente (tick .NET) calcolata nel C. */
long long gmb_bsp_rc_source_ticks_now(const char* path, const char* const* deps, int ndeps);

/* Selezione motore C per pagina (CommonLib.Http.BspRuntime.SetEngineCPages/UseCEngine):
 * imposta l'elenco CSV (separatori ','/';', trim, basename) e dice se una pagina vi
 * appartiene (confronto case-insensitive ASCII). */
void gmb_bsp_engine_pages_set(const char* csv);
int  gmb_bsp_engine_pages_use(const char* page_file_path);
/* Policy BspRuntime.UseCEngine: preferenza globale C (1) oppure elenco per pagina. */
int  gmb_bsp_engine_use_with_pref(int prefer_c, const char* page_file_path);

#ifdef __cplusplus
}
#endif

#endif /* GMB_BSP_CACHE_ABI_H */
