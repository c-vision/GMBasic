/* ============================================================================
 * gmb_gfx_draw_selfcheck.c — P7 blocco 6: `DRAW` con `S` (scala) e `A` (angolo).
 *
 * Verifica il contratto di `gmb_gfx_draw` (include/gmb_graphics.h) sui comandi che il
 * blocco 6 aggiunge, su un canvas offscreen (nessuno schermo, nessun SDL):
 *   S<n>  scala in quarti (S4 = ×1, default), applicata ai passi RELATIVI;
 *   A<n>  rotazione di n×90° in senso orario sullo schermo (0..3, default 0);
 *   S e A sono stato fra una `DRAW` e l'altra (il turtle continua da riga a riga);
 *   il salto assoluto `M x,y` resta in pixel assoluti e non scrive (invariato);
 *   `B`/`N` (penna su/giù), `C` (colore) e il cursore finale restano quelli di prima.
 *
 * Colori: si usano indici di palette (15 bianco, 1 rosso) e non RGB diretti, perché
 * `DRAW` parte da `g_gfx.fg` (indice) come le altre primitive; il canvas restituisce
 * il colore impacchettato, mascherato a RGB.
 *
 * Eseguito da: ctest -R gmb_gfx_draw_selfcheck (target `gmb_gfx_draw_selfcheck`, CMakeLists P7);
 * il gate A/B `cc`+`zcc` compila lo stesso file con i due compilatori.
 * ============================================================================ */
#include "gmb_graphics.h"

#include <stdio.h>
#include <string.h>
#include <strings.h>

/* Risolutore di prova per `X<var$>` (la gamba registra il proprio: qui un finto ambiente).
 * A$ = "R5D5" (destra 5, giù 5), B$ = "X A$" (annidamento). */
static int x_get(void* ctx, const char* name, char* out, int cap)
{
    (void)ctx;
    if (!name || !out || cap <= 0) return 0;
    if (!strcasecmp(name, "A$")) { snprintf(out, (size_t)cap, "%s", "R5D5"); return 1; }
    if (!strcasecmp(name, "B$")) { snprintf(out, (size_t)cap, "%s", "X A$"); return 1; }
    return 0;
}

#define WHITE 0xFFFFFFu
#define RED   0xFF0000u

static int g_fails = 0;
static int g_checks = 0;
static void check(int cond, const char* what, int line)
{
    g_checks++;
    if (!cond) { printf("FAIL riga %d: %s\n", line, what); g_fails++; }
}
#define CHECK(c, w) check((c) != 0, (w), __LINE__)

static int g_cvs = 0;

static unsigned rgb_of(int packed) { return (unsigned)packed & 0xFFFFFFu; }

/* pixel del canvas, mascherato a RGB (il canvas restituisce il colore impacchettato) */
static unsigned px(int x, int y) { return rgb_of(gmb_gfx_canvas_get(g_cvs, x, y)); }

