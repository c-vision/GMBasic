/* ============================================================================
 * gmb_ini_abi.c — ABI piatta per CommonLib.FileReadWriteUtils (P/Invoke).
 * Delega a gmb_ini_read_value/read_section/section_to_dict_val/write_value/
 * write_section di gmb_file.c (fonte unica condivisa con VM/C e C99Native).
 * ============================================================================ */
#include "gmb_ini_abi.h"
#include <stdlib.h>
#include <string.h>

void gmb_ini_free(void* p) { free(p); }

void gmb_ini_free_section(char** lines, int count) {
    if (!lines) return;
    for (int i = 0; i < count; i++) free(lines[i]);
    free(lines);
}

int gmb_ini_abi_section_object_json(const char* path, const char* section, char** out_json) {
    if (out_json) *out_json = NULL;
    gmb_val_t v = gmb_ini_section_to_dict_val(path, section);
    gmb_string_t js = gmb_val_to_json(v);
    char* out = strdup(js.data ? js.data : "{}");
    gmb_string_free(&js);
    gmb_val_free_temp_dict(v);
    if (!out) return -1;
    if (out_json) *out_json = out;
    else free(out);
    return 0;
}

int gmb_ini_abi_write_section(const char* path, const char* section,
                              const char* const* keys, const char* const* values, int count) {
    gmb_dict_t d = gmb_dict_new();
    for (int i = 0; i < count; i++) {
        const char* k = (keys && keys[i]) ? keys[i] : "";
        const char* v = (values && values[i]) ? values[i] : "";
        gmb_dict_set(&d, k, gmb_make_val_string(v));
    }
    gmb_ini_write_section(path, section, &d);
    for (size_t i = 0; i < d.count; i++) {
        if (d.items[i].value.kind == GMB_TYPE_STRING && d.items[i].value.v_string.data)
            gmb_string_free(&d.items[i].value.v_string);
    }
    gmb_dict_free(&d);
    return 0;
}
