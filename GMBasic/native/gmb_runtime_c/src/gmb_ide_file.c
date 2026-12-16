/* ============================================================================
 * gmb_ide_file.c — encoding/BOM/fine riga/righe vuote finali dei sorgenti.
 * Vedi gmb_ide_file.h per il contratto.
 * ============================================================================ */
#include "gmb_ide_file.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    unsigned char* data;
    size_t len;
    size_t cap;
    int oom;
} ByteBuf;

static void bb_init(ByteBuf* b, size_t hint)
{
    b->len = 0;
    b->oom = 0;
    b->cap = hint > 16 ? hint : 16;
    b->data = (unsigned char*)malloc(b->cap);
    if (!b->data) { b->cap = 0; b->oom = 1; }
}

static void bb_reserve(ByteBuf* b, size_t extra)
{
    if (b->oom) return;
    if (b->len + extra <= b->cap) return;
    size_t cap = b->cap ? b->cap : 16;
    while (cap < b->len + extra) {
        if (cap > (size_t)-1 / 2) { b->oom = 1; return; }
        cap *= 2;
    }
    unsigned char* p = (unsigned char*)realloc(b->data, cap);
    if (!p) { b->oom = 1; return; }
    b->data = p;
    b->cap = cap;
}

static void bb_put_byte(ByteBuf* b, unsigned char c)
{
    bb_reserve(b, 1);
    if (!b->oom) b->data[b->len++] = c;
}

static void bb_put_utf8(ByteBuf* b, unsigned cp)
{
    if (cp < 0x80) {
        bb_put_byte(b, (unsigned char)cp);
    } else if (cp < 0x800) {
        bb_put_byte(b, (unsigned char)(0xC0 | (cp >> 6)));
        bb_put_byte(b, (unsigned char)(0x80 | (cp & 0x3F)));
    } else if (cp < 0x10000) {
        bb_put_byte(b, (unsigned char)(0xE0 | (cp >> 12)));
        bb_put_byte(b, (unsigned char)(0x80 | ((cp >> 6) & 0x3F)));
        bb_put_byte(b, (unsigned char)(0x80 | (cp & 0x3F)));
    } else {
        bb_put_byte(b, (unsigned char)(0xF0 | (cp >> 18)));
        bb_put_byte(b, (unsigned char)(0x80 | ((cp >> 12) & 0x3F)));
        bb_put_byte(b, (unsigned char)(0x80 | ((cp >> 6) & 0x3F)));
        bb_put_byte(b, (unsigned char)(0x80 | (cp & 0x3F)));
    }
}

/* Valida UTF-8 rigoroso (niente overlong, surrogate, > U+10FFFF, troncati). */
static int utf8_valid(const unsigned char* s, size_t n)
{
    size_t i = 0;
    while (i < n) {
        unsigned char c = s[i];
        if (c < 0x80) { i++; continue; }
        size_t need;
        unsigned cp;
        if (c >= 0xC2 && c <= 0xDF) { need = 1; cp = c & 0x1F; }
        else if (c >= 0xE0 && c <= 0xEF) { need = 2; cp = c & 0x0F; }
        else if (c >= 0xF0 && c <= 0xF4) { need = 3; cp = c & 0x07; }
        else return 0;
        if (i + need > n - 1) return 0;
        for (size_t k = 1; k <= need; k++) {
            unsigned char cc = s[i + k];
            if ((cc & 0xC0) != 0x80) return 0;
            cp = (cp << 6) | (cc & 0x3F);
        }
        if (need == 2 && cp < 0x800) return 0;
        if (need == 3 && cp < 0x10000) return 0;
        if (cp >= 0xD800 && cp <= 0xDFFF) return 0;
        if (cp > 0x10FFFF) return 0;
        i += need + 1;
    }
    return 1;
}

/* Decodifica un code point UTF-8; avanza `*i`. Byte non validi -> U+FFFD. */
static unsigned utf8_next(const unsigned char* s, size_t n, size_t* i)
{
    unsigned char c = s[*i];
    if (c < 0x80) { (*i)++; return c; }
    size_t need;
    unsigned cp;
    if (c >= 0xC2 && c <= 0xDF) { need = 1; cp = c & 0x1F; }
    else if (c >= 0xE0 && c <= 0xEF) { need = 2; cp = c & 0x0F; }
    else if (c >= 0xF0 && c <= 0xF4) { need = 3; cp = c & 0x07; }
    else { (*i)++; return 0xFFFD; }
    if (*i + need > n - 1) { (*i)++; return 0xFFFD; }
    for (size_t k = 1; k <= need; k++) {
        unsigned char cc = s[*i + k];
        if ((cc & 0xC0) != 0x80) { (*i)++; return 0xFFFD; }
        cp = (cp << 6) | (cc & 0x3F);
    }
    *i += need + 1;
    return cp;
}

