/* ============================================================================
 * gmb_record.c — codec RECORD di file RANDOM (layout canonico packed little-endian).
 * Unica sorgente: gmb_file_put_record/get_record (VM/C, C99Native) e ABI piatta per
 * CommonLib.RandomRecordCodec (IL/PCode) chiamano queste funzioni.
 * ============================================================================ */
#include "gmb_record.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

static int gmb_record_tok(const char** p, int* n_out) {
    char c = **p;
    if (!c) return 0;
    (*p)++;
    *n_out = 0;
    switch (c) {
        case 't': case 'y': case 'Y': return 1;
        case 'i': case 'I': return 2;
        case 'f': return 4;
        case 'l': case 'd': return 8;
        case 'c': return 16;
        case 's': {
            int n = 0;
            while (**p >= '0' && **p <= '9') { n = n * 10 + (**p - '0'); (*p)++; }
            *n_out = n;
            return n + 1;
        }
        default: return 0;
    }
}

gmb_int_t gmb_record_size_tokens(const char* tokens) {
    gmb_int_t total = 0;
    int n;
    const char* p = tokens ? tokens : "";
    for (;;) {
        int w = gmb_record_tok(&p, &n);
        if (w == 0) break;
        total += w;
    }
    return total;
}

int gmb_record_mark_len(long long record_length) {
    if (record_length <= 0) return 128;
    if (record_length > 2147483647LL) return 2147483647;
    return (int)record_length;
}

int gmb_record_check_len(const char* tokens, int rec_len) {
    return gmb_record_size_tokens(tokens) > rec_len ? -2 : 0;
}

int gmb_record_seek_offset(long long record, int rec_len, long long* out_offset) {
    if (out_offset) *out_offset = 0;
    if (record <= 0) return 0;
    if (rec_len < 0) return -1;
    if (out_offset) *out_offset = (record - 1) * (long long)rec_len;
    return 1;
}

static void gmb_rec_put_le(unsigned char* b, unsigned long long v, int bytes) {
    for (int i = 0; i < bytes; i++) b[i] = (unsigned char)((v >> (8 * i)) & 0xFF);
}
static unsigned long long gmb_rec_get_le(const unsigned char* b, int bytes) {
    unsigned long long v = 0;
    for (int i = 0; i < bytes; i++) v |= (unsigned long long)b[i] << (8 * i);
    return v;
}

int gmb_record_encode_tokens(const char* tokens, const gmb_record_value_t* vals,
                             int nvals, unsigned char* out, int out_len) {
    if (!out || out_len < 0) return -1;
    if (gmb_record_size_tokens(tokens) > out_len) return -2;
    memset(out, 0, (size_t)out_len);
    size_t off = 0;
    int n, idx = 0;
    const char* p = tokens ? tokens : "";
    char c;
    while ((c = *p) != 0) {
        int w = gmb_record_tok(&p, &n);
        if (w == 0) break;
        gmb_record_value_t v;
        v.d = 0.0;
        v.i = 0;
        v.s = "";
        if (vals && idx < nvals) v = vals[idx];
        idx++;
        switch (c) {
            case 't': out[off] = v.d != 0.0 ? 1 : 0; break;
            case 'y': case 'Y': out[off] = (unsigned char)((long long)v.d & 0xFF); break;
            case 'i': case 'I': gmb_rec_put_le(out + off, (unsigned long long)(long long)v.d, 2); break;
            case 'f': { float fv = (float)v.d; unsigned int u; memcpy(&u, &fv, 4); gmb_rec_put_le(out + off, u, 4); break; }
            case 'l': gmb_rec_put_le(out + off, (unsigned long long)v.i, 8); break;
            case 'd': { double dv = v.d; unsigned long long u; memcpy(&u, &dv, 8); gmb_rec_put_le(out + off, u, 8); break; }
            case 'c': gmb_rec_put_le(out + off, (unsigned long long)llround(v.d * 10000.0), 8); break;
            case 's': {
                const unsigned char* s = (const unsigned char*)(v.s ? v.s : "");
                size_t len = strlen((const char*)s);
                if (len > (size_t)n) len = (size_t)n;
                if (len) memcpy(out + off, s, len);
                for (size_t k = len; k < (size_t)n; k++) out[off + k] = ' ';
                break;
            }
        }
        off += (size_t)w;
    }
    return 0;
}

