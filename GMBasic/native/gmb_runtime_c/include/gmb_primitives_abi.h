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

#ifdef __cplusplus
}
#endif

#endif /* GMB_PRIMITIVES_ABI_H */
