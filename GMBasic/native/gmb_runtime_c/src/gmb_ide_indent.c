/* ============================================================================
 * gmb_ide_indent.c — rientro del codice BASIC (vedi include/gmb_ide_indent.h).
 * ============================================================================ */
#include "gmb_ide_indent.h"

#include <ctype.h>
#include <string.h>

int gmb_ide_indent_width(const char* line)
{
    if (!line) return 0;
    int w = 0;
    for (const char* p = line; *p; p++) {
        if (*p == ' ') w++;
        else if (*p == '\t') w += GMB_IDE_INDENT_UNIT;
        else break;
    }
    return w;
}

/* ---- parole ----------------------------------------------------------------- */

static int word_char(int c) { return isalnum((unsigned char)c) || c == '_'; }

/* Copia la parola a `p` (lettere minuscole) in `out`; ritorna il puntatore dopo. */
static const char* next_word(const char* p, char* out, int cap)
{
    while (*p == ' ' || *p == '\t') p++;
    int n = 0;
    while (word_char(*p)) {
        if (n < cap - 1) out[n++] = (char)tolower((unsigned char)*p);
        p++;
    }
    out[n] = '\0';
    return p;
}

/* Trova la parola `then` (a un confine di parola, fuori da stringhe/commenti).
 * Se c'è, `after` punta al carattere dopo la parola. Ritorna 1 se trovata. */
static int find_then(const char* p, const char** after)
{
    int in_str = 0;
    int prev_word = 0;
    while (*p) {
        if (*p == '\'') return 0;                    /* commento: niente Then */
        if (*p == '"') { in_str = !in_str; prev_word = 0; p++; continue; }
        if (in_str) { p++; continue; }
        if (word_char(*p)) {
            if (!prev_word) {
                if ((p[0] == 't' || p[0] == 'T') && (p[1] == 'h' || p[1] == 'H') &&
                    (p[2] == 'e' || p[2] == 'E') && (p[3] == 'n' || p[3] == 'N') &&
                    !word_char(p[4])) {
                    if (after) *after = p + 4;
                    return 1;
                }
            }
            prev_word = 1;
        } else {
            prev_word = 0;
        }
        p++;
    }
    return 0;
}

static int is_modifier(const char* w)
{
    return !strcmp(w, "public") || !strcmp(w, "private") || !strcmp(w, "friend") ||
           !strcmp(w, "static") || !strcmp(w, "shared") || !strcmp(w, "global");
}

static int is_opener_word(const char* w)
{
    return !strcmp(w, "sub") || !strcmp(w, "function") || !strcmp(w, "type") ||
           !strcmp(w, "enum") || !strcmp(w, "while") || !strcmp(w, "with") ||
           !strcmp(w, "do") || !strcmp(w, "for") || !strcmp(w, "property") ||
           !strcmp(w, "namespace") || !strcmp(w, "class") || !strcmp(w, "module") ||
           !strcmp(w, "try");
}

int gmb_ide_block_delta(const char* line)
{
    if (!line) return 0;
    const char* p = line;
    while (*p == ' ' || *p == '\t') p++;
    if (!*p || *p == '\'') return 0;                 /* vuota o commento */

    char w1[16], w2[16];
    p = next_word(p, w1, sizeof w1);
    if (!w1[0]) return 0;
    if (!strcmp(w1, "rem")) return 0;                /* REM ... è un commento */

    /* chiudenti veri */
    if (!strcmp(w1, "end") || !strcmp(w1, "next") || !strcmp(w1, "loop") ||
        !strcmp(w1, "wend") || !strcmp(w1, "else") || !strcmp(w1, "elseif") ||
        !strcmp(w1, "case") || !strcmp(w1, "catch") || !strcmp(w1, "finally"))
        return -1;

    if (!strcmp(w1, "if")) {
        const char* after = NULL;
        if (!find_then(line, &after)) return 0;
        while (*after == ' ' || *after == '\t' || *after == '\r' || *after == '\n') after++;
        /* If x Then <istruzione> = una riga sola: non apre un blocco */
        return (*after == '\0' || *after == '\'') ? 1 : 0;
    }
    if (!strcmp(w1, "select")) {
        p = next_word(p, w2, sizeof w2);
        return !strcmp(w2, "case") ? 1 : 0;
    }
    if (is_opener_word(w1)) return 1;

    if (is_modifier(w1)) {
        p = next_word(p, w2, sizeof w2);
        if (!strcmp(w2, "declare")) return 0;
        return is_opener_word(w2) ? 1 : 0;
    }
    return 0;
}

