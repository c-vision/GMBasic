/* ============================================================================
 * gmb_db.h — ABI commerciale DBF / ISAM / SPEED / LEDGER (D8/D11)
 * File: native/gmb_db_c/include/gmb_db.h
 *
 * NON è il runtime community. I stub gmb_dbf_* in gmb_runtime.h restano stub.
 * Handle opachi int64_t. Errori: codice + gmb_db_last_error. Niente eccezioni.
 * ============================================================================ */

#ifndef GMB_DB_H
#define GMB_DB_H

#include <stdint.h>
#include <stddef.h>
#include "gmb_runtime.h"
/* Ordinali TokenKind usati dall'ABI DB (GMB_DB_TOK_*): GENERATI da TokenKind.cs. */
#include "gmb_db_tokenkind_gen.h"

#ifdef __cplusplus
extern "C" {
#endif

#if defined(_WIN32) && defined(GMB_DB_BUILD_SHARED)
#  define GMB_DB_API __declspec(dllexport)
#else
#  define GMB_DB_API
#endif

#define GMB_DB_OK          0
#define GMB_DB_ERR        -1
#define GMB_DB_NOTFOUND    1
#define GMB_DB_VERSION     0x00010000
#define GMB_DB_LEDGER_NAME 128

/* SysCall ordinals — keep in sync with Compiler.SysCall (SysCalls.cs) */
#define GMB_SYS_ISAM_USE        65
#define GMB_SYS_ISAM_SELECT     66
#define GMB_SYS_ISAM_SET_RELATION 80
#define GMB_SYS_ISAM_JOIN_WITH   85
#define GMB_SYS_ISAM_RECORD     67
#define GMB_SYS_ISAM_SKIP       68
/* `GMB_SYS_ISAM_RECORD` (ISAM GO) e `GMB_SYS_SPEED_GO` (SPEED GO) trasportano
 * `stmt.Location.Kind`, che il compilatore C# emette come valore GREZZO dell'enum
 * `TokenKind` (`Compiler.Isam.cs` / `Compiler.Speed.cs`: EmitConstant((double)kind)),
 * cioè la posizione del membro in common/Ast/TokenKind.cs.
 *
 * Qui NON si scrivono numeri: gli ordinali arrivano da `gmb_db_tokenkind_gen.h`, GENERATO
 * da TokenKind.cs da `tools/gen_db_tokenkind.bas` (che con `--check` esce 1 sul drift).
 * Scritti a mano si sono disallineati tre volte (498 → 479 → 480, mentre i valori reali
 * erano 480/481 e poi 482/483): `TOP` finiva nel ramo BOTTOM e `BOTTOM` in un no-op muto
 * senza alcun errore (bug VM-C-Ordinali-TokenKind-Hardcoded-Stale). */
#define GMB_SYS_ISAM_SEEK       69
#define GMB_SYS_ISAM_DELETE     70
#define GMB_SYS_ISAM_RECALL     71
#define GMB_SYS_ISAM_PACK       72
#define GMB_SYS_ISAM_REINDEX    73
#define GMB_SYS_ISAM_REPAIR     74
#define GMB_SYS_ISAM_BACKUP     75
#define GMB_SYS_ISAM_APPEND     76
#define GMB_SYS_ISAM_LOCK       77
#define GMB_SYS_ISAM_UNLOCK     78
#define GMB_SYS_ISAM_SET_ORDER  79
#define GMB_SYS_ISAM_CREATE_INDEX 81
#define GMB_SYS_ISAM_DROP_INDEX 82
#define GMB_SYS_ISAM_VALIDATE   83
#define GMB_SYS_ISAM_COPY_TO    84
#define GMB_SYS_ISAM_SORT_TO    86
#define GMB_SYS_ISAM_SET_FILTER 87
#define GMB_SYS_ISAM_INTEGRITY  88
#define GMB_SYS_ISAM_INFO       89
#define GMB_SYS_ISAM_EOF        90
#define GMB_SYS_ISAM_BOF        91
/* SysCall.ISAM_RECNO (common/Compiler/SysCalls.cs) = 357: ISAM.RECNO(alias). Il valore
 * era fissato a 355 ma l'enum C# e' cresciuto (2 voci inserite prima di ISAM_RECNO) →
 * il chunk emetteva 357 e la route table VM/C (355) non lo instradava → RECNO sempre 0. */
#define GMB_SYS_ISAM_RECNO      357
#define GMB_SYS_ISAM_PUT        106
#define GMB_SYS_ISAM_APPENDMANY 110
/* SysCall.ISAM_CLOSE (common/Compiler/SysCalls.cs, valore ESPLICITO 440): ISAM CLOSE [alias] chiude l'area. */
#define GMB_SYS_ISAM_CLOSE      440
#define GMB_SYS_ISAM_SET_REPLICATION 107
#define GMB_SYS_ISAM_APPLY_REPLICATION 108
#define GMB_SYS_ISAM_FOLLOW_REPLICATION 109
#define GMB_SYS_BEGIN_TRANSACTION 111
#define GMB_SYS_COMMIT          112
#define GMB_SYS_ROLLBACK        113
#define GMB_SYS_DBF_USE         117
#define GMB_SYS_DBF_GET_RECORD  119
/* DBF GET su variabile UDT tipizzata: (src dict nome→valore, dest istanza) → riempie i campi.
 * Stesso numero del membro C# `SysCall.DBF_FILL_UDT` (Compilatore PCode/VM-C condividono il
 * chunk: il compilatore emette questa syscall per ENTRAMBE le gambe). */
#define GMB_SYS_DBF_FILL_UDT    576
#define GMB_SYS_DBF_SELECT      118
#define GMB_SYS_DBF_SORT        123
#define GMB_SYS_DBF_UPDATE      124
#define GMB_SYS_DBF_TOTAL_ON    125
#define GMB_SYS_DBF_CLOSE_DATABASES 131
#define GMB_SYS_DBF_APPEND_FROM 137
#define GMB_SYS_DBF_JOIN_WITH   138
#define GMB_SYS_DBF_COPY_STRUCTURE 139
#define GMB_SYS_DBF_SET_RELATION 141
#define GMB_SYS_DBF_INDEX_ON    142
#define GMB_SYS_DBF_SET_DEFAULT 144
#define GMB_SYS_DBF_SET_PATH    145
#define GMB_SYS_DBF_SET_EXCLUSIVE 146
#define GMB_SYS_DBF_SET_SCHEMA  147
#define GMB_SYS_CONVERT_DBF_TO_ISAM 116
#define GMB_SYS_DBF_CONVERT_TO_ISAM 150
#define GMB_SYS_DBF_APPENDMANY  154
#define GMB_SYS_DBF_SET_DURABILITY 155
#define GMB_SYS_DBF_SET_REPLICATION 159
#define GMB_SYS_DBF_APPLY_REPLICATION 160
#define GMB_SYS_DBF_FOLLOW_REPLICATION 161
#define GMB_SYS_DBF_CREATE_TABLE 153
#define GMB_SYS_DBF_APPEND_RECORD 136
#define GMB_SYS_DBF_REPLACE     120
#define GMB_SYS_DBF_DELETE      121
#define GMB_SYS_DBF_RECALL      122
#define GMB_SYS_DBF_PACK        126
#define GMB_SYS_DBF_ZAP         127
#define GMB_SYS_DBF_GO          128
#define GMB_SYS_DBF_SKIP        129
#define GMB_SYS_DBF_SEEK        130
#define GMB_SYS_DBF_SET_DELETED 132
#define GMB_SYS_DBF_SET_FILTER  133
#define GMB_SYS_DBF_COPY_TO     134
#define GMB_SYS_DBF_REINDEX     135
#define GMB_SYS_DBF_SET_ORDER   140
#define GMB_SYS_DBF_SET_EXACT   143
#define GMB_SYS_DBF_SET_NEAR    597
#define GMB_SYS_DBF_LOCATE      598
#define GMB_SYS_DBF_CONTINUE    599
#define GMB_SYS_DBF_SET_UNIQUE  600
#define GMB_SYS_DBF_SET_INDEX   601
#define GMB_SYS_DBF_CLEAR_RELATION 602
#define GMB_SYS_DBF_AGGREGATE_EXPR 603
#define GMB_SYS_DBF_COPY_STRUCTURE_EXTENDED 604
#define GMB_SYS_DBF_CREATE_FROM 605
#define GMB_SYS_DBF_APPEND_BLANK 148
#define GMB_SYS_DBF_VALIDATE    149
#define GMB_SYS_DBF_RECNO       151
#define GMB_SYS_DBF_LASTREC     152
#define GMB_SYS_DBF_BEGIN_GROUP_COMMIT 156
#define GMB_SYS_DBF_END_GROUP_COMMIT 157
#define GMB_SYS_DBF_LUPDATE       162
#define GMB_SYS_DBF_CLOSE_CURRENT 158
#define GMB_SYS_DBF_CLOSE_AREA 459   /* DBF CLOSE <alias|area>: chiude SOLO l'area */
#define GMB_SYS_SPEED_OPEN      163
#define GMB_SYS_SPEED_USE       164
#define GMB_SYS_SPEED_CREATE_INDEX 165
#define GMB_SYS_SPEED_DROP_INDEX 166
#define GMB_SYS_SPEED_DELETE_RECORD 169
#define GMB_SYS_SPEED_SET_FILTER 174
#define GMB_SYS_SPEED_SET_RELATION 175
#define GMB_SYS_SPEED_CREATE_VIEW 177
#define GMB_SYS_SPEED_REFRESH_VIEW 178
#define GMB_SYS_SPEED_DROP_VIEW  179
#define GMB_SYS_SPEED_PUT       168
#define GMB_SYS_SPEED_GET       167
#define GMB_SYS_SPEED_SEEK      170
#define GMB_SYS_SPEED_GO        171
#define GMB_SYS_SPEED_SKIP      172
#define GMB_SYS_SPEED_SET_ORDER 173
#define GMB_SYS_SPEED_SETMANY    180
#define GMB_SYS_SPEED_SELECT    176
#define GMB_SYS_SPEED_CLOSE     383
#define GMB_SYS_LEDGER_OPEN     181
#define GMB_SYS_LEDGER_ADD      182
#define GMB_SYS_LEDGER_EDIT     186
#define GMB_SYS_LEDGER_BUDGET   193
#define GMB_SYS_LEDGER_VARIANCE 194
#define GMB_SYS_LEDGER_ACCOUNTS 191
#define GMB_SYS_LEDGER_BALANCE  184
#define GMB_SYS_LEDGER_REGISTER 183
#define GMB_SYS_LEDGER_PLOT     195
#define GMB_SYS_LEDGER_GET      185
#define GMB_SYS_LEDGER_DELETE   187
#define GMB_SYS_LEDGER_SAVE     188
#define GMB_SYS_LEDGER_CLOSE    189
#define GMB_SYS_LEDGER_PACK     190
#define GMB_SYS_LEDGER_VALIDATE 192
#define GMB_SYS_LEDGER_IMPORT   196

/* DBF report/query/listing (Cat3) — valori = posizioni enum C# (fine) */
#define GMB_SYS_DBF_LIST         363
#define GMB_SYS_DBF_CREATE_VIEW  364
#define GMB_SYS_DBF_AGGREGATE    365
#define GMB_SYS_DBF_REPORT       366

GMB_DB_API int32_t  gmb_db_version(void);
GMB_DB_API int      gmb_db_last_error(char* buf, int cap);

/* ---- DBF (dBase III/IV / VFP header) ----------------------------------- */
GMB_DB_API int64_t  gmb_db_dbf_create(const char* path, const char* field_defs);
GMB_DB_API int64_t  gmb_db_dbf_open(const char* path);
GMB_DB_API int      gmb_db_dbf_close(int64_t h);
GMB_DB_API int      gmb_db_dbf_close_all(void);
GMB_DB_API int      gmb_db_dbf_gotop(int64_t h);
GMB_DB_API int      gmb_db_dbf_gobottom(int64_t h);
GMB_DB_API int      gmb_db_dbf_go(int64_t h, int recno);
GMB_DB_API int      gmb_db_dbf_skip(int64_t h, int n);
GMB_DB_API int      gmb_db_dbf_eof(int64_t h);
GMB_DB_API int      gmb_db_dbf_bof(int64_t h);
GMB_DB_API int      gmb_db_dbf_found(int64_t h);
GMB_DB_API int      gmb_db_dbf_recno(int64_t h);
GMB_DB_API int      gmb_db_dbf_lastrec(int64_t h);
GMB_DB_API int      gmb_db_dbf_deleted(int64_t h);
GMB_DB_API int      gmb_db_dbf_field_count(int64_t h);
GMB_DB_API int      gmb_db_dbf_field_name(int64_t h, int idx, char* buf, int cap);
GMB_DB_API int      gmb_db_dbf_lookup(int64_t h, const char* retField, const char* searchVal, const char* searchField, char* out, int cap);
GMB_DB_API int      gmb_db_dbf_record_size(int64_t h);
GMB_DB_API int      gmb_db_dbf_relation_key(int64_t h, char* buf, int cap);
GMB_DB_API int      gmb_db_dbf_field_type(int64_t h, int idx);
/* Lunghezza in byte e decimali dichiarati del campo i-esimo: servono al driver C# per
 * ricostruire lo schema (JOIN/sidecar) dal file, senza duplicare il parser dell'header. */
GMB_DB_API int      gmb_db_dbf_field_length(int64_t h, int idx);
GMB_DB_API int      gmb_db_dbf_field_decimals(int64_t h, int idx);
GMB_DB_API int      gmb_db_dbf_get_field(int64_t h, int idx, char* buf, int cap);
/* Varianti DINAMICHE (malloc, liberare con gmb_db_free): restituiscono il testo COMPLETO
 * del campo, senza il tetto dei buffer dei chiamanti. Servono per i MEMO e per le stringhe
 * lunghe (record larghi): con i buffer fissi il valore veniva troncato. */
GMB_DB_API char*    gmb_db_dbf_get_field_alloc(int64_t h, int idx);
/* Visual FoxPro: NULL del campo i-esimo nel record corrente. */
GMB_DB_API int      gmb_db_dbf_field_is_null(int64_t h, int idx);
GMB_DB_API int      gmb_db_dbf_set_null(int64_t h, int idx, int isNull);
GMB_DB_API int      gmb_db_dbf_set_null_by_name(int64_t h, const char* name, int isNull);
GMB_DB_API int      gmb_db_dbf_set_null_or_empty(int64_t h, const char* name, int isNull);
GMB_DB_API char*    gmb_db_dbf_lookup_alloc(int64_t h, const char* retField, const char* searchVal, const char* searchField);
GMB_DB_API gmb_string_t gmb_db_dbf_get_field_str(int64_t h, int idx);
GMB_DB_API void     gmb_db_free(void* p);
GMB_DB_API int      gmb_db_dbf_get_field_name(int64_t h, const char* name, char* buf, int cap);
GMB_DB_API gmb_val_t gmb_db_dbf_field_val_name(int64_t h, const char* name);
/* DBF GET <variabile UDT tipizzata>: riempie l'istanza `o` (campi in `o->data`) con i valori
 * del record corrente. `layout` = "campo:offset:tipo,..." (sintassi del registro UDT, la stessa
 * passata alle APPENDMANY): tipo 2 = campo STRING (gmb_string_t nella struct), ogni altro tipo
 * è scritto come gmb_double_t — il layout di `map_type` del transpiler. Il nome del campo DBF è
 * risolto late-binding (troncamento a 10 caratteri compreso), quindi il TYPE può usare nomi
 * più lunghi di quelli su disco. */
GMB_DB_API int      gmb_db_dbf_get_udt(int64_t h, gmb_obj_t* o, const char* layout);
GMB_DB_API int      gmb_db_dbf_append(int64_t h, const char* values_csv);
/* APPEND MANY dal gestito (P/Invoke): un CSV per record, group commit. Ritorna i record
 * scritti. Stessa semantica di append_many_boxed, senza oggetti runtime da attraversare. */
GMB_DB_API int      gmb_db_dbf_append_many_csv(int64_t h, const char* const* records, int n);
/* APPEND da VALORI TESTUALI nell'ordine dello schema (nessun CSV, quindi nessun tetto per
 * cella: i MEMO/stringhe lunghe arrivano interi). append_many_values = nrows*nfields piatti. */
GMB_DB_API int      gmb_db_dbf_append_values(int64_t h, const char* const* values, int n);
/* Varianti con maschera NULL (Visual FoxPro): nulls[i] != 0 = campo NULL. */
GMB_DB_API int      gmb_db_dbf_append_values_null(int64_t h, const char* const* values, const int* nulls, int n);
GMB_DB_API int      gmb_db_dbf_append_many_values(int64_t h, const char* const* values, int nrows, int nfields);
GMB_DB_API int      gmb_db_dbf_append_many_values_null(int64_t h, const char* const* values, const int* nulls, int nrows, int nfields);
/* APPEND da gmb_val_t (emitter C99 / VM/C): converte col runtime e appende. */
GMB_DB_API int      gmb_db_dbf_append_boxed(int64_t h, const gmb_val_t* vals, int n);
GMB_DB_API int      gmb_db_dbf_append_many(int64_t h, gmb_list_t list);
GMB_DB_API int      gmb_db_dbf_append_many_boxed(int64_t h, const gmb_val_t* vals, int n);
/* Varianti con LAYOUT del TYPE esplicito — stessa ragione di gmb_db_isam_append_many_layout:
 * il registro UDT di gmb_runtime_c è stato per immagine e libgmb_db ne ha una copia propria. */
GMB_DB_API int      gmb_db_dbf_append_many_layout(int64_t h, gmb_list_t list, const char* layout);
GMB_DB_API int      gmb_db_dbf_append_many_boxed_layout(int64_t h, const gmb_val_t* vals, int n,
                                                        const char* layout);
GMB_DB_API int      gmb_db_isam_append_many_boxed(int64_t h, const gmb_val_t* vals, int n);
/* Varianti con LAYOUT esplicito del TYPE: "campo:offset:tipo,..." (t 0=int 1=double
 * 2=string 3=bool), la stessa sintassi del registro UDT di gmb_runtime_c.
 *
 * Perché servono. Il registro UDT di gmb_runtime_c è STATO PER IMMAGINE: `libgmb_db` porta
 * dentro una copia statica del runtime, quindi la `gmb_type_register_udt` chiamata dal
 * PROGRAMMA non è la stessa che `gmb_db_isam_append_many` interroga. L'effetto misurato sulla
 * gamba C99 era `ISAM.APPENDMANY(list)` che scriveva record con OGNI campo vuoto (chiave ""),
 * mentre il conteggio tornava "giusto": lookup fallito → campo "" → 3 righe identiche.
 * Passando il layout come DATO il percorso non dipende più da quale copia del runtime risponde. */
GMB_DB_API int      gmb_db_isam_append_many_layout(int64_t h, gmb_list_t list, const char* layout);
GMB_DB_API int      gmb_db_isam_append_many_boxed_layout(int64_t h, const gmb_val_t* vals, int n,
                                                         const char* layout);
GMB_DB_API int      gmb_db_dbf_replace_field(int64_t h, int idx, const char* value);
GMB_DB_API int      gmb_db_dbf_delete(int64_t h);
GMB_DB_API int      gmb_db_dbf_recall(int64_t h);
GMB_DB_API int      gmb_db_dbf_pack(int64_t h);
GMB_DB_API int      gmb_db_dbf_index_on(int64_t h, const char* field, const char* index_path, int unique);
/* `INDEX ON <key> TAG <nome> OF <file.mdx|cdx>`: crea/sostituisce il TAG nel file compound. */
GMB_DB_API int      gmb_db_dbf_index_on_tag(int64_t h, const char* field, const char* index_path,
                                            int unique, const char* tag);
/* INDEX ON ... [FOR <cond>]: indice PARZIALE (solo i record che soddisfano la condizione);
 * la condizione resta nell'indice e viene riapplicata da REINDEX/PACK. */
GMB_DB_API int      gmb_db_dbf_index_on_cond(int64_t h, const char* field, const char* index_path,
                                             int unique, const char* tag, const char* condition);
GMB_DB_API int      gmb_db_dbf_append_blank(int64_t h);
GMB_DB_API int      gmb_db_dbf_export(int64_t h, const char* path, int fmt);   /* fmt 0=CSV 1=JSON */
GMB_DB_API int      gmb_db_dbf_import(int64_t h, const char* path, int fmt);
GMB_DB_API int      gmb_db_dbf_append_from(int64_t h, const char* sourceFilePath);
GMB_DB_API int      gmb_db_dbf_append_from_cond(int64_t h, const char* sourceFilePath, const char* condition);
/* APPEND FROM con PROIEZIONE (FIELDS): `fieldsCsv` = "A,B" (NULL/vuoto = tutti i campi comuni). */
GMB_DB_API int      gmb_db_dbf_append_from_fields(int64_t h, const char* sourceFilePath,
                                                  const char* condition, const char* fieldsCsv);
/* APPEND FROM con WHILE: la clausola si valuta sul file SORGENTE (si ferma al primo
 * record che non soddisfa); `condition` resta il FOR. */
GMB_DB_API int      gmb_db_dbf_append_from_fields_while(int64_t h, const char* sourceFilePath,
                                                        const char* condition, const char* fieldsCsv,
                                                        const char* whileCondition);
/* SCOPE Clipper (0=ALL 1=NEXT 2=REST 3=RECORD) su COPY/SORT/TOTAL/APPEND FROM. */
GMB_DB_API int      gmb_db_dbf_append_from_ranged(int64_t h, const char* sourceFilePath,
                                                  const char* condition, const char* fieldsCsv,
                                                  const char* whileCondition,
                                                  int scopeKind, int scopeCount);
/* APPEND FROM <file> SDF | DELIMITED [WITH ...]: file di TESTO (una riga per record). */
GMB_DB_API int      gmb_db_dbf_append_from_sdf(int64_t h, const char* sourceFilePath);
GMB_DB_API int      gmb_db_dbf_append_from_delimited(int64_t h, const char* sourceFilePath,
                                                     int delim, int quoted);
/* COPY TO <file> SDF | DELIMITED [WITH ...]: esporta in TESTO (una riga per record). */
GMB_DB_API int      gmb_db_dbf_copy_to_text(int64_t h, const char* destPath, const char* fieldsCsv,
                                            int delimited, int delim, int quoted);
GMB_DB_API int      gmb_db_dbf_copy_to(int64_t h, const char* destPath);
/* COPY TO con PROIEZIONE: la tabella di uscita ha solo i campi elencati ("A,B"). */
GMB_DB_API int      gmb_db_dbf_copy_to_fields(int64_t h, const char* destPath, const char* fieldsCsv);
/* COPY TO unificato DBF/SDF/DELIMITED con scope: format 0=DBF 1=SDF 2=DELIMITED;
 * forText salta, whileText TERMINA la scansione (semantica Clipper). */
GMB_DB_API int      gmb_db_dbf_copy_to_scope(int64_t h, const char* destPath, const char* fieldsCsv,
                                             int format, int delim, int quoted,
                                             const char* forText, const char* whileText);
GMB_DB_API int      gmb_db_dbf_copy_to_ranged(int64_t h, const char* destPath, const char* fieldsCsv,
                                              int format, int delim, int quoted,
                                              const char* forText, const char* whileText,
                                              int scopeKind, int scopeCount);
GMB_DB_API int      gmb_db_dbf_sort_to(int64_t h, const char* destPath, const char* fieldName, int descending);
GMB_DB_API int      gmb_db_dbf_sort_to_multi(int64_t h, const char* destPath, const char* fieldsCsv, const char* descCsv);
GMB_DB_API int      gmb_db_dbf_sort_to_multi_scope(int64_t h, const char* destPath, const char* fieldsCsv,
                                                   const char* descCsv, const char* forText, const char* whileText);
GMB_DB_API int      gmb_db_dbf_sort_to_multi_ranged(int64_t h, const char* destPath, const char* fieldsCsv,
                                                    const char* descCsv, const char* forText, const char* whileText,
                                                    int scopeKind, int scopeCount);
GMB_DB_API int      gmb_db_dbf_copy_structure(int64_t h, const char* newFilePath);
/* COPY STRUCTURE EXTENDED: DBF di descrittori (FIELD_NAME/TYPE/LEN/DEC). */
GMB_DB_API int      gmb_db_dbf_copy_structure_extended(int64_t h, const char* newFilePath);
/* CREATE <file> FROM <struttura>: crea E APRE il file; ritorna l'handle (>=0) o -1. */
GMB_DB_API int64_t  gmb_db_dbf_create_from(const char* newFilePath, const char* structureFilePath);
GMB_DB_API int      gmb_db_dbf_total_on(int64_t h, const char* destPath, const char* keyField, const char* sumFieldsCsv);
GMB_DB_API int      gmb_db_dbf_total_on_cond(int64_t h, const char* destPath, const char* keyField, const char* sumFieldsCsv, const char* condition);
GMB_DB_API int      gmb_db_dbf_total_on_scope(int64_t h, const char* destPath, const char* keyField,
                                              const char* sumFieldsCsv, const char* condition,
                                              const char* whileCondition);
GMB_DB_API int      gmb_db_dbf_total_on_ranged(int64_t h, const char* destPath, const char* keyField,
                                               const char* sumFieldsCsv, const char* condition,
                                               const char* whileCondition,
                                               int scopeKind, int scopeCount);
/* SUM/AVERAGE/COUNT scalari (Clipper: `SUM <expr> TO <var>`): kind 0=SUM, 1=AVERAGE,
 * 2=COUNT. out_value = somma/media/conteggio; out_count = record considerati. */
GMB_DB_API int      gmb_db_dbf_aggregate_expr(int64_t h, const char* expression, int kind,
                                               const char* condition, const char* whileCondition,
                                               int scopeKind, int scopeCount,
                                               double* outValue, double* outCount);
GMB_DB_API int      gmb_db_dbf_zap(int64_t h);
GMB_DB_API int      gmb_db_dbf_set_filter(int64_t h, const char* expression);
/* LOCATE FOR <cond> / CONTINUE (Clipper): scansione fisica dall'inizio (LOCATE) o dal
 * record successivo (CONTINUE) della condizione dell'ultimo LOCATE; FOUND()/EOF()
 * riflettono l'esito. Il filtro utente e' ripristinato dopo la scansione. */
GMB_DB_API int      gmb_db_dbf_locate(int64_t h, const char* condition);
/* LOCATE con SCOPE Clipper: kind 0=ALL 1=NEXT 2=REST 3=RECORD; whileText ferma la
 * scansione al primo record che non soddisfa (CONTINUE poi ignora scope e WHILE). */
GMB_DB_API int      gmb_db_dbf_locate_scoped(int64_t h, const char* condition, int scopeKind,
                                             int scopeCount, const char* whileText);
GMB_DB_API int      gmb_db_dbf_continue(int64_t h);
/* SET UNIQUE ON|OFF: il prossimo INDEX ON dell'area crea un indice UNIQUE. */
GMB_DB_API int      gmb_db_dbf_set_unique(int64_t h, int on);
/* SET INDEX TO <lista>: closeFirst=1 chiude gli indici dell'area e apre `path` (primo
 * della lista); closeFirst=0 apre un indice successivo. path vuoto/NULL = chiude tutto. */
GMB_DB_API int      gmb_db_dbf_set_index(int64_t h, const char* path, int closeFirst);
/* SET RELATION ... [ADDITIVE]: additive=0 (default Clipper) sostituisce le relazioni
 * uscenti dal padre; additive=1 le conserva. */
GMB_DB_API int      gmb_db_dbf_set_relation_ex(int64_t child, int64_t parent,
                                               const char* keyExpr, int additive);
/* `SET RELATION OFF INTO <child>`: rimuove SOLO la relazione padre->figlio indicata. */
GMB_DB_API int      gmb_db_dbf_clear_relation_from(int64_t child, int64_t parent);
/* Valuta una condizione (testo) sul record corrente: scope WHILE di DELETE/RECALL/REPLACE. */
GMB_DB_API int      gmb_db_dbf_eval_condition(int64_t h, const char* expression);
GMB_DB_API int      gmb_db_dbf_get_filter(int64_t h, char* out, int outCap);
GMB_DB_API gmb_string_t gmb_db_dbf_get_filter_str(int64_t h);
GMB_DB_API int      gmb_db_dbf_set_deleted(int64_t h, int on);
GMB_DB_API int      gmb_db_dbf_set_exact(int64_t h, int on);
/* SET NEAR/SOFTSEEK ON|OFF: su SEEK fallito, record pointer a EOF (0) o sul piu' vicino (1). */
GMB_DB_API int      gmb_db_dbf_set_near(int64_t h, int on);
GMB_DB_API int      gmb_db_dbf_set_replication(int64_t h, const char* logPath);
GMB_DB_API int      gmb_db_dbf_apply_replication(int64_t h, const char* replLogPath);
GMB_DB_API int      gmb_db_dbf_replication_ship(int64_t h, const char* host, int port);
GMB_DB_API int      gmb_db_dbf_replication_recv(int64_t h, int port);
GMB_DB_API int      gmb_db_isam_replication_ship(int64_t h, const char* host, int port);
GMB_DB_API int      gmb_db_isam_replication_recv(int64_t h, int port);
GMB_DB_API int      gmb_db_dbf_follow_replication(int64_t h, const char* replLogPath, const char* checkpointPath);
GMB_DB_API int      gmb_db_dbf_rlock(int64_t h);
GMB_DB_API int      gmb_db_dbf_flock(int64_t h);
/* Rilascio: UNLOCK (record) e UNLOCK ALL (record+file). Prima il motore sapeva solo acquisire. */
GMB_DB_API int      gmb_db_dbf_unlock(int64_t h);
GMB_DB_API int      gmb_db_dbf_unlock_all(int64_t h);
/* Lunghezza fisica del file in byte (-1 su errore). */
GMB_DB_API int64_t  gmb_db_dbf_file_length(int64_t h);
/* Sidecar di schema (.gms, GMS1) del TYPE: `defs` = "Nome:tag:len,..." (tag = DataType
 * BASIC, lo stesso di MapDataTypeTag). Senza questo, dopo un CREATE FROM TYPE il file
 * riaperso SENZA il TYPE perderebbe nomi lunghi e tipi originali. */
GMB_DB_API int      gmb_db_dbf_write_schema_sidecar(int64_t h, const char* type_name, const char* defs);
GMB_DB_API int      gmb_db_dbf_begin_group_commit(int64_t h);
GMB_DB_API int      gmb_db_dbf_end_group_commit(int64_t h);
GMB_DB_API int      gmb_db_dbf_begin_transaction(int64_t h);
GMB_DB_API int      gmb_db_dbf_commit(int64_t h);
GMB_DB_API int      gmb_db_dbf_rollback(int64_t h);
GMB_DB_API int      gmb_db_dbf_fields(int64_t h, char* out, int outCap);
GMB_DB_API int      gmb_db_dbf_lupdate(int64_t h, char* out, int outCap);
GMB_DB_API int      gmb_db_dbf_set_default_path(const char* path);
GMB_DB_API int      gmb_db_dbf_validate(int64_t h);
GMB_DB_API int      gmb_db_dbf_set_durability(int64_t h, const char* mode);
GMB_DB_API int      gmb_db_dbf_flush_durability(int64_t h);
GMB_DB_API int      gmb_db_dbf_update(int64_t h, const char* fieldsCsv, const char* exprsCsv);
GMB_DB_API int      gmb_db_dbf_update_on(int64_t dest_h, int64_t src_h, const char* src_alias,
                                          const char* keyField, const char* fieldsCsv,
                                          const char* exprsCsv);
GMB_DB_API int      gmb_db_dbf_join_with(int64_t h1, int64_t h2, const char* destPath, const char* condition);
/* JOIN con PROIEZIONE: `fieldsCsv` = "A.ID,B.NOME" (NULL/vuoto = tutti i campi visibili). */
GMB_DB_API int      gmb_db_dbf_join_with_fields(int64_t h1, int64_t h2, const char* destPath,
                                                const char* condition, const char* fieldsCsv);
GMB_DB_API int      gmb_db_dbf_set_exclusive(int64_t h, int on);
GMB_DB_API int      gmb_db_dbf_set_schema_strict(int64_t h, int on);
GMB_DB_API int      gmb_db_dbf_set_relation(int64_t child, int64_t parent, const char* keyExpr);
GMB_DB_API int      gmb_db_dbf_clear_relation(int64_t child);
GMB_DB_API int      gmb_db_dbf_sync_relations(int64_t parent);
GMB_DB_API int      gmb_db_dbf_list(int64_t h, const char* fieldsCsv, const char* destination, int toPrint);
/* LIST con FOR (salta) e WHILE (si FERMA al primo record che non soddisfa). */
GMB_DB_API int      gmb_db_dbf_list_cond(int64_t h, const char* fieldsCsv, const char* destination,
                                         int toPrint, const char* forText, const char* whileText);
GMB_DB_API int      gmb_db_dbf_create_view(const char* viewName);
GMB_DB_API int      gmb_db_dbf_drop_view(const char* viewName);
GMB_DB_API int      gmb_db_dbf_aggregate(int64_t h, const char* keyField, const char* destPath, const char* aggregations);
GMB_DB_API int      gmb_db_dbf_report(int64_t h, const char* formFile, const char* destination, int toPrint);
GMB_DB_API int      gmb_db_isam_set_relation(int64_t child, int64_t parent, const char* keyField);
GMB_DB_API int      gmb_db_isam_clear_relation(int64_t child);
GMB_DB_API int      gmb_db_isam_sync_relations(int64_t parent);
GMB_DB_API int      gmb_db_speed_set_relation(int64_t child, int64_t parent);
GMB_DB_API int      gmb_db_speed_clear_relation(int64_t child);
GMB_DB_API int      gmb_db_speed_sync_relations(int64_t parent);
GMB_DB_API int      gmb_db_speed_set_durability(int64_t h, const char* mode);
GMB_DB_API int      gmb_db_speed_flush_durability(int64_t h);
GMB_DB_API int      gmb_db_speed_begin_group_commit(int64_t h);
GMB_DB_API int      gmb_db_speed_end_group_commit(int64_t h);
GMB_DB_API gmb_string_t gmb_db_speed_set_durability_str(int64_t h, const char* mode);
GMB_DB_API gmb_string_t gmb_db_speed_info_str(int64_t h);
GMB_DB_API int      gmb_db_speed_register_table_alias(const char* alias, int tableId);
/* Rende `h` il database SPEED CORRENTE del processo (gmb_db_current_speed()).
 * Serve a IL/PCode, che tengono piu' handle e devono dire al motore quale usano
 * le funzioni FFI (INFO/EOF/VALIDATE/...). */
GMB_DB_API void     gmb_db_speed_make_current(int64_t h);
/* Alias di DATABASE (SPEED OPEN … ALIAS <x>): registra/risolve l'handle, così
 * `SPEED USE … FROM <dbAlias>` lavora sul database giusto anche con più DB aperti. */
GMB_DB_API void     gmb_db_speed_register_db_alias(const char* alias, int64_t h);
GMB_DB_API int64_t  gmb_db_speed_db_by_alias(const char* alias);
GMB_DB_API int      gmb_db_speed_table_by_alias(const char* alias);
/* Handle del database a cui appartiene l'alias (risolve l'alias e commuta il DB
 * corrente). Usato negli emitter per non dipendere dall'ordine di valutazione. */
GMB_DB_API int64_t  gmb_db_speed_alias_handle(const char* alias);
GMB_DB_API int      gmb_db_speed_set_relation_table(int64_t h, int parentTable, int childTable,
                                                    const char* keyExpr);
/* VISTE: la vista è una TABELLA FISICA, creata e popolata eseguendo il piano di
 * query (`planJson`, formato di gmb_speed_query.c) sul motore. `refresh` la
 * ricalcola, `drop` rimuove tabella + registrazione. */
GMB_DB_API int      gmb_db_speed_create_view(int64_t h, const char* viewName, const char* planJson);
GMB_DB_API int      gmb_db_speed_refresh_view(int64_t h, const char* viewName);
GMB_DB_API int      gmb_db_speed_drop_view(int64_t h, const char* viewName);
GMB_DB_API int      gmb_db_speed_view_table(const char* viewName);
GMB_DB_API int      gmb_db_speed_curtable(int64_t h);
GMB_DB_API int      gmb_db_dbf_replace_field_name(int64_t h, const char* fieldName, const char* value);

GMB_DB_API int      gmb_db_dbf_set_order(int64_t h, int order);
/* Ordine attivo (0 = nessuno, 1 = primario, 2+i = secondaria i): per INDEXORD() e per la
 * facciata managed (DbfDriver.DriverFor/CurrentKey). */
GMB_DB_API int      gmb_db_dbf_get_order(int64_t h);
GMB_DB_API int      gmb_db_dbf_set_order_by_name(int64_t h, const char* name);
GMB_DB_API int      gmb_db_dbf_seek(int64_t h, const char* key);
GMB_DB_API int      gmb_db_dbf_reindex(int64_t h);
/* Apre un file indice ESISTENTE e lo aggiunge all'area (`SET INDEX TO` a runtime). */
GMB_DB_API int      gmb_db_dbf_open_index(int64_t h, const char* indexPath);
/* RDD CLOSE INDEX / DbfEngine.CloseIndexFile: chiude l'indice e lo toglie dall'area. */
GMB_DB_API int      gmb_db_dbf_close_index(int64_t h, const char* name);
/* Espressione chiave dell'ordine attivo ("" se nessuno): INDEXKEY()/CurrentKey. */
GMB_DB_API int      gmb_db_dbf_index_key_expression(int64_t h, char* buf, int cap);

/* ---- SPEED (logical k/v; WAL proprio) ---------------------------------- */
GMB_DB_API int64_t  gmb_db_speed_open(const char* dir);
GMB_DB_API int      gmb_db_speed_close(int64_t h);
/* Chiude tutti i database SPEED aperti (SPEED CLOSE DATABASES). */
GMB_DB_API int      gmb_db_speed_close_all(void);
GMB_DB_API int      gmb_db_speed_set_many(int64_t h, gmb_list_t list, const char* alias);
GMB_DB_API int      gmb_db_speed_set_filter(int64_t h, const char* filterExpr);
GMB_DB_API int      gmb_db_speed_set(int64_t h, int table_id, const void* key, int klen,
                                     const void* val, int vlen);
GMB_DB_API int      gmb_db_speed_get(int64_t h, int table_id, const void* key, int klen,
                                     void* val, int* vlen);
GMB_DB_API int      gmb_db_speed_delete(int64_t h, int table_id, const void* key, int klen);
GMB_DB_API int      gmb_db_speed_compact(int64_t h);
GMB_DB_API int      gmb_db_speed_use(int64_t h, int tableId);
GMB_DB_API int      gmb_db_speed_create_table(int64_t h, const char* typeName, const char* fieldsCsv);
GMB_DB_API int      gmb_db_speed_drop_table(int64_t h, const char* tableName);
GMB_DB_API int      gmb_db_speed_create_index(int64_t h, int tableId, const char* indexName, const char* keyExpression, int keyLength);
GMB_DB_API int      gmb_db_speed_drop_index(int64_t h, int tableId, const char* indexName);
GMB_DB_API int      gmb_db_speed_set_order(int64_t h, int tableId, const char* indexName);
GMB_DB_API int      gmb_db_speed_go_top(int64_t h, int tableId);
GMB_DB_API int      gmb_db_speed_go_bottom(int64_t h, int tableId);
GMB_DB_API int      gmb_db_speed_skip(int64_t h, int tableId, int recordCount);
GMB_DB_API int      gmb_db_speed_seek(int64_t h, int tableId, const void* key, int keyLen, const char* indexName);
GMB_DB_API int      gmb_db_speed_get_current(int64_t h, int tableId, void* val, int* vlen);
GMB_DB_API int      gmb_db_speed_eof(int64_t h, int tableId);
GMB_DB_API int      gmb_db_speed_bof(int64_t h, int tableId);
/* Chiave corrente del cursore: `pk` = chiave primaria, `index` = chiave
 * dell'indice attivo (o la primaria se nessun ordine secondario).
 * Ritorna GMB_DB_OK e imposta *klen alla lunghezza REALE (copiando solo se
 * la capacità in *klen è sufficiente), GMB_DB_NOTFOUND se non c'è posizione. */
GMB_DB_API int      gmb_db_speed_get_current_key(int64_t h, int tableId, void* key, int* klen);
GMB_DB_API int      gmb_db_speed_get_current_index_key(int64_t h, int tableId, void* key, int* klen);
/* Snapshot NON distruttivo di TUTTE le coppie vive della tabella, come JSON
 * `[{"k":"<base64>","v":"<base64>"},...]` in un buffer per-thread (valido fino
 * alla chiamata successiva sullo stesso thread). NULL se il database non è aperto. */
GMB_DB_API const char* gmb_db_speed_scan_json(int64_t h, int tableId);
/* Cancella TUTTE le coppie della tabella. Ritorna il numero rimosso. */
GMB_DB_API int      gmb_db_speed_zap(int64_t h, int tableId);
GMB_DB_API int      gmb_db_speed_validate(int64_t h, char* out, int outCap);
/* Validazione COMPLETA: scansione di tutte le tabelle/indici senza limite di righe,
 * con verifica e riallineamento del RowCount del manifest. */
GMB_DB_API int      gmb_db_speed_validate_full(int64_t h, char* out, int outCap);
/* Motore di query SPEED (port JSON di SpeedExecuteSelect): piano JSON → array JSON di righe.
 * Vedi native/gmb_db_c/src/speed/gmb_speed_query.c per il formato del piano. */
GMB_DB_API int      gmb_db_speed_select(int64_t h, const char* planJson, gmb_string_t* outJson);


/* ---- LEDGER (journal UTF-8 + .idx LDGIDX) ------------------------------ */
GMB_DB_API int64_t  gmb_db_ledger_open(const char* journal_path);
GMB_DB_API int      gmb_db_ledger_close(int64_t h);
GMB_DB_API int64_t  gmb_db_ledger_add(int64_t h, const char* date_ymd, const char* desc,
                                      const char* const* accounts, const double* amounts, int n);
GMB_DB_API int64_t  gmb_db_ledger_add_csv(int64_t h, const char* date_ymd, const char* desc,
                                          const char* accounts_csv, const char* amounts_csv);
GMB_DB_API int      gmb_db_ledger_count(int64_t h);
GMB_DB_API int      gmb_db_ledger_get(int64_t h, int64_t tx_id, char* date_buf, int dcap,
                                      char* desc_buf, int cap);

/* ---- LEDGER cursore + operazioni estese (port C# ILBackend 2026-08-24) ------
   Cursore = posizione nella lista transazioni ORDINATA per ID (pattern DBF/ISAM):
   -1 = BOF, nIndex = EOF. EOF/BOF/FOUND ritornano 1 (vero) / 0. ----------------- */
GMB_DB_API int      gmb_db_ledger_go_top(int64_t h);
GMB_DB_API int      gmb_db_ledger_go_bottom(int64_t h);
GMB_DB_API int      gmb_db_ledger_go(int64_t h, int64_t tx_id);
GMB_DB_API int      gmb_db_ledger_skip(int64_t h, int n);
GMB_DB_API int      gmb_db_ledger_eof(int64_t h);
GMB_DB_API int      gmb_db_ledger_bof(int64_t h);
GMB_DB_API int64_t  gmb_db_ledger_recno(int64_t h);
GMB_DB_API int      gmb_db_ledger_found(int64_t h);
GMB_DB_API int      gmb_db_ledger_get_current(int64_t h, char* date_buf, int dcap,
                                              char* desc_buf, int cap);
GMB_DB_API int64_t  gmb_db_ledger_edit(int64_t h, int64_t tx_id, const char* date_ymd,
                                       const char* desc, const char* const* accounts,
                                       const double* amounts, int n);
GMB_DB_API int      gmb_db_ledger_delete(int64_t h, int64_t tx_id);
GMB_DB_API int      gmb_db_ledger_save(int64_t h);
GMB_DB_API int      gmb_db_ledger_pack(int64_t h);
GMB_DB_API int      gmb_db_ledger_validate(int64_t h);
/* Varianti VALORE (liste) per l'emitter C99Native: gli array del ledger come liste, non JSON. */
GMB_DB_API gmb_val_t gmb_db_ledger_accounts_val(int64_t h, const char* root);
GMB_DB_API gmb_val_t gmb_db_ledger_balance_val(int64_t h, const char* query);
GMB_DB_API gmb_val_t gmb_db_ledger_register_val(int64_t h, const char* query);
GMB_DB_API int      gmb_db_ledger_budget(int64_t h, const char* account, double amount,
                                         const char* period);
GMB_DB_API int      gmb_db_ledger_variance(int64_t h, const char* account, const char* period,
                                           double* var_out);
GMB_DB_API int      gmb_db_ledger_get_json(int64_t h, int64_t tx_id, char* out, int outCap);
/* GET come lista (parità IL object?[]): elementi = movimenti della transazione. */
GMB_DB_API gmb_val_t gmb_db_ledger_get_val(int64_t h, int64_t tx_id);
GMB_DB_API int      gmb_db_ledger_plot(int64_t h, const char* query, char labels[][GMB_DB_LEDGER_NAME],
                                       double* amounts, int max, int* n_out);
GMB_DB_API int      gmb_db_ledger_import(int64_t h, const char* csv_path, const char* mapping_rules);
GMB_DB_API gmb_string_t gmb_db_dbf_lupdate_str(int64_t h);
GMB_DB_API gmb_string_t gmb_db_dbf_field_name_str(int64_t h, int idx);
GMB_DB_API gmb_string_t gmb_db_dbf_relation_key_str(int64_t h);
GMB_DB_API gmb_string_t gmb_db_dbf_set_replication_str(int64_t h, const char* logPath);
GMB_DB_API int         gmb_db_dbf_set_alias(int64_t h, const char* alias);
GMB_DB_API int         gmb_db_dbf_get_alias(int64_t h, char* out, int cap);
GMB_DB_API int64_t     gmb_db_dbf_find_handle_by_alias(const char* alias);
GMB_DB_API gmb_double_t gmb_indexord_dbl(int area);
GMB_DB_API gmb_string_t gmb_db_dbf_get_alias_str(int64_t h);
GMB_DB_API gmb_string_t gmb_alias(int area);
GMB_DB_API gmb_double_t gmb_selected(const char* alias);
/* Numero d'area 1-based dell'area DBF corrente / di un alias (0 = nessuna). Ordine di
 * apertura, parità IL/PCode; lo usa SELECTED() su VM/C e C99Native. */
GMB_DB_API int gmb_db_current_area(void);
GMB_DB_API int gmb_db_area_of_alias(const char* alias);
/* Handle DBF aperto per numero d'area 1-based (0 = non trovato): DBF CLOSE <area>. */
GMB_DB_API int64_t gmb_db_dbf_find_handle_by_area(int area);
GMB_DB_API gmb_string_t gmb_indexord(int area);
GMB_DB_API gmb_string_t gmb_indexkey(int area);
GMB_DB_API gmb_double_t gmb_neterr(int area);
GMB_DB_API gmb_string_t gmb_fieldtype(int idx);
GMB_DB_API gmb_string_t gmb_db_dbf_lookup_str(int64_t h, const char* retField, const char* searchVal, const char* searchField);
GMB_DB_API gmb_string_t gmb_db_isam_set_replication_str(int64_t h, const char* logPath);
GMB_DB_API gmb_string_t gmb_db_isam_integrity_str(int64_t h);
GMB_DB_API gmb_string_t gmb_db_isam_log_str(int64_t h);   /* ISAM.LOG: riepilogo WAL (WriteAheadLog_Inspect) */
GMB_DB_API gmb_string_t gmb_db_ledger_register_str(int64_t h, const char* query);
GMB_DB_API gmb_string_t gmb_db_ledger_balance_str(int64_t h, const char* query);
GMB_DB_API gmb_string_t gmb_db_ledger_accounts_str(int64_t h, const char* root);
GMB_DB_API gmb_string_t gmb_db_ledger_plot_json(int64_t h, const char* query);
GMB_DB_API int      gmb_db_ledger_accounts(int64_t h, const char* root, char* out, int outCap);
GMB_DB_API int      gmb_db_ledger_balance(int64_t h, const char* query, char* out, int outCap);
GMB_DB_API int      gmb_db_ledger_register(int64_t h, const char* query, char* out, int outCap);


/* ---- ISAM (heap + sorted PK; convert da DBF) --------------------------- */
GMB_DB_API int      gmb_db_isam_create(const char* path, const char* schema);
GMB_DB_API int64_t  gmb_db_isam_open(const char* path);
/* OPEN con schema dal TYPE (crea se manca; MEM: usa lo schema in memoria). */
GMB_DB_API int64_t  gmb_db_isam_open_schema(const char* path, const char* schemaDef);
GMB_DB_API int      gmb_db_isam_close(int64_t h);
/* "Full" = fsync a ogni scrittura, "Buffered" = fflush (default). */
GMB_DB_API int      gmb_db_isam_set_durability(int64_t h, const char* mode);
/* fflush + fsync: rende durevoli su disco le scritture già effettuate. */
GMB_DB_API int      gmb_db_isam_flushdurability(int64_t h);
GMB_DB_API void     gmb_db_isam_set_alias(int64_t h, const char* alias);
GMB_DB_API int64_t  gmb_db_isam_select(const char* alias);
GMB_DB_API int64_t  gmb_db_isam_selected(const char* alias);   /* read-only */
GMB_DB_API int      gmb_db_isam_insert(int64_t h, const char* values_csv);
GMB_DB_API int      gmb_db_isam_go(int64_t h, int recno);
GMB_DB_API int      gmb_db_isam_skip(int64_t h, int n);
GMB_DB_API int      gmb_db_isam_seek(int64_t h, const char* key);
GMB_DB_API int      gmb_db_isam_eof(int64_t h);
/* Lettura in BLOCCHI (prototipo): fino a maxRecs record dal cursore in un buffer,
 * campi 0x1F / record 0x1E. Ritorna il numero di record, *bytes i byte scritti. */
GMB_DB_API int      gmb_db_isam_get_block(int64_t h, char* out, int cap, int maxRecs, int* bytes);
GMB_DB_API int      gmb_db_isam_found(int64_t h);
GMB_DB_API int      gmb_db_isam_flock(int64_t h);
GMB_DB_API int      gmb_db_isam_funlock(int64_t h);
GMB_DB_API int      gmb_db_isam_recsize(int64_t h);
GMB_DB_API int64_t  gmb_db_isam_handle_for(const char* alias);
GMB_DB_API int      gmb_db_isam_count(int64_t h);
GMB_DB_API int      gmb_db_isam_read(int64_t h, int field_idx, char* buf, int cap);
/* Tipo del campo ISAM i-esimo ('N'/'L'/'D'/'C' — stessa convenzione di
 * gmb_db_dbf_field_type). Permette a chi legge un record ISAM (gmb_syscall_fileio.c,
 * GET_FILE) di popolare l'UDT col tipo giusto (double vs stringa) invece di sempre testo. */
GMB_DB_API int      gmb_db_isam_field_type(int64_t h, int idx);
GMB_DB_API int      gmb_db_isam_pack(int64_t h);
GMB_DB_API int      gmb_db_isam_reindex(int64_t h);
GMB_DB_API int      gmb_db_isam_import_dbf(int64_t h, const char* dbf_path);
/* ISAM EXPORT/IMPORT area TO/FROM file AS CSV|JSON: sul handle aperto (append sull'import).
 * format 0 = CSV, 1 = JSON. Una sola implementazione per IL/PCode, VM/C e C99Native. */
GMB_DB_API int      gmb_db_isam_export(int64_t h, const char* path, int format);
GMB_DB_API int      gmb_db_isam_import(int64_t h, const char* path, int format);
GMB_DB_API int      gmb_db_isam_integrity(int64_t h, char* out, int outCap);
GMB_DB_API int      gmb_db_isam_fields(int64_t h, char* out, int outCap);
/* Lunghezza dichiarata del campo `index` (4096 se non dichiarata), -1 se fuori range. */
GMB_DB_API int      gmb_db_isam_field_length(int64_t h, int index);
GMB_DB_API int      gmb_db_isam_go_top(int64_t h);
GMB_DB_API int      gmb_db_isam_go_bottom(int64_t h);
GMB_DB_API int      gmb_db_isam_bof(int64_t h);
GMB_DB_API int64_t  gmb_db_isam_recno(int64_t h);
GMB_DB_API int      gmb_db_isam_put(int64_t h, const char* values_csv);
GMB_DB_API int      gmb_db_isam_deleted(int64_t h);   /* 1 = tombstone (DELETE soft) sul record corrente */
GMB_DB_API int      gmb_db_isam_delete(int64_t h);
GMB_DB_API int      gmb_db_isam_recall(int64_t h);
GMB_DB_API int      gmb_db_isam_appendmany(int64_t h, const char* records_csv);
GMB_DB_API int      gmb_db_isam_append_many(int64_t h, gmb_list_t list);
GMB_DB_API int      gmb_db_isam_zap(int64_t h);
GMB_DB_API int      gmb_db_isam_set_filter(int64_t h, const char* expression);
GMB_DB_API int      gmb_db_isam_set_order(int64_t h, const char* indexName);
/* Ordine attivo dell'area ISAM come ordinale 1-based (0 = nessuno). Usato da INDEXORD()
 * quando l'area corrente è ISAM: `gmb_indexord_dbl` guardava solo il DBF e rispondeva 0. */
GMB_DB_API int      gmb_db_isam_get_order(int64_t h);
GMB_DB_API int      gmb_db_isam_create_index(int64_t h, const char* indexName, const char* keyExpression, int keyLength);
GMB_DB_API int      gmb_db_isam_drop_index(int64_t h, const char* indexName);
GMB_DB_API int      gmb_db_isam_lock(int64_t h);
GMB_DB_API int      gmb_db_isam_unlock(int64_t h);
GMB_DB_API int      gmb_db_isam_validate(int64_t h);
GMB_DB_API int      gmb_db_isam_info(int64_t h, char* out, int outCap);
GMB_DB_API gmb_string_t gmb_db_isam_info_str(int64_t h);
GMB_DB_API int      gmb_db_isam_backup(int64_t h, const char* destDir);
GMB_DB_API int      gmb_db_isam_snapshot(int64_t h, const char* destFile);   /* flush + copia: un file */
GMB_DB_API int      gmb_db_isam_restore(const char* backupDir, const char* targetIsdb);
GMB_DB_API int      gmb_db_isam_repair(int64_t h);
GMB_DB_API int      gmb_db_isam_copy_to(int64_t h, const char* destPath, const char* forCondition);
GMB_DB_API int      gmb_db_isam_sort_to(int64_t h, const char* destPath, const char* fieldName, int descending, const char* forCondition);
GMB_DB_API int      gmb_db_isam_sort_to_multi(int64_t h, const char* destPath, const char* fieldsCsv, const char* dirsCsv, const char* forCondition);
GMB_DB_API int      gmb_db_isam_begin_transaction(int64_t h);
GMB_DB_API int      gmb_db_isam_commit(int64_t h);
GMB_DB_API int      gmb_db_isam_rollback(int64_t h);
GMB_DB_API int      gmb_db_isam_set_replication(int64_t h, const char* logPath);
GMB_DB_API int      gmb_db_isam_join_with(int64_t h1, int64_t h2, const char* destPath, const char* leftField, const char* rightField);
GMB_DB_API int      gmb_db_isam_apply_replication(int64_t h, const char* replLogPath);
GMB_DB_API int      gmb_db_isam_follow_replication(int64_t h, const char* replLogPath, const char* checkpointPath);



/* ---- WAL: due moduli distinti (DBF/ISAM vs SPEED) ---------------------- */
GMB_DB_API int64_t  gmb_db_wal_open(const char* path);
GMB_DB_API int      gmb_db_wal_append(int64_t h, int op, int64_t offset, const void* data, int len);
GMB_DB_API int      gmb_db_wal_checkpoint(int64_t h);
GMB_DB_API int      gmb_db_wal_replay_count(int64_t h);
GMB_DB_API int      gmb_db_wal_close(int64_t h);

GMB_DB_API int64_t  gmb_db_speed_wal_open(const char* dir);
GMB_DB_API int      gmb_db_speed_wal_log_set(int64_t h, int table_id, const void* key, int klen,
                                             const void* val, int vlen);
GMB_DB_API int      gmb_db_speed_wal_log_delete(int64_t h, int table_id, const void* key, int klen);
GMB_DB_API int      gmb_db_speed_wal_close(int64_t h);

/* ---- lock / replica ---------------------------------------------------- */
GMB_DB_API int      gmb_db_lock_file(const char* path, int exclusive);
GMB_DB_API int      gmb_db_unlock(int fd);
GMB_DB_API int      gmb_db_repl_append(const char* log_path, const char* line);
GMB_DB_API int      gmb_db_repl_count(const char* log_path);

/* Syscall helper (VM commerciale / test): 0 handled, 1 unknown. */
GMB_DB_API int      gmb_db_apply_syscall(int code, const char* sarg, int64_t iarg, int64_t* result);
GMB_DB_API int      gmb_db_apply_syscall_known(int code);
GMB_DB_API int64_t  gmb_db_current_isam(void);
GMB_DB_API void     gmb_db_set_current_isam(int64_t h);
GMB_DB_API int64_t  gmb_db_current_dbf(void);
GMB_DB_API void     gmb_db_set_current_dbf(int64_t h);
GMB_DB_API void     gmb_db_set_current_ledger(int64_t h);
GMB_DB_API int64_t  gmb_db_current_speed(void);
GMB_DB_API void     gmb_db_set_current_speed(int64_t h);
GMB_DB_API int64_t  gmb_db_current_ledger(void);

#ifdef __cplusplus
}
#endif

#endif /* GMB_DB_H */
