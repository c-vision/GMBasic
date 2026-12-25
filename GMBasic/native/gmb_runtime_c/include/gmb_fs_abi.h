/* ============================================================================
 * gmb_fs_abi.h — ABI piatta per CommonLib.FileSystemUtils (host C#):
 * normalizzazione/risoluzione percorsi, copia/delete directory, dimensione,
 * conteggio righe, operazioni file e root del progetto sorgente.
 * ============================================================================ */
#ifndef GMB_FS_ABI_H
#define GMB_FS_ABI_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

int       gmb_fsabi_normalize(const char* path, char* out, size_t cap);
int       gmb_fsabi_resolve_file(const char* fileName, const char* default_dir,
                                 const char* search_joined, char* out, size_t cap);
int       gmb_fsabi_cwd(char* out, size_t cap);
int       gmb_fsabi_set_cwd(const char* path);
int       gmb_fsabi_project_path(const char* app_path, char* out, size_t cap);
int       gmb_fsabi_source_project_root(const char* start_dir, char* out, size_t cap);
int       gmb_fsabi_delete_dir(const char* path, int recursive);
int       gmb_fsabi_move_dir(const char* src, const char* dst);
int       gmb_fsabi_copy_dir(const char* src, const char* dst, int copy_subdirs, int overwrite);
long long gmb_fsabi_dir_size(const char* path, int recursive);
int       gmb_fsabi_delete_file(const char* path);
int       gmb_fsabi_move_file(const char* src, const char* dst);
int       gmb_fsabi_copy_file(const char* src, const char* dst, int overwrite);
int       gmb_fsabi_count_lines(const char* path);
long long gmb_fsabi_file_size(const char* path);
int       gmb_fsabi_file_exists(const char* path);
int       gmb_fsabi_dir_exists(const char* path);
int       gmb_fsabi_create_empty_file(const char* path);
/* Crea la directory e i genitori (mkdir -p). Ritorna 1 ok, 0 errore/argomento vuoto. */
int       gmb_fsabi_mkdir_p(const char* path);
int       gmb_fsabi_same_path(const char* a, const char* b);
/* Elenca voci di directory: kind 0=file, 1=directory, 2=entrambe; pattern glob
 * (NULL/vuoto = tutte, supporta * e ?); recursive > 0 include sottodirectory.
 * Output heap array liberare con gmb_fsabi_free_list; ritorna 1 ok, 0 errore. */
int       gmb_fsabi_list_dir(const char* dir, const char* pattern, int kind, int recursive,
                             char*** out_items, int* out_count);
/* Enumerazione su PIU' pattern con deduplica per path (ordine pattern e voci preservato). */
int       gmb_fsabi_list_dir_multi(const char* dir, const char* const* patterns, int pattern_count,
                                   int kind, int recursive, char*** out_items, int* out_count);
/* Legge tutte le righe UTF-8 di un file (split CR/LF/CRLF, BOM UTF-8 rimosso).
 * Ritorna 1 ok (anche vuoto), 2 file non apribile/mancante, 0 errore memoria/lettura.
 * Output heap liberare con gmb_fsabi_free_list. */
int       gmb_fsabi_read_lines(const char* path, char*** out_items, int* out_count);
void      gmb_fsabi_free_list(char** items, int count);
/* Legge l'intero file in byte (1 ok anche vuoto, 2 mancante/apertura, 0 errore).
 * Output malloc (gmb_fsabi_free). La variante text rimuove il BOM UTF-8 e termina NUL. */
int       gmb_fsabi_read_all(const char* path, unsigned char** out_data, size_t* out_len);
int       gmb_fsabi_read_all_text(const char* path, char** out_text, size_t* out_len);
/* Scrive/appende byte su file (1 ok, 0 errore). write_lines scrive ogni riga + newline
 * di piattaforma (anche lista vuota crea/tronca o apre in append). */
