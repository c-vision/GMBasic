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

/* Risolve la palette di una ScreenConfig (SettingsLoader.Merge): nome registrato e/o dati
 * inline RGB piatti (has_inline=1 anche se inline_count=0). Ritorna uno status:
 * 0 = inline registrata, 1 = nome trovato, 2 = inline fallita -> VGA16,
 * 3 = nome non trovato -> Console, 4 = inline senza nome, 5 = nessuna -> Console, -1 errore.
 * out_rgb è malloc (gmb_settingsabi_free), out_count = numero colori. */
int gmb_settingsabi_resolve_palette(const char* name, int has_inline,
                                    const unsigned char* inline_rgb, int inline_count,
                                    unsigned char** out_rgb, int* out_count);

/* Validazione+registrazione palette custom: 0 ok, 1 nome nullo, 2 nome vuoto/spazi,
 * 3 data nulla (has_data=0), 4 registrazione fallita (count negativo o malloc). */
int gmb_settingsabi_register_palette_status(const char* name, const unsigned char* rgb,
                                            int count, int has_data);
/* Registra la palette custom e ritorna la riga di warning heap (gmb_settingsabi_free) se
 * fallita, NULL se registrata con successo. */
char* gmb_settingsabi_custom_palette_warning(const char* name, const unsigned char* rgb,
                                             int count, int has_data);
/* Riga di warning heap (free con gmb_settingsabi_free) per l'esito di resolve_palette
 * (status 2/3), NULL se lo status non produce warning. */
char* gmb_settingsabi_palette_resolve_warning(int status, const char* name);

/* Warning formattati per SettingsLoader/PaletteConverter (heap, free gmb_settingsabi_free). */
char* gmb_settingsabi_system_read_warning(const char* message);
char* gmb_settingsabi_app_read_warning(const char* message);
char* gmb_settingsabi_palette_converter_warning(int kind, const char* name);

/* Riga flag da command line (CompilerSettings.*Line): lista unita da '\n' (count elementi).
 * Vuota se count<=0; altrimenti spazio iniziale e separatori spazio (heap, gmb_settingsabi_free). */
char* gmb_settingsabi_flags_line(const char* joined, int count);

/* Legge da un file JSONC (es. app.settings.json) l'array di stringhe `key`. Ritorna 1 se
 * l'array esiste (anche vuoto), 0 altrimenti; items sono heap (liberare con free_strings). */
int  gmb_settingsabi_read_string_array(const char* path, const char* key,
                                       char*** out_items, int* out_count);
void gmb_settingsabi_free_strings(char** items, int count);
/* Voci non blank di una lista di stringhe dell'app (chiave `key`, es. skills/plugins):
 * ordine preservato, nessuna deduplica. Output heap con free_strings; ritorna 1 se ok. */
int  gmb_settingsabi_bundle_declared_names(const char* app_path, const char* key,
                                           char*** out_items, int* out_count);
/* Elenco config del bundle: "providers.json" in testa + voci non blank/deduplicate di
 * `config` dall'app (ordine preservato). Output heap con free_strings, ritorna 1 se ok. */
int  gmb_settingsabi_bundle_config_names(const char* app_path, char*** out_items, int* out_count);

/* Deduplica una lista di stringhe preservando l'ordine di prima occorrenza
 * (SettingsLoader.Merge delle liste). Output heap liberato con free_strings. */
int  gmb_settingsabi_distinct_list(const char* const* items, int count,
                                   char*** out_items, int* out_count);

/* CompilerSettings.Apply: cc (trim, override se non blank) e liste per chiave
 * (override se presente anche vuota, altrimenti base). Liste codificate con '\n'. */
int gmb_settingsabi_compiler_apply(const char* base_cc,
                                   const char* base_cflags, const char* base_ldflags,
                                   const char* base_defines, const char* base_search,
                                   int has_override,
                                   const char* over_cc, const char* over_cflags,
                                   const char* over_ldflags, const char* over_defines,
                                   const char* over_search,
                                   char** out_cc, char** out_cflags, char** out_ldflags,
                                   char** out_defines, char** out_search);

/* BuildRuntimeSettings (ProgramBundle): merge JSONC delle sole sezioni runtime
 * (paths, consoleConfiguration, engine) con app che vince chiave per chiave sugli oggetti;
 * ritorna JSON heap (liberare con gmb_settingsabi_free) o NULL se mancano entrambi i file. */
