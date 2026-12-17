/* ============================================================================
 * gmb_ide_syntax_selfcheck.c — tokenizzatore BASIC condiviso (GUI + TUI):
 * parole chiave, tipi, funzioni, costanti, commenti, stringhe, numeri,
 * operatori e la mappa per-carattere usata dal CodeArea della TUI.
 * ============================================================================ */
#include "gmb_ide_syntax.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_fails = 0;
static int g_checks = 0;
static void check(int cond, const char* msg)
{
    g_checks++;
    if (!cond) { printf("FAIL %s\n", msg); g_fails++; }
}

/* Classe dello span che copre esattamente [start, start+len), o -1 se non c'e'
 * (le classi di default non producono span). */
static int span_at(const gmb_ide_syn_spans_t* spans, size_t start, size_t len)
{
    for (size_t i = 0; i < spans->count; i++) {
        if (spans->items[i].start == start && spans->items[i].len == len)
            return spans->items[i].cls;
    }
    return -1;
}

/* Classi per-carattere di una riga, restituite come stringa di lettere:
 * K keyword, T type, F function, C constant, M comment, S string, N number,
 * O operator, '.' default. */
static void line_map(const char* line, char* out, size_t cap)
{
    unsigned char cls[512];
    int n = (int)strlen(line);
    size_t i;
    if (n > (int)sizeof(cls)) n = (int)sizeof(cls);
    gmb_ide_syntax_line(line, n, cls, (int)sizeof(cls));
    for (i = 0; i < (size_t)n && i + 1 < cap; i++) {
        switch (cls[i]) {
            case GMB_IDE_SYN_KEYWORD: out[i] = 'K'; break;
            case GMB_IDE_SYN_TYPE: out[i] = 'T'; break;
            case GMB_IDE_SYN_FUNCTION: out[i] = 'F'; break;
            case GMB_IDE_SYN_CONSTANT: out[i] = 'C'; break;
            case GMB_IDE_SYN_COMMENT: out[i] = 'M'; break;
            case GMB_IDE_SYN_STRING: out[i] = 'S'; break;
            case GMB_IDE_SYN_NUMBER: out[i] = 'N'; break;
            case GMB_IDE_SYN_OPERATOR: out[i] = 'O'; break;
            default: out[i] = '.'; break;
        }
    }
    out[i] = '\0';
}