int main(void)
{
    gmb_gfx_init();
    gmb_gfx_palette(15, 255, 255, 255);   /* penna: bianco */
    gmb_gfx_palette(1, 255, 0, 0);        /* C1: rosso */
    gmb_gfx_color(15, 0);

    g_cvs = gmb_gfx_canvas_new(320, 200);
    CHECK(g_cvs > 0, "canvas offscreen 320×200");
    CHECK(gmb_gfx_canvas_use(g_cvs) == 0, "canvas attivo");
    CHECK(gmb_gfx_canvas_clear(g_cvs, 0) == 0, "canvas nero");

    /* ---- 1. default: nessuna scala (S4 implicito) e penna giù ---- */
    gmb_gfx_pset(10, 10, 15);
    gmb_gfx_draw("R10");
    CHECK(px(20, 10) == WHITE, "R10 con scala di default arriva a 10 px");
    CHECK(px(25, 10) == 0, "R10 con scala di default non va oltre");
    CHECK(gmb_gfx_get_cursor_x() == 20 && gmb_gfx_get_cursor_y() == 10,
          "il cursore resta il punto d'arrivo del turtle");

    /* ---- 2. S2 = ×0,5 e S8 = ×2 ---- */
    gmb_gfx_pset(10, 40, 15);
    gmb_gfx_draw("S2R10");
    CHECK(px(15, 40) == WHITE, "S2 dimezza il passo (10 → 5)");
    CHECK(px(20, 40) == 0, "S2 non arriva al passo pieno");
    gmb_gfx_pset(10, 60, 15);
    gmb_gfx_draw("S8R10");
    CHECK(px(30, 60) == WHITE, "S8 raddoppia il passo (10 → 20)");
    CHECK(px(35, 60) == 0, "S8 non va oltre il raddoppio");

    /* ---- 3. mezzi passi: arrotondamento all'intero più vicino (5 × 2/4 = 2,5 → 3) ---- */
    gmb_gfx_pset(10, 80, 15);
    gmb_gfx_draw("S2R5");
    CHECK(px(13, 80) == WHITE, "S2 su 5 px arriva a 3 (arrotondamento, non troncamento)");
    CHECK(px(14, 80) == 0, "S2 su 5 px non arriva a 4");

    /* ---- 4. A1 = 90° orario: la stessa R10 scende (S4 esplicito: S e A persistono) ---- */
    gmb_gfx_pset(100, 10, 15);
    gmb_gfx_draw("S4A1R10");
    CHECK(px(100, 20) == WHITE, "A1: R10 scende di 10");
    CHECK(px(110, 10) == 0, "A1: R10 non va più a destra");

    /* ---- 5. A2 = 180°, A3 = 270° ---- */
    gmb_gfx_pset(100, 100, 15);
    gmb_gfx_draw("S4A2U10");
    CHECK(px(100, 110) == WHITE, "A2: U10 scende di 10");
    gmb_gfx_pset(150, 100, 15);
    gmb_gfx_draw("S4A3D10");
    CHECK(px(160, 100) == WHITE, "A3: D10 va a destra di 10");

    /* ---- 6. i movimenti diagonali ruotano come i passi dritti ---- */
    gmb_gfx_pset(150, 150, 15);
    gmb_gfx_draw("S4A0E10");
    CHECK(px(160, 140) == WHITE, "A0: E10 sale a destra");
    gmb_gfx_pset(200, 150, 15);
    gmb_gfx_draw("S4A1E10");
    CHECK(px(210, 160) == WHITE, "A1: E10 scende a destra");

    /* ---- 7. scala e angolo insieme, e A0 che riporta il turtle dritto ---- */
    gmb_gfx_pset(250, 20, 15);
    gmb_gfx_draw("S8A1R10");
    CHECK(px(250, 40) == WHITE, "S8 + A1: 20 px verso il basso");
    gmb_gfx_pset(250, 100, 15);
    gmb_gfx_draw("S4A0R10");
    CHECK(px(260, 100) == WHITE, "A0 riporta il passo a destra, S4 torna al passo pieno");

    /* ---- 8. il salto assoluto M x,y ignora scala e angolo e non scrive ---- */
    gmb_gfx_pset(10, 180, 15);
    gmb_gfx_draw("S8A1M200,150");
    CHECK(gmb_gfx_get_cursor_x() == 200 && gmb_gfx_get_cursor_y() == 150,
          "M x,y salta al punto assoluto, senza scala");
    CHECK(px(204, 150) == 0, "M x,y non traccia (salto di punto, non passo)");
    gmb_gfx_draw("R10");
    CHECK(px(200, 170) == WHITE, "dopo il salto S8+A1 valgono ancora (20 px in giù)");
    CHECK(px(220, 150) == 0, "nessuna riga orizzontale lasciata dal salto");

    /* ---- 9. B/N (penna su/giù) e C (colore) con il nuovo passo ---- */
    gmb_gfx_pset(50, 20, 15);
    gmb_gfx_draw("S4A0BR10NR10");
    CHECK(px(55, 20) == 0, "con la penna su il passo non scrive");
    CHECK(px(65, 20) == WHITE, "N riabbassa la penna e il passo scrive");
    gmb_gfx_pset(50, 60, 15);
    gmb_gfx_draw("C1R5");
    CHECK(px(55, 60) == RED, "C cambia il colore del tratto");

    /* ---- 10. X<var$>: esegue la stringa contenuta in una variabile, risolta dall'hook ---- */
    gmb_gfx_pset(100, 100, 15);
    gmb_gfx_draw_set_var_fn(x_get, NULL);
    gmb_gfx_draw("X A$;");
    CHECK(gmb_gfx_get_cursor_x() == 105 && gmb_gfx_get_cursor_y() == 105,
          "X A$ esegue il contenuto (R5D5) dal punto corrente");
    CHECK(gmb_gfx_draw_error()[0] == 0, "X risolto: nessun errore riportato");
    gmb_gfx_draw("X Z$");
    CHECK(strstr(gmb_gfx_draw_error(), "Z$") != NULL,
          "X con nome ignoto: errore esplicito che nomina la variabile");
    gmb_gfx_draw("X B$");
    CHECK(gmb_gfx_get_cursor_x() == 110 && gmb_gfx_get_cursor_y() == 110,
          "X annidato (B$ = \"X A$\")");
    gmb_gfx_draw_set_var_fn(NULL, NULL);
    gmb_gfx_draw("X A$");
    CHECK(strstr(gmb_gfx_draw_error(), "risolutore") != NULL,
          "senza risolutore registrato: errore esplicito (mai muto)");

    /* ---- 11. risoluzione colore BASIC → ARGB (finestre PIXEL: COLOR) ---- */
    CHECK(gmb_gfx_resolve_color_argb(1u) == 0xFFFF0000u, "colore: indice palette 1 = rosso");
    CHECK(gmb_gfx_resolve_color_argb(0x40001234u) == 0xFF001234u, "colore: flag RGB diretto");
    CHECK(gmb_gfx_resolve_color_argb(0x80123456u) == 0x80123456u, "colore: ARGB diretto conserva alpha");
    CHECK(gmb_gfx_resolve_color_argb(0x00123456u) == 0xFF123456u, "colore: ARGB con alpha 0 → alpha pieno");
    double rgba4[4] = { 10, 20, 30, 128 };
    double rgba3[3] = { 1, 2, 3 };
    CHECK(gmb_gfx_resolve_color_rgba(rgba4, 4, 0u) == 0x800A141Eu, "colore: rgba con alpha");
    CHECK(gmb_gfx_resolve_color_rgba(rgba3, 3, 0u) == 0xFF010203u, "colore: rgba senza alpha → 255");
    CHECK(gmb_gfx_resolve_color_rgba(rgba3, 0, 0xFFABCDEFu) == 0xFFABCDEFu, "colore: rgba vuoto → fallback");

    gmb_gfx_canvas_use(0);
    printf("gmb_gfx_draw_selfcheck: %d check, %d fail\n", g_checks, g_fails);
    return g_fails ? 1 : 0;
}