static gmb_ide_eol_t detect_eol(const char* s, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        if (s[i] == '\r') return (i + 1 < n && s[i + 1] == '\n') ? GMB_IDE_EOL_CRLF : GMB_IDE_EOL_CR;
        if (s[i] == '\n') return GMB_IDE_EOL_LF;
    }
    return GMB_IDE_EOL_LF;
}

static void normalize_lf(char* s, size_t* io_len)
{
    char* dst = s;
    const char* src = s;
    const char* end = s + *io_len;
    while (src < end) {
        if (*src == '\r') {
            src++;
            if (src < end && *src == '\n') src++;
            *dst++ = '\n';
        } else {
            *dst++ = *src++;
        }
    }
    *dst = '\0';
    *io_len = (size_t)(dst - s);
}

char* gmb_ide_file_decode(const unsigned char* data, size_t len, gmb_ide_filemeta_t* meta)
{
    gmb_ide_enc_t enc = GMB_IDE_ENC_UTF8;
    size_t start = 0;
    if (data && len >= 3 && data[0] == 0xEF && data[1] == 0xBB && data[2] == 0xBF) {
        enc = GMB_IDE_ENC_UTF8_BOM;
        start = 3;
    } else if (data && len >= 2 && data[0] == 0xFF && data[1] == 0xFE) {
        enc = GMB_IDE_ENC_UTF16LE;
        start = 2;
    } else if (data && len >= 2 && data[0] == 0xFE && data[1] == 0xFF) {
        enc = GMB_IDE_ENC_UTF16BE;
        start = 2;
    } else if (data && len > 0 && !utf8_valid(data, len)) {
        enc = GMB_IDE_ENC_LATIN1;
    }

    ByteBuf bb;
    bb_init(&bb, len + 1);
    if (enc == GMB_IDE_ENC_UTF16LE || enc == GMB_IDE_ENC_UTF16BE) {
        int le = (enc == GMB_IDE_ENC_UTF16LE);
        size_t i = start;
        while (i + 1 < len) {
            unsigned u = le ? (unsigned)data[i] | ((unsigned)data[i + 1] << 8)
                            : ((unsigned)data[i] << 8) | (unsigned)data[i + 1];
            i += 2;
            unsigned cp = u;
            if (u >= 0xD800 && u <= 0xDBFF && i + 1 < len) {
                unsigned lo = le ? (unsigned)data[i] | ((unsigned)data[i + 1] << 8)
                                 : ((unsigned)data[i] << 8) | (unsigned)data[i + 1];
                if (lo >= 0xDC00 && lo <= 0xDFFF) {
                    cp = 0x10000 + ((u - 0xD800) << 10) + (lo - 0xDC00);
                    i += 2;
                } else {
                    cp = 0xFFFD;
                }
            } else if (u >= 0xD800 && u <= 0xDFFF) {
                cp = 0xFFFD;
            }
            bb_put_utf8(&bb, cp);
        }
        /* byte dispari in coda: ignorato come farebbe un decoder tollerante */
    } else if (enc == GMB_IDE_ENC_LATIN1) {
        for (size_t i = 0; i < len; i++) bb_put_utf8(&bb, data[i]);
    } else {
        if (len > start) {
            bb_reserve(&bb, len - start);
            if (!bb.oom) {
                memcpy(bb.data + bb.len, data + start, len - start);
                bb.len += len - start;
            }
        }
    }
    if (bb.oom) { free(bb.data); return NULL; }
    bb_put_byte(&bb, 0);
    if (bb.oom) { free(bb.data); return NULL; }

    char* text = (char*)bb.data;
    size_t tlen = bb.len - 1;
    gmb_ide_eol_t eol = detect_eol(text, tlen);
    normalize_lf(text, &tlen);
    if (meta) {
        meta->encoding = enc;
        meta->eol = eol;
    }
    return text;
}

