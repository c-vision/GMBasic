/* gmb_fsutil.h — utilità di filesystem condivise dal runtime (una sola implementazione).
 *
 * Erano copie locali in gmb_libs_fetch.c / gmb_fetch.c / gmb_brains.c (mkdir -p, rmtree,
 * isdir). Chi ne ha bisogno (cervelli, fixture, download) usa QUESTE.
 */
#ifndef GMB_FSUTIL_H
#define GMB_FSUTIL_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

int  gmb_fs_isdir(const char* path);
int  gmb_fs_isfile(const char* path);

/* mkdir -p. Ritorna 1 se alla fine `path` è una directory. */
int  gmb_fs_mkdir_p(const char* path);

/* Rimozione ricorsiva (file o cartella). NON segue i symlink: rimuove il link, non il target. */
void gmb_fs_rmtree(const char* path);

/* Byte liberi nella filesystem che contiene `dir`; (unsigned long long)-1 se non determinabile. */
unsigned long long gmb_fs_free_bytes(const char* dir);

/* Parse del nome di una cartella speciale .NET (Environment.SpecialFolder): nomi
 * case-insensitive con trim, lista separata da virgole (OR dei valori) e numero decimale.
 * Ritorna 1 e scrive *out_value se valido, 0 altrimenti. */
int  gmb_fs_special_folder_parse(const char* name, int* out_value);

/* Messaggio errore per nome cartella speciale non valido (heap, liberare con
 * gmb_fs_special_folder_free): elenco nomi validi nell'ordine canonico. */
char* gmb_fs_special_folder_invalid_error(const char* name);
void  gmb_fs_special_folder_free(char* p);

/* Messaggi errore CommonLib (heap, liberare con gmb_fs_error_free):
 * kind 1..20 FileSystemUtils, 21 scrittura file, 22 file not found,
 * 23 lettura fetta, 24 aggiornamento .env, 25 chiave .env vuota,
 * 26 creazione cartella output bundle; a/b sono i segnaposto (%s). */
char* gmb_fs_error_text(int kind, const char* a, const char* b);
void  gmb_fs_error_free(char* p);

/* Legge fino a `count` byte da `start` e alloca il risultato esatto (malloc, liberare con
 * free/gmb_fsabi_free). count <= 0 -> 0 con *out=NULL,*out_len=0; ritorna byte letti (>=0),
 * -1 errore argomenti/seek, -2 file assente. */
long long gmb_fs_read_slice_alloc(const char* path, long long start, long long count,
                                  unsigned char** out, size_t* out_len);

/* Conteggio byte per CommonLib.FileReadWriteUtils.ReadBytes/WriteBytes:
 * read: 0 se requested<=0 o available<=0, altrimenti min(requested, available);
 * write: requested se has_requested, altrimenti length; mai oltre length. */
int gmb_fs_read_bytes_count(int requested, long long available);
int gmb_fs_write_bytes_count(int requested, int has_requested, int length);

#ifdef __cplusplus
}
#endif

#endif /* GMB_FSUTIL_H */
