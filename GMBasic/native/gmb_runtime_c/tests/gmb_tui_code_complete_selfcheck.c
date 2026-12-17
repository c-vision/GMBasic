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

    /* ---- popup del completamento: cella del caret + mostra/nascondi --------- */
    gmb_tui_controls_reset();
    gmb_tui_add_codearea(0, 2, 40, 8, "");
    code = gmb_tui_control_count() - 1;
    gmb_tui_add_statusbar(0, 12, 40, "");
    status = gmb_tui_control_count() - 1;
    {
        gmb_code_area_t* ca = (gmb_code_area_t*)gmb_tui_control_at(code);
        int gw = gmb_code_area_gutter(ca);
        type_text(code, "Dim x\nPrint y");
        gmb_code_area_goto_pos(code, 1, 3);
        check(gmb_tui_code_caret_row(code) == 2 + 1, "caret_row: riga schermo (ctrl.y + riga - scroll)");
        check(gmb_tui_code_caret_col(code) == gw + 3, "caret_col: colonna schermo (gutter + colonna)");
        check(gmb_tui_code_caret_row(status) == -1, "caret_row: -1 fuori da un CodeArea");
        check(gmb_tui_code_caret_col(status) == -1, "caret_col: -1 fuori da un CodeArea");
    }
    {
        /* Il popup e' un controllo registrato: si mostra/nasconde in place (nessun
         * ricreare la UI, il caret del CodeArea resta dov'e'). */
        gmb_tui_add_listbox(0, 3, 16, 4, "Print|Println|Printf");
        int pop = gmb_tui_control_count() - 1;
        check(gmb_tui_control_at(pop)->visible == true, "popup: nasce visibile");
        gmb_tui_control_set_visible(pop, 0);
        check(gmb_tui_control_at(pop)->visible == false, "popup: nascosto da set_visible");
        gmb_tui_control_set_visible(pop, 1);
        check(gmb_tui_control_at(pop)->visible == true, "popup: rimostrato in place");
        gmb_tui_control_set_visible(999, 0);   /* fuori range: no-op, nessun crash */
        check(gmb_tui_control_at(pop)->visible == true, "popup: set_visible fuori range e' un no-op");
        check(!strcmp(gmb_tui_control_text_ptr(pop), "Print"), "popup: voce selezionata leggibile");
        /* ancoraggio al caret: il popup si sposta/ridimensiona in place */
        gmb_tui_control_set_rect(pop, 5, 6, 12, 3);
        check(gmb_tui_control_at(pop)->x == 5 && gmb_tui_control_at(pop)->y == 6 &&
              gmb_tui_control_at(pop)->width == 12 && gmb_tui_control_at(pop)->height == 3,
              "popup: set_rect sposta e ridimensiona");
        gmb_tui_control_set_rect(pop, -1, 7, -1, 4);
        check(gmb_tui_control_at(pop)->x == 5 && gmb_tui_control_at(pop)->width == 12 &&
              gmb_tui_control_at(pop)->y == 7 && gmb_tui_control_at(pop)->height == 4,
              "popup: set_rect con -1 non tocca posizione/dimensione");
        /* la voce scelta con Invio e' quella selezionata nella lista */
        gmb_tui_control_set_sel(pop, 2);
        check(!strcmp(gmb_tui_control_text_ptr(pop), "Printf"), "popup: set_sel sceglie la voce");
        gmb_tui_control_set_sel(pop, 99);
        check(!strcmp(gmb_tui_control_text_ptr(pop), "Printf"), "popup: set_sel fuori range fa clamp");
        gmb_tui_control_set_sel(pop, 0);
        /* Il routing dell'host si regge su questo: le FRECCE le consuma la ListBox
         * (cambiano la selezione), Invio NON e' consumato -> arriva all'host, che
         * inserisce la voce scelta. */
        check(gmb_control_handle_key(gmb_tui_control_at(pop), GMB_K_DOWN) == true,
              "popup: le frecce le consuma la ListBox");
        check(!strcmp(gmb_tui_control_text_ptr(pop), "Println"), "popup: DOWN cambia la selezione");
        check(gmb_control_handle_key(gmb_tui_control_at(pop), 13) == false,
              "popup: Invio arriva all'host (la ListBox non lo consuma)");
    }

    /* ---- flusso dell'host: popup al caret -> frecce -> Invio inserisce --------- */
    gmb_tui_controls_reset();
    gmb_tui_add_codearea(0, 2, 40, 10, "");
    code = gmb_tui_control_count() - 1;
    gmb_tui_add_listbox(0, 2, 20, 4, "");
    {
        int pop = gmb_tui_control_count() - 1;
        char pref[32];
        gmb_tui_control_set_visible(pop, 0);
        type_text(code, "Pr");
        /* il buffer statico di ritorno vale fino alla chiamata successiva: copialo */
        snprintf(pref, sizeof pref, "%s", gmb_idef_prefix_at("Pr", 2));
        check(has_word(gmb_idef_complete_at("Pr", 2), "Print"), "flow: 'Pr' ha candidati");
        check(!strcmp(pref, "Pr"), "flow: prefisso digitato");
        /* l'host riempie la lista (voci unite con CHR(10)), la ancora al caret e la mostra */
        gmb_tui_control_set_text(pop, "Print\nPrintln");
        gmb_tui_control_set_rect(pop, gmb_tui_code_caret_col(code),
                                 gmb_tui_code_caret_row(code) + 1, 20, 2);
        gmb_tui_control_set_sel(pop, 0);
        gmb_tui_control_set_visible(pop, 1);
        gmb_tui_control_focus(pop);
        check(gmb_tui_control_at(pop)->visible == true && gmb_tui_control_focused() == pop,
              "flow: popup aperto e a fuoco");
        check(gmb_control_handle_key(gmb_tui_control_at(pop), GMB_K_DOWN) == true,
              "flow: la freccia giu' va alla ListBox");
        check(!strcmp(gmb_tui_control_text_ptr(pop), "Println"), "flow: selezione su Println");
        check(gmb_control_handle_key(gmb_tui_control_at(pop), 13) == false,
              "flow: Invio non e' consumato -> arriva all'host");
        /* l'host sostituisce il prefisso con la voce scelta, poi chiude il popup */
        check(gmb_tui_code_replace_before(code, (int)strlen(pref), gmb_tui_control_text_ptr(pop)) == 1,
              "flow: sostituzione del prefisso");
        gmb_tui_control_set_visible(pop, 0);
        gmb_tui_control_focus(code);
        check(!strcmp(gmb_tui_code_line_text(code, 0), "Println"), "flow: buffer con la voce scelta");
        check(gmb_tui_code_cursor_col(code) == 7, "flow: caret dopo la voce inserita");
    }

    /* ---- set_text: la ListBox accetta anche '|', come le factory ------------ */
    {
        gmb_tui_controls_reset();
        gmb_tui_add_listbox(0, 0, 20, 4, "");
        int lb = gmb_tui_control_count() - 1;
        gmb_tui_control_set_text(lb, "alpha|beta|gamma");
        gmb_tui_control_set_sel(lb, 1);
        check(!strcmp(gmb_tui_control_text_ptr(lb), "beta"),
              "set_text: '|' separa le voci come le factory");
        gmb_tui_control_set_sel(lb, 2);
        check(!strcmp(gmb_tui_control_text_ptr(lb), "gamma"), "set_text: terza voce con '|'");
        /* un testo multi-riga resta a righe: '|' e' contenuto, non separatore */
        gmb_tui_control_set_text(lb, "A|B\nC");
        gmb_tui_control_set_sel(lb, 0);
        check(!strcmp(gmb_tui_control_text_ptr(lb), "A|B"),
              "set_text: con newline il '|' resta nel contenuto");
        gmb_tui_control_set_sel(lb, 1);
        check(!strcmp(gmb_tui_control_text_ptr(lb), "C"),
              "set_text: con newline le voci sono le righe");
    }

    /* ---- setter per NOME (ListBox) e voci dei TAB -------------------------- */
    {
        gmb_tui_controls_reset();
        gmb_tui_add_listbox(0, 0, 20, 4, "");
        int lb = gmb_tui_control_count() - 1;
        snprintf(gmb_tui_control_at(lb)->name, sizeof gmb_tui_control_at(lb)->name, "Pop");
        gmb_tui_control_set_text_by_name("Pop", "uno|due|tre");
        gmb_tui_control_set_sel(lb, 2);
        check(!strcmp(gmb_tui_control_text_ptr(lb), "tre"),
              "set_text_by_name: risolve il controllo e usa '|'");
        /* nome sconosciuto: nessun effetto (il valore resta quello di prima) */
        gmb_tui_control_set_text_by_name("NonEsiste", "x|y");
        check(!strcmp(gmb_tui_control_text_ptr(lb), "tre"),
              "set_text_by_name: nome sconosciuto non tocca il controllo");

        /* TAB per nome: voci separate da '|', come la factory */
        gmb_tui_add_tab(0, 6, 20, "A|B");
        int tab = gmb_tui_control_count() - 1;
        snprintf(gmb_tui_control_at(tab)->name, sizeof gmb_tui_control_at(tab)->name, "Tabs1");
        gmb_tui_tab_set_items("Tabs1", "One|Two|Three");
        gmb_widget_t* tw = (gmb_widget_t*)gmb_tui_control_at(tab);
        check(tw->nitems == 3, "tab_set_items: tre voci");
        check(!strcmp(tw->items[1], "Two"), "tab_set_items: seconda voce");
        /* su un controllo che NON e' un TAB non fa nulla */
        gmb_tui_tab_set_items("Pop", "x|y");
        check(tw->nitems == 3, "tab_set_items: ignora i controlli non-TAB");
    }

    /* ---- text_ptr: due buffer a rotazione (uso annidato) ------------------- */
    {
        gmb_tui_controls_reset();
        gmb_tui_add_listbox(0, 0, 20, 2, "primo");
        int a = gmb_tui_control_count() - 1;
        gmb_tui_add_listbox(0, 3, 20, 2, "secondo");
        int b = gmb_tui_control_count() - 1;
        const char* ta = gmb_tui_control_text_ptr(a);
        const char* tb = gmb_tui_control_text_ptr(b);
        check(!strcmp(ta, "primo"), "text_ptr: primo valore");
        check(!strcmp(tb, "secondo"), "text_ptr: secondo valore");
        /* la prima lettura NON e' stata clobberata dalla seconda */
        check(!strcmp(ta, "primo"), "text_ptr: la prima lettura resta valida");
    }

    /* ---- dimensione reale del terminale (fallback 80x25) ------------------- */
    check(gmb_tui_term_width() >= 20, "term: larghezza >= 20 (fallback 80)");
    check(gmb_tui_term_height() >= 8, "term: altezza >= 8 (fallback 25)");

    if (g_fails == 0) printf("gmb_tui_code_complete_selfcheck: %d controlli, 0 falliti\n", g_checks);
    return g_fails == 0 ? 0 : 1;
}
