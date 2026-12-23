/* ============================================================================
 * gmb_ini_abi.h — ABI piatta per CommonLib.FileReadWriteUtils (ReadValue/ReadSection/
 * ReadSectionObject/WriteValue/WriteSection). I kernel INI/JSONC vivono in gmb_file.c
 * (gmb_ini_*); qui solo free e due wrapper (dict JSON e write_section da stringhe).
 * ============================================================================ */
#ifndef GMB_INI_ABI_H
#define GMB_INI_ABI_H

#include "gmb_runtime.h"

#ifdef __cplusplus
extern "C" {
#endif

void gmb_ini_free(void* p);
void gmb_ini_free_section(char** lines, int count);
int  gmb_ini_abi_section_object_json(const char* path, const char* section, char** out_json);
int  gmb_ini_abi_write_section(const char* path, const char* section,
                               const char* const* keys, const char* const* values, int count);
/* Varianti con status di file mancante (out_status: 0 ok, 2 file assente, 1 errore interno)
 * per CommonLib.FileReadWriteUtils.FileError. */
char* gmb_ini_abi_read_value_status(const char* path, const char* section, const char* key,
                                    const char* def, int* out_status);
char** gmb_ini_abi_read_section_status(const char* path, const char* section,
                                       int* out_count, int* out_status);
int  gmb_ini_abi_section_object_json_status(const char* path, const char* section,
                                            char** out_json, int* out_status);
/* Voci tipizzate della sezione (stessa coercizione INI/JSONC): kind 0=null,1=int64,
 * 2=double,3=string,4=bool (i=1/0). Sostituisce il passaggio JSON→Dictionary managed. */
typedef struct gmb_ini_entry {
    int kind;
    long long i;
    double d;
    char* key;
    char* s;
} gmb_ini_entry_t;
int  gmb_ini_abi_section_object_entries(const char* path, const char* section,
                                        gmb_ini_entry_t** out_entries, int* out_count,
                                        int* out_status);
void gmb_ini_abi_free_entries(gmb_ini_entry_t* entries, int count);
/* Split di una riga CSV (quote/escape, virgola separatore) per FileReadWriteUtils.SplitCsvLine. */
char** gmb_ini_split_csv_line(const char* line, int* out_count);
void   gmb_ini_free_fields(char** fields, int count);

#ifdef __cplusplus
}
#endif

#endif /* GMB_INI_ABI_H */