void gmb_ide_file_detect(const unsigned char* data, size_t len, gmb_ide_filemeta_t* meta)
{
    if (!meta) return;
    gmb_ide_filemeta_t tmp = { GMB_IDE_ENC_UTF8, GMB_IDE_EOL_LF };
    char* text = gmb_ide_file_decode(data, len, &tmp);
    free(text);
    *meta = tmp;
}

unsigned char* gmb_ide_file_encode(const char* text, size_t len,
                                   const gmb_ide_filemeta_t* meta, size_t* out_len)
{
    gmb_ide_filemeta_t m = { GMB_IDE_ENC_UTF8, GMB_IDE_EOL_LF };
    if (meta) m = *meta;
    if (!text) { text = ""; len = 0; }

    ByteBuf bb;
    bb_init(&bb, len + 8);
    int utf16 = (m.encoding == GMB_IDE_ENC_UTF16LE || m.encoding == GMB_IDE_ENC_UTF16BE);
    int le = (m.encoding == GMB_IDE_ENC_UTF16LE);
    if (m.encoding == GMB_IDE_ENC_UTF8_BOM) {
        bb_put_byte(&bb, 0xEF); bb_put_byte(&bb, 0xBB); bb_put_byte(&bb, 0xBF);
    } else if (utf16) {
        bb_put_byte(&bb, le ? 0xFF : 0xFE);
        bb_put_byte(&bb, le ? 0xFE : 0xFF);
    }

    const int crlf = (m.eol == GMB_IDE_EOL_CRLF);
    const int cr = (m.eol == GMB_IDE_EOL_CR);
    size_t i = 0;
    while (i < len && !bb.oom) {
        unsigned char c = (unsigned char)text[i];
        if (c == '\n') {
            i++;
            if (utf16) {
                unsigned units[2] = { crlf ? 0x0D : (cr ? 0x0D : 0x0A), 0x0A };
                int nu = crlf ? 2 : 1;
                for (int k = 0; k < nu; k++) {
                    bb_put_byte(&bb, le ? (unsigned char)(units[k] & 0xFF) : (unsigned char)(units[k] >> 8));
                    bb_put_byte(&bb, le ? (unsigned char)(units[k] >> 8) : (unsigned char)(units[k] & 0xFF));
                }
            } else if (crlf) {
                bb_put_byte(&bb, '\r'); bb_put_byte(&bb, '\n');
            } else if (cr) {
                bb_put_byte(&bb, '\r');
            } else {
                bb_put_byte(&bb, '\n');
            }
            continue;
        }
        unsigned cp;
        if (c < 0x80) { cp = c; i++; }
        else cp = utf8_next((const unsigned char*)text, len, &i);

        if (utf16) {
            if (cp <= 0xFFFF) {
                bb_put_byte(&bb, le ? (unsigned char)(cp & 0xFF) : (unsigned char)(cp >> 8));
                bb_put_byte(&bb, le ? (unsigned char)(cp >> 8) : (unsigned char)(cp & 0xFF));
            } else {
                unsigned v = cp - 0x10000;
                unsigned hi = 0xD800 + (v >> 10);
                unsigned lo = 0xDC00 + (v & 0x3FF);
                bb_put_byte(&bb, le ? (unsigned char)(hi & 0xFF) : (unsigned char)(hi >> 8));
                bb_put_byte(&bb, le ? (unsigned char)(hi >> 8) : (unsigned char)(hi & 0xFF));
                bb_put_byte(&bb, le ? (unsigned char)(lo & 0xFF) : (unsigned char)(lo >> 8));
                bb_put_byte(&bb, le ? (unsigned char)(lo >> 8) : (unsigned char)(lo & 0xFF));
            }
        } else if (m.encoding == GMB_IDE_ENC_LATIN1) {
            bb_put_byte(&bb, cp <= 0xFF ? (unsigned char)cp : (unsigned char)'?');
        } else {
            bb_put_utf8(&bb, cp);
        }
    }
    if (bb.oom) { free(bb.data); return NULL; }
    if (out_len) *out_len = bb.len;
    return bb.data;
}

unsigned char* gmb_ide_file_read(const char* path, size_t* out_len)
{
    if (!path || !*path) return NULL;
    FILE* f = fopen(path, "rb");
    if (!f) return NULL;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return NULL; }
    long size = ftell(f);
    if (size < 0) { fclose(f); return NULL; }
    rewind(f);
    unsigned char* data = (unsigned char*)malloc((size_t)size + 1);
    if (!data) { fclose(f); return NULL; }
    size_t got = size > 0 ? fread(data, 1, (size_t)size, f) : 0;
    fclose(f);
    data[got] = 0;
    if (out_len) *out_len = got;
    return data;
}

