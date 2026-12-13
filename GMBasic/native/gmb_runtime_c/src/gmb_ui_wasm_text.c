/* ============================================================================
 * gmb_ui_wasm_text.c — testo e schermo di testo nel profilo wasm32-wasi.
 *
 * PERCHÉ ESISTE. Il modello dello schermo di testo (`gmb_graphics_textscreen.c`) è
 * testato e non dipende da SDL: nel profilo wasm lo includiamo così com'è (stesso
 * file, stesso codice, nessuna copia: gli unici simboli esterni che tocca sono i
 * bitmap a celle di `gmb_gfx_cellfont_bitmap.h`). Manca però il testo della PAGINA
 * grafica (`gmb_graphics_text.c`, SDL_ttf, fuori profilo): `PRINT`/`LOCATE`/
 * `TEXTHEIGHT`/le griglie `render_cells*`/il glifo naturale, tutti definiti qui coi
 * glifi a CELLE (`gmb_gfx_cellfont.c`), come sul nativo:
 *
 *   - PRINT: cursore `g_gfx.cursor_x/y`, colore `g_gfx.fg`, cella 8x16, `\n` va a
 *     capo (colonna 0), ogni carattere avanza di una cella;
 *   - TEXTHEIGHT = altezza cella, TEXTWIDTH = larghezza della riga piu' lunga;
 *   - `render_cells_at/ex` = sfondo + glifo per cella di un buffer del chiamante.
 *
 * Il `#include` del modulo vero passa dall'include-path perché CMake NON lo compila
 * per wasm (dipende dal font TrueType, che qui non c'è): così la griglia del testo
 * resta UNA sola implementazione per entrambi i mondi (AGENTS §0bis), e questo
 * file aggiunge solo la parte che nel profilo va sostituita col font a celle.
 *
 * CONFINE: `__wasm32__` soltanto. Sui RID nativi è una TU vuota (il typedef finale
 * evita la TU vuota, che ISO C vieta) e le definizioni vere restano quelle di
 * gmb_graphics_textscreen.c + gmb_graphics_text.c.
 * ========================================================================== */
#if defined(__wasm32__)

#include "gmb_graphics.h"
#include "gmb_graphics_internal.h"   /* g_gfx, resolve_color */
#include <string.h>

/* Il modello dello schermo di testo, IDENTICO al nativo (vedi testa del file). */
#include "gmb_graphics_textscreen.c"

#define WASM_TEXT_CW 8
#define WASM_TEXT_CH 16

/* Codepoint di un carattere UTF-8; `*adv` = byte consumati (1 per byte invalido). */
static uint32_t wasm_cp(const unsigned char* s, int* adv)
{
    if (s[0] < 0x80) { *adv = 1; return s[0]; }
    if ((s[0] & 0xE0) == 0xC0 && (s[1] & 0xC0) == 0x80) {
        *adv = 2; return ((uint32_t)(s[0] & 0x1F) << 6) | (uint32_t)(s[1] & 0x3F);
    }
    if ((s[0] & 0xF0) == 0xE0 && (s[1] & 0xC0) == 0x80 && (s[2] & 0xC0) == 0x80) {
        *adv = 3; return ((uint32_t)(s[0] & 0x0F) << 12) | ((uint32_t)(s[1] & 0x3F) << 6)
                      | (uint32_t)(s[2] & 0x3F);
    }
    if ((s[0] & 0xF8) == 0xF0 && (s[1] & 0xC0) == 0x80 && (s[2] & 0xC0) == 0x80 && (s[3] & 0xC0) == 0x80) {
        *adv = 4; return ((uint32_t)(s[0] & 0x07) << 18) | ((uint32_t)(s[1] & 0x3F) << 12)
                      | ((uint32_t)(s[2] & 0x3F) << 6) | (uint32_t)(s[3] & 0x3F);
    }
    *adv = 1; return '?';
}

/* Larghezza in pixel della riga piu' lunga (già conclusa o corrente). */
static int wasm_line_width(const char* text)
{
    int n = 0, best = 0;
    const unsigned char* s = (const unsigned char*)text;
    while (*s) {
        int adv = 1;
        uint32_t cp = wasm_cp(s, &adv);
        s += adv;
        if (cp == '\n') { if (n > best) best = n; n = 0; continue; }
        if (cp == '\r') continue;
        n++;
    }
    return (n > best ? n : best) * WASM_TEXT_CW;
}

