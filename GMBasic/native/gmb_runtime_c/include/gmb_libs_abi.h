/* ============================================================================
 * gmb_libs_abi.h — helper C per CommonLib.LibsResolver:
 * estrazione di una singola entry ZIP (STORE/DEFLATE) e alias dinamyc del linker.
 * ============================================================================ */
#ifndef GMB_LIBS_ABI_H
#define GMB_LIBS_ABI_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Estrae in `dest` l'entry `name` (match per nome o suffisso "/<name>"), preferendo
 * quella che contiene `extract_root/`. Ritorna 1 se trovata e scritta, 0 altrimenti. */
int gmb_libs_extract_entry(const char* archive, const char* name,
                           const char* extract_root, const char* dest);

/* Per un file soname versionato (es. libzstd.1.5.7.dylib) crea l'alias relativo
 * nel linker (libzstd.dylib) accanto al file, se manca. Ritorna 1 se ok (anche se
 * non serve alias), 0 su errore. */
int gmb_libs_ensure_alias(const char* path);

/* Directory legacy di import di LibsResolver (checkout/build): <libsDir>/<rid>,
 * <repoLibs>, <appBase>/libs/<rid>. Output heap con voci separate da '\n'
 * (liberare con gmb_libs_free), NULL su errore. */
char* gmb_libs_legacy_dirs_joined(const char* rid, const char* app_base);

/* Importa fileName in cache dest cercandolo nelle directory legacy (anche in
 * <dir>/tessdata/<basename> come fallback), copiandolo con overwrite. Ritorna:
 * 1 importato (out_src), 2 trovato ma copia fallita (out_src), 0 non trovato
 * (out_tried = dir provate separate da " · "), -1 argomenti invalidi. */
int gmb_libs_import_legacy(const char* rid, const char* fileName, const char* dest,
                           const char* app_base, char* out_src, size_t src_cap,
                           char* out_tried, size_t tried_cap);
void gmb_libs_free(void* p);

/* Percorso in cache di un file del manifest: <libsCacheRoot>/<rid>/<name>, con '/'
 * normalizzato al separatore di piattaforma. Ritorna 1 se scritto, 0 altrimenti. */
int gmb_libs_cache_path(const char* rid, const char* name, char* out, size_t cap);

/* Stato di un file di cache: 0 Cached (esiste e sha combacia), 1 Missing (non esiste),
 * 2 BadSha (esiste ma sha diverso), -1 percorso invalido. */
int gmb_libs_file_status(const char* path, const char* sha256);

/* Percorsi manifest/download di LibsResolver (Path.Combine e fallback nel C):
 * local = <sharedConfigDir>/libs-manifest.json; shipped = <appBase>/config/libs-manifest.json;
 * cache = <libsCacheRoot>/.manifest.json; downloads = <libsCacheRoot>/.downloads;
 * archive = <downloads>/<archive o group.zip>. Ritorno 1 se scritto, 0 altrimenti. */
int gmb_libs_manifest_local_path(const char* shared_config_dir, char* out, size_t cap);
int gmb_libs_manifest_shipped_path(const char* app_base, char* out, size_t cap);
int gmb_libs_manifest_cache_path(char* out, size_t cap);
int gmb_libs_downloads_dir(char* out, size_t cap);
int gmb_libs_download_archive_path(const char* group, const char* archive, char* out, size_t cap);

/* File del gruppo (match case-insensitive su group) ordinati per nome (ordinale).
 * names/groups hanno `count` elementi; output heap liberare con gmb_libs_free_strings.
 * Ritorna 1 ok (anche vuoto), 0 errore. */
int gmb_libs_group_files(const char* const* names, const char* const* groups, int count,
                         const char* group, char*** out_items, int* out_count);
void gmb_libs_free_strings(char** items, int count);

/* Riepilogo gruppi: raggruppa case-insensitive, ordina per nome gruppo (ordinale) e
 * ritorna righe heap `gruppo\tfile\tbyte\n` (liberare con gmb_libs_free), NULL errore. */
char* gmb_libs_groups_summary(const char* const* groups, const long long* sizes, int count);

/* Scansione stato cache dei file (opzionalmente filtrati per gruppo wanted, has_filter=1):
 * ordina per nome (ordinale), calcola cache path + file_status (0 Cached, 1 Missing,
 * 2 BadSha, -1 errore percorso) e ritorna nomi ordinati + stati paralleli. Output:
 * out_names (gmb_libs_free_strings), out_statuses (gmb_libs_free_ints), out_count.
 * Ritorna 1 ok (anche vuoto), 0 errore. */
int  gmb_libs_status_scan_filtered(const char* rid, const char* const* names,
                                   const char* const* groups, const char* const* shas,
                                   int count, const char* const* wanted, int wanted_count,
                                   int has_filter, char*** out_names, int** out_statuses,
                                   int* out_count);
void gmb_libs_free_ints(int* p);

/* Deduplica nomi preservando l'ordine di prima occorrenza (confronto ordinale esatto).
 * Output heap (gmb_libs_free_strings); ritorna 1 ok, 0 errore. */
int gmb_libs_distinct_names(const char* const* names, int count,
                            char*** out_items, int* out_count);

/* Partiziona i file mancanti per gruppo (case-insensitive, ordine di prima occorrenza):
 * per ogni gruppo prima i nomi con URL diretto (has_url!=0) poi quelli senza URL.
 * out_groups/out_ordered_names heap stringhe (gmb_libs_free_strings), counts heap int
 * (gmb_libs_free_ints). Ritorna 1 ok, 0 errore. */
int gmb_libs_partition_missing(const char* const* names, const char* const* groups,
                               const int* has_url, int count,
                               char*** out_groups, int** out_direct_counts,
                               int** out_archived_counts, char*** out_ordered_names,
                               int* out_group_count, int* out_name_count);

/* Gruppi base per un RID dalla lista gruppi file del manifest: se esiste `runtime`
 * (case-insensitive) -> ["runtime"], altrimenti i tre storici ["support","core","engine"];
 * se esiste `ffi` (case-insensitive) accoda "ffi". Output heap (gmb_libs_free_strings). */
int gmb_libs_base_groups_for_manifest(const char* const* groups, int count,
                                      char*** out_items, int* out_count);

/* Candidati manifest in ordine di ricerca: copia condivisa nel repo, copia spedita
 * accanto all'app, cache. Output heap (gmb_libs_free_strings); ritorna 1 ok, 0 errore. */
int gmb_libs_manifest_candidates(const char* shared_config_dir, const char* app_base,
                                 char*** out_items, int* out_count);

/* Dimensione leggibile (LibsResolver log): "<n> B", "%.0f KB", "%.1f MB" con separatore
 * decimale indicato dall'host (NULL/vuoto = '.'). Stringa heap (gmb_libs_free). */
char* gmb_libs_format_size(long long bytes, const char* decimal_sep);

/* Messaggi errore/log LibsResolver (heap, liberare con gmb_libs_free):
 * kind 1..19 errori, 20..30 righe di log; argomenti a/b/c/d e n/n2 secondo il template. */
char* gmb_libs_message_text(int kind, int n, int n2,
                            const char* a, const char* b, const char* c, const char* d);

/* Nomi di file mancanti/non verificati in cache (ordine preservato, shas opzionale per indice).
 * Output heap con gmb_libs_free_strings; ritorna 1 ok (anche vuoto), 0 errore. */
int gmb_libs_missing_files(const char* rid, const char* const* names, const char* const* shas,
                           int count, char*** out_items, int* out_count);

#ifdef __cplusplus
}
#endif

#endif /* GMB_LIBS_ABI_H */