int main(void)
{
    gmb_ide_syn_spans_t spans;
    gmb_ide_syn_init(&spans);

    /* ---- parole chiave, tipi, funzioni, costanti -------------------------- */
    {
        const char* text = "Private Sub Foo()\nDim x As Integer\n";
        check(gmb_ide_syntax_spans(text, strlen(text), &spans), "spans: testo semplice");
        check(span_at(&spans, 0, 7) == GMB_IDE_SYN_KEYWORD, "keyword: Private");
        check(span_at(&spans, 8, 3) == GMB_IDE_SYN_KEYWORD, "keyword: Sub");
        check(span_at(&spans, 12, 3) == GMB_IDE_SYN_FUNCTION, "funzione: Foo(");
        check(span_at(&spans, 18, 3) == GMB_IDE_SYN_KEYWORD, "keyword: Dim");
        check(span_at(&spans, 24, 2) == GMB_IDE_SYN_KEYWORD, "keyword: As");
        check(span_at(&spans, 27, 7) == GMB_IDE_SYN_TYPE, "tipo: Integer");
        check(gmb_ide_syntax_word_class("integer", 7) == GMB_IDE_SYN_TYPE, "word_class: case-insensitive");
    }
    {
        const char* text = "x = MsgBox(\"hi\")\n";
        check(gmb_ide_syntax_spans(text, strlen(text), &spans), "spans: builtin");
        check(span_at(&spans, 4, 6) == GMB_IDE_SYN_FUNCTION, "builtin: MsgBox");
        check(span_at(&spans, 11, 4) == GMB_IDE_SYN_STRING, "stringa dopo builtin");
    }
    {
        const char* text = "If vbCrLf = adOpenStatic Then End If\n";
        check(gmb_ide_syntax_spans(text, strlen(text), &spans), "spans: costanti");
        check(span_at(&spans, 3, 6) == GMB_IDE_SYN_CONSTANT, "costante: vbCrLf");
        check(span_at(&spans, 12, 12) == GMB_IDE_SYN_CONSTANT, "costante: adOpenStatic");
        check(span_at(&spans, 0, 2) == GMB_IDE_SYN_KEYWORD, "keyword: If");
        check(span_at(&spans, 30, 3) == GMB_IDE_SYN_KEYWORD, "keyword: End (secondo)");
    }
    {
        /* il suffisso di tipo fa parte della parola */
        const char* text = "name$ = Mid$(s, 1)\n";
        check(gmb_ide_syntax_spans(text, strlen(text), &spans), "spans: suffisso $");
        check(span_at(&spans, 0, 5) == -1, "suffisso: name$ non keyword");
        check(span_at(&spans, 8, 4) == GMB_IDE_SYN_FUNCTION, "suffisso: Mid$ builtin");
    }

    /* ---- commenti ---------------------------------------------------------- */
    {
        const char* text = "' tutto commento\nx = 1 ' coda\n";
        check(gmb_ide_syntax_spans(text, strlen(text), &spans), "spans: commenti");
        check(span_at(&spans, 0, 16) == GMB_IDE_SYN_COMMENT, "commento: riga intera");
        check(span_at(&spans, 23, 6) == GMB_IDE_SYN_COMMENT, "commento: coda dopo il codice");
    }
    {
        const char* text = "Rem commento\nRemain = 1\n";
        check(gmb_ide_syntax_spans(text, strlen(text), &spans), "spans: Rem");
        check(span_at(&spans, 0, 12) == GMB_IDE_SYN_COMMENT, "commento: Rem a inizio riga");
        check(span_at(&spans, 13, 6) == -1, "Remain NON e' un commento");
    }
    {
        const char* text = "x = 1\n    Rem rientrato\n";
        check(gmb_ide_syntax_spans(text, strlen(text), &spans), "spans: Rem rientrato");
        check(span_at(&spans, 10, 13) == GMB_IDE_SYN_COMMENT, "commento: Rem dopo spazi");
    }

    /* ---- stringhe ---------------------------------------------------------- */
    {
        const char* text = "s = \"a\"\"b\" & \"c\n";
        check(gmb_ide_syntax_spans(text, strlen(text), &spans), "spans: stringhe");
        check(span_at(&spans, 4, 6) == GMB_IDE_SYN_STRING, "stringa: escape \"\"");
        check(span_at(&spans, 13, 2) == GMB_IDE_SYN_STRING, "stringa: non chiusa a fine riga");
    }
    {
        /* l'apostrofo dentro una stringa non apre un commento */
        const char* text = "s = \"it's fine\"\n";
        check(gmb_ide_syntax_spans(text, strlen(text), &spans), "spans: apostrofo in stringa");
        check(span_at(&spans, 4, 11) == GMB_IDE_SYN_STRING, "stringa: apostrofo interno");
        for (size_t i = 0; i < spans.count; i++)
            check(spans.items[i].cls != GMB_IDE_SYN_COMMENT, "stringa: nessun commento da apostrofo");
    }

    /* ---- numeri e operatori ------------------------------------------------ */
    {
        const char* text = "x = 123 + 1.5 - 2e-3 * &HFF\n";
        check(gmb_ide_syntax_spans(text, strlen(text), &spans), "spans: numeri");
        check(span_at(&spans, 4, 3) == GMB_IDE_SYN_NUMBER, "numero: intero");
        check(span_at(&spans, 10, 3) == GMB_IDE_SYN_NUMBER, "numero: decimale");
        check(span_at(&spans, 16, 4) == GMB_IDE_SYN_NUMBER, "numero: esponente");
        check(span_at(&spans, 23, 4) == GMB_IDE_SYN_NUMBER, "numero: &HFF");
        check(span_at(&spans, 2, 1) == GMB_IDE_SYN_OPERATOR, "operatore: =");
    }
    {
        const char* text = "If a <= b And c <> d Then\n";
        check(gmb_ide_syntax_spans(text, strlen(text), &spans), "spans: operatori");
        check(span_at(&spans, 5, 2) == GMB_IDE_SYN_OPERATOR, "operatore: <=");
        check(span_at(&spans, 16, 2) == GMB_IDE_SYN_OPERATOR, "operatore: <>");
        check(span_at(&spans, 10, 3) == GMB_IDE_SYN_KEYWORD, "keyword: And");
    }

    /* ---- casi limite ------------------------------------------------------- */
    {
        check(gmb_ide_syntax_spans("", 0, &spans) && spans.count == 0, "spans: testo vuoto");
        check(gmb_ide_syntax_spans(NULL, 0, &spans) && spans.count == 0, "spans: NULL");
        const char* text = "   \n\n\t\n";
        check(gmb_ide_syntax_spans(text, strlen(text), &spans) && spans.count == 0,
              "spans: solo spazi e righe vuote");
    }
    {
        /* i commenti non attraversano il fine riga */
        const char* text = "' primo\nx = 1\n";
        check(gmb_ide_syntax_spans(text, strlen(text), &spans), "spans: commento limitato alla riga");
        for (size_t i = 0; i < spans.count; i++)
            check(spans.items[i].cls != GMB_IDE_SYN_COMMENT || spans.items[i].start == 0,
                  "commento: si ferma al newline");
    }
    {
        /* riuso della lista: il secondo giro non accumula */
        const char* a = "Sub A()\n";
        const char* b = "' solo commento\n";
        gmb_ide_syntax_spans(a, strlen(a), &spans);
        size_t first = spans.count;
        gmb_ide_syntax_spans(b, strlen(b), &spans);
        check(first == 2 && spans.count == 1, "spans: la lista si azzera a ogni chiamata");
        check(spans.items[0].cls == GMB_IDE_SYN_COMMENT, "spans: riuso, classe corretta");
    }

    /* ---- mappa per-carattere (TUI CodeArea) -------------------------------- */
    {
        char map[128];
        line_map("Dim x As Long", map, sizeof(map));
        check(strcmp(map, "KKK...KK.TTTT") == 0, "line: Dim x As Long");
    }
    {
        char map[128];
        line_map("x = 1 ' nota", map, sizeof(map));
        check(strcmp(map, "..O.N.MMMMMM") == 0, "line: commento in coda");
    }
    {
        char map[128];
        line_map("\"ciao\"", map, sizeof(map));
        check(strcmp(map, "SSSSSS") == 0, "line: stringa intera");
    }
    {
        unsigned char cls[8];
        int n = gmb_ide_syntax_line("Sub", 3, cls, (int)sizeof(cls));
        check(n == 3 && cls[0] == GMB_IDE_SYN_KEYWORD && cls[2] == GMB_IDE_SYN_KEYWORD,
              "line: classe per ogni carattere della parola");
        check(gmb_ide_syntax_line("", 0, cls, (int)sizeof(cls)) == 0, "line: vuota");
    }

    gmb_ide_syn_free(&spans);
    printf("gmb_ide_syntax_selfcheck: %d controlli, %d falliti\n", g_checks, g_fails);
    return g_fails == 0 ? 0 : 1;
}
