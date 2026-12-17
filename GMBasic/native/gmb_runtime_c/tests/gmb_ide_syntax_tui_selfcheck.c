/* ============================================================================
 * gmb_ide_syntax_tui_selfcheck.c — il CodeArea della TUI colora con le classi
 * del nucleo condiviso (gmb_ide_syntax): keyword, commento, numero, tipo e il
 * fallback sulle parole aggiunte dall'app. Prova il percorso vero di disegno
 * (codearea_draw su un buffer di celle), non solo il tokenizzatore.
 * ============================================================================ */
#include "gmb_tui_widgets.h"
#include "gmb_tui.h"

#include <stdio.h>
#include <string.h>

static int g_fails = 0;
static int g_checks = 0;
static void check(int cond, const char* msg)
{
    g_checks++;
    if (!cond) { printf("FAIL %s\n", msg); g_fails++; }
}

static gmb_screen_cell_t* cell_at(gmb_screen_buffer_t* b, int x, int y)
{
    int w = gmb_screen_width(b);
    if (x < 0 || x >= w || y < 0 || y >= gmb_screen_height(b)) return NULL;
    return &gmb_screen_cells(b)[(size_t)y * w + x];
}

static int cell_is(gmb_screen_buffer_t* b, int x, int y, uint32_t ch, gmb_cell_color_t fg)
{
    gmb_screen_cell_t* c = cell_at(b, x, y);
    return c && c->character == ch && gmb_cellcolor_eq(c->fg_rgb, fg);
}

