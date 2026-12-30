/* ============================================================================
 * gmb_line_edit_abi.c — editor di riga testuale: buffer di code point e cursore.
 * ============================================================================ */
#include "gmb_line_edit_abi.h"
#include <stdlib.h>
#include <string.h>

typedef struct {
    unsigned int* cps;
    int len;
    int cap;
    int cursor;
} gmb_line_edit_t;

static int le_reserve(gmb_line_edit_t* e, int need)
{
    if (need <= e->cap) return 1;
    int nc = e->cap ? e->cap * 2 : 32;
    while (nc < need) nc *= 2;
    unsigned int* np = (unsigned int*)realloc(e->cps, (size_t)nc * sizeof(*np));
    if (!np) return 0;
    e->cps = np;
    e->cap = nc;
    return 1;
}

void* gmb_line_edit_abi_new(void)
{
    gmb_line_edit_t* e = (gmb_line_edit_t*)calloc(1, sizeof(*e));
    return e;
}

void gmb_line_edit_abi_free(void* h)
{
    if (!h) return;
    gmb_line_edit_t* e = (gmb_line_edit_t*)h;
    free(e->cps);
    free(e);
}

int gmb_line_edit_abi_cursor(void* h)
{
    return h ? ((gmb_line_edit_t*)h)->cursor : 0;
}

int gmb_line_edit_abi_length(void* h)
{
    return h ? ((gmb_line_edit_t*)h)->len : 0;
}

void gmb_line_edit_abi_set_cursor(void* h, int pos)
{
    if (!h) return;
    gmb_line_edit_t* e = (gmb_line_edit_t*)h;
    if (pos < 0) pos = 0;
    if (pos > e->len) pos = e->len;
    e->cursor = pos;
}

void gmb_line_edit_abi_insert(void* h, unsigned int ch)
{
    if (!h) return;
    gmb_line_edit_t* e = (gmb_line_edit_t*)h;
    if (!le_reserve(e, e->len + 1)) return;
    if (e->cursor < 0) e->cursor = 0;
    if (e->cursor > e->len) e->cursor = e->len;
    if (e->cursor < e->len)
        memmove(e->cps + e->cursor + 1, e->cps + e->cursor,
                (size_t)(e->len - e->cursor) * sizeof(unsigned int));
    e->cps[e->cursor++] = ch;
    e->len++;
}

void gmb_line_edit_abi_set_text(void* h, const char* text)
{
    if (!h) return;
    gmb_line_edit_t* e = (gmb_line_edit_t*)h;
    e->len = 0;
    e->cursor = 0;
    if (!text) return;
    const unsigned char* p = (const unsigned char*)text;
    while (*p)
    {
        unsigned int cp;
        if (p[0] < 0x80) { cp = p[0]; p++; }
        else if ((p[0] & 0xE0) == 0xC0 && p[1]) { cp = ((unsigned int)(p[0] & 0x1F) << 6) | (p[1] & 0x3F); p += 2; }
        else if ((p[0] & 0xF0) == 0xE0 && p[1] && p[2])
        {
            cp = ((unsigned int)(p[0] & 0x0F) << 12) | ((unsigned int)(p[1] & 0x3F) << 6) | (p[2] & 0x3F);
            p += 3;
        }
        else if ((p[0] & 0xF8) == 0xF0 && p[1] && p[2] && p[3])
        {
            cp = ((unsigned int)(p[0] & 0x07) << 18) | ((unsigned int)(p[1] & 0x3F) << 12)
               | ((unsigned int)(p[2] & 0x3F) << 6) | (p[3] & 0x3F);
            p += 4;
        }
        else { cp = 0xFFFD; p++; }
        gmb_line_edit_abi_insert(h, cp);
    }
}

int gmb_line_edit_abi_apply_key(void* h, int key_code)
{
    if (!h) return 0;
    gmb_line_edit_t* e = (gmb_line_edit_t*)h;
    switch (key_code)
    {
        case 8:  /* Backspace */
            if (e->cursor <= 0) return 0;
            e->cursor--;
            if (e->cursor < e->len - 1)
                memmove(e->cps + e->cursor, e->cursor + 1 < e->len ? e->cps + e->cursor + 1 : e->cps,
                        (size_t)(e->len - e->cursor - 1) * sizeof(unsigned int));
            e->len--;
            return 1;
        case 46: /* Delete */
            if (e->cursor >= e->len) return 0;
            if (e->cursor < e->len - 1)
                memmove(e->cps + e->cursor, e->cps + e->cursor + 1,
                        (size_t)(e->len - e->cursor - 1) * sizeof(unsigned int));
            e->len--;
            return 1;
        case 37: /* LeftArrow */
            if (e->cursor <= 0) return 0;
            e->cursor--;
            return 2;
        case 39: /* RightArrow */
            if (e->cursor >= e->len) return 0;
            e->cursor++;
            return 2;
        case 36: /* Home */
            e->cursor = 0;
            return 2;
        case 35: /* End */
            e->cursor = e->len;
            return 2;
        default:
            return 0;
    }
}

