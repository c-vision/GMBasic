/* ============================================================================
 * gmb_primitives_abi.h — geometria rettangolo e mapping tasti per CommonLib.Tui
 * (ScreenRect.Contains/Intersect, TuiKeyMapper.ToInternalKey) sul runtime C.
 * ============================================================================ */
#ifndef GMB_PRIMITIVES_ABI_H
#define GMB_PRIMITIVES_ABI_H

#ifdef __cplusplus
extern "C" {
#endif

int gmb_tui_rect_contains(int x, int y, int w, int h, int px, int py);
int gmb_tui_rect_intersect(int ax, int ay, int aw, int ah,
                           int bx, int by, int bw, int bh,
                           int* ox, int* oy, int* ow, int* oh);
int gmb_tui_key_from_console(int console_key);
int gmb_tui_mouse_from_inkey_state(int inkey, int mouse_x, int mouse_y, int shift, int ctrl,
                                   int* out_kind, int* out_x, int* out_y, int* out_mods);
/* Aggrega i flag shift/ctrl dei tre tasti (ball/left/middle/right) e decodifica l'azione. */
int gmb_tui_mouse_from_inkey_flags(int inkey, int mouse_x, int mouse_y,
                                   int sh0, int sh1, int sh2,
                                   int ct0, int ct1, int ct2,
                                   int* out_kind, int* out_x, int* out_y, int* out_mods);
/* MouseActionKind (GMB_MA_*) → codice INKEY (GMB_MOUSE_BASE - kind). */
int  gmb_tui_mouse_inkey_from_kind(int kind);
void gmb_tui_tilegrid_init(int rows, int cols, int* out_rows, int* out_cols);
int  gmb_tui_tilegrid_cells(int rows, int cols);
void gmb_tui_tilegrid_rowcol(int rows, int cols, int index, int* out_row, int* out_col);

#ifdef __cplusplus
}
#endif

#endif /* GMB_PRIMITIVES_ABI_H */
