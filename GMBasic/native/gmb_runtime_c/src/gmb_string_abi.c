/* ============================================================================
 * gmb_string_abi.c — ABI piatta per CommonLib.StringUtils (P/Invoke).
 * Ogni funzione delega ai kernel gmb_str_* / gmb_string_padc / gmb_str_basic
 * di gmb_strings.c e gmb_core.c; ritorna una stringa mallocata da liberare con
 * gmb_str_abi_free.
 * ============================================================================ */
#include "gmb_string_abi.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char* gmb_sabi_take(gmb_string_t r) {
    char* out = strdup(r.data ? r.data : "");
    gmb_string_free(&r);
    return out;
}

char* gmb_str_abi_left(const char* s, gmb_int_t n) {
    return gmb_sabi_take(gmb_str_left(gmb_string_alloc(s ? s : ""), n));
}

char* gmb_str_abi_right(const char* s, gmb_int_t n) {
    return gmb_sabi_take(gmb_str_right(gmb_string_alloc(s ? s : ""), n));
}

char* gmb_str_abi_mid(const char* s, gmb_int_t start, gmb_int_t len) {
    return gmb_sabi_take(gmb_str_mid(gmb_string_alloc(s ? s : ""), start, len));
}

gmb_int_t gmb_str_abi_instr(const char* s, const char* sub, gmb_int_t start) {
    gmb_string_t a = gmb_string_alloc(s ? s : "");
    gmb_string_t b = gmb_string_alloc(sub ? sub : "");
    gmb_int_t r = gmb_str_instr(a, b, start);
    gmb_string_free(&a);
    gmb_string_free(&b);
    return r;
}

gmb_int_t gmb_str_abi_chars(const char* s) {
    return gmb_chars_len(s ? s : "");
}

gmb_int_t gmb_str_abi_bytes(const char* s) {
    gmb_string_t a = gmb_string_alloc(s ? s : "");
    gmb_int_t r = gmb_str_bytes(a);
    gmb_string_free(&a);
    return r;
}

char* gmb_str_abi_repeat(const char* s, gmb_int_t count, const char* sep) {
    gmb_string_t a = gmb_string_alloc(s ? s : "");
    gmb_string_t b = gmb_string_alloc(sep ? sep : "");
    gmb_string_t r = gmb_str_repeat(a, count, b);
    gmb_string_free(&a);
    gmb_string_free(&b);
    return gmb_sabi_take(r);
}

char* gmb_str_abi_dup_first(gmb_int_t n, const char* s) {
    return gmb_sabi_take(gmb_dup_str(n, s ? s : ""));
}

char* gmb_str_abi_dup_cp(gmb_int_t n, int cp) {
    return gmb_sabi_take(gmb_dup_cp(n, cp));
}

char* gmb_str_abi_title(const char* s) {
    return gmb_sabi_take(gmb_str_title(gmb_string_alloc(s ? s : "")));
}

char* gmb_str_abi_sentence(const char* s) {
    return gmb_sabi_take(gmb_str_sentence(gmb_string_alloc(s ? s : "")));
}

char* gmb_str_abi_pascal(const char* s) {
    return gmb_sabi_take(gmb_str_pascal(gmb_string_alloc(s ? s : "")));
}

char* gmb_str_abi_camel(const char* s) {
    return gmb_sabi_take(gmb_str_camel(gmb_string_alloc(s ? s : "")));
}

char* gmb_str_abi_wrap(const char* text, gmb_int_t width, gmb_int_t alignment) {
    return gmb_sabi_take(gmb_str_wrap(gmb_string_alloc(text ? text : ""), width, alignment));
}

gmb_int_t gmb_str_abi_count(const char* s, const char* value) {
    gmb_string_t a = gmb_string_alloc(s ? s : "");
    gmb_string_t b = gmb_string_alloc(value ? value : "");
    gmb_int_t r = gmb_str_count(a, b);
    gmb_string_free(&a);
    gmb_string_free(&b);
    return r;
}

int gmb_str_abi_endswith(const char* s, const char* suffix) {
    gmb_string_t a = gmb_string_alloc(s ? s : "");
    gmb_string_t b = gmb_string_alloc(suffix ? suffix : "");
    int r = gmb_str_endswith(a, b) ? 1 : 0;
    gmb_string_free(&a);
    gmb_string_free(&b);
    return r;
}

char* gmb_str_abi_padc(const char* s, gmb_int_t width, const char* pad) {
    gmb_string_t a = gmb_string_alloc(s ? s : "");
    gmb_string_t b = gmb_string_alloc(pad ? pad : "");
    gmb_string_t r = gmb_string_padc(a, width, b);
    gmb_string_free(&a);
    gmb_string_free(&b);
    return gmb_sabi_take(r);
}

char* gmb_str_abi_pad_or_truncate(const char* s, gmb_int_t length, int* status) {
    gmb_string_t v = gmb_string_alloc(s ? s : "");
    gmb_string_t r = gmb_str_pad_or_truncate(v, length, status);
    gmb_string_free(&v);
    return gmb_sabi_take(r);
}

char* gmb_str_abi_str_basic(double value, int is_single) {
    if (is_single) {
        char buf[80];
        int n = 0;
        float f = (float)value;
        if (f >= 0.0f) buf[n++] = ' ';
        snprintf(buf + n, sizeof(buf) - (size_t)n, "%.9g", (double)f);
        gmb_exp_upper(buf);
        return strdup(buf);
    }
    return gmb_sabi_take(gmb_str_basic(value));
}

char* gmb_str_abi_chr(gmb_int_t code) {
    return gmb_sabi_take(gmb_chr(code));
}

char** gmb_str_abi_tokens(const char* s, const char* delims, int* out_count) {
    if (out_count) *out_count = 0;
    if (!s || !*s) return NULL;
    int n = 0;
    gmb_string_t* arr = gmb_str_tokens_strings(s, delims ? delims : " ", &n);
    if (!arr || n <= 0) { free(arr); return NULL; }
    char** out = (char**)calloc((size_t)n, sizeof(char*));
    if (!out) {
        for (int i = 0; i < n; i++) gmb_string_free(&arr[i]);
        free(arr);
        return NULL;
    }
    int m = 0;
    for (int i = 0; i < n; i++) {
        char* copy = strdup(arr[i].data ? arr[i].data : "");
        gmb_string_free(&arr[i]);
        if (!copy) {
            for (int j = 0; j < m; j++) free(out[j]);
            free(out);
            for (int j = i + 1; j < n; j++) gmb_string_free(&arr[j]);
            free(arr);
            return NULL;
        }
        out[m++] = copy;
    }
    free(arr);
    if (out_count) *out_count = m;
    return m > 0 ? out : NULL;
}

void gmb_str_abi_free_tokens(char** items, int count) {
    if (!items) return;
    if (count > 0) for (int i = 0; i < count; i++) free(items[i]);
    free(items);
}

void gmb_str_abi_free(void* p) { free(p); }
