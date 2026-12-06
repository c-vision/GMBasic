/* gmbcompression.h — API del pacchetto `compression` (libgmbcompression).
 *
 * Espone SOLO le funzioni usate dai wrapper BASIC: testo → base64 compresso,
 * base64 → testo. ZIP/UNZIP NON sono qui: restano builtin del runtime
 * (gmb_zip_*), per non avere due implementazioni dello stesso archivio.
 *
 * Le stringhe di ritorno sono char* malloc'd (il bridge FFI le copia e libera).
 */
#ifndef GMBCOMPRESSION_H
#define GMBCOMPRESSION_H

#include <stdint.h>   /* int64_t: la firma deve combaciare con `dummy AS LONG` (gmb_int_t) */

#ifdef __cplusplus
extern "C" {
#endif

/* Compress: testo UTF-8 → base64 del flusso compresso.
 * algo: gzip | deflate | zlib | bzip2 | brotli | zstd | lz4 | xz (case-insensitive).
 * Ritorna NULL su errore/algoritmo non disponibile. Liberare con free(). */
char* ofx_cp_compress_b64(const char* text, const char* algo);

/* Decompress: base64 del flusso compresso → testo (NUL-terminato).
 * Ritorna NULL su base64 non valido o flusso corrotto. */
char* ofx_cp_decompress_b64(const char* b64, const char* algo);

/* Elenco algoritmi supportati (stringa costante, virgole).
 * Il parametro `dummy` esiste perche' la dichiarazione BASIC (`compression.inc`) e'
 * `CPALGORITHMS(dummy AS LONG)`, cioe' `gmb_int_t` (int64): sul nativo un `(void)` passava
 * lo stesso per tolleranza dell'ABI C, su wasm32 la firma fa parte del tipo e il thunk
 * veniva rifiutato da wasm-opt ("non-final block elements ... type i64"). Tenere la stessa
 * firma in header, definizione e DECLARE e' l'unico modo per averla identica sulle 4 gambe. */
const char* ofx_cp_algorithms(int64_t dummy);

#ifdef __cplusplus
}
#endif

#endif /* GMBCOMPRESSION_H */
