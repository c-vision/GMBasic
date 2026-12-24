/* ============================================================================
 * gmb_paths_host_abi.h — ABI piatta per CommonLib.GmbiPaths (host C#):
 * root discovery/reset, risoluzione host delle cartelle condivise, espansione
 * di ~ / %VAR%, lettura raw della sezione "paths" e accessori file.
 * ============================================================================ */
#ifndef GMB_PATHS_HOST_ABI_H
#define GMB_PATHS_HOST_ABI_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Hook host in gmb_paths.c (seed root/base del host C# e reset cache). */
void gmb_paths_host_set_root(const char* root);
void gmb_paths_host_set_base(const char* base);
void gmb_paths_reset_cache(void);
int  gmb_paths_raw(const char* key, char* out, size_t cap);

/* Host API (GmbiPaths). Tutte le stringhe sono UTF-8; cap e' la dimensione del buffer. */
int  gmb_paths_host_discover_root(const char* start_dir, char* out, size_t cap);
int  gmb_paths_host_is_source_checkout(const char* root);
int  gmb_paths_host_locate_settings(const char* root, const char* app_base, char* out, size_t cap);
int  gmb_paths_host_repo_libs_dir(const char* root, char* out, size_t cap);
int  gmb_paths_host_shared_config_dir(const char* root, const char* app_base, char* out, size_t cap);
int  gmb_paths_host_shared_samples_root(const char* root, char* out, size_t cap);
int  gmb_paths_host_shared_resources_dir(const char* root, const char* app_base, char* out, size_t cap);
int  gmb_paths_host_packages_dir_for(const char* root, const char* configured, char* out, size_t cap);
int  gmb_paths_host_packages_dir(char* out, size_t cap);
int  gmb_paths_host_local_packages_dir(const char* app_base, char* out, size_t cap);
int  gmb_paths_host_packages_search(char* out, size_t cap);
int  gmb_paths_host_libs_dir(char* out, size_t cap);
/* Cache del RID: <libsCacheRoot>/<rid> (stessa regola di GmbiPaths.LibsCacheDir). */
int  gmb_paths_host_libs_cache_dir_for(const char* rid, char* out, size_t cap);
int  gmb_paths_host_abi_dir(char* out, size_t cap);
int  gmb_paths_host_component_dir(const char* comp, const char* rid, char* out, size_t cap);
int  gmb_paths_host_expand(const char* path, char* out, size_t cap);
int  gmb_paths_host_home_root(char* out, size_t cap);

#ifdef __cplusplus
}
#endif

#endif /* GMB_PATHS_HOST_ABI_H */
