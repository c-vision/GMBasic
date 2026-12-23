/* ============================================================================
 * gmb_primitives_abi.c — geometria rettangolo e mapping tasti per CommonLib.Tui
 * (ScreenRect e TuiKeyMapper). Riusa i primitivi gmb_rect_* di gmb_tui.h.
 * ============================================================================ */
#include "gmb_primitives_abi.h"
#include "gmb_tui.h"
#include "gmb_tui_mouse.h"
#include "gmb_tui_widgets.h"

int gmb_tui_rect_contains(int x, int y, int w, int h, int px, int py)
{
    gmb_rect_t r = gmb_rect_new(x, y, w, h);
    return gmb_rect_contains(r, px, py) ? 1 : 0;
}

int gmb_tui_rect_intersect(int ax, int ay, int aw, int ah,
                           int bx, int by, int bw, int bh,
                           int* ox, int* oy, int* ow, int* oh)
{
    gmb_rect_t a = gmb_rect_new(ax, ay, aw, ah);
    gmb_rect_t b = gmb_rect_new(bx, by, bw, bh);
    gmb_rect_t out;
    if (!gmb_rect_intersect(a, b, &out)) return 0;
    if (ox) *ox = out.x;
    if (oy) *oy = out.y;
    if (ow) *ow = out.w;
    if (oh) *oh = out.h;
    return 1;
}

/* Mapping ConsoleKey .NET (valori VK) → codici interni GMB_K_* (gmb_tui.h). */
int gmb_tui_key_from_console(int console_key)
{
    switch (console_key)
    {
        case 38: return GMB_K_UP;
        case 40: return GMB_K_DOWN;
        case 37: return GMB_K_LEFT;
        case 39: return GMB_K_RIGHT;
        case 9:  return GMB_K_TAB;
        case 13: return GMB_K_ENTER;
        case 27: return GMB_K_ESC;
        case 8:  return GMB_K_BS;
        case 46: return GMB_K_DEL;
        case 45: return GMB_K_INS;
        case 36: return GMB_K_HOME;
        case 35: return GMB_K_END;
        case 33: return GMB_K_PGUP;
        case 34: return GMB_K_PGDN;
        default: return console_key;
    }
}

/* Decodifica MouseAction da codice INKEY + stato mouse del chiamante (modificatori). */
int gmb_tui_mouse_from_inkey_state(int inkey, int mouse_x, int mouse_y, int shift, int ctrl,
                                   int* out_kind, int* out_x, int* out_y, int* out_mods)
{
    int raw = GMB_MOUSE_BASE - inkey;
    if (raw < 0 || raw >= GMB_MA_COUNT) return 0;
    unsigned int mods = 0;
    if (shift) mods |= GMB_MODKEY_SHIFT;
    if (ctrl) mods |= GMB_MODKEY_CONTROL;
    if (out_kind) *out_kind = raw;
    if (out_x) *out_x = mouse_x;
    if (out_y) *out_y = mouse_y;
    if (out_mods) *out_mods = (int)mods;
    return 1;
}

int gmb_tui_mouse_from_inkey_flags(int inkey, int mouse_x, int mouse_y,
                                   int sh0, int sh1, int sh2,
                                   int ct0, int ct1, int ct2,
                                   int* out_kind, int* out_x, int* out_y, int* out_mods)
{
    int shift = (sh0 || sh1 || sh2) ? 1 : 0;
    int ctrl = (ct0 || ct1 || ct2) ? 1 : 0;
    return gmb_tui_mouse_from_inkey_state(inkey, mouse_x, mouse_y, shift, ctrl,
                                          out_kind, out_x, out_y, out_mods);
}

int gmb_tui_mouse_inkey_from_kind(int kind)
{
    gmb_mouse_action_t a = {0};
    a.kind = kind;
    return gmb_mouse_action_inkey(&a);
}

void gmb_tui_tilegrid_init(int rows, int cols, int* out_rows, int* out_cols)
{
    gmb_tile_grid_t g;
    gmb_tile_grid_init(&g, rows, cols);
    if (out_rows) *out_rows = g.rows;
    if (out_cols) *out_cols = g.cols;
}

int gmb_tui_tilegrid_cells(int rows, int cols)
{
    gmb_tile_grid_t g;
    gmb_tile_grid_init(&g, rows, cols);
    return gmb_tile_grid_cells(&g);
}

void gmb_tui_tilegrid_rowcol(int rows, int cols, int index, int* out_row, int* out_col)
{
    gmb_tile_grid_t g;
    gmb_tile_grid_init(&g, rows, cols);
    gmb_tile_grid_rowcol(&g, index, out_row, out_col);
}