int   gmb_gfx_text_height(void) { return WASM_TEXT_CH; }
int   gmb_gfx_text_width(const char* text) { return text ? wasm_line_width(text) : 0; }
int   gmb_gfx_text_width_logical(const char* text) { return text ? wasm_line_width(text) : 0; }
/* Metrica LOGICA (`TEXTHEIGHT`/`FONT LOGICAL SIZE` del BASIC). Sul nativo la calcola
 * `gmb_graphics_text.c` (SDL_ttf, pixel × render-scale); qui il font È la cella 8x16 e non
 * esiste render-scale, quindi la metrica logica coincide con l'altezza della cella. Senza
 * queste due, il layer TUI del profilo (etichette, menu, textinput) resta con simboli
 * `undefined` al link del `.wasm` — È il caso misurato il 2026-12-10. */
int   gmb_gfx_text_height_logical(void) { return WASM_TEXT_CH; }
int   gmb_gfx_font_logical_size(void) { return WASM_TEXT_CH; }
int   gmb_gfx_text_end_x(const char* text, int x, int y)
{ (void)y; return x + (text ? wasm_line_width(text) : 0); }

void gmb_gfx_locate(int x, int y) { g_gfx.cursor_x = x; g_gfx.cursor_y = y; }

/* Testo a coordinate PIXEL (`GRAPHICS DRAWTEXT`, etichette dei grafici, controlli PIXEL):
 * sul nativo lo rasterizza SDL_ttf e lo BLENDA sulla pagina esistente. Qui non c'è TrueType:
 * ogni carattere è una cella 8x16 e si disegna SOLO il glifo (`gmb_gfx_cell_glyph`, nessun
 * riquadro di sfondo), così il testo si posa su quello che c'è già — stessa semantica.
 * `align`: 0 = sinistra, 1 = centro, 2 = destra (calcolato per RIGA, come si vede).
 * `color < 0` = colore di primo piano corrente. */
void gmb_gfx_draw_text(const char* text, int x, int y, int align, int color)
{
    if (!text || !*text || !g_gfx.screen_on) return;
    uint32_t col = resolve_color(color < 0 ? g_gfx.fg : color);
    const unsigned char* s = (const unsigned char*)text;
    int ly = y;
    while (*s) {
        const unsigned char* end = s;
        int lw = 0;
        while (*end && *end != '\n') {
            int adv = 1;
            uint32_t cp = wasm_cp(end, &adv);
            (void)cp;
            lw += WASM_TEXT_CW;
            end += adv;
        }
        int lx = x;
        if (align == 1) lx = x - lw / 2;
        else if (align == 2) lx = x - lw;
        for (const unsigned char* p = s; p < end; ) {
            int adv = 1;
            uint32_t cp = wasm_cp(p, &adv);
            p += adv;
            if (cp == '\r') continue;
            gmb_gfx_cell_glyph(lx, ly, WASM_TEXT_CW, WASM_TEXT_CH, cp, col);
            lx += WASM_TEXT_CW;
        }
        if (!*end) break;
        ly += WASM_TEXT_CH;
        s = end + 1;
    }
}

void gmb_gfx_print(const char* text)
{
    if (!text || !*text || !g_gfx.screen_on) return;
    uint32_t fg = resolve_color(g_gfx.fg);
    uint32_t bg = resolve_color(g_gfx.bg);
    const unsigned char* s = (const unsigned char*)text;
    while (*s) {
        int adv = 1;
        uint32_t cp = wasm_cp(s, &adv);
        s += adv;
        if (cp == '\n') { g_gfx.cursor_x = 0; g_gfx.cursor_y += WASM_TEXT_CH; continue; }
        if (cp == '\r') continue;
        gmb_gfx_draw_cell(g_gfx.cursor_x, g_gfx.cursor_y, WASM_TEXT_CW, WASM_TEXT_CH, cp, fg, bg);
        g_gfx.cursor_x += WASM_TEXT_CW;
    }
}

