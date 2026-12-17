/* ============================================================================
 * gmb_ide_tasks_selfcheck.c — task list dai commenti (parte pura, headless).
 *
 * Copre: marker TODO/FIXME/HACK nei commenti (' e Rem), esclusione di stringhe e
 * codice, confini di parola, piu' righe, ordine, testo/colonna, formattazione.
 * ============================================================================ */
#include "gmb_ide_tasks.h"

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
    gmb_ide_task_t tasks[16];
    char out[1024];

    /* ---- nessun task ------------------------------------------------------ */
    check(gmb_ide_tasks_scan("", tasks, 16) == 0, "vuoto: nessun task");
    check(gmb_ide_tasks_scan(NULL, tasks, 16) == 0, "NULL: nessun task");
    check(gmb_ide_tasks_scan("Print x\nx = 1\n", tasks, 16) == 0, "codice: nessun task");
    check(gmb_ide_tasks_scan("x = TODO\n", tasks, 16) == 0, "identificatore nel codice: nessun task");
    check(gmb_ide_tasks_scan("s = \"' TODO non e' un commento\"\n", tasks, 16) == 0,
          "apostrofo dentro stringa: nessun task");
    check(gmb_ide_tasks_scan("s = \"TODO\"\n", tasks, 16) == 0, "TODO in stringa: nessun task");
    check(gmb_ide_tasks_scan("'MYTODO senza confine\n", tasks, 16) == 0,
          "marker senza confine di parola: nessun task");
    check(gmb_ide_tasks_scan("' TODOS e' un'altra parola\n", tasks, 16) == 0,
          "marker seguito da lettera: nessun task");

    /* ---- un commento con apostrofo --------------------------------------- */
    {
        int n = gmb_ide_tasks_scan("x = 1   ' TODO finire il calcolo\n", tasks, 16);
        check(n == 1, "apostrofo: un task");
        check(tasks[0].line == 1, "apostrofo: riga 1");
        check(tasks[0].column == 11, "apostrofo: colonna del marker");
        check(!strcmp(tasks[0].marker, "TODO"), "apostrofo: marker TODO");
        check(!strcmp(tasks[0].text, "finire il calcolo"), "apostrofo: testo del task");
    }

    /* ---- Rem, minuscolo, con due punti ----------------------------------- */
    {
        int n = gmb_ide_tasks_scan("   Rem fixme: manca il controllo\n", tasks, 16);
        check(n == 1, "Rem: un task");
        check(!strcmp(tasks[0].marker, "FIXME"), "Rem: marker normalizzato");
        check(!strcmp(tasks[0].text, "manca il controllo"), "Rem: testo senza ':'");
        check(tasks[0].column == 8, "Rem: colonna del marker");
    }

    /* ---- piu' task in ordine di riga, tipi diversi ----------------------- */
    {
        const char* code =
            "' TODO primo\n"
            "Print 1\n"
            "' HACK workaround\n"
            "' FIXME secondo\n";
        int n = gmb_ide_tasks_scan(code, tasks, 16);
        check(n == 3, "piu' task: tre trovati");
        check(tasks[0].line == 1 && tasks[1].line == 3 && tasks[2].line == 4, "piu' task: righe");
        check(!strcmp(tasks[0].marker, "TODO") && !strcmp(tasks[1].marker, "HACK") &&
              !strcmp(tasks[2].marker, "FIXME"), "piu' task: marker");
        check(!strcmp(tasks[1].text, "workaround"), "piu' task: testo HACK");
    }

    /* ---- un solo task per commento --------------------------------------- */
    {
        int n = gmb_ide_tasks_scan("' TODO uno, FIXME due\n", tasks, 16);
        check(n == 1, "un task per commento");
        check(!strcmp(tasks[0].marker, "TODO"), "un task per commento: vince il primo");
    }

    /* ---- marker a inizio commento senza testo ---------------------------- */
    {
        int n = gmb_ide_tasks_scan("'TODO\n", tasks, 16);
        check(n == 1, "senza testo: un task");
        check(tasks[0].text[0] == '\0', "senza testo: testo vuoto");
    }

    /* ---- limite di capacita' --------------------------------------------- */
    {
        const char* code = "' TODO a\n' TODO b\n' TODO c\n";
        check(gmb_ide_tasks_scan(code, tasks, 2) == 2, "cap: si ferma a 2");
        check(gmb_ide_tasks_scan(code, NULL, 2) == -1, "cap: out NULL = -1");
        check(gmb_ide_tasks_scan(code, tasks, 0) == -1, "cap: cap 0 = -1");
    }

    /* ---- CRLF e testo lungo ---------------------------------------------- */
    {
        int n = gmb_ide_tasks_scan("' TODO con CRLF\r\nx = 1\r\n", tasks, 16);
        check(n == 1, "CRLF: un task");
        check(strchr(tasks[0].text, '\r') == NULL, "CRLF: rimosso dal testo");
        check(tasks[0].line == 1, "CRLF: riga");
    }

    /* ---- formattazione --------------------------------------------------- */
    {
        int n = gmb_ide_tasks_scan("' TODO uno\nx = 1\n' FIXME due\n", tasks, 16);
        int w = gmb_ide_tasks_format(tasks, n, out, (int)sizeof out);
        check(w > 0, "format: scritto");
        check(!strcmp(out, "1: TODO uno\n3: FIXME due"), "format: righe e marker");
        check(gmb_ide_tasks_format(tasks, 0, out, (int)sizeof out) == 0 && out[0] == '\0',
              "format: nessun task = stringa vuota");
        check(gmb_ide_tasks_format(NULL, 3, out, (int)sizeof out) == 0, "format: tasks NULL");
    }
    {
        int n = gmb_ide_tasks_scan("'TODO\n", tasks, 16);
        int w = gmb_ide_tasks_format(tasks, n, out, (int)sizeof out);
        check(w == 7 && !strcmp(out, "1: TODO"), "format: task senza testo");
    }

    if (g_fails == 0) printf("gmb_ide_tasks_selfcheck: %d controlli, 0 falliti\n", g_checks);
    return g_fails == 0 ? 0 : 1;
}
