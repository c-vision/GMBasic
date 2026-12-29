/* ============================================================================
 * gmb_conv_abi.c — ABI piatta per CommonLib.ConversionUtils (P/Invoke).
 * VAL = gmb_parse_num; CSTR numerico = gmb_str_basic (G15, spazio se >= 0);
 * HEX/OCT/BIN = gmb_str_hex/oct/bin; formattazione PRINT/GFX scalare con
 * gmb_exp_upper (stessa convenzione .NET G9/G15).
 * ============================================================================ */
#include "gmb_conv_abi.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char* gmb_conv_take(gmb_string_t s) {
    char* out = strdup(s.data ? s.data : "");
    gmb_string_free(&s);
    return out;
}

static char* gmb_conv_wrap(const char* body, int lead, int trail) {
    size_t l = strlen(body);
    char* out = (char*)malloc(l + (size_t)lead + (size_t)trail + 1);
    if (!out) return NULL;
    size_t o = 0;
    if (lead) out[o++] = ' ';
    if (l) memcpy(out + o, body, l);
    o += l;
    if (trail) out[o++] = ' ';
    out[o] = 0;
    return out;
}

double gmb_conv_val(const char* s) {
    return gmb_parse_num(s, NULL);
}

char* gmb_conv_cstr_double(double v) {
    return gmb_conv_take(gmb_str_basic(v));
}

char* gmb_conv_cstr_int(long long v) {
    char buf[40];
    snprintf(buf, sizeof(buf), "%lld", v);
    return gmb_conv_wrap(buf, v >= 0, 0);
}

char* gmb_conv_cstr_ulong(unsigned long long v) {
    char buf[40];
    snprintf(buf, sizeof(buf), "%llu", v);
    return gmb_conv_wrap(buf, 1, 0);
}

char* gmb_conv_cstr_err(const char* number, const char* line, int has_line, const char* desc) {
    const char* num = number ? number : "";
    const char* lin = line ? line : "";
    const char* dsc = desc ? desc : "";
    size_t cap = strlen(num) + strlen(lin) + strlen(dsc) + 64;
    char* out = (char*)malloc(cap);
    if (!out) return NULL;
    if (has_line) snprintf(out, cap, "ERR %s (riga %s): %s", num, lin, dsc);
    else snprintf(out, cap, "ERR %s: %s", num, dsc);
    return out;
}

char* gmb_conv_text_wrap(const char* text, double value, int trailing) {
    const char* body = text ? text : "";
    size_t l = strlen(body);
    int lead = value >= 0.0 ? 1 : 0;
    int trail = trailing ? 1 : 0;
    char* out = (char*)malloc(l + (size_t)lead + (size_t)trail + 1);
    if (!out) return NULL;
    size_t o = 0;
    if (lead) out[o++] = ' ';
    if (l) memcpy(out + o, body, l);
    o += l;
    if (trail) out[o++] = ' ';
    out[o] = '\0';
    return out;
}

char* gmb_conv_hex(long long v) { return gmb_conv_take(gmb_str_hex((gmb_int_t)v)); }
char* gmb_conv_oct(long long v) { return gmb_conv_take(gmb_str_oct((gmb_int_t)v)); }
char* gmb_conv_bin(long long v) { return gmb_conv_take(gmb_str_bin((gmb_int_t)v)); }

static void gmb_conv_fmt_g(double v, int prec, int is_single, char* buf, size_t cap) {
    snprintf(buf, cap, is_single ? "%.9g" : "%.15g", is_single ? (double)(float)v : v);
    gmb_exp_upper(buf);
}

char* gmb_conv_fmt_print(double v, int is_single) {
    if (is_single) {
        float f = (float)v;
        char body[80];
        gmb_conv_fmt_g((double)f, 9, 1, body, sizeof(body));
        return gmb_conv_wrap(body, f >= 0.0f, 1);
    }
    char* core = gmb_conv_take(gmb_str_basic(v));   /* già con spazio iniziale se >= 0 */
    if (!core) return NULL;
    size_t l = strlen(core);
    char* out = (char*)malloc(l + 2);
    if (out) { memcpy(out, core, l); out[l] = ' '; out[l + 1] = 0; }
    free(core);
    return out;
}

char* gmb_conv_fmt_print_int(long long v) {
    char buf[40];
    snprintf(buf, sizeof(buf), "%lld", v);
    return gmb_conv_wrap(buf, v >= 0, 1);
}

char* gmb_conv_fmt_print_ulong(unsigned long long v) {
    char buf[40];
    snprintf(buf, sizeof(buf), "%llu", v);
    return gmb_conv_wrap(buf, 1, 1);
}

char* gmb_conv_fmt_gfx(double v, int is_single) {
    char body[80];
    if (is_single) {
        gmb_conv_fmt_g(v, 9, 1, body, sizeof(body));
        return strdup(body);
    }
    char* core = gmb_conv_take(gmb_str_basic(v));
    if (!core) return NULL;
    char* out = strdup(core[0] == ' ' ? core + 1 : core);
    free(core);
    return out;
}

const char* gmb_conv_bool_text(int value) { return value ? "True" : "False"; }
const char* gmb_conv_delimiter(int id) {
    switch (id) {
        case 0: return "[";
        case 1: return "]";
        case 2: return "{";
        case 3: return "}";
        case 4: return ", ";
        case 5: return ": ";
        default: return "";
    }
}

void gmb_conv_free(void* p) { free(p); }
