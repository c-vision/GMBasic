/* ============================================================================
 * gmb_envfile_abi.c — parsing/scrittura dotenv per CommonLib.EnvFile.
 * ============================================================================ */
#include "gmb_envfile_abi.h"
#include "gmb_runtime.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int env_is_space(unsigned char c) {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\v' || c == '\f';
}

static int env_trim_range(const char* s, size_t n, size_t* start, size_t* end) {
    size_t a = 0, b = n;
    while (a < b && env_is_space((unsigned char)s[a])) a++;
    while (b > a && env_is_space((unsigned char)s[b - 1])) b--;
    *start = a; *end = b;
    return (int)(b - a);
}

static char* env_dup_range(const char* s, size_t n) {
    char* out = (char*)malloc(n + 1);
    if (!out) return NULL;
    if (n) memcpy(out, s, n);
    out[n] = '\0';
    return out;
}

/* Carica l'intero file in memoria. Ritorna 0 su successo (buf anche NULL se vuoto). */
static int env_read_file(const char* path, char** out_buf, size_t* out_len) {
    *out_buf = NULL; *out_len = 0;
    FILE* f = fopen(path, "rb");
    if (!f) return -1;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return -1; }
    long sz = ftell(f);
    if (sz < 0) { fclose(f); return -1; }
    if (fseek(f, 0, SEEK_SET) != 0) { fclose(f); return -1; }
    size_t n = (size_t)sz;
    char* buf = (char*)malloc(n + 1);
    if (!buf) { fclose(f); return -1; }
    size_t got = n ? fread(buf, 1, n, f) : 0;
    fclose(f);
    buf[got] = '\0';
    *out_buf = buf;
    *out_len = got;
    return 0;
}

/* Itera le righe secondo le regole di File.ReadAllLines (\r\n, \n, \r). */
static size_t env_next_line(const char* buf, size_t len, size_t pos, size_t* line_start, size_t* line_len) {
    if (pos >= len) return len;
    *line_start = pos;
    while (pos < len && buf[pos] != '\n' && buf[pos] != '\r') pos++;
    *line_len = pos - *line_start;
    if (pos < len) {
        if (buf[pos] == '\r' && pos + 1 < len && buf[pos + 1] == '\n') pos += 2;
        else pos += 1;
    }
    return pos;
}

static int env_parse_content(const char* buf, size_t len, gmb_envfile_pair_t** out_pairs, int* out_count) {
    *out_pairs = NULL; *out_count = 0;
    size_t cap = 0;
    gmb_envfile_pair_t* pairs = NULL;
    int count = 0;
    size_t pos = 0;
    while (pos < len) {
        size_t ls = 0, ll = 0;
        pos = env_next_line(buf, len, pos, &ls, &ll);
        const char* raw = buf + ls;
        size_t ts = 0, te = 0;
        int tlen = env_trim_range(raw, ll, &ts, &te);
        if (tlen <= 0 || raw[ts] == '#') continue;
        const char* line = raw + ts;
        size_t llen = (size_t)tlen;
        size_t eq = 0;
        while (eq < llen && line[eq] != '=') eq++;
        if (eq == 0 || eq >= llen) continue;
        size_t ks = 0, ke = 0;
        if (env_trim_range(line, eq, &ks, &ke) <= 0) continue;
        size_t vs = 0, ve = 0;
        env_trim_range(line + eq + 1, llen - eq - 1, &vs, &ve);
        size_t vpos = eq + 1 + vs;
        size_t vlen = ve - vs;
        if (vlen >= 2) {
            char q = line[vpos];
            if ((q == '"' || q == '\'') && line[vpos + vlen - 1] == q) {
                vpos += 1; vlen -= 2;
            }
        }
        if ((size_t)count >= cap) {
            size_t nc = cap ? cap * 2 : 16;
            gmb_envfile_pair_t* np = (gmb_envfile_pair_t*)realloc(pairs, nc * sizeof(*np));
            if (!np) {
                for (int i = 0; i < count; i++) { free(pairs[i].key); free(pairs[i].value); }
                free(pairs);
                return -1;
            }
            pairs = np; cap = nc;
        }
        pairs[count].key = env_dup_range(line + ks, ke - ks);
        pairs[count].value = env_dup_range(line + vpos, vlen);
        if (!pairs[count].key || !pairs[count].value) {
            free(pairs[count].key); free(pairs[count].value);
            for (int i = 0; i < count; i++) { free(pairs[i].key); free(pairs[i].value); }
            free(pairs);
            return -1;
        }
        count++;
    }
    *out_pairs = pairs; *out_count = count;
    return 0;
}

