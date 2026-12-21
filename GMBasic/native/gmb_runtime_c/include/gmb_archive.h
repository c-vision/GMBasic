/* ============================================================================
 * gmb_archive.h — download, verifica ed estrazione archivi condivisi.
 * Sorgente unica C per CommonLib.ArchiveFetcher (§0bis).
 * ============================================================================ */
#ifndef GMB_ARCHIVE_H
#define GMB_ARCHIVE_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*gmb_archive_progress_fn)(void* user, long long done, long long total,
                                        double bytes_per_sec, long long eta_sec);
typedef int  (*gmb_archive_cancel_fn)(void* user);

/* Scarica url in dest_path usando il motore gmb_fetch (curl). Ritorna 0 ok, -1 errore
 * (err riceve il messaggio). progress/cancel opzionali. */
int gmb_archive_download(const char* url, const char* dest_path,
                         gmb_archive_progress_fn progress, void* progress_user,
                         gmb_archive_cancel_fn cancel, void* cancel_user,
                         char* err, size_t errcap);

/* Estrae un archivio in dest_dir: .zip, .tar.gz/.tgz, .tar, .gz (file singolo);
 * formato sconosciuto = copia del file. Ritorna 0 ok, -1 errore. */
int gmb_archive_extract(const char* archive_path, const char* dest_dir);

/* Verifica sha256 del file secondo la policy di ArchiveFetcher.VerifySha256:
 * expected_sha null/vuoto = accettato senza leggere il file; altrimenti
 * gmb_fetch_verify_file (trim/64 hex case-insensitive). Ritorna 1 se valido. */
int gmb_archive_verify_sha256(const char* path, const char* expected_sha);

#ifdef __cplusplus
}
#endif

#endif /* GMB_ARCHIVE_H */