int gmb_ide_file_write(const char* path, const unsigned char* data, size_t len)
{
    if (!path || !*path || (!data && len > 0)) return 0;
    FILE* f = fopen(path, "wb");
    if (!f) return 0;
    size_t put = len > 0 ? fwrite(data, 1, len, f) : 0;
    int close_ok = (fclose(f) == 0);
    return put == len && close_ok;
}

/* ---- registro metadati per percorso ------------------------------------- */
#define GMB_IDE_FILE_META_MAX 64
#define GMB_IDE_FILE_PATH_MAX 1024

typedef struct {
    int used;
    char path[GMB_IDE_FILE_PATH_MAX];
    gmb_ide_filemeta_t meta;
} FileMetaEntry;

static FileMetaEntry g_meta[GMB_IDE_FILE_META_MAX];
static int g_meta_next = 0;

static FileMetaEntry* meta_find(const char* path)
{
    if (!path || !*path) return NULL;
    for (int i = 0; i < GMB_IDE_FILE_META_MAX; i++) {
        if (g_meta[i].used && strcmp(g_meta[i].path, path) == 0) return &g_meta[i];
    }
    return NULL;
}

static void meta_put(const char* path, const gmb_ide_filemeta_t* meta)
{
    if (!path || !*path || !meta || strlen(path) >= GMB_IDE_FILE_PATH_MAX) return;
    FileMetaEntry* e = meta_find(path);
    if (!e) {
        for (int i = 0; i < GMB_IDE_FILE_META_MAX; i++) {
            int idx = (g_meta_next + i) % GMB_IDE_FILE_META_MAX;
            if (!g_meta[idx].used) { e = &g_meta[idx]; g_meta_next = (idx + 1) % GMB_IDE_FILE_META_MAX; break; }
        }
        if (!e) { e = &g_meta[g_meta_next]; g_meta_next = (g_meta_next + 1) % GMB_IDE_FILE_META_MAX; }
        e->used = 1;
        snprintf(e->path, sizeof(e->path), "%s", path);
    }
    e->meta = *meta;
}

char* gmb_ide_file_load(const char* path)
{
    if (!path || !*path) return NULL;
    size_t len = 0;
    unsigned char* raw = gmb_ide_file_read(path, &len);
    if (!raw) return NULL;
    gmb_ide_filemeta_t meta;
    char* text = gmb_ide_file_decode(raw, len, &meta);
    free(raw);
    if (text) meta_put(path, &meta);
    return text;
}

int gmb_ide_file_save(const char* path, const char* text)
{
    if (!path || !*path) return 0;
    gmb_ide_filemeta_t meta = { GMB_IDE_ENC_UTF8, GMB_IDE_EOL_LF };
    FileMetaEntry* e = meta_find(path);
    if (e) meta = e->meta;
    size_t out_len = 0;
    unsigned char* data = gmb_ide_file_encode(text ? text : "", text ? strlen(text) : 0,
                                               &meta, &out_len);
    if (!data) return 0;
    int ok = gmb_ide_file_write(path, data, out_len);
    free(data);
    return ok;
}

int gmb_ide_file_copy_meta(const char* from, const char* to)
{
    FileMetaEntry* e = meta_find(from);
    if (!e || !to || !*to) return 0;
    meta_put(to, &e->meta);
    return 1;
}

int gmb_ide_file_meta_for(const char* path, gmb_ide_filemeta_t* out)
{
    FileMetaEntry* e = meta_find(path);
    if (!e) return 0;
    if (out) *out = e->meta;
    return 1;
}

void gmb_ide_file_forget(const char* path)
{
    FileMetaEntry* e = meta_find(path);
    if (e) e->used = 0;
}

/* ---- faccia FFI (BASIC) ------------------------------------------------- */
static char* g_ffi_file_buf = NULL;

const char* gmb_idef_file_load(const char* path)
{
    free(g_ffi_file_buf);
    g_ffi_file_buf = gmb_ide_file_load(path);
    return g_ffi_file_buf ? g_ffi_file_buf : "";
}

int gmb_idef_file_save(const char* path, const char* text)
{
    return gmb_ide_file_save(path, text);
}
