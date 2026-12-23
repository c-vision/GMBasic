/* ============================================================================
 * gmb_ini_abi.c — ABI piatta per CommonLib.FileReadWriteUtils (P/Invoke).
 * Delega a gmb_ini_read_value/read_section/section_to_dict_val/write_value/
 * write_section di gmb_file.c (fonte unica condivisa con VM/C e C99Native).
 * ============================================================================ */
#include "gmb_ini_abi.h"
#include "gmb_fs_abi.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

void gmb_ini_free(void* p) { free(p); }

char* gmb_ini_abi_read_value_status(const char* path, const char* section, const char* key,
                                    const char* def, int* out_status)
{
    if (out_status) *out_status = 0;
    if (!gmb_fsabi_file_exists(path)) {
        if (out_status) *out_status = 2;
        return strdup(def ? def : "");
    }
    return gmb_ini_read_value(path, section, key, def);
}

char** gmb_ini_abi_read_section_status(const char* path, const char* section,
                                       int* out_count, int* out_status)
{
    if (out_count) *out_count = 0;
    if (out_status) *out_status = 0;
    if (!gmb_fsabi_file_exists(path)) {
        if (out_status) *out_status = 2;
        return NULL;
    }
    return gmb_ini_read_section(path, section, out_count);
}

int gmb_ini_abi_section_object_json_status(const char* path, const char* section,
                                           char** out_json, int* out_status)
{
    if (out_json) *out_json = NULL;
    if (out_status) *out_status = 0;
    if (!gmb_fsabi_file_exists(path)) {
        if (out_status) *out_status = 2;
        return -1;
    }
    int rc = gmb_ini_abi_section_object_json(path, section, out_json);
    if (rc != 0 && out_status) *out_status = 1;
    return rc;
}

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

int gmb_ini_abi_section_object_entries(const char* path, const char* section,
                                       gmb_ini_entry_t** out_entries, int* out_count,
                                       int* out_status)
{
    if (out_entries) *out_entries = NULL;
    if (out_count) *out_count = 0;
    if (out_status) *out_status = 0;
    if (!gmb_fsabi_file_exists(path)) {
        if (out_status) *out_status = 2;
        return 0;
    }
    gmb_val_t v = gmb_ini_section_to_dict_val(path, section);
    int ok = 0, count = 0;
    gmb_ini_entry_t* entries = NULL;
    if (v.kind == GMB_TYPE_OBJECT && v.v_ptr)
    {
        gmb_obj_t* o = (gmb_obj_t*)v.v_ptr;
        gmb_dict_t* d = (gmb_dict_t*)o->data;
        if (d)
        {
            count = (int)d->count;
            entries = count > 0 ? (gmb_ini_entry_t*)calloc((size_t)count, sizeof(gmb_ini_entry_t)) : NULL;
            if (count == 0 || entries)
            {
                ok = 1;
                for (int n = 0; n < count; n++)
                {
                    gmb_ini_entry_t* e = &entries[n];
                    e->key = strdup(d->items[n].key ? d->items[n].key : "");
                    if (!e->key) { ok = 0; break; }
                    gmb_val_t val = d->items[n].value;
                    if (val.kind == GMB_TYPE_STRING)
                    {
                        e->kind = 3;
                        e->s = strdup(val.v_string.data ? val.v_string.data : "");
                        if (!e->s) { ok = 0; break; }
                    }
                    else if (val.kind == GMB_TYPE_BOOL)
                    {
                        e->kind = 4;
                        e->i = val.v_bool ? 1 : 0;
                    }
                    else if (val.kind == GMB_TYPE_INT)
                    {
                        e->kind = 1;
                        e->i = (long long)val.v_int;
                    }
                    else if (val.kind == GMB_TYPE_DOUBLE)
                    {
                        double dd = val.v_double;
                        if (dd == (double)(long long)dd && fabs(dd) < 1e15)
                        {
                            e->kind = 1;
                            e->i = (long long)dd;
                        }
                        else { e->kind = 2; e->d = dd; }
                    }
                    else e->kind = 0;
                }
            }
        }
    }
    gmb_val_free_temp_dict(v);
    if (!ok)
    {
        gmb_ini_abi_free_entries(entries, count);
        if (out_status) *out_status = 1;
        return 0;
    }
    if (out_entries) *out_entries = entries;
    if (out_count) *out_count = count;
    return 1;
}