/* Griglia di celle di un buffer del chiamante: sfondo + glifo per cella. */
void gmb_gfx_render_cells_at(const int* chars, const unsigned int* fg, const unsigned int* bg,
                             int w, int h, int cw, int ch, int ox, int oy)
{
    if (!chars || !fg || !bg || w <= 0 || h <= 0 || cw <= 0 || ch <= 0) return;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            size_t i = (size_t)y * (size_t)w + (size_t)x;
            gmb_gfx_draw_cell(ox + x * cw, oy + y * ch, cw, ch, (uint32_t)chars[i], fg[i], bg[i]);
        }
}
void gmb_gfx_render_cells_ex(const int* chars, const unsigned int* fg, const unsigned int* bg,
                             int w, int h, int cw, int ch)
{ gmb_gfx_render_cells_at(chars, fg, bg, w, h, cw, ch, 0, 0); }

/* Glifo SENZA sfondo, dal bitmap a CELLE (il profilo non ha un font TrueType:
 * il "glifo naturale del font" qui È il bitmap Terminus, come nel text screen).
 *
 * PERCHÉ NON `gmb_gfx_draw_cell`: `gmb_gfx_cell_glyph` (gmb_gfx_cellfont.c)
 * chiama PROPRIO `gmb_gfx_draw_glyph` per i caratteri non-cornice, e
 * `gmb_gfx_draw_cell` richiama `gmb_gfx_cell_glyph`: chiudendo il cerchio
 * (draw_cell → cell_glyph → draw_glyph → draw_cell) il wasm ricorre fino a
 * sfondare lo stack al PRIMO `PRINT` con lo schermo acceso — misurato:
 * `RangeError: Maximum call stack size exceeded` su tre funzioni in ciclo,
 * con 3 caratteri già scritti. Il nativo non ha il problema perché lì
 * `gmb_gfx_draw_glyph` è SDL_ttf (gmb_graphics_text.c).
 *
 * Campionamento identico a `ts_render` (16 righe di font → `ch`, 8 colonne →
 * `cw`): una sola sorgente di glifi per il profilo, nessun font duplicato. */
static void wasm_blit_glyph(uint32_t cp, int x, int y, int cw, int ch, uint32_t color)
{
    if (cp < 32 || cp > 126 || cw <= 0 || ch <= 0) return;
    const unsigned char* rows = gmb_cellfont_ascii[cp - 32];
    uint32_t px = 0xFF000000u | (color & 0xFFFFFFu);
    for (int gy = 0; gy < ch; gy++) {
        unsigned char bits = rows[gy * 16 / ch];
        if (!bits) continue;
        for (int gx = 0; gx < cw; gx++)
            if (bits & (0x80u >> (gx * 8 / cw))) gmb_gfx_cell_bg(x + gx, y + gy, 1, 1, px);
    }
}

/* Glifi "naturali" del font (nativo: SDL_ttf) e font di default: qui il font è a celle. */
void gmb_gfx_draw_glyph(uint32_t cp, int x, int y, uint32_t color)
{ wasm_blit_glyph(cp, x, y, WASM_TEXT_CW, WASM_TEXT_CH, color); }
void gmb_gfx_draw_glyph_cell(uint32_t cp, int x, int y, int cw, int ch, uint32_t color)
{ wasm_blit_glyph(cp, x, y, cw, ch, color); }
void gmb_gfx_draw_glyph_vfill(int cp, int x, int y, int cw, int ch, uint32_t color)
{ wasm_blit_glyph((uint32_t)cp, x, y, cw, ch, color); }
int  gmb_gfx_font_default(int size) { (void)size; return 1; }

/* Nessun File TrueType caricato in questo profilo: la vista è vuota (vero stato). */
const char* gmb_gfx_font_path(void) { return ""; }
int   gmb_gfx_font_size(void) { return 0; }
void  gmb_gfx_font(const char* path, int size) { (void)path; (void)size; }

#else
/* Fuori da wasm: nessun simbolo (definizioni vere in gmb_graphics_textscreen.c +
 * gmb_graphics_text.c). Il typedef evita la TU vuota. */
typedef int gmb_gfx_textscreen_unused_t;
#endif