char* gmb_settingsabi_build_runtime_settings(const char* system_path, const char* app_path);
void  gmb_settingsabi_free(void* p);
/* Messaggi errore ABI settings (heap, gmb_settingsabi_free): kind 1 merge fallito. */
char* gmb_settingsabi_error_text(int kind);

/* Bundle ProgramBundle: copia i config dichiarati (`providers.json` + app `config`) e le
 * voci skills/plugins dichiarate dall'app (copiando l'albero dalla cartella sorgente).
 * out_written/out_missing sono stringhe heap con voci separate da '\n' (liberare con
 * gmb_settingsabi_free). Ritorna 0 ok, -1 errore. */
int gmb_settingsabi_bundle_copy_config(const char* app_path, const char* shared_config_dir,
                                       const char* output_dir, char** out_written,
                                       char** out_missing);
int gmb_settingsabi_bundle_copy_declared(const char* app_path, const char* key,
                                         const char* src_root, const char* output_dir,
                                         const char* kind, char** out_written,
                                         char** out_missing);
/* Bundle ProgramBundle: copia i file top-level di shared Resources in <out>/Resources e
 * prepara settings/brains-manifest.json + <out>/brains.txt (+ <exe>.brains.txt). Output:
 * stringhe heap con voci '\n' (free con gmb_settingsabi_free). out_index = path dell'indice
 * creato (stringa vuota se non emesso). Ritorno 0 ok, -1 errore. */
int gmb_settingsabi_bundle_copy_resources(const char* shared_resources_dir,
                                          const char* output_dir, char** out_written);
int gmb_settingsabi_bundle_prepare_brains(const char* app_path, const char* shared_config_dir,
                                          const char* output_dir, const char* exe_path,
                                          char** out_written, char** out_index);
/* Assicura (best-effort, quiet) le fixture dichiarate dall'app; 0 se manca/non dichiarate. */
int gmb_settingsabi_bundle_ensure_fixtures(const char* app_path);
/* Costruisce il merge runtime system+app e lo scrive pretty (WriteIndented 2 spazi) in
 * <output_dir>/app.settings.json solo se cambiato, tranne quando coincide con app_path
 * (mai sovrascrivere l'origine). Ritorna 1 scritto, 0 non scritto/unchanged, <0 errore. */
int gmb_settingsabi_bundle_write_runtime_settings(const char* shared_config_dir, const char* app_path,
                                                  const char* output_dir);
/* Path di app.settings.json del programma data la entry .bas (stessa cartella, normalizzata);
 * 1 se path prodotto. */
int gmb_settingsabi_bundle_app_path(const char* bas_file, char* out, size_t cap);

/* Riga di log bundle (heap, liberare con gmb_settingsabi_free): kind 1 non scritto (a),
 * 2 "[bundle] <file>" (a), 3 settings non generati (a), 4 cervelli non indicizzati (a),
 * 5 indice cervelli -> (a), 6 fixture scaricate (count), 7 fixture non scaricate (a),
 * 8 skills/plugins dichiarati (count), 9 skills/plugins non copiati (a),
 * 10 config non copiata (a), 11 config <a> non trovato, 12 <a> '<b>' non trovato in <c>. */
char* gmb_settingsabi_bundle_log_text(int kind, int count, const char* a, const char* b, const char* c);
/* 1 se path termina con "brains-manifest.json" (case-sensitive). */
int gmb_settingsabi_bundle_is_manifest(const char* path);
/* Righe di log (heap, gmb_settingsabi_free) per liste di path separate da '\n':
 * path_logs = "[bundle] <filename>" per ogni path; manifest_logs = solo brains-manifest;
 * missing_config_logs = log 11; declared_missing_logs = log 12 (kind, src_root, names). */
char* gmb_settingsabi_bundle_path_logs(const char* lines);
char* gmb_settingsabi_bundle_manifest_logs(const char* lines);
char* gmb_settingsabi_bundle_missing_config_logs(const char* names);
char* gmb_settingsabi_bundle_declared_missing_logs(const char* kind, const char* src_root,
                                                   const char* names);

#ifdef __cplusplus
}
#endif

#endif /* GMB_SETTINGS_ABI_H */