int gmb_record_decode_tokens(const char* tokens, const unsigned char* rec, int rec_len,
                             gmb_record_out_t** out_vals, int* out_count) {
    if (out_vals) *out_vals = NULL;
    if (out_count) *out_count = 0;
    int count = 0, n;
    const char* q = tokens ? tokens : "";
    while (gmb_record_tok(&q, &n) != 0) count++;
    if (count == 0) return 0;
    gmb_record_out_t* arr = (gmb_record_out_t*)calloc((size_t)count, sizeof(gmb_record_out_t));
    if (!arr) return -1;
    static const unsigned char zero_rec[32] = { 0 };
    if (!rec) rec = zero_rec;
    if (rec_len < 0) rec_len = 0;
    size_t off = 0;
    int idx = 0;
    const char* p = tokens ? tokens : "";
    char c;
    while ((c = *p) != 0 && idx < count) {
        int w = gmb_record_tok(&p, &n);
        if (w == 0) break;
        const unsigned char* b = (off < (size_t)rec_len) ? rec + off : zero_rec;
        int avail = (off < (size_t)rec_len) ? (int)((size_t)rec_len - off) : 0;
        if (avail > w) avail = w;
        switch (c) {
            case 't': arr[idx].kind = 0; arr[idx].d = b[0] ? -1.0 : 0.0; break;
            case 'y': arr[idx].kind = 0; arr[idx].d = (double)b[0]; break;
            case 'Y': arr[idx].kind = 0; arr[idx].d = (double)(signed char)b[0]; break;
            case 'i': arr[idx].kind = 0; arr[idx].d = (double)(short)gmb_rec_get_le(b, 2); break;
            case 'I': arr[idx].kind = 0; arr[idx].d = (double)(unsigned short)gmb_rec_get_le(b, 2); break;
            case 'f': { unsigned int u = (unsigned int)gmb_rec_get_le(b, 4); float fv; memcpy(&fv, &u, 4); arr[idx].kind = 0; arr[idx].d = (double)fv; break; }
            case 'l': arr[idx].kind = 1; arr[idx].i = (long long)gmb_rec_get_le(b, 8); break;
            case 'd': { unsigned long long u = gmb_rec_get_le(b, 8); double dv; memcpy(&dv, &u, 8); arr[idx].kind = 0; arr[idx].d = dv; break; }
            case 'c': arr[idx].kind = 0; arr[idx].d = (double)(long long)gmb_rec_get_le(b, 8) / 10000.0; break;
            case 's': {
                size_t len = 0;
                size_t maxlen = (size_t)n;
                if ((size_t)avail < maxlen) maxlen = (size_t)avail;
                while (len < maxlen && b[len] != 0) len++;
                char* pad = (char*)malloc((size_t)n + 1);
                if (pad) {
                    if (len) memcpy(pad, b, len);
                    for (size_t k = len; k < (size_t)n; k++) pad[k] = ' ';
                    pad[n] = 0;
                }
                arr[idx].kind = 2;
                arr[idx].s = pad;
                break;
            }
        }
        idx++;
        off += (size_t)w;
    }
    if (out_vals) *out_vals = arr;
    else gmb_record_free_out(arr, idx);
    if (out_count) *out_count = idx;
    return 0;
}

void gmb_record_free_out(gmb_record_out_t* vals, int count) {
    if (!vals) return;
    for (int i = 0; i < count; i++) free(vals[i].s);
    free(vals);
}

int gmb_record_parse_descriptor(const char* descriptor, char*** out_names,
                                char** out_tokens, int* out_count) {
    if (out_names) *out_names = NULL;
    if (out_tokens) *out_tokens = NULL;
    if (out_count) *out_count = 0;
    size_t tokcap = 64, toklen = 0;
    char* tokens = (char*)malloc(tokcap);
    if (!tokens) return -1;
    tokens[0] = 0;
    size_t capn = 8;
    int n = 0;
    char** names = (char**)malloc(capn * sizeof(char*));
    if (!names) { free(tokens); return -1; }
    const char* p = descriptor ? descriptor : "";
    while (*p) {
        const char* semi = strchr(p, ';');
        size_t partlen = semi ? (size_t)(semi - p) : strlen(p);
        if (partlen > 0) {
            const char* colon = NULL;
            for (const char* q = p; q < p + partlen; q++)
                if (*q == ':') colon = q;
            if (colon && colon > p) {
                size_t nlen = (size_t)(colon - p);
                if ((size_t)n >= capn) {
                    size_t nc = capn * 2;
                    char** nn = (char**)realloc(names, nc * sizeof(char*));
                    if (!nn) { gmb_record_free_descriptor(names, n, tokens); return -1; }
                    names = nn; capn = nc;
                }
                char* nm = (char*)malloc(nlen + 1);
                if (!nm) { gmb_record_free_descriptor(names, n, tokens); return -1; }
                memcpy(nm, p, nlen);
                nm[nlen] = 0;
                names[n++] = nm;
                size_t tlen = (size_t)((p + partlen) - (colon + 1));
                if (toklen + tlen + 1 > tokcap) {
                    size_t nc = tokcap;
                    while (nc < toklen + tlen + 1) nc *= 2;
                    char* nt = (char*)realloc(tokens, nc);
                    if (!nt) { gmb_record_free_descriptor(names, n, tokens); return -1; }
                    tokens = nt; tokcap = nc;
                }
                memcpy(tokens + toklen, colon + 1, tlen);
                toklen += tlen;
                tokens[toklen] = 0;
            }
        }
        if (!semi) break;
        p = semi + 1;
    }
    if (out_names) *out_names = names; else gmb_record_free_descriptor(names, n, NULL);
    if (out_tokens) *out_tokens = tokens; else free(tokens);
    if (out_count) *out_count = n;
    return 0;
}

void gmb_record_free_descriptor(char** names, int count, char* tokens) {
    if (names) {
        for (int i = 0; i < count; i++) free(names[i]);
        free(names);
    }
    free(tokens);
}

double gmb_record_bool_to_double(int value) { return value ? -1.0 : 0.0; }

char* gmb_record_error_text(int kind)
{
    const char* s = (kind == 1) ? "Bad record length" : "";
    size_t n = strlen(s) + 1;
    char* out = (char*)malloc(n);
    if (out) memcpy(out, s, n);
    return out;
}

void gmb_record_free_str(void* p) { free(p); }

double gmb_record_string_to_double(const char* text) {
    if (!text) return 0.0;
    const char* s = text;
    while (*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n' || *s == '\v' || *s == '\f') s++;
    const char* e = text + strlen(text);
    while (e > s && (e[-1] == ' ' || e[-1] == '\t' || e[-1] == '\r' || e[-1] == '\n' || e[-1] == '\v' || e[-1] == '\f')) e--;
    if (s == e) return 0.0;
    size_t len = (size_t)(e - s);
    if (len >= 2 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) return 0.0;
    char buf[256];
    if (len >= sizeof(buf)) return 0.0;
    memcpy(buf, s, len);
    buf[len] = '\0';
    char* end = NULL;
    double v = strtod(buf, &end);
    if (end == buf || *end != '\0') return 0.0;
    return v;
}
