/* ============================================================================
 * gmb_chunk.h — Loader del CompiledChunk serializzato (formato A1)
 * File: native/gmb_vm_c/gmb_chunk.h
 * Deserializza il byte[] prodotto da ChunkSerializer.cs (MAGIC "GMBC", big-endian).
 * ============================================================================ */

#ifndef GMB_CHUNK_H
#define GMB_CHUNK_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "gmb_vm_value.h"

#ifdef __cplusplus
extern "C" {
#endif

#define GMB_CHUNK_MAGIC "GMBC"
/* 4 = PRINT # (PRINT_FILE) con un TAG DI TIPO prima di ogni argomento (2026-12-10): slot
 * numerico 0 = dato (il valore segue), 1 = zona di 14 colonne del separatore ','.
 * 3 = tabella delle firme callback in coda a OP_CALL_FFI_T (2026-11-11: firma interna dei
 * callback PER-SLOT, arità 0-64). La 2 (descrittore FFI per argomento, 2026-11-06) resta letta;
 * la 1 (formato storico a maschere) è valida solo per chunk SENZA chiamate FFI, altrimenti
 * errore esplicito ("ricompilare"), mai un parse silenzioso. */
#define GMB_CHUNK_VERSION 4
/* Prima versione con il layout a tag di PRINT #: un chunk < 4 ha UN solo slot per argomento,
 * quindi la VM/C deve rifiutare PRINT # con un errore esplicito invece di leggere un valore
 * 0/1 come tag (un chunk salvato prima del 2026-12-10). */
#define GMB_CHUNK_PRINTFILE_TAG_VERSION 4

/* ---- Tipi di valore nel constant pool ---- */
enum {
    GMB_CONST_NIL = 0,
    GMB_CONST_DOUBLE = 1,
    GMB_CONST_STRING = 2,
    GMB_CONST_DICT = 3,
    GMB_CONST_LIST = 4,
    GMB_CONST_INT = 5,
    GMB_CONST_DATATYPE = 6,   /* categoria 0=num 1=str 2=other */
};

/* Categoria DataType (specchio del default value della VM C#) */
enum { GMB_DT_NUM = 0, GMB_DT_STR = 1, GMB_DT_OTHER = 2 };

/* ---- Costanti: dict e list (descrittori UDT/class) ---- */
typedef struct gmb_chunk_dict_entry {
    /* chiave: int o stringa */
    int      key_is_int;
    int64_t  key_int;
    char*    key_str;
    /* valore: boxed */
    int      val_type;         /* GMB_CONST_* */
    double   val_double;
    char*    val_str;
    /* dict/list ricorsivi */
    struct gmb_chunk_dict*    val_dict;
    struct gmb_chunk_list*    val_list;
    uint8_t  val_dt_cat;
} gmb_chunk_dict_entry_t;

typedef struct gmb_chunk_dict {
    uint32_t count;
    gmb_chunk_dict_entry_t* entries;
} gmb_chunk_dict_t;

typedef struct gmb_chunk_list {
    uint32_t count;
    gmb_chunk_dict_entry_t* items;  /* riusa la stessa entry boxed */
} gmb_chunk_list_t;

/* ---- Valore boxed generico (costante o DATA) ---- */
typedef struct {
    int type;               /* GMB_CONST_* */
    double d;
    char*  s;
    /* Lunghezza ESPLICITA della stringa (0 = usa strlen). Le costanti binarie
     * (EMBEDFILE) possono contenere NUL: il wire format porta già la lunghezza, qui
     * la conserviamo per materializzare la stringa senza troncarla. */
    uint32_t s_len;
    gmb_chunk_dict_t* dict;
    gmb_chunk_list_t* list;
    uint8_t dt_cat;
} gmb_value_t;

/* ---- Chunk deserializzato ---- */
typedef struct {
    uint8_t* code;
    uint32_t code_len;
    uint32_t* lines;          /* code_len entries (può essere NULL se non richiesto) */
    gmb_value_t* constants;
    uint32_t consts_len;
    gmb_value_t* data;
    uint32_t data_len;
    int32_t entry_point;
    uint32_t global_count;
    /* procedure name -> addr */
    char**   proc_names;
    uint32_t* proc_addrs;
    uint32_t proc_count;
    /* addr -> arity */
    uint32_t* arity_addrs;
    uint32_t* arity_vals;
    uint32_t arity_count;
    /* nomi globali (slot → nome), coda opzionale del GMBC */
    char**   global_names;
    uint32_t global_name_count;
    /* LOCAL COUNT (coda opzionale A1) */
    uint32_t local_count;
    /* TRY regions (unwind sospendibile, coda opzionale A1): indirizzo dell'opcode
     * OP_PUSH_TRY -> (FinallyIp, EndIp, HasCatch). Specchio di
     * CompiledChunk.TryRegions/TryRegionMetadata (Compiler.Exceptions.cs). */
    uint32_t* try_ips;
    uint32_t* try_finally_ips;
    uint32_t* try_end_ips;
    uint8_t*  try_has_catch;
    uint32_t  try_region_count;
    /* Intervalli [start,end) del bytecode emesso da OGNI istruzione BASIC (coda FINALE
     * opzionale A1; annidati: il corpo di un IF è dentro l'intervallo dell'IF). Servono a
     * RESUME NEXT: la ripresa va all'END dell'istruzione che contiene l'opcode fallito (la
     * più interna), non allo STORE che segue un errore nato a metà di un'espressione.
     * Specchio di CompiledChunk.StatementRanges. */
    uint32_t* stmt_starts;
    uint32_t* stmt_ends;
    uint32_t  stmt_range_count;
    /* LOCAL NUMERIC (coda FINALE opzionale A1): per procedura (indirizzo iniziale), quali
     * slot locali sono numerici (default 0). La VM inizializza quegli slot alla creazione
     * del frame/root: senza, una variabile mai scritta restava nil (TYPENAME NIL, stampa
     * vuota) mentre IL/C99Native danno 0/DOUBLE. Specchio ProcedureLocalNumeric. */
    uint32_t* plnum_addrs;
    uint8_t** plnum_flags;
    uint32_t* plnum_counts;
    uint32_t  plnum_count;
    /* USES TRAY (coda FINALE opzionale): il programma usa il namespace TRAY. Il pump della
     * coda va fatto sul MAIN THREAD del host (Cocoa/NSStatusItem) mentre il BASIC gira sui
     * worker: attivo solo per questi programmi. Specchio CompiledChunk.UsesTray. */
    uint8_t   uses_tray;
    /* nomi locali per procedura (coda opzionale A1, S_eval EVAL/macro): per voce indirizzo
     * di inizio procedura + nomi per slot (NULL = slot anonimo). Specchio di
     * CompiledChunk.ProcedureLocalNames (C#) / ploc_* del compilatore nativo. */
    uint32_t* ploc_addrs;
    char***   ploc_names;
    uint32_t* ploc_counts;
    uint32_t  ploc_count;
    /* DEFAULT dei parametri OPTIONAL per procedura (coda FINALE opzionale A1): per voce
     * indirizzo di inizio procedura + nparams + per parametro kind {0=nessuno,1=f64,2=stringa}.
     * Servono a `gmb_vm_call_proc_sync_vals` (macro che chiama una procedura: gli argomenti
     * omessi prendono il default dichiarato). Specchio CompiledChunk.ProcedureParamDefaults. */
    uint32_t* pdef_addrs;
    uint32_t* pdef_counts;
    uint8_t** pdef_kinds;
    double**  pdef_nums;
    char***   pdef_strs;
    uint32_t  pdef_count;
    /* TESTO SORGENTE (coda opzionale): testo delle righe, indice 0 = riga 1, per
     * ERR.SourceLineText. Specchio CompiledChunk.SourceTexts. */
    char**    src_texts;
    uint32_t  src_text_count;
    /* pool di stringhe deserializzate (ownership) */
    char** _strings;
    uint32_t _strings_count;
    uint32_t _strings_cap;
    /* Versione del formato letta dall'header: 1 = storico (maschere FFI), 2 = descrittore
     * per argomento. Un OP_CALL_FFI_T in un chunk v1 è un errore esplicito (ricompilare). */
    uint8_t   version;
    /* Refcount: il chunk compilato è IMMUTABILE durante l'esecuzione → la cache in-memory del
     * motore BSP lo condivide fra render concorrenti (eviction quando l'ultimo render finisce). */
    int refs;
} gmb_chunk_t;

/* ---- API ---- */
gmb_chunk_t* gmb_chunk_load(const uint8_t* data, size_t len, bool load_lines);
void         gmb_chunk_free(gmb_chunk_t* chunk);
/* Aggiunge una referenza (il chunk è condivisibile: immutabile dopo il load). */
gmb_chunk_t* gmb_chunk_retain(gmb_chunk_t* chunk);

/* Accesso costanti */
const gmb_value_t* gmb_chunk_const(const gmb_chunk_t* chunk, uint32_t idx);
/* Lookup TRY region per indirizzo opcode OP_PUSH_TRY (ritorna 0 se assente, 1 se trovata). */
int gmb_chunk_try_region(const gmb_chunk_t* chunk, int try_ip, uint32_t* finally_ip, uint32_t* end_ip, int* has_catch);
/* Risolve uno slot locale per nome nella procedura che contiene ip (indirizzo di inizio
 * massimo <= ip, confronto case-insensitive con retry senza suffisso tipo come
 * gmb_expr lookup). Ritorna lo slot o -1 (sconosciuto / fuori da ogni procedura nota). */
int gmb_chunk_local_slot(const gmb_chunk_t* chunk, int ip, const char* name);
/* Valore di default per un campo (da categoria DataType): numerico → 0.0, stringa → "" */
gmb_value_t gmb_field_default(uint8_t dt_cat);

#ifdef __cplusplus
}
#endif

#endif /* GMB_CHUNK_H */