int       gmb_fsabi_write_all(const char* path, const unsigned char* data, size_t len, int append);
int       gmb_fsabi_write_lines(const char* path, const char* const* items, int count, int append);
/* Scrittura byte con preamble (se overwrite o file nuovo/vuoto in append) e righe codificate:
 * ogni riga e' seguita da newline (byte gia' codificati dall'host). Ritorna 1 ok, 0 errore. */
int       gmb_fsabi_write_encoded_text(const char* path, const unsigned char* pre, size_t pre_len,
                                       const unsigned char* data, size_t len, int append);
int       gmb_fsabi_write_encoded_lines(const char* path, const unsigned char* pre, size_t pre_len,
                                        const unsigned char* nl, size_t nl_len,
                                        const unsigned char* const* lines, const size_t* lens,
                                        int count, int append);
/* Utility di manipolazione percorsi (parità CommonLib.FileSystemUtils con System.IO.Path):
 * trim separatori finali, dirname/filename/extension/noext/changeExtension, combine da lista
 * separata da '\n', is_rooted e parent della directory che contiene il file. */
int       gmb_fsabi_trim_trailing_seps(const char* path, char* out, size_t cap);
int       gmb_fsabi_path_dirname(const char* path, char* out, size_t cap);
int       gmb_fsabi_path_parent_of_file_dir(const char* path, char* out, size_t cap);
int       gmb_fsabi_path_extension(const char* path, char* out, size_t cap);
int       gmb_fsabi_path_filename(const char* path, char* out, size_t cap);
int       gmb_fsabi_path_filename_noext(const char* path, char* out, size_t cap);
int       gmb_fsabi_path_change_extension(const char* path, const char* ext, char* out, size_t cap);
int       gmb_fsabi_path_combine_joined(const char* joined, char* out, size_t cap);
/* Path.Combine(a, b): se b è rooted vince b, altrimenti join con separatore piattaforma. */
int       gmb_fsabi_path_join(const char* a, const char* b, char* out, size_t cap);
int       gmb_fsabi_path_is_rooted(const char* path);
int       gmb_fsabi_relative_path(const char* relative_to, const char* path, char* out, size_t cap);
int       gmb_fsabi_write_if_changed(const char* dst, const char* content, size_t len);
int       gmb_fsabi_copy_if_newer(const char* src, const char* dst);
/* Directory temporanea di sistema e file temporaneo univoco (parità Path.GetTempPath/
 * GetTempFileName): scrivono in out e ritornano 1 se prodotti. */
int       gmb_fsabi_temp_dir(char* out, size_t cap);
int       gmb_fsabi_temp_file(char* out, size_t cap);

/* Legge un metadato tempo del file in tick Unix (100ns dal 1970-01-01 UTC):
 * which 0 = accesso, 1 = ultima scrittura, 2 = creazione (birthtime su macOS/Windows,
 * status-change su Linux come il fallback .NET). Ritorna 1 se esiste, 0 se assente. */
int       gmb_fsabi_file_time_ticks(const char* path, int which, long long* out_ticks);

/* Legge fino a count byte del file path partendo da start (I/O fetta HTTP Range).
 * Ritorna byte letti (0..out_cap), -1 argomenti/seek invalidi, -2 apertura fallita. */
long long gmb_fsabi_read_slice(const char* path, long long start, long long count,
                               unsigned char* out, int out_cap);

/* Copia albero/file top-level in dst solo se mancanti o più vecchi (stessa regola di
 * copy_if_newer). Ritorna stringa malloc con i path destinazione copiati separati da '\n'
 * (vuota se nessuno), NULL se la sorgente non è una directory. Liberare con gmb_fsabi_free. */
char*     gmb_fsabi_copy_tree_newer(const char* src_dir, const char* dst_dir);
char*     gmb_fsabi_copy_top_files_newer(const char* src_dir, const char* dst_dir);
void      gmb_fsabi_free(void* p);

#ifdef __cplusplus
}
#endif

#endif /* GMB_FS_ABI_H */
