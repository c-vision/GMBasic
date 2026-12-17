/* ============================================================================
 * gmb_tui_code_complete_selfcheck.c — caret e completamento per la TUI (headless).
 *
 * Copre le funzioni che la TUI usa per (a) mostrare riga/colonna nella status bar e
 * (b) completare la parola al cursore:
 *   - gmb_tui_code_cursor_line / _col (sul registro dei controlli, nessun SDL);
 *   - gmb_tui_code_replace_before (cancella il prefisso e scrive il candidato);
 *   - gmb_idef_prefix_at / gmb_idef_complete_at (stesso nucleo della GUI).
 * ============================================================================ */
#include "gmb_ide.h"
#include "gmb_ide_complete.h"
#include "gmb_tui_app.h"
#include "gmb_tui.h"
#include "gmb_tui_widgets.h"

#include <stdio.h>
#include <string.h>

static int g_fails = 0;
static int g_checks = 0;
static void check(int cond, const char* msg)
{
    g_checks++;
    if (!cond) { printf("FAIL %s\n", msg); g_fails++; }
}

static int has_word(const char* list, const char* word)
{
    int start = 0;
    size_t len = strlen(list);
    for (size_t i = 0; i <= len; i++)
        if (i == len || list[i] == ';')
        {
            size_t n = i - (size_t)start;
            if (n == strlen(word) && !strncasecmp(list + start, word, n)) return 1;
            start = (int)i + 1;
        }
    return 0;
}

static void type_text(int idx, const char* text)
{
    gmb_control_t* c = gmb_tui_control_at(idx);
    for (const char* p = text; *p; p++)
        gmb_control_handle_key(c, *p == '\n' ? GMB_K_ENTER : (unsigned char)*p);
}

int main(void)
{
    int code = 0;
    int status = 0;
    gmb_tui_controls_reset();
    gmb_tui_add_codearea(0, 0, 40, 10, "");
    code = gmb_tui_control_count() - 1;   /* indice nel registro (0-based) */
    gmb_tui_add_statusbar(0, 12, 40, "");
    status = gmb_tui_control_count() - 1;

    /* ---- caret: riga e colonna (0-based) --------------------------------- */
    check(gmb_tui_code_cursor_line(code) == 0, "caret: riga iniziale 0");
    check(gmb_tui_code_cursor_col(code) == 0, "caret: colonna iniziale 0");
    type_text(code, "Dim x");
    check(gmb_tui_code_cursor_line(code) == 0, "caret: ancora riga 0");
    check(gmb_tui_code_cursor_col(code) == 5, "caret: colonna dopo 'Dim x'");
    type_text(code, "\n    Pri");
    check(gmb_tui_code_cursor_line(code) == 1, "caret: riga 1 dopo Enter");
    check(gmb_tui_code_cursor_col(code) == 7, "caret: colonna con il rientro");
    /* le frecce muovono il cursore e la colonna lo segue */
    gmb_control_handle_key(gmb_tui_control_at(code), GMB_K_LEFT);
    check(gmb_tui_code_cursor_col(code) == 6, "caret: freccia sinistra");
    gmb_control_handle_key(gmb_tui_control_at(code), GMB_K_HOME);
    check(gmb_tui_code_cursor_col(code) == 0, "caret: Home");
    /* controllo che non e' un CodeArea: -1 */
    check(gmb_tui_code_cursor_line(status) == -1, "caret: statusbar = -1 (riga)");
    check(gmb_tui_code_cursor_col(status) == -1, "caret: statusbar = -1 (colonna)");

    /* ---- replace_before: cancella il prefisso e scrive la parola --------- */
    gmb_tui_controls_reset();
    gmb_tui_add_codearea(0, 0, 40, 10, "");
    code = gmb_tui_control_count() - 1;
    type_text(code, "    Pri");
    check(gmb_tui_code_replace_before(code, 3, "Print") == 1, "replace: chiamata ok");
    check(!strcmp(gmb_tui_code_line_text(code, 0), "    Print"), "replace: parola completata");
    check(gmb_tui_code_cursor_col(code) == 9, "replace: cursore in fondo alla parola");
    check(gmb_tui_code_replace_before(code, 0, " x") == 1, "replace: solo inserimento");
    check(!strcmp(gmb_tui_code_line_text(code, 0), "    Print x"), "replace: testo inserito");
    check(gmb_tui_code_replace_before(code, 2, "") == 1, "replace: solo cancellazione");
    check(!strcmp(gmb_tui_code_line_text(code, 0), "    Print"), "replace: due caratteri tolti");
    check(gmb_tui_code_replace_before(status, 1, "x") == 0, "replace: non CodeArea = 0");

    /* ---- prefisso e candidati alla posizione del cursore ------------------ */
    {
        const char* text = "Dim total As Long\n    tot";
        int caret = (int)strlen(text);
        check(!strcmp(gmb_idef_prefix_at(text, caret), "tot"), "prefix_at: parola digitata");
        check(!strcmp(gmb_idef_prefix_at("Dim x = ", 8), ""), "prefix_at: nessuna parola");
        check(!strcmp(gmb_idef_prefix_at("", 0), ""), "prefix_at: testo vuoto");
    }
    {
        const char* list = gmb_idef_complete_at("Di", 2);
        check(has_word(list, "Dim"), "complete_at: Dim fra i candidati");
        check(list[0] != '\0' && !has_word(list, "Print"),
              "complete_at: solo parole col prefisso");
    }
    {
        /* dopo "Form1." arrivano i MEMBRI del controllo (catalogo registrato dall'host) */
        gmb_ide_complete_controls("Form1:Form;Text1:TextBox");
        const char* list = gmb_idef_complete_at("Form1.Cap", 9);
        check(has_word(list, "Caption"), "complete_at: Caption del Form dopo il punto");
        check(!has_word(list, "Dim"), "complete_at: i membri non sono parole chiave");
        list = gmb_idef_complete_at("Text1.Sel", 9);
        check(has_word(list, "SelStart"), "complete_at: membri del TextBox");
        check(!strcmp(gmb_idef_prefix_at("Form1.Cap", 9), "Cap"),
              "prefix_at: prefisso dopo il punto");
        gmb_ide_complete_controls("");
    }

    /* ---- insert alla posizione del cursore ------------------------------- */
    gmb_tui_controls_reset();
    gmb_tui_add_codearea(0, 0, 40, 10, "");
    code = gmb_tui_control_count() - 1;
    type_text(code, "Pri");
    check(gmb_tui_code_insert(code, "nt") == 1, "insert: chiamata ok");
    check(!strcmp(gmb_tui_code_line_text(code, 0), "Print"), "insert: testo al cursore");
    check(gmb_tui_code_cursor_col(code) == 5, "insert: cursore avanzato");
    check(gmb_tui_code_insert(code, "\nEnd") == 1, "insert: newline");
    check(gmb_tui_code_line_count(code) == 2, "insert: nuova riga");
    check(gmb_tui_code_cursor_line(code) == 1, "insert: cursore sulla nuova riga");

    if (g_fails == 0) printf("gmb_tui_code_complete_selfcheck: %d controlli, 0 falliti\n", g_checks);
    return g_fails == 0 ? 0 : 1;
}
