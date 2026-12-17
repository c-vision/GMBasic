/* ============================================================================
 * gmb_ide_search.c — ricerca/sostituzione nel testo (vedi include/gmb_ide_search.h).
 *
 * Solo logica: nessuna UI, nessuno stato globale nella parte pura. Le funzioni
 * `gmb_idef_*` in fondo sono la FACCIA FFI per gli host BASIC (TUI): tengono un
 * ultimo esito in un buffer statico, perché la FFI non può restituire struct.
 * ============================================================================ */
#include "gmb_ide_search.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>

/* ---- righe ---------------------------------------------------------------- */

int gmb_ide_text_line_count(const char* text)
{
    if (!text) return 1;
    int n = 1;
    for (const char* p = text; *p; p++) if (*p == '\n') n++;
    return n;
}

int gmb_ide_text_line_offset(const char* text, int line)
{
    if (!text) return 0;
    if (line <= 1) return 0;
    int cur = 1;
    for (int i = 0; text[i]; i++) {
        if (text[i] == '\n' && ++cur == line) return i + 1;
    }
    return (int)strlen(text);
}

void gmb_ide_text_linecol(const char* text, int off, int* line, int* col)
{
    int ln = 1, last = 0;
    if (!text) { if (line) *line = 1; if (col) *col = 1; return; }
    int len = (int)strlen(text);
    if (off < 0) off = 0;
    if (off > len) off = len;
    for (int i = 0; i < off; i++) {
        if (text[i] == '\n') { ln++; last = i + 1; }
    }
    if (line) *line = ln;
    if (col) *col = off - last + 1;
}

/* ---- confronto ------------------------------------------------------------ */

static int chr_eq(int a, int b, int flags)
{
    if (a == b) return 1;
    if (flags & GMB_IDE_FIND_CASE) return 0;
    return tolower((unsigned char)a) == tolower((unsigned char)b);
}

static int match_at(const char* text, int at, const char* term, int tlen, int flags)
{
    for (int k = 0; k < tlen; k++)
        if (!text[at + k] || !chr_eq((unsigned char)text[at + k], (unsigned char)term[k], flags))
            return 0;
    if (flags & GMB_IDE_FIND_WORD) {
        /* bordo sinistro: il carattere precedente non deve essere "di parola" */
        if (at > 0) {
            unsigned char c = (unsigned char)text[at - 1];
            if (isalnum(c) || c == '_') return 0;
        }
        /* bordo destro */
        {
            unsigned char c = (unsigned char)text[at + tlen];
            if (c && (isalnum(c) || c == '_')) return 0;
        }
    }
    return 1;
}

static void make_hit(const char* text, int at, int tlen, gmb_ide_hit_t* hit)
{
    if (!hit) return;
    hit->start = at;
    hit->len = tlen;
    gmb_ide_text_linecol(text, at, &hit->line, &hit->col);
}

int gmb_ide_text_find(const char* text, const char* term, int from, int flags,
                      gmb_ide_hit_t* hit)
{
    if (!text || !term || !*term) return 0;
    int len = (int)strlen(text);
    int tlen = (int)strlen(term);
    if (tlen > len) return 0;
    if (from < 0) from = 0;
    if (from > len) from = len;
    for (int at = from; at + tlen <= len; at++)
        if (match_at(text, at, term, tlen, flags)) { make_hit(text, at, tlen, hit); return 1; }
    if (flags & GMB_IDE_FIND_WRAP) {
        for (int at = 0; at < from && at + tlen <= len; at++)
            if (match_at(text, at, term, tlen, flags)) { make_hit(text, at, tlen, hit); return 1; }
    }
    return 0;
}

int gmb_ide_text_find_back(const char* text, const char* term, int from, int flags,
                           gmb_ide_hit_t* hit)
{
    if (!text || !term || !*term) return 0;
    int len = (int)strlen(text);
    int tlen = (int)strlen(term);
    if (tlen > len) return 0;
    if (from > len) from = len;
    if (from < 0) from = 0;
    int at = from - tlen;                 /* il match deve TERMINARE entro `from` */
    for (; at >= 0; at--)
        if (match_at(text, at, term, tlen, flags)) { make_hit(text, at, tlen, hit); return 1; }
    if (flags & GMB_IDE_FIND_WRAP) {
        for (int k = len - tlen; k >= from; k--)
            if (match_at(text, k, term, tlen, flags)) { make_hit(text, k, tlen, hit); return 1; }
    }
    return 0;
}

