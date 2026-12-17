/* ============================================================================
 * gmb_ide_search_selfcheck.c — ricerca/sostituzione (parte pura, headless).
 *
 * Verifica righe/offset, ricerca avanti/indietro con case/word/wrap, sostituzione
 * singola e globale, e la faccia FFI usata dagli host BASIC (ultimo esito).
 * ============================================================================ */
#include "gmb_ide_search.h"

#include <stdio.h>
#include <string.h>

static int g_fails = 0;
static int g_checks = 0;
static void check(int cond, const char* msg)
{
    g_checks++;
    if (!cond) { printf("FAIL %s\n", msg); g_fails++; }
}

extern int gmb_idef_find(const char* text, const char* term, int from, int flags);
extern int gmb_idef_findback(const char* text, const char* term, int from, int flags);
extern int gmb_idef_hitline(void);
extern int gmb_idef_hitcol(void);
extern int gmb_idef_hitlen(void);
extern const char* gmb_idef_replace(const char* text, const char* term, const char* repl,
                                    int flags, int all);
extern int gmb_idef_replacecount(void);
extern int gmb_idef_gotoline(const char* text, int line);
extern int gmb_idef_linecount(const char* text);

int main(void)
{
    const char* doc = "SUB Main()\n    PRINT x\n    print y\nEND SUB\n";
    gmb_ide_hit_t h;
    char out[256];
    int n = 0;

    /* ---- righe ------------------------------------------------------------ */
    check(gmb_ide_text_line_count(doc) == 5, "righe: 5 (con la coda dopo l'ultimo \\n)");
    check(gmb_ide_text_line_count("") == 1, "righe: testo vuoto = 1");
    check(gmb_ide_text_line_offset(doc, 1) == 0, "offset: riga 1 = 0");
    check(gmb_ide_text_line_offset(doc, 2) == 11, "offset: riga 2 = 11");
    check(gmb_ide_text_line_offset(doc, 99) == (int)strlen(doc), "offset: riga oltre = fine testo");
    {
        int line = 0, col = 0;
        gmb_ide_text_linecol(doc, 13, &line, &col);
        check(line == 2 && col == 3, "linecol: offset 13 = 2:3");
    }

    /* ---- ricerca ---------------------------------------------------------- */
    check(gmb_ide_text_find(doc, "print", 0, 0, &h) == 1, "find: 'print' case-insensitive");
    check(h.line == 2 && h.col == 5 && h.len == 5, "find: hit 2:5 len 5");
    check(gmb_ide_text_find(doc, "PRINT", 0, GMB_IDE_FIND_CASE, &h) == 1, "find: 'PRINT' con CASE");
    check(h.line == 2, "find: CASE trova solo la maiuscola (riga 2)");
    check(gmb_ide_text_find(doc, "PRINT", h.start + h.len, GMB_IDE_FIND_CASE, &h) == 0,
          "find: dopo il match della riga 2 la maiuscola non c'è più");
    check(gmb_ide_text_find(doc, "print", 11, 0, &h) == 1 && h.line == 2,
          "find: dalla riga 2 trova la maiuscola (case-insensitive)");
    check(gmb_ide_text_find(doc, "print", 15 + 5, 0, &h) == 1 && h.line == 3,
          "find: dopo la riga 2 trova la minuscola alla riga 3");
    check(gmb_ide_text_find(doc, "print", (int)strlen(doc), GMB_IDE_FIND_WRAP, &h) == 1 && h.line == 2,
          "find: WRAP dalla fine riparte dall'inizio");

    /* parola intera: "Main" sì, "Mai" no */
    check(gmb_ide_text_find(doc, "Mai", 0, GMB_IDE_FIND_WORD, &h) == 0, "word: 'Mai' non è parola");
    check(gmb_ide_text_find(doc, "Main", 0, GMB_IDE_FIND_WORD, &h) == 1, "word: 'Main' è parola");

    /* all'indietro */
    check(gmb_ide_text_find_back(doc, "print", (int)strlen(doc), 0, &h) == 1 && h.line == 3,
          "findback: ultima occorrenza = riga 3");
    check(gmb_ide_text_find_back(doc, "print", h.start, 0, &h) == 1 && h.line == 2,
          "findback: prima della riga 3 = riga 2");
    check(gmb_ide_text_find_back(doc, "print", 0, 0, &h) == 0, "findback: da 0 nessuna");
    check(gmb_ide_text_find_back(doc, "print", 0, GMB_IDE_FIND_WRAP, &h) == 1 && h.line == 3,
          "findback: WRAP dall'inizio prende l'ultima");

    /* argomenti limite */
    check(gmb_ide_text_find(doc, "", 0, 0, &h) == 0, "find: termine vuoto = nessun match");
    check(gmb_ide_text_find(NULL, "x", 0, 0, &h) == 0, "find: testo NULL = nessun match");
    check(gmb_ide_text_find("abc", "abcd", 0, 0, &h) == 0, "find: termine più lungo del testo");

    /* ---- sostituzione ----------------------------------------------------- */
    check(gmb_ide_text_replace(out, sizeof out, doc, "print", "PRINT", 0, 0, &n) > 0,
          "replace: scrive il risultato");
    check(n == 1, "replace: un solo rimpiazzo");
    check(strstr(out, "PRINT x") != NULL && strstr(out, "print y") != NULL,
          "replace: solo la prima occorrenza (riga 2)");
    check(gmb_ide_text_replace(out, sizeof out, doc, "print", "PRINT", 0, 1, &n) > 0 && n == 2,
          "replace: globale = due rimpiazzi");
    check(strstr(out, "PRINT x") != NULL && strstr(out, "PRINT y") != NULL,
          "replace: globale su entrambe le righe");
    check(gmb_ide_text_replace(out, sizeof out, doc, "zzz", "x", 0, 1, &n) > 0 && n == 0,
          "replace: nessun match = testo invariato");
    check(!strcmp(out, doc), "replace: nessun match lascia il testo identico");
    check(gmb_ide_text_replace(out, sizeof out, doc, "PRIN", "P", GMB_IDE_FIND_WORD, 0, &n) > 0 && n == 0,
          "replace: WORD non tocca 'PRIN' dentro 'PRINT'");
    check(gmb_ide_text_replace(out, sizeof out, doc, "PRINT", "P", GMB_IDE_FIND_WORD, 0, &n) > 0 && n == 1,
          "replace: WORD tocca 'PRINT' isolato");
    /* piccolo buffer: tronca senza sforare */
    {
        char tiny[8];
        int w = gmb_ide_text_replace(tiny, sizeof tiny, doc, "print", "PRINT", 0, 0, &n);
        check(w >= 0 && w < (int)sizeof tiny, "replace: buffer piccolo tronca senza sforare");
        check((int)strlen(tiny) == w, "replace: lunghezza coerente col contenuto");
    }
    check(gmb_ide_text_replace(out, sizeof out, doc, "", "x", 0, 0, &n) == -1,
          "replace: termine vuoto = errore");

    /* ---- tutte le occorrenze ---------------------------------------------- */
    {
        gmb_ide_hit_t hits[8];
        int total = gmb_ide_text_find_all(doc, "print", 0, hits, 8);
        check(total == 2, "find_all: 'print' = 2 occorrenze");
        check(hits[0].line == 2 && hits[0].col == 5 && hits[0].len == 5,
              "find_all: prima hit 2:5 len 5");
        check(hits[1].line == 3 && hits[1].col == 5, "find_all: seconda hit 3:5");
        check(gmb_ide_text_find_all(doc, "PRINT", GMB_IDE_FIND_CASE, hits, 8) == 1,
              "find_all: CASE prende solo la maiuscola");
        check(gmb_ide_text_find_all("aaaa", "aa", 0, hits, 8) == 2,
              "find_all: senza sovrapposizioni (aa in aaaa = 2)");
        check(gmb_ide_text_find_all(doc, "print", 0, hits, 1) == 2 && hits[0].line == 2,
              "find_all: cap 1 riempie una hit ma conta il totale");
        check(gmb_ide_text_find_all(doc, "print", 0, NULL, 0) == 2,
              "find_all: out NULL = solo conteggio");
        check(gmb_ide_text_find_all(doc, "", 0, hits, 8) == 0,
              "find_all: termine vuoto = 0");
        check(gmb_ide_text_find_all(NULL, "x", 0, hits, 8) == 0,
              "find_all: testo NULL = 0");
        check(gmb_ide_text_find_all(doc, "Main", GMB_IDE_FIND_WORD, hits, 8) == 1,
              "find_all: WORD trova 'Main' isolato");
        check(gmb_ide_text_find_all(doc, "Mai", GMB_IDE_FIND_WORD, hits, 8) == 0,
              "find_all: WORD ignora 'Mai' dentro 'Main'");
    }

    /* ---- faccia FFI ------------------------------------------------------- */
    check(gmb_idef_find(doc, "print", 0, 0) == 15, "ffi find: offset 15");
    check(gmb_idef_hitline() == 2 && gmb_idef_hitcol() == 5 && gmb_idef_hitlen() == 5,
          "ffi hit: 2:5 len 5");
    check(gmb_idef_find(doc, "zzz", 0, 0) == -1, "ffi find: nessun match = -1");
    check(gmb_idef_hitline() == 0, "ffi hit: nessun match azzera la riga");
    check(!strcmp(gmb_idef_replace(doc, "print", "PRINT", 0, 1), "SUB Main()\n    PRINT x\n    PRINT y\nEND SUB\n"),
          "ffi replace: testo globale atteso");
    check(gmb_idef_replacecount() == 2, "ffi replace: due rimpiazzi");
    check(gmb_idef_gotoline(doc, 2) == 11, "ffi gotoline: riga 2 = 11");
    check(gmb_idef_gotoline(doc, 0) == 0, "ffi gotoline: riga 0 = inizio");
    check(gmb_idef_gotoline(doc, 999) == (int)strlen(doc), "ffi gotoline: oltre = fine");
    check(gmb_idef_linecount(doc) == 5, "ffi linecount: 5");

    if (g_fails == 0) printf("gmb_ide_search_selfcheck: %d controlli, 0 falliti\n", g_checks);
    return g_fails == 0 ? 0 : 1;
}
