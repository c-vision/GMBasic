/* ============================================================================
 * gmb_record.h — codec RECORD di file RANDOM (layout canonico packed LE).
 * Fonte unica per VM/C, C99Native e (via ABI piatta/PInvoke) CommonLib.RandomRecordCodec:
 *   t BIT(1) y BYTE(1) Y SBYTE(1) i INTEGER(2) I UINT(2) f SINGLE(4)
 *   l LONG(8) d DOUBLE(8) c CURRENCY(16: int64*10000 + 8 zero) sN STRING*N(N+1)
 * ============================================================================ */
#ifndef GMB_RECORD_H
#define GMB_RECORD_H

#include "gmb_runtime.h"
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct gmb_record_value {
    double d;           /* valore numerico (t/y/Y/i/I/f/d/c; default per l) */
    long long i;        /* valore intero esatto per l */
    const char* s;      /* testo per sN (NULL = "") */
} gmb_record_value_t;

typedef struct gmb_record_out {
    int kind;           /* 0=double, 1=long long, 2=string */
    double d;
    long long i;
    char* s;            /* allocata (da liberare con gmb_record_free_out) */
} gmb_record_out_t;

/* Larghezza in byte del layout descritto dai token. */
gmb_int_t gmb_record_size_tokens(const char* tokens);

/* Normalizza la lunghezza record: <=0 → 128, oltre int.Max → int.Max. */
int gmb_record_mark_len(long long record_length);
/* Offset (byte) del record 1-based da rec_len: 0 = posizione corrente (record <= 0),
 * 1 = usa *out_offset = (record-1)*rec_len, -1 se rec_len < 0. */
int gmb_record_seek_offset(long long record, int rec_len, long long* out_offset);
/* 0 se il layout sta in rec_len, -2 se lo supera (stessa convenzione di encode). */
int gmb_record_check_len(const char* tokens, int rec_len);

/* Codifica i valori nel buffer (out_len byte, azzerato); 0 ok, -2 layout > out_len. */
int gmb_record_encode_tokens(const char* tokens, const gmb_record_value_t* vals,
                             int nvals, unsigned char* out, int out_len);

/* Decodifica il record: alloca *out_vals / *out_count (liberare con gmb_record_free_out). */
int gmb_record_decode_tokens(const char* tokens, const unsigned char* rec, int rec_len,
                             gmb_record_out_t** out_vals, int* out_count);
void gmb_record_free_out(gmb_record_out_t* vals, int count);

/* Scompone il descrittore "nome:token;nome:token" in nomi e token concatenati. */
int  gmb_record_parse_descriptor(const char* descriptor, char*** out_names,
                                 char** out_tokens, int* out_count);
void gmb_record_free_descriptor(char** names, int count, char* tokens);

/* Coercizione valore BASIC → record: TRUE = -1, FALSE = 0; testo numerico via
 * NumberStyles.Float invariante (virgola decimale, segno, esponente, spazi esterni;
 * vuoto o non numerico → 0). */
double gmb_record_bool_to_double(int value);
double gmb_record_string_to_double(const char* text);
/* Messaggi errore RECORD (heap, gmb_record_free_str): kind 1 = Bad record length. */
char* gmb_record_error_text(int kind);
void  gmb_record_free_str(void* p);

#ifdef __cplusplus
}
#endif

#endif /* GMB_RECORD_H */