int main(void)
{
    gmb_screen_buffer_t* buf = gmb_screen_new(80, 25);
    gmb_code_area_t ca;
    const char* lines[] = { "' nota", "Dim x As Long", "x = 42" };
    int gw;
    if (!buf) { printf("FAIL buffer di schermo\n"); return 1; }

    gmb_code_area_init(&ca, 0, 0, 60, 10);
    gmb_code_area_set_lines(&ca, lines, 3);
    gw = gmb_code_area_gutter(&ca);
    check(gw > 0, "gutter visibile");
    check(ca.ctrl.draw_fn != NULL, "callback di disegno presente");

    gmb_screen_clear(buf, GMB_CELLCOLOR_BLACK, GMB_CELLCOLOR_BLACK);
    ca.ctrl.draw_fn(&ca, &ca.ctrl, buf);

    /* commento: verde */
    check(cell_is(buf, gw + 0, 0, '\'', GMB_CELLCOLOR_GREEN), "TUI: commento verde");
    /* keyword: colore keyword del CodeArea (giallo di default) */
    check(cell_is(buf, gw + 0, 1, 'D', ca.keyword_color), "TUI: keyword colorata");
    check(cell_is(buf, gw + 1, 1, 'i', ca.keyword_color), "TUI: tutta la keyword colorata");
    /* tipo: ciano */
    check(cell_is(buf, gw + 9, 1, 'L', GMB_CELLCOLOR_CYAN), "TUI: tipo ciano");
    /* numero: ciano */
    check(cell_is(buf, gw + 4, 2, '4', GMB_CELLCOLOR_CYAN), "TUI: numero ciano");
    check(cell_is(buf, gw + 5, 2, '2', GMB_CELLCOLOR_CYAN), "TUI: numero, seconda cifra");
    /* identificatore normale: nessun colore sintattico */
    {
        gmb_screen_cell_t* c = cell_at(buf, gw + 4, 1);   /* 'x' in "Dim x As Long" */
        check(c && c->character == 'x', "TUI: identificatore al suo posto");
        check(c && !gmb_cellcolor_eq(c->fg_rgb, ca.keyword_color) &&
              !gmb_cellcolor_eq(c->fg_rgb, GMB_CELLCOLOR_CYAN) &&
              !gmb_cellcolor_eq(c->fg_rgb, GMB_CELLCOLOR_GREEN),
              "TUI: identificatore senza evidenziazione");
    }
    /* operatore '=' del colore del testo */
    {
        gmb_screen_cell_t* eq = cell_at(buf, gw + 2, 2);
        gmb_screen_cell_t* x = cell_at(buf, gw + 0, 2);
        check(eq && eq->character == '=', "TUI: operatore al suo posto");
        check(eq && x && gmb_cellcolor_eq(eq->fg_rgb, x->fg_rgb),
              "TUI: operatore col colore del testo");
    }

    /* fallback: una parola aggiunta dall'app viene colorata come keyword */
    {
        const char* extra[] = { "MioKw = 1" };
        gmb_code_area_set_lines(&ca, extra, 1);
        gmb_code_area_add_keyword(&ca, "MioKw");
        gmb_screen_clear(buf, GMB_CELLCOLOR_BLACK, GMB_CELLCOLOR_BLACK);
        ca.ctrl.draw_fn(&ca, &ca.ctrl, buf);
        check(cell_is(buf, gw + 0, 0, 'M', ca.keyword_color), "TUI: parola aggiunta dall'app colorata");
        check(cell_is(buf, gw + 3, 0, 'K', ca.keyword_color), "TUI: parola aggiunta, tutte le lettere");
        check(cell_is(buf, gw + 4, 0, 'w', ca.keyword_color), "TUI: parola aggiunta, ultima lettera");
    }

    /* ricerca: le occorrenze del termine hanno lo sfondo dedicato (stesso nucleo
     * gmb_ide_text_find_all della GUI) */
    {
        gmb_code_area_set_lines(&ca, lines, 3);
        gmb_code_area_set_search(&ca, "x");
        gmb_screen_clear(buf, GMB_CELLCOLOR_BLACK, GMB_CELLCOLOR_BLACK);
        ca.ctrl.draw_fn(&ca, &ca.ctrl, buf);
        {
            gmb_screen_cell_t* h1 = cell_at(buf, gw + 4, 1);   /* 'x' in "Dim x As Long" */
            gmb_screen_cell_t* h2 = cell_at(buf, gw + 0, 2);   /* 'x' in "x = 42" */
            gmb_screen_cell_t* plain = cell_at(buf, gw + 0, 1); /* 'D', non occorrenza */
            check(h1 && h1->character == 'x' &&
                  gmb_cellcolor_eq(h1->bg_rgb, GMB_CELLCOLOR_DARKCYAN),
                  "TUI: occorrenza evidenziata (riga 1)");
            check(h2 && h2->character == 'x' &&
                  gmb_cellcolor_eq(h2->bg_rgb, GMB_CELLCOLOR_DARKCYAN),
                  "TUI: occorrenza evidenziata (riga 2)");
            check(plain && !gmb_cellcolor_eq(plain->bg_rgb, GMB_CELLCOLOR_DARKCYAN),
                  "TUI: non occorrenza senza sfondo di ricerca");
        }
        /* case-insensitive, come la ricerca smart */
        gmb_code_area_set_search(&ca, "DIM");
        gmb_screen_clear(buf, GMB_CELLCOLOR_BLACK, GMB_CELLCOLOR_BLACK);
        ca.ctrl.draw_fn(&ca, &ca.ctrl, buf);
        {
            gmb_screen_cell_t* d = cell_at(buf, gw + 0, 1);
            check(d && gmb_cellcolor_eq(d->bg_rgb, GMB_CELLCOLOR_DARKCYAN),
                  "TUI: ricerca case-insensitive");
        }
        /* termine vuoto: nessuna evidenziazione */
        gmb_code_area_set_search(&ca, "");
        gmb_screen_clear(buf, GMB_CELLCOLOR_BLACK, GMB_CELLCOLOR_BLACK);
        ca.ctrl.draw_fn(&ca, &ca.ctrl, buf);
        {
            gmb_screen_cell_t* d = cell_at(buf, gw + 0, 1);
            check(d && !gmb_cellcolor_eq(d->bg_rgb, GMB_CELLCOLOR_DARKCYAN),
                  "TUI: termine vuoto = nessuna evidenziazione");
        }
    }

    /* riga oltre il numero di righe: niente da disegnare, nessun crash */
    {
        gmb_code_area_set_lines(&ca, lines, 3);
        gmb_screen_clear(buf, GMB_CELLCOLOR_BLACK, GMB_CELLCOLOR_BLACK);
        ca.ctrl.height = 10;
        ca.ctrl.draw_fn(&ca, &ca.ctrl, buf);
        check(cell_at(buf, 0, 9) != NULL, "TUI: area oltre il testo resta valida");
    }

    gmb_screen_free(buf);
    printf("gmb_ide_syntax_tui_selfcheck: %d controlli, %d falliti\n", g_checks, g_fails);
    return g_fails == 0 ? 0 : 1;
}
