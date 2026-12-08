/* FILE: gmb_db_internal.h — handle table + error buffer (commercial C engines) */
#ifndef GMB_DB_INTERNAL_H
#define GMB_DB_INTERNAL_H

#include "gmb_db.h"
#include "gmb_db_port.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <ctype.h>
#ifndef _WIN32
#include <strings.h>
#else
#define strcasecmp _stricmp
#endif

#define GMB_DB_MAX_HANDLES 64
/* Massimo numero di campi VISIBILI di una tabella DBF (formato: 255). Prima 64: un JOIN
 * di due tabelle da 40 campi (80 campi) veniva rifiutato dall'ABI anche col motore capace. */
#define GMB_DB_MAX_FIELDS  256
/* ISAM: indice secondario da INDEXED BY (limite storico del motore ISAM). */
#define GMB_DB_MAX_INDEXES 4
/* DBF: indici APERTI nello stesso momento sull'area. Il motore C ne gestisce 32
 * (GMB_DBF_ENGINE_MAX_INDEXES) ma la cache dell'area ne registrava solo 4: oltre il
 * quarto indice SET ORDER TO "<nome>" non lo trovava e INDEXORD() restava indietro. */
#define GMB_DBF_AREA_MAX_INDEXES 32
#define GMB_DB_ERRCAP      256

enum {
    GMB_H_FREE = 0,
    GMB_H_DBF,
    GMB_H_SPEED,
    GMB_H_LEDGER,
    GMB_H_ISAM,
    GMB_H_WAL,
    GMB_H_SPEED_WAL
};

typedef struct {
    char name[12];
    char type;
    unsigned char length;
    unsigned char decimals;
    unsigned int  offset; /* within record payload (after delete flag) */
    unsigned char flags;  /* VFP field flags (byte 18 del descrittore) */
    unsigned char nullable;
    int null_bit;         /* posizione nel bitmap _NullFlags (-1 = non nullable) */
    int varlen_bit;       /* V/Q: bit "varlength" nel bitmap (-1 = non V/Q) */
    unsigned int autoinc_next;
    unsigned char autoinc_step;
    int engine_index;     /* indice del descrittore nel DbfFile (per autoinc) */
} gmb_dbf_field_t;

typedef struct {
    char key[256];
    unsigned int recno;
} gmb_idx_entry_t;

typedef struct {
    struct DbfEngine* engine;
    FILE* fp; /* unused when engine is set */
    char  path[1024];
    unsigned char version;
    unsigned int  rec_count;
    unsigned short header_len;
    unsigned short rec_len;
    int field_count;
    gmb_dbf_field_t fields[GMB_DB_MAX_FIELDS];
    int recno; /* 1-based; 0 = BOF; count+1 = EOF */
    int eof;
    int bof;
    int found;
    /* LOCATE FOR … / CONTINUE: condizione dell'ultimo LOCATE (testo, allocato) e stato
     * SET DELETED (0 = OFF, default Clipper: i cancellati sono visibili). */
    char* locate_cond;
    int deleted_on;
    /* SET UNIQUE ON|OFF (Clipper): il prossimo INDEX ON crea un indice UNIQUE (una sola
     * voce per chiave). Vale per l'area corrente, come il resto dei SET del dominio. */
    int unique_index;
    int index_count;
    char index_path[GMB_DBF_AREA_MAX_INDEXES][1024];
    int  index_key_field[GMB_DBF_AREA_MAX_INDEXES];
    int  index_key_len[GMB_DBF_AREA_MAX_INDEXES];
    int  active_order; /* 0 = physical */
    char alias[64];    /* DBF USE ... ALIAS <n>: ALIAS()/SELECTED() */
    int area;          /* numero d'area 1-based (ordine di apertura), 0 = chiusa */
    int exclusive;     /* DBF SET EXCLUSIVE: flock esclusivo sul file */
    int strict_schema; /* DBF SET SCHEMA ON: validazione schema all'open */
    gmb_idx_entry_t* idx;
    int idx_n;
    int idx_pos;
    /* Visual FoxPro NULL: il campo di sistema _NullFlags (tipo '0') e' fisicamente
     * nell'ultima parte del record; qui se ne tengono offset/lunghezza (payload-relative)
     * e il numero di campi nullable (ordine fisico). */
    int null_flags_present;
    int null_flags_offset;
    int null_flags_len;
    int nullable_count;
} gmb_dbf_t;

typedef struct {
    struct Database* db;
    int curTable;
    int durability; /* SPEED SET DURABILITY: 0=Full, 1=Buffered */
    char* filter; /* SPEED SET FILTER: espressione (allocata: nessun limite di lunghezza,
                   * prima un buffer da 1024 troncava in silenzio la coda del filtro) */
} gmb_speed_t;

typedef struct {
    struct LedgerContext* ctx;
    int cursor; /* 0-based indice nella lista transazioni ordinate per ID;
                   -1 = BOF (prima della prima), nIndex = EOF (dopo l'ultima) */
} gmb_ledger_t;

typedef struct {
    struct Engine* engine;
    IsamSchema schema;
    IsamFieldSchema fields[GMB_DB_MAX_FIELDS];
    IsamIndexDefinition secs[GMB_DB_MAX_INDEXES];
    char idx_field[256];   /* campo della clausola INDEXED BY (parità C#: PK+secondary) */
    char path[1024];
    char alias[64];
    /* Cache dell'ultimo record letto da gmb_db_isam_read: la GET per CAMPO rifaceva
     * Engine_GetCurrent (lettura + parsing dell'INTERO record) per ogni campo: con F
     * campi il record veniva letto/parsato F volte. Cache su (offset, versione). */
    int64_t rd_off;
    int64_t rd_ver;
    int rd_n;
    IsamFieldValue* rd_vals;
    char* rd_buf;      /* testi del record in cache: un buffer, capacità per campo */
    int* rd_textoff;   /* offset di ogni campo in rd_buf */
    int* rd_textcap;   /* capacità di ogni campo (Length+1 dallo schema) */
    int rd_ncap;
    /* CSV di lavoro per isam_parse_values: i campi di testo possono superare i 255
     * byte (prima erano troncati da un buffer [256] fisso). */
    char* val_scratch;
    int val_scratch_cap;
} gmb_isam_t;

typedef struct {
    FILE* fp;
    char  path[1024];
    int   count;
} gmb_wal_t;

typedef struct {
    int kind;
    union {
        gmb_dbf_t    dbf;
        gmb_speed_t  speed;
        gmb_ledger_t ledger;
        gmb_isam_t   isam;
        gmb_wal_t    wal;
    } u;
} gmb_handle_t;

extern gmb_handle_t g_handles[GMB_DB_MAX_HANDLES];
extern char g_db_err[GMB_DB_ERRCAP];

int64_t gmb_db_alloc(int kind);
gmb_handle_t* gmb_db_get(int64_t h, int kind);
void gmb_db_set_err(const char* msg);
void gmb_db_write_u16(FILE* f, unsigned short v);
void gmb_db_write_u32(FILE* f, unsigned int v);
unsigned short gmb_db_read_u16(const unsigned char* p);
unsigned int   gmb_db_read_u32(const unsigned char* p);
int gmb_db_split_csv(const char* csv, char out[][256], int maxn);
void gmb_db_trim_field(char* s);
void gmb_db_dbf_after_close(int64_t h);   /* ripristina l'area corrente DBF dopo la chiusura */
void gmb_dbf_sync(gmb_handle_t* hh);
/* Risolve un path relativo col DEFAULT dir (stessa regola di DBF USE). */
void gmb_dbf_resolve_path(const char* path, char* out, int cap);

#endif