int gmb_envfile_parse_file(const char* path, gmb_envfile_pair_t** out_pairs, int* out_count) {
    if (!out_pairs || !out_count) return -1;
    *out_pairs = NULL; *out_count = 0;
    if (!path) return -1;
    char* buf = NULL;
    size_t len = 0;
    if (env_read_file(path, &buf, &len) != 0) return -1;
    int rc = env_parse_content(buf, len, out_pairs, out_count);
    free(buf);
    return rc;
}

void gmb_envfile_free_pairs(gmb_envfile_pair_t* pairs, int count) {
    if (!pairs) return;
    for (int i = 0; i < count; i++) {
        free(pairs[i].key);
        free(pairs[i].value);
    }
    free(pairs);
}

int gmb_envfile_key_status(const char* key) {
    if (!key) return 1;
    while (*key && env_is_space((unsigned char)*key)) key++;
    return *key == '\0' ? 2 : 0;
}

int gmb_envfile_set_value(const char* path, const char* key, const char* value) {
    if (!path || !value || gmb_envfile_key_status(key) != 0) return -1;
    char* buf = NULL;
    size_t len = 0, pos = 0;
    int existed = 1;
    if (env_read_file(path, &buf, &len) != 0) {
        buf = NULL; len = 0;
        existed = 0;
    }
    size_t key_len = strlen(key);
    size_t val_len = strlen(value);
    size_t new_line_len = key_len + 1 + val_len;

    typedef struct { const char* p; size_t n; } line_t;
    size_t cap = 0, nlines = 0;
    line_t* lines = NULL;
    int replaced = 0;

    while (existed && pos < len) {
        size_t ls = 0, ll = 0;
        pos = env_next_line(buf, len, pos, &ls, &ll);
        if (!replaced && ll >= key_len + 1 && memcmp(buf + ls, key, key_len) == 0 && buf[ls + key_len] == '=') {
            if (nlines >= cap) {
                size_t nc = cap ? cap * 2 : 16;
                line_t* nl = (line_t*)realloc(lines, nc * sizeof(*nl));
                if (!nl) { free(lines); free(buf); return -1; }
                lines = nl; cap = nc;
            }
            /* marker: p=NULL significa riga sostituita da key=value */
            lines[nlines].p = NULL; lines[nlines].n = 0; nlines++;
            replaced = 1;
        } else {
            if (nlines >= cap) {
                size_t nc = cap ? cap * 2 : 16;
                line_t* nl = (line_t*)realloc(lines, nc * sizeof(*nl));
                if (!nl) { free(lines); free(buf); return -1; }
                lines = nl; cap = nc;
            }
            lines[nlines].p = buf + ls; lines[nlines].n = ll; nlines++;
        }
    }
    if (!replaced) {
        if (nlines >= cap) {
            size_t nc = cap ? cap * 2 : 16;
            line_t* nl = (line_t*)realloc(lines, nc * sizeof(*nl));
            if (!nl) { free(lines); free(buf); return -1; }
            lines = nl; cap = nc;
        }
        lines[nlines].p = NULL; lines[nlines].n = 0; nlines++;
    }

    /* Calcola dimensione output: ogni riga + '\n'. */
    size_t total = 0;
    for (size_t i = 0; i < nlines; i++)
        total += (lines[i].p ? lines[i].n : new_line_len) + 1;
    char* out = (char*)malloc(total ? total : 1);
    if (!out) { free(lines); free(buf); return -1; }
    size_t o = 0;
    for (size_t i = 0; i < nlines; i++) {
        if (lines[i].p) {
            if (lines[i].n) { memcpy(out + o, lines[i].p, lines[i].n); o += lines[i].n; }
        } else {
            memcpy(out + o, key, key_len); o += key_len;
            out[o++] = '=';
            memcpy(out + o, value, val_len); o += val_len;
        }
        out[o++] = '\n';
    }
    free(lines);
    free(buf);

    {
        char dbuf[2048];
        snprintf(dbuf, sizeof dbuf, "%s", path);
        char* slash = strrchr(dbuf, '/');
#if defined(_WIN32) || defined(_WIN64)
        char* bslash = strrchr(dbuf, '\\');
        if (bslash && (!slash || bslash > slash)) slash = bslash;
#endif
        if (slash && slash != dbuf)
        {
            *slash = '\0';
            gmb_file_mkdir(gmb_string_alloc(dbuf));
        }
    }
    FILE* f = fopen(path, "wb");
    if (!f) { free(out); return -1; }
    size_t written = o ? fwrite(out, 1, o, f) : 0;
    int rc = (written == o) ? 0 : -1;
    if (fclose(f) != 0) rc = -1;
    free(out);
    return rc;
}
