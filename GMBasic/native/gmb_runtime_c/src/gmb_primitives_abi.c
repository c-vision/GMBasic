/* ============================================================================
 * gmb_primitives_abi.c — geometria rettangolo e mapping tasti per CommonLib.Tui
 * (ScreenRect e TuiKeyMapper). Riusa i primitivi gmb_rect_* di gmb_tui.h.
 * ============================================================================ */
#include "gmb_primitives_abi.h"
#include "gmb_tui.h"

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
