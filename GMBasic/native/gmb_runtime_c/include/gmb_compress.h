/* ============================================================================
 * gmb_compress.h — Compressione reale via zlib (gzip/deflate/zlib).
 * ============================================================================ */
#ifndef GMB_COMPRESS_H
#define GMB_COMPRESS_H

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif
/* ZIP store-format: archivia file (ZIP(src[], dest)) ed estrae (UNZIP(zip, outdir)).
   Ritorna 1 su successo, 0 altrimenti. */
int gmb_zip_files(const char* const* files, int count, const char* dest);
/* Ritorno 0 = OK, -1 = errore (convenzione unica della famiglia gmb_zip_*). */
int gmb_unzip_files(const char* zip, const char* outdir);

/* Nome di entry ZIP SICURO (zip-slip): 1 = ok (scritto in `out`), 0 = entry da scartare
 * (path assoluto o componente ".."). Usata da gmb_unzip_files; esposta per i test. */
int gmb_zip_entry_safe(const char* name, char* out, size_t cap);

/* Compress data: algo 0=deflate, 1=gzip (con header), 2=zlib.
   Ritorna buffer malloc (chiamante libera con free) o NULL. */
unsigned char* gmb_compress_data(const char* algo, const unsigned char* data, size_t len, size_t* out_len);

/* Decompress data dello stesso formato. Ritorna malloc o NULL. */
unsigned char* gmb_decompress_data(const char* algo, const unsigned char* data, size_t len, size_t* out_len);

/* Algoritmi singoli (gzip/zlib/deflate/bzip2/brotli) */
unsigned char* gmb_compress_algo(int algo, const unsigned char* data, size_t len, size_t* out_len);
unsigned char* gmb_decompress_algo(int algo, const unsigned char* data, size_t len, size_t* out_len);

/* bzip2 / brotli (gmb_bzip2.c) */
unsigned char* gmb_bzip2_compress(const unsigned char* data, size_t len, size_t* out_len);
unsigned char* gmb_bzip2_decompress(const unsigned char* data, size_t len, size_t* out_len);
unsigned char* gmb_brotli_compress(const unsigned char* data, size_t len, size_t* out_len);
/* Come sopra con qualità ESPLICITA 0..11 (quality < 0 = default della libreria). Il server
 * HTTP usa 5: rapporto vicino a gzip -9 con una frazione del costo della qualità 11. */
unsigned char* gmb_brotli_compress_q(const unsigned char* data, size_t len, size_t* out_len, int quality);
unsigned char* gmb_brotli_decompress(const unsigned char* data, size_t len, size_t* out_len);

/* Variante char* (ABI stabile per P/Invoke C#): testo/base64 in e out (malloc, gmb_compress_free).
 * algo: gzip/zlib/deflate/bzip2/brotli/zstd/lz4/xz. */
char* gmb_compress_b64(const char* algo, const char* text);
char* gmb_decompress_b64(const char* algo, const char* b64);
void  gmb_compress_free(char* p);

/* Decompressione per nome su buffer binario (malloc: free dal chiamante). Usata dal grep
 * per la ricerca trasparente dentro file compressi. algo: gzip/zlib/deflate/bzip2/brotli/
 * zstd/lz4/xz. Ritorna NULL se l'algoritmo non è disponibile o i dati sono invalidi. */
unsigned char* gmb_decompress_named(const char* algo, const unsigned char* d, size_t n, size_t* out_len);

/* Itera le entry di un archivio ZIP in memoria (STORE+DEFLATE), senza toccare il disco.
 * Per ogni file regolare invoca cb(name, content, clen, ctx). Ritorna il numero di entry. */
int gmb_zip_foreach_mem(const unsigned char* data, size_t len,
                        int (*cb)(const char* name, const unsigned char* content, size_t clen, void* ctx),
                        void* ctx);

/* Risoluzione algoritmo per nome/caso (CommonLib.CompressionUtils): ritorna il codice 0..7
 * (0 gzip,1 zlib,2 deflate,3 bzip2,4 brotli,5 zstd,6 lz4,7 xz) e il nome canonico in
 * `canonical`, oppure -1 se sconosciuto. */
int gmb_compress_algo_code(const char* algo, char* canonical, size_t cap);
/* Elenco canonico degli algoritmi supportati, separato da virgole (stessa tabella di
 * gmb_compress_algo_code): 0 ok, -1 buffer insufficiente. */
int gmb_compress_supported_algorithms(char* out, size_t cap);
unsigned char* gmb_compress_named(const char* algo, const unsigned char* data, size_t len, size_t* out_len);
/* 1 se path è null o solo whitespace (validazione destinazioni ZIP lato C). */
int gmb_compress_path_blank(const char* path);

/* Status espliciti per CommonLib.CompressionUtils (policy guardie/errore nel runtime C):
 * - zip_create: 0 ok, 1 destinazione vuota, 2 errore;
 * - unzip: 0 ok, 1 destinazione vuota, 2 archivio assente, 3 estrazione fallita;
 * - zip_list: 0 ok, 1 archivio assente, 2 lettura fallita. */
int gmb_compress_zip_create_status(const char* dest, char* const* sources, int nsources);
int gmb_compress_zip_extract_status(const char* zip, const char* outdir);
int gmb_compress_zip_list_status(const char* archive, char*** outNames, int* outCount);
/* Elenco ZIP in una stringa heap (una voce per riga) con status 0 ok/1 assente/2 errore.
 * Ritorna NULL se status != 0; liberare con gmb_compress_zip_list_joined_free. */
char* gmb_compress_zip_list_joined_status(const char* archive, int* out_status);
void  gmb_compress_zip_list_joined_free(char* listing);
/* Messaggi errore CommonLib.CompressionUtils (heap, liberare con gmb_compress_free):
 * 1 algoritmo sconosciuto (arg=algo), 2 compressione fallita (arg=nome),
 * 3 decompressione fallita (arg=nome), 4 destinazione ZIP mancante,
 * 5 creazione ZIP fallita (arg=path), 6 cartella ZIP destinazione mancante,
 * 7 archivio ZIP non trovato (arg=path), 8 estrazione fallita (arg=path),
 * 9 lettura ZIP fallita (arg=path). */
char* gmb_compress_error_text(int kind, const char* arg);

#ifdef __cplusplus
}
#endif

#endif /* GMB_COMPRESS_H */

int gmb_zip_create(const char* dest, char* const* sources, int nsources);
int gmb_zip_extract(const char* archive, const char* dir);
int gmb_zip_list(const char* archive, char*** outNames, int* outCount);
void gmb_zip_list_free(char** names, int count);

/* COMPRESSION.ZIP con elenco di percorsi ';'-separati (parità PCode). */
int gmb_zip_files_semicolon(const char* paths, const char* dest);