void gmb_ini_abi_free_entries(gmb_ini_entry_t* entries, int count)
{
    if (!entries) return;
    for (int i = 0; i < count; i++)
    {
        free(entries[i].key);
        free(entries[i].s);
    }
    free(entries);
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

/* ── Split CSV (CommonLib.FileReadWriteUtils.SplitCsvLine) ───────────────────────────────
 * Stessa semantica del managed: virgolette di apertura solo se il campo corrente è vuoto o
 * composto da soli spazi (Unicode White_Space); `""` dentro le virgolette è un apice
 * letterale; fuori dalle virgolette la virgola separa; un apice non iniziale è letterale. */
typedef struct { char* buf; size_t len, cap; } csv_fld_t;

static int csv_fld_reserve(csv_fld_t* f, size_t need) {
    if (need <= f->cap) return 1;
    size_t nc = f->cap ? f->cap * 2 : 32;
    while (nc < need) nc *= 2;
    char* nb = (char*)realloc(f->buf, nc);
    if (!nb) return 0;
    f->buf = nb; f->cap = nc;
    return 1;
}

static int csv_fld_putc(csv_fld_t* f, char c) {
    if (!csv_fld_reserve(f, f->len + 2)) return 0;
    f->buf[f->len++] = c;
    f->buf[f->len] = '\0';
    return 1;
}

static int csv_is_ws_cp(unsigned int cp) {
    return (cp >= 0x09 && cp <= 0x0D) || cp == 0x20 || cp == 0x85 || cp == 0xA0 ||
           cp == 0x1680 || (cp >= 0x2000 && cp <= 0x200A) || cp == 0x2028 ||
           cp == 0x2029 || cp == 0x202F || cp == 0x205F || cp == 0x3000;
}

static int csv_is_all_ws(const char* s, size_t len) {
    size_t i = 0;
    while (i < len) {
        unsigned char c = (unsigned char)s[i];
        unsigned int cp; size_t adv;
        if (c < 0x80) { cp = c; adv = 1; }
        else if ((c & 0xE0) == 0xC0 && i + 1 < len) {
            cp = ((unsigned int)(c & 0x1F) << 6) | (unsigned int)((unsigned char)s[i + 1] & 0x3F); adv = 2;
        } else if ((c & 0xF0) == 0xE0 && i + 2 < len) {
            cp = ((unsigned int)(c & 0x0F) << 12) |
                 ((unsigned int)((unsigned char)s[i + 1] & 0x3F) << 6) |
                 (unsigned int)((unsigned char)s[i + 2] & 0x3F); adv = 3;
        } else if ((c & 0xF8) == 0xF0 && i + 3 < len) {
            cp = ((unsigned int)(c & 0x07) << 18) |
                 ((unsigned int)((unsigned char)s[i + 1] & 0x3F) << 12) |
                 ((unsigned int)((unsigned char)s[i + 2] & 0x3F) << 6) |
                 (unsigned int)((unsigned char)s[i + 3] & 0x3F); adv = 4;
        } else { cp = c; adv = 1; }
        if (!csv_is_ws_cp(cp)) return 0;
        i += adv;
    }
    return 1;
}

void gmb_ini_free_fields(char** fields, int count) {
    if (!fields) return;
    if (count > 0) for (int i = 0; i < count; i++) free(fields[i]);
    free(fields);
}

char** gmb_ini_split_csv_line(const char* line, int* out_count) {
    if (out_count) *out_count = -1;
    if (!line) line = "";
    size_t n = strlen(line);
    int cap = 8, count = 0;
    char** fields = (char**)malloc(sizeof(char*) * (size_t)cap);
    csv_fld_t fld = {0};
    if (!fields || !csv_fld_reserve(&fld, n + 1)) {
        free(fields); free(fld.buf);
        return NULL;
    }
    fld.buf[0] = '\0';
    int in_quotes = 0;
    for (size_t i = 0; i < n; i++) {
        char c = line[i];
        if (in_quotes) {
            if (c == '"') {
                if (i + 1 < n && line[i + 1] == '"') { if (!csv_fld_putc(&fld, '"')) goto oom; i++; }
                else in_quotes = 0;
            } else if (!csv_fld_putc(&fld, c)) goto oom;
        } else if (c == '"' && csv_is_all_ws(fld.buf, fld.len)) {
            fld.len = 0; fld.buf[0] = '\0'; in_quotes = 1;
        } else if (c == ',') {
            if (count >= cap) {
                int nc = cap * 2;
                char** nf = (char**)realloc(fields, sizeof(char*) * (size_t)nc);
                if (!nf) goto oom;
                fields = nf; cap = nc;
            }
            char* copy = strdup(fld.buf ? fld.buf : "");
            if (!copy) goto oom;
            fields[count++] = copy;
            fld.len = 0; fld.buf[0] = '\0';
        } else if (!csv_fld_putc(&fld, c)) goto oom;
    }
    if (count >= cap) {
        char** nf = (char**)realloc(fields, sizeof(char*) * (size_t)(cap + 1));
        if (!nf) goto oom;
        fields = nf;
    }
    {
        char* copy = strdup(fld.buf ? fld.buf : "");
        if (!copy) goto oom;
        fields[count++] = copy;
    }
    free(fld.buf);
    if (out_count) *out_count = count;
    return fields;
oom:
    gmb_ini_free_fields(fields, count);
    free(fld.buf);
    return NULL;
}