int gmb_ide_text_find_all(const char* text, const char* term, int flags,
                          gmb_ide_hit_t* out, int cap)
{
    if (!text || !term || !*term) return 0;
    int len = (int)strlen(text);
    int tlen = (int)strlen(term);
    if (tlen > len) return 0;
    if (cap < 0) cap = 0;
    int n = 0;
    /* riga/colonna calcolate in modo incrementale (at cresce sempre): niente O(n^2)
     * quando le occorrenze sono tante */
    int line = 1, line_start = 0, scan = 0;
    /* qui la WRAP non ha senso: si enumera in un solo passaggio, senza cicli */
    flags &= ~GMB_IDE_FIND_WRAP;
    for (int at = 0; at + tlen <= len; ) {
        if (match_at(text, at, term, tlen, flags)) {
            if (out && n < cap) {
                while (scan < at) {
                    if (text[scan] == '\n') { line++; line_start = scan + 1; }
                    scan++;
                }
                out[n].start = at;
                out[n].len = tlen;
                out[n].line = line;
                out[n].col = at - line_start + 1;
            }
            n++;
            at += tlen;
        } else {
            at++;
        }
    }
    return n;
}

int gmb_ide_text_replace(char* out, int cap, const char* text,
                         const char* term, const char* repl,
                         int flags, int all, int* count)
{
    if (!out || cap <= 0) return -1;
    out[0] = '\0';
    if (count) *count = 0;
    if (!text || !term || !*term) return -1;
    if (!repl) repl = "";

    int len = (int)strlen(text);
    int tlen = (int)strlen(term);
    int rlen = (int)strlen(repl);
    int w = 0, n = 0, at = 0;

    while (at < len) {
        if ((all || n == 0) && at + tlen <= len &&
            match_at(text, at, term, tlen, flags)) {
            if (w + rlen >= cap) break;
            memcpy(out + w, repl, (size_t)rlen);
            w += rlen;
            at += tlen;
            n++;
            continue;
        }
        if (w + 1 >= cap) break;
        out[w++] = text[at++];
    }
    /* se il buffer si è riempito, il resto del testo resta fuori: il chiamante
     * vede un risultato troncato ma coerente (mai un byte a metà) */
    out[w] = '\0';
    if (count) *count = n;
    return w;
}

/* ============================================================================
 * Faccia FFI (host BASIC, TUI): l'ultimo esito resta in un buffer statico.
 * ============================================================================ */

static gmb_ide_hit_t g_hit;
static int g_hit_ok = 0;
static int g_replace_count = 0;
static char g_out[1 << 20];

int gmb_idef_find(const char* text, const char* term, int from, int flags)
{
    g_hit_ok = gmb_ide_text_find(text, term, from, flags, &g_hit);
    return g_hit_ok ? g_hit.start : -1;
}

int gmb_idef_findback(const char* text, const char* term, int from, int flags)
{
    g_hit_ok = gmb_ide_text_find_back(text, term, from, flags, &g_hit);
    return g_hit_ok ? g_hit.start : -1;
}

int gmb_idef_hitline(void) { return g_hit_ok ? g_hit.line : 0; }
int gmb_idef_hitcol(void)  { return g_hit_ok ? g_hit.col : 0; }
int gmb_idef_hitlen(void)  { return g_hit_ok ? g_hit.len : 0; }

const char* gmb_idef_replace(const char* text, const char* term, const char* repl,
                             int flags, int all)
{
    g_replace_count = 0;
    if (gmb_ide_text_replace(g_out, (int)sizeof(g_out), text, term, repl,
                             flags, all, &g_replace_count) < 0) {
        g_out[0] = '\0';
        g_replace_count = -1;
    }
    return g_out;
}

int gmb_idef_replacecount(void) { return g_replace_count; }

int gmb_idef_gotoline(const char* text, int line)
{
    if (!text) return 0;
    int n = gmb_ide_text_line_count(text);
    if (line < 1) line = 1;
    if (line > n) line = n;
    return gmb_ide_text_line_offset(text, line);
}

int gmb_idef_linecount(const char* text) { return gmb_ide_text_line_count(text); }