int gmb_line_edit_abi_handle_key(void* h, int key_code, unsigned int key_char)
{
    switch (key_code)
    {
        case 13: /* Enter */
            return GMB_LINE_KEY_ENTER;
        case 8:  /* Backspace */
        case 46: /* Delete */
            return gmb_line_edit_abi_apply_key(h, key_code) ? GMB_LINE_KEY_EDIT : GMB_LINE_KEY_NONE;
        case 37: /* LeftArrow */
        case 39: /* RightArrow */
        case 36: /* Home */
        case 35: /* End */
            return gmb_line_edit_abi_apply_key(h, key_code) ? GMB_LINE_KEY_MOVE : GMB_LINE_KEY_NONE;
        default:
            /* char.IsControl: categoria Cc (C0, DEL, C1). */
            if (key_char < 0x20 || (key_char >= 0x7F && key_char <= 0x9F)) return GMB_LINE_KEY_NONE;
            return GMB_LINE_KEY_TEXT;
    }
}

static size_t le_utf8_len(unsigned int cp)
{
    if (cp < 0x80) return 1;
    if (cp < 0x800) return 2;
    if (cp < 0x10000) return 3;
    return 4;
}

char* gmb_line_edit_abi_text(void* h)
{
    if (!h) return strdup("");
    gmb_line_edit_t* e = (gmb_line_edit_t*)h;
    size_t total = 0;
    for (int i = 0; i < e->len; i++) total += le_utf8_len(e->cps[i]);
    char* out = (char*)malloc(total + 1);
    if (!out) return NULL;
    size_t p = 0;
    for (int i = 0; i < e->len; i++)
    {
        unsigned int cp = e->cps[i];
        if (cp < 0x80)
        {
            out[p++] = (char)cp;
        }
        else if (cp < 0x800)
        {
            out[p++] = (char)(0xC0 | (cp >> 6));
            out[p++] = (char)(0x80 | (cp & 0x3F));
        }
        else if (cp < 0x10000)
        {
            out[p++] = (char)(0xE0 | (cp >> 12));
            out[p++] = (char)(0x80 | ((cp >> 6) & 0x3F));
            out[p++] = (char)(0x80 | (cp & 0x3F));
        }
        else
        {
            out[p++] = (char)(0xF0 | (cp >> 18));
            out[p++] = (char)(0x80 | ((cp >> 12) & 0x3F));
            out[p++] = (char)(0x80 | ((cp >> 6) & 0x3F));
            out[p++] = (char)(0x80 | (cp & 0x3F));
        }
    }
    out[p] = '\0';
    return out;
}

void gmb_line_edit_abi_free_str(char* s) { free(s); }

int gmb_kbd_abi_key_for_char(unsigned int ch)
{
    if (ch == '\r' || ch == '\n') return 13; /* ConsoleKey.Enter */
    if (ch == '\b') return 8;                /* ConsoleKey.Backspace */
    return 0;
}

int gmb_kbd_abi_split_input(const unsigned short* keys, size_t len,
                            unsigned short** out_keys, size_t* out_key_count,
                            unsigned short** out_lines, size_t** out_line_lens,
                            size_t* out_line_count)
{
    if (out_keys) *out_keys = NULL;
    if (out_key_count) *out_key_count = 0;
    if (out_lines) *out_lines = NULL;
    if (out_line_lens) *out_line_lens = NULL;
    if (out_line_count) *out_line_count = 0;
    if (!out_keys || !out_key_count || !out_lines || !out_line_lens || !out_line_count)
        return 0;
    if (len > 0 && !keys) return 0;

    unsigned short* kbuf = len ? (unsigned short*)malloc(len * sizeof(unsigned short)) : NULL;
    unsigned short* lbuf = len ? (unsigned short*)malloc(len * sizeof(unsigned short)) : NULL;
    size_t* llens = len ? (size_t*)malloc(len * sizeof(size_t)) : NULL;
    if (len && (!kbuf || !lbuf || !llens))
    {
        free(kbuf);
        free(lbuf);
        free(llens);
        return 0;
    }

    size_t klen = 0, llen = 0, lcount = 0, line_start = 0;
    for (size_t i = 0; i < len; i++)
    {
        unsigned short ch = keys[i];
        if (ch == '\r' || ch == '\n')
        {
            if (llen > line_start)
            {
                llens[lcount++] = llen - line_start;
                line_start = llen;
            }
        }
        else
        {
            kbuf[klen++] = ch;
            lbuf[llen++] = ch;
        }
    }
    if (llen > line_start)
        llens[lcount++] = llen - line_start;

    if (klen == 0) { free(kbuf); kbuf = NULL; }
    if (lcount == 0) { free(lbuf); lbuf = NULL; free(llens); llens = NULL; }

    *out_keys = kbuf;
    *out_key_count = klen;
    *out_lines = lbuf;
    *out_line_lens = llens;
    *out_line_count = lcount;
    return 1;
}

void gmb_kbd_abi_free_split(unsigned short* keys, unsigned short* lines, size_t* line_lens)
{
    free(keys);
    free(lines);
    free(line_lens);
}

char* gmb_line_edit_abi_error_text(int kind)
{
    const char* s = NULL;
    switch (kind) {
        case 1: s = "LineEditor: allocazione C fallita."; break;
        case 2: s = "KeyboardService has been stopped."; break;
        default: s = ""; break;
    }
    size_t n = strlen(s) + 1;
    char* out = (char*)malloc(n);
    if (out) memcpy(out, s, n);
    return out;
}

void gmb_line_edit_abi_error_free(void* p) { free(p); }
