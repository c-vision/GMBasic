/* ============================================================================
 * gmb_ide_rename_selfcheck.c — rename e snippet del nucleo IDE (headless).
 *
 * Copre:
 *   - gmb_ide_text_rename: sostituzione a CONFINE DI PAROLA su un testo, guardia
 *     keyword, nessuna modifica quando non c'e' match (la usa anche gmb_ide_rename);
 *   - gmb_ide_word_at: identificatore SOTTO il cursore (quello che il rename cambia);
 *   - gmb_ide_snippet: template per kind;
 *   - i wrapper FFI che usano gli host (gmb_idef_rename_in/_count/_word_at/_snippet).
 * ============================================================================ */
#include "gmb_ide.h"
#include "gmb_ide_complete.h"

#include <stdio.h>
#include <string.h>

static int g_fails = 0;
static int g_checks = 0;
static void check(int cond, const char* msg)
{
    g_checks++;
    if (!cond) { printf("FAIL %s\n", msg); g_fails++; }
}

int main(void)
{
    char out[256];

    /* ---- rename su testo: solo a confine di parola ------------------------ */
    {
        int n = gmb_ide_text_rename("x = max + x", "x", "y", out, (int)sizeof out);
        check(n == 2, "text_rename: sostituisce solo le parole intere");
        check(!strcmp(out, "y = max + y"), "text_rename: 'x' non tocca 'max'");
    }
    {
        int n = gmb_ide_text_rename("tot = tot + tot", "tot", "somma", out, (int)sizeof out);
        check(n == 3, "text_rename: conta tutte le occorrenze");
        check(!strcmp(out, "somma = somma + somma"), "text_rename: riscrive tutte le occorrenze");
    }
    {
        int n = gmb_ide_text_rename("Print nome", "nome", "N", out, (int)sizeof out);
        check(n == 1 && !strcmp(out, "Print N"), "text_rename: prefisso/suffisso adiacente");
    }
    {
        /* guardia keyword: nessuna sostituzione */
        int n = gmb_ide_text_rename("IF x THEN", "IF", "y", out, (int)sizeof out);
        check(n < 0, "text_rename: rifiuta una keyword come sorgente");
        n = gmb_ide_text_rename("x = 1", "x", "FOR", out, (int)sizeof out);
        check(n < 0, "text_rename: rifiuta una keyword come destinazione");
    }
    {
        int n = gmb_ide_text_rename("Print a", "zz", "b", out, (int)sizeof out);
        check(n == 0, "text_rename: nessuna occorrenza -> 0");
        check(!strcmp(out, "Print a"), "text_rename: senza occorrenze il testo resta uguale");
        n = gmb_ide_text_rename("abc", "", "x", out, (int)sizeof out);
        check(n == 0, "text_rename: sorgente vuota -> 0");
        n = gmb_ide_text_rename("abc", "a", "", out, (int)sizeof out);
        check(n == 0, "text_rename: destinazione vuota -> 0");
    }
    {
        /* confine anche sul carattere DOPO (non solo prima) */
        int n = gmb_ide_text_rename("abc abcd", "abc", "z", out, (int)sizeof out);
        check(n == 1 && !strcmp(out, "z abcd"), "text_rename: confine sul carattere seguente");
    }

    /* ---- parola SOTTO il cursore (simbolo da rinominare) ------------------ */
    check(gmb_ide_word_at("Dim max", 6, out, (int)sizeof out) == 3 && !strcmp(out, "max"),
          "word_at: cursore dentro la parola");
    check(gmb_ide_word_at("Dim max", 7, out, (int)sizeof out) == 3 && !strcmp(out, "max"),
          "word_at: cursore subito dopo la parola");
    check(gmb_ide_word_at("Dim max", 0, out, (int)sizeof out) == 3 && !strcmp(out, "Dim"),
          "word_at: cursore sul bordo iniziale");
    check(gmb_ide_word_at("x = 123", 6, out, (int)sizeof out) == 0,
          "word_at: un numero non e' un identificatore");
    check(gmb_ide_word_at("a   b", 2, out, (int)sizeof out) == 0,
          "word_at: su uno spazio non c'e' parola");
    check(gmb_ide_word_at("Form1.Text1", 11, out, (int)sizeof out) == 5 && !strcmp(out, "Text1"),
          "word_at: dopo il punto prende il membro");
    check(gmb_ide_word_at(NULL, 0, out, (int)sizeof out) == 0, "word_at: testo NULL -> 0");

    /* ---- snippet --------------------------------------------------------- */
    {
        int n = gmb_ide_snippet("SUB", out, (int)sizeof out);
        check(n > 0 && strstr(out, "END SUB") != NULL, "snippet: SUB con END SUB");
        n = gmb_ide_snippet("for", out, (int)sizeof out);
        check(n > 0 && strstr(out, "NEXT") != NULL, "snippet: FOR (kind case-insensitive)");
        n = gmb_ide_snippet("CLASS", out, (int)sizeof out);
        check(n > 0 && strstr(out, "END CLASS") != NULL, "snippet: CLASS");
        n = gmb_ide_snippet("NONESISTE", out, (int)sizeof out);
        check(n == 0, "snippet: kind sconosciuto -> 0");
    }
    {
        /* Ogni kind che l'host mette nel popup deve avere un template: se un giorno
         * il nucleo rinuncia a un kind, questa lista fa fallire il test (niente
         * voci morte nel menu). */
        static const char* kinds[] = { "SUB", "FUNCTION", "GENERATOR", "FOR", "IF",
                                       "WHILE", "DO", "SELECT", "CLASS", "TRY" };
        for (size_t i = 0; i < sizeof kinds / sizeof kinds[0]; i++)
        {
            char msg[64];
            int n = gmb_ide_snippet(kinds[i], out, (int)sizeof out);
            snprintf(msg, sizeof msg, "snippet: kind del popup [%s] ha un template", kinds[i]);
            check(n > 0, msg);
        }
    }

    /* ---- wrapper FFI degli host ------------------------------------------- */
    {
        const char* r = gmb_idef_rename_in("Dim x\nx = x + 1", "x", "conta");
        check(gmb_idef_rename_count() == 3, "ffi rename_in: conteggio");
        check(!strcmp(r, "Dim conta\nconta = conta + 1"), "ffi rename_in: testo rinominato");
        r = gmb_idef_rename_in("Dim x", "IF", "y");
        check(gmb_idef_rename_count() == 0 && !strcmp(r, "Dim x"),
              "ffi rename_in: keyword -> testo invariato e conteggio 0");
        check(!strcmp(gmb_idef_word_at("Dim max", 6), "max"), "ffi word_at: parola al cursore");
        check(strstr(gmb_idef_snippet("WHILE"), "WEND") != NULL, "ffi snippet: WHILE con WEND");
    }

    if (g_fails == 0) printf("gmb_ide_rename_selfcheck: %d controlli, 0 falliti\n", g_checks);
    return g_fails == 0 ? 0 : 1;
}