int gmb_ide_indent_for_line(const char* line, int unit)
{
    if (!line) return -1;
    const char* p = line;
    while (*p == ' ' || *p == '\t') p++;
    if (!*p) return -1;
    char w[16];
    next_word(p, w, sizeof w);
    int closer = !strcmp(w, "end") || !strcmp(w, "next") || !strcmp(w, "loop") ||
                 !strcmp(w, "wend") || !strcmp(w, "else") || !strcmp(w, "elseif") ||
                 !strcmp(w, "case") || !strcmp(w, "catch") || !strcmp(w, "finally");
    if (!closer) return -1;
    int cur = gmb_ide_indent_width(line);
    int want = cur - unit;
    if (want < 0) want = 0;
    return want == cur ? -1 : want;
}

int gmb_ide_indent_after(const char* line, int unit)
{
    int cur = gmb_ide_indent_width(line);
    if (!line) return 0;
    const char* p = line;
    while (*p == ' ' || *p == '\t') p++;
    char w[16];
    next_word(p, w, sizeof w);
    /* Else/ElseIf/Case/Catch/Finally: la riga sta un livello fuori, il ramo dopo
       rientra un livello dentro (dove sta il corpo). */
    int branch = !strcmp(w, "else") || !strcmp(w, "elseif") || !strcmp(w, "case") ||
                 !strcmp(w, "catch") || !strcmp(w, "finally");
    if (branch) return cur + unit;
    int delta = gmb_ide_block_delta(line);
    if (delta > 0) return cur + unit;
    return cur;
}

int gmb_ide_shift_indent(char* out, int cap, const char* text,
                         int first, int last, int delta, int unit)
{
    if (!out || cap <= 0) return -1;
    out[0] = '\0';
    if (!text) return -1;
    if (first < 1) first = 1;
    if (last < first || delta == 0) {
        int len = (int)strlen(text);
        if (len >= cap) len = cap - 1;
        memcpy(out, text, (size_t)len);
        out[len] = '\0';
        return len;
    }
    int w = 0;
    int ln = 1;
    const char* p = text;
    while (*p) {
        const char* nl = strchr(p, '\n');
        int len = nl ? (int)(nl - p) : (int)strlen(p);
        int ws = 0;
        while (ws < len && (p[ws] == ' ' || p[ws] == '\t')) ws++;
        int add = 0, skip = 0;
        if (ln >= first && ln <= last) {
            int cur = 0;
            for (int k = 0; k < ws; k++) cur += (p[k] == '\t') ? unit : 1;
            if (delta > 0) add = delta * unit;
            else {
                int cut = -delta * unit;
                if (cut > cur) cut = cur;
                /* togli `cut` spazi dai soli spazi già presenti */
                skip = 0;
                int removed = 0;
                while (skip < ws && removed < cut) {
                    if (p[skip] == '\t') { removed += unit; skip++; }
                    else { removed++; skip++; }
                }
                /* un tab rimosso per intero può superare `cut`: rimborso con spazi */
                if (removed > cut) add = removed - cut;
            }
        }
        if (add > 0) {
            if (w + add >= cap) break;
            for (int k = 0; k < add; k++) out[w++] = ' ';
        }
        int rest = len - skip;
        if (w + rest + 2 >= cap) break;
        memcpy(out + w, p + skip, (size_t)rest);
        w += rest;
        if (nl) {
            if (w + 2 >= cap) break;
            out[w++] = '\n';
        }
        p = nl ? nl + 1 : p + len;
        ln++;
    }
    out[w] = '\0';
    return w;
}
