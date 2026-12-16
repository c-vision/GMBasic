/* ============================================================================
 * gmb_ide_file.h — lettura/scrittura dei sorgenti preservando encoding, BOM,
 * fine riga (LF/CRLF/CR) e righe vuote finali. Logica UNA per GUI e TUI.
 *
 * Il testo in memoria è sempre UTF-8 con fine riga LF e senza BOM (quello che
 * gli editor e il modello gmb_ide si aspettano). Il file su disco riprende
 * l'encoding e il fine riga originali: il modulo ricorda i metadati per
 * percorso (`gmb_ide_file_load`) e li riapplica al salvataggio
 * (`gmb_ide_file_save`). Un percorso mai letto usa il default UTF-8/LF.
 * ============================================================================ */
#ifndef GMB_IDE_FILE_H
#define GMB_IDE_FILE_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    GMB_IDE_EOL_LF = 0,   /* \n   (default) */
    GMB_IDE_EOL_CRLF = 1, /* \r\n */
    GMB_IDE_EOL_CR = 2    /* \r   (vecchi Mac) */
} gmb_ide_eol_t;

typedef enum {
    GMB_IDE_ENC_UTF8 = 0,     /* UTF-8 senza BOM (default) */
    GMB_IDE_ENC_UTF8_BOM = 1, /* UTF-8 con BOM EF BB BF */
    GMB_IDE_ENC_UTF16LE = 2,  /* UTF-16 LE con BOM FF FE */
    GMB_IDE_ENC_UTF16BE = 3,  /* UTF-16 BE con BOM FE FF */
    GMB_IDE_ENC_LATIN1 = 4    /* byte singolo (fallback non-UTF-8, roundtrip esatto) */
} gmb_ide_enc_t;

typedef struct {
    gmb_ide_enc_t encoding;
    gmb_ide_eol_t eol;
} gmb_ide_filemeta_t;

/* Analizza i byte grezzi: encoding (BOM/UTF-8/fallback) e fine riga prevalente. */
void gmb_ide_file_detect(const unsigned char* data, size_t len, gmb_ide_filemeta_t* meta);

/* Decodifica i byte grezzi in testo UTF-8 con fine riga LF, BOM rimosso.
 * Riempie `meta` (puo' essere NULL). Ritorna una stringa malloc'd (da liberare),
 * NULL solo se manca memoria. */
char* gmb_ide_file_decode(const unsigned char* data, size_t len, gmb_ide_filemeta_t* meta);

/* Codifica il testo UTF-8/LF secondo `meta` (BOM e fine riga originali).
 * Ritorna un buffer malloc'd (da liberare); la lunghezza va in `*out_len`. */
unsigned char* gmb_ide_file_encode(const char* text, size_t len,
                                   const gmb_ide_filemeta_t* meta, size_t* out_len);

/* I/O grezzo: ritorna il contenuto del file (malloc'd, `*out_len` byte) o NULL. */
unsigned char* gmb_ide_file_read(const char* path, size_t* out_len);
int gmb_ide_file_write(const char* path, const unsigned char* data, size_t len);

/* Lettura/scrittura per gli host: load ricorda encoding/eol del percorso e
 * ritorna il testo UTF-8/LF; save riapplica i metadati ricordati. */
char* gmb_ide_file_load(const char* path);
int gmb_ide_file_save(const char* path, const char* text);

/* Copia i metadati da un percorso a un altro (Save As). Ritorna 1 se copiati. */
int gmb_ide_file_copy_meta(const char* from, const char* to);
int gmb_ide_file_meta_for(const char* path, gmb_ide_filemeta_t* out);
void gmb_ide_file_forget(const char* path);

/* Faccia FFI per gli host BASIC (DECLARE ... LIB "gmb_gfx"):
 * load ritorna un buffer statico valido fino alla chiamata successiva; save
 * ritorna 1 se ha scritto. */
const char* gmb_idef_file_load(const char* path);
int gmb_idef_file_save(const char* path, const char* text);

#ifdef __cplusplus
}
#endif

#endif /* GMB_IDE_FILE_H */
