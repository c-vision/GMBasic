/* ============================================================================
 * gmb_settings_abi.h — ABI piatta per CommonLib.SettingsLoader (host C#):
 * normalizzazione project dir, discovery app.settings.json risalendo le cartelle
 * e scelta di system.settings.json.
 * ============================================================================ */
#ifndef GMB_SETTINGS_ABI_H
#define GMB_SETTINGS_ABI_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Se input e' un file, ritorna la directory (full path); altrimenti input invariato. */
void gmb_settingsabi_project_dir(const char* input, char* out, size_t cap);

/* Cerca app.settings.json partendo da project_root e risalendo le cartelle.
 * Fallback: <project_root>/app.settings.json. */
void gmb_settingsabi_find_app(const char* project_root, char* out, size_t cap);

/* Sceglie system.settings.json: explicit esistente -> <project_root>/system.settings.json
 * -> <app_base>/system.settings.json -> <app_base>/Assets/Config/system.settings.json.
 * Ritorna 1 se trovato (path in out), 0 altrimenti. */
int gmb_settingsabi_locate_system(const char* project_root, const char* explicit_path,
                                  const char* app_base, char* out, size_t cap);

/* BuildRuntimeSettings (ProgramBundle): merge JSONC delle sole sezioni runtime
 * (paths, consoleConfiguration, engine) con app che vince chiave per chiave sugli oggetti;
 * ritorna JSON heap (liberare con gmb_settingsabi_free) o NULL se mancano entrambi i file. */
char* gmb_settingsabi_build_runtime_settings(const char* system_path, const char* app_path);
void  gmb_settingsabi_free(void* p);

#ifdef __cplusplus
}
#endif

#endif /* GMB_SETTINGS_ABI_H */
