/* ============================================================================
 * gmb_tui_windowmanager.c — WindowManager.cs (specchio ClipperLib/Controls).
 * ============================================================================ */
#include "gmb_tui_widgets.h"
#include "gmb_tui_windowstmt.h"
#include "gmb_graphics.h"
#include "gmb_runtime.h"   /* gmb_window_fire: eventi MOVE/RESIZE per-handle */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

void gmb_tile_grid_init(gmb_tile_grid_t* g, int rows, int cols)
{
    memset(g, 0, sizeof(*g));
    g->rows = rows < 1 ? 1 : rows;
    g->cols = cols < 1 ? 1 : cols;
}
int gmb_tile_grid_cells(const gmb_tile_grid_t* g) { return g->rows * g->cols; }
void gmb_tile_grid_rowcol(const gmb_tile_grid_t* g, int index, int* row, int* col)
{
    *row = index / g->cols;
    *col = index % g->cols;
}

gmb_rect_t gmb_managed_window_content_rect(const gmb_managed_window_t* w)
{
    gmb_rect_t r = { w->rect.x + 1, w->rect.y + 1, w->rect.w - 2, w->rect.h - 2 };
    if (r.w < 0) r.w = 0;
    if (r.h < 0) r.h = 0;
    return r;
}

void gmb_window_manager_init(gmb_window_manager_t* m, gmb_rect_t work)
{
    memset(m, 0, sizeof(*m));
    memset(m, 0, sizeof(*m));
    m->work_area = work;
    m->focus = -1;
    m->drag_id = -1;
    m->resize_id = -1;
    m->next_id = 1;
    m->next_z = 1;
    m->current_desktop = 1; /* WindowManager.cs: default Desktop=1 */
}

int gmb_window_manager_add(gmb_window_manager_t* m, const char* title, gmb_rect_t rect)
{
    if (m->count >= GMB_WM_MAX_WINDOWS) return -1;
    int id = m->next_id++;
    int z = m->next_z++;
    gmb_managed_window_t* w = &m->windows[m->count++];
    memset(w, 0, sizeof(*w));
    w->id = id;
    snprintf(w->title, sizeof(w->title), "%s", title);
    w->rect = rect;
    w->z = z;
    w->state = GMB_WSTATE_FLOATING;
    w->restore_rect = rect;
    w->border = GMB_WM_BORDER_SINGLE;
    w->closable = true;
    w->draggable = true;
    w->desktop = 1; /* WindowManager.cs:67 ManagedWindow.Desktop default 1 */
    m->focus = id;
    return id;
}

gmb_managed_window_t* gmb_window_manager_get(gmb_window_manager_t* m, int id)
{
    for (int i = 0; i < m->count; i++)
        if (m->windows[i].id == id) return &m->windows[i];
    return NULL;
}
int gmb_window_manager_focused(gmb_window_manager_t* m) { return m->focus; }

int gmb_window_manager_topmost_at(gmb_window_manager_t* m, int x, int y)
{
    int best = -1, best_z = -1;
    for (int i = 0; i < m->count; i++)
    {
        gmb_managed_window_t* w = &m->windows[i];
        if (w->minimized) continue;
        if (x >= w->rect.x && x < w->rect.x + w->rect.w &&
            y >= w->rect.y && y < w->rect.y + w->rect.h &&
            w->z >= best_z)
        {
            best = w->id;
            best_z = w->z;
        }
    }
    return best;
}

void gmb_window_manager_raise(gmb_window_manager_t* m, int id)
{
    gmb_managed_window_t* w = gmb_window_manager_get(m, id);
    if (!w) return;
    w->z = m->next_z++;
    w->focused = true;
    m->focus = id;
}

void gmb_window_manager_deactivate(gmb_window_manager_t* m, int id)
{
    if (m->focus == id)
    {
        gmb_managed_window_t* w = gmb_window_manager_get(m, id);
        if (w) w->focused = false;
        m->focus = -1;
    }
}

static bool wm_title_iequals(const char* a, const char* b)
{
    while (*a && *b)
    {
        char ca = *a, cb = *b;
        if (ca >= 'A' && ca <= 'Z') ca = (char)(ca + 32);
        if (cb >= 'A' && cb <= 'Z') cb = (char)(cb + 32);
        if (ca != cb) return false;
        a++; b++;
    }
    return *a == *b;
}

int gmb_window_manager_find_by_title(gmb_window_manager_t* m, const char* title)
{
    if (!title || title[0] == 0) return -1;
    for (int i = 0; i < m->count; i++)
        if (wm_title_iequals(m->windows[i].title, title)) return m->windows[i].id;
    return -1;
}

/* Ricerca per titolo LIMITATA alle finestre PIXEL (parità GfxWindowManager.Find). */
int gmb_window_manager_find_pixel_by_title(gmb_window_manager_t* m, const char* title)
{
    if (!m || !title || title[0] == 0) return -1;
    for (int i = 0; i < m->count; i++)
        if (m->windows[i].pixel && wm_title_iequals(m->windows[i].title, title))
            return m->windows[i].id;
    return -1;
}

int gmb_window_manager_find_pixel_tui(gmb_window_manager_t* m, const char* name)
{
    if (!m || !name || name[0] == 0) return -1;
    int id = gmb_winstmt_id(name);
    gmb_managed_window_t* w = id >= 0 ? gmb_window_manager_get(m, id) : NULL;
    if (w && w->pixel) return id;
    return gmb_window_manager_find_pixel_by_title(m, name);
}

int gmb_window_manager_char_width(void)
{
    int w = gmb_gfx_text_width_logical("M");
    return w > 0 ? w : 8;
}

int gmb_window_manager_char_height(void)
{
    int h = gmb_gfx_text_height_logical();
    return h > 0 ? h : 16;
}

/* Nome BASIC della finestra (`WINDOW DEFINE nome ...`): distinto dal titolo. Serve a
 * riconoscere un re-DEFINE dello stesso nome → si aggiorna la finestra, non se ne crea
 * una seconda (parità con gmb_winstmt_define). */
int gmb_window_manager_find_by_name(gmb_window_manager_t* m, const char* name)
{
    if (!name || name[0] == 0) return -1;
    for (int i = 0; i < m->count; i++)
        if (m->windows[i].name[0] && wm_title_iequals(m->windows[i].name, name))
            return m->windows[i].id;
    return -1;
}

void gmb_window_manager_move_by(gmb_window_manager_t* m, int id, int dx, int dy)
{
    gmb_managed_window_t* w = gmb_window_manager_get(m, id);
    if (w) { w->rect.x += dx; w->rect.y += dy; gmb_window_fire(id, "MOVE"); }
}
void gmb_window_manager_move_to(gmb_window_manager_t* m, int id, int x, int y)
{
    gmb_managed_window_t* w = gmb_window_manager_get(m, id);
    if (w) { w->rect.x = x; w->rect.y = y; gmb_window_fire(id, "MOVE"); }
}
void gmb_window_manager_resize_by(gmb_window_manager_t* m, int id, int dw, int dh)
{
    gmb_managed_window_t* w = gmb_window_manager_get(m, id);
    if (w)
    {
        w->rect.w += dw;
        w->rect.h += dh;
        if (w->rect.w < 1) w->rect.w = 1;
        if (w->rect.h < 1) w->rect.h = 1;
        gmb_window_fire(id, "RESIZE");
    }
}

int gmb_window_manager_move_by_floating(gmb_window_manager_t* m, int id, int dx, int dy)
{
    gmb_managed_window_t* w = gmb_window_manager_get(m, id);
    if (!w) return 0;
    int ox = w->rect.x, oy = w->rect.y;
    gmb_window_manager_move_by(m, id, dx, dy);
    w = gmb_window_manager_get(m, id);
    if (!w) return 0;
    w->state = GMB_WSTATE_FLOATING;
    return (w->rect.x != ox || w->rect.y != oy) ? 1 : 0;
}

int gmb_window_manager_move_to_floating(gmb_window_manager_t* m, int id, int x, int y)
{
    gmb_managed_window_t* w = gmb_window_manager_get(m, id);
    if (!w) return 0;
    int ox = w->rect.x, oy = w->rect.y;
    gmb_window_manager_move_to(m, id, x, y);
    w = gmb_window_manager_get(m, id);
    if (!w) return 0;
    w->state = GMB_WSTATE_FLOATING;
    return (w->rect.x != ox || w->rect.y != oy) ? 1 : 0;
}

int gmb_window_manager_resize_to_floating(gmb_window_manager_t* m, int id, int wNew, int hNew)
{
    gmb_managed_window_t* w = gmb_window_manager_get(m, id);
    if (!w) return 0;
    int ow = w->rect.w, oh = w->rect.h;
    gmb_window_manager_resize_by(m, id, wNew - ow, hNew - oh);
    w = gmb_window_manager_get(m, id);
    if (!w) return 0;
    w->state = GMB_WSTATE_FLOATING;
    return (w->rect.w != ow || w->rect.h != oh) ? 1 : 0;
}

void gmb_window_manager_minimize(gmb_window_manager_t* m, int id)
{
    gmb_managed_window_t* w = gmb_window_manager_get(m, id);
    if (!w) return;
    w->restore_rect = w->rect;
    w->state = GMB_WSTATE_MINIMIZED;
    w->minimized = true;
    if (m->focus == id) { w->focused = false; m->focus = -1; }
}
void gmb_window_manager_restore(gmb_window_manager_t* m, int id)
{
    gmb_managed_window_t* w = gmb_window_manager_get(m, id);
    if (!w) return;
    w->state = GMB_WSTATE_FLOATING;
    w->minimized = false;
    w->rect = w->restore_rect;
}
int gmb_window_manager_restore_if_minimized(gmb_window_manager_t* m, int id)
{
    gmb_managed_window_t* w = gmb_window_manager_get(m, id);
    if (!w || !w->minimized) return 0;
    gmb_window_manager_restore(m, id);
    return 1;
}

int gmb_window_manager_restore_raised_if_minimized(gmb_window_manager_t* m, int id)
{
    if (!gmb_window_manager_restore_if_minimized(m, id)) return 0;
    gmb_window_manager_raise(m, id);
    return 1;
}
void gmb_window_manager_maximize(gmb_window_manager_t* m, int id)
{
    gmb_managed_window_t* w = gmb_window_manager_get(m, id);
    if (!w) return;
    w->restore_rect = w->rect;
    w->rect = m->work_area;
    w->state = GMB_WSTATE_MAXIMIZED;
    w->minimized = false;
}

void gmb_window_manager_tile(gmb_window_manager_t* m, int rows, int cols)
{
    gmb_tile_grid_t g;
    gmb_tile_grid_init(&g, rows, cols);
    int cw = m->work_area.w / g.cols;
    int ch = m->work_area.h / g.rows;
    for (int i = 0; i < m->count && i < gmb_tile_grid_cells(&g); i++)
    {
        int r, c;
        gmb_tile_grid_rowcol(&g, i, &r, &c);
        gmb_managed_window_t* w = &m->windows[i];
        w->rect.x = m->work_area.x + c * cw;
        w->rect.y = m->work_area.y + r * ch;
        w->rect.w = cw;
        w->rect.h = ch;
        w->minimized = false;
        if (w->state == GMB_WSTATE_MINIMIZED) w->state = GMB_WSTATE_FLOATING;
    }
}

/* Snap a zona (parità WindowManager.cs Snap(id, zone)): 0=left half, 1=right half. */
void gmb_window_manager_snap_zone(gmb_window_manager_t* m, int id, int zone)
{
    gmb_managed_window_t* w = gmb_window_manager_get(m, id);
    if (!w) return;
    int half = m->work_area.w / 2;
    if (zone == 0) { gmb_rect_t r = { m->work_area.x, m->work_area.y, half, m->work_area.h }; w->rect = r; w->state = GMB_WSTATE_SNAPPED_LEFT; }
    else if (zone == 1) { gmb_rect_t r = { m->work_area.x + half, m->work_area.y, m->work_area.w - half, m->work_area.h }; w->rect = r; w->state = GMB_WSTATE_SNAPPED_RIGHT; }
}

void gmb_window_manager_cascade(gmb_window_manager_t* m, int offset_x, int offset_y)
{
    if (offset_x <= 0) offset_x = 2;
    if (offset_y <= 0) offset_y = 1;
    int x = m->work_area.x, y = m->work_area.y;
    for (int i = 0; i < m->count; i++) {
        gmb_managed_window_t* w = &m->windows[i];
        w->rect.x = x + (i * offset_x) % (m->work_area.w / 2);
        w->rect.y = y + (i * offset_y) % (m->work_area.h / 2);
        w->rect.w = m->work_area.w / 2;
        w->rect.h = m->work_area.h / 2;
        w->minimized = false;
        if (w->state == GMB_WSTATE_MINIMIZED) w->state = GMB_WSTATE_FLOATING;
    }
}

void gmb_window_manager_arrange_tiled(gmb_window_manager_t* m) { gmb_window_manager_tile(m, 2, 2); }
void gmb_window_manager_arrange_cascaded(gmb_window_manager_t* m) { gmb_window_manager_cascade(m, 2, 1); }

void gmb_window_manager_remove(gmb_window_manager_t* m, int id)
{
    int pos = -1;
    for (int i = 0; i < m->count; i++)
        if (m->windows[i].id == id) { pos = i; break; }
    if (pos < 0) return;
    if (m->focus == id) m->focus = -1;
    for (int i = pos; i < m->count - 1; i++) m->windows[i] = m->windows[i + 1];
    m->count--;
}

gmb_window_manager_t* gmb_window_manager_static(void)
{
    static gmb_window_manager_t wm;
    static bool inited = false;
    if (!inited)
    {
        gmb_window_manager_init(&wm, gmb_rect_new(1, 1, 80, 24));
        inited = true;
    }
    return &wm;
}

/* ── WINDOWS.X/Y/THEME/DESKTOP — stato del window manager GLOBALE ─────────────────
 * Parità IlRuntime: X/Y = posizione della finestra attiva (headless: -1), THEME =
 * tema corrente ("Turbo" default), DESKTOP = desktop corrente (1 default). Condivisi
 * da VM/C, C99Native (§0bis). */
double gmb_window_x(void)
{
    gmb_window_manager_t* m = gmb_window_manager_static();
    int id = gmb_window_manager_focused(m);
    gmb_managed_window_t* w = id >= 0 ? gmb_window_manager_get(m, id) : NULL;
    return w ? (double)w->rect.x : -1.0;
}
double gmb_window_y(void)
{
    gmb_window_manager_t* m = gmb_window_manager_static();
    int id = gmb_window_manager_focused(m);
    gmb_managed_window_t* w = id >= 0 ? gmb_window_manager_get(m, id) : NULL;
    return w ? (double)w->rect.y : -1.0;
}
double gmb_window_desktop(void)
{
    gmb_window_manager_t* m = gmb_window_manager_static();
    return (double)(m->current_desktop > 0 ? m->current_desktop : 1);
}
/* Tema corrente: UNICA fonte = registro tema del runtime (gmb_ui_theme_name, default
 * "turbo"). Prima era la costante "Turbo": su VM/C e C99Native il lettore
 * WINDOWS.THEME() ignorava il tema impostato (divergenza da IL). */
const char* gmb_window_theme(void) { return gmb_ui_theme_name(); }

/* Dimensioni della finestra attiva (celle, come X/Y): -1 se non c'e' finestra.
 * Prima erano stub (-1.0) su VM/C e C99Native. */
double gmb_window_width(void)
{
    gmb_window_manager_t* m = gmb_window_manager_static();
    int id = gmb_window_manager_focused(m);
    gmb_managed_window_t* w = id >= 0 ? gmb_window_manager_get(m, id) : NULL;
    return w ? (double)w->rect.w : -1.0;
}
double gmb_window_height(void)
{
    gmb_window_manager_t* m = gmb_window_manager_static();
    int id = gmb_window_manager_focused(m);
    gmb_managed_window_t* w = id >= 0 ? gmb_window_manager_get(m, id) : NULL;
    return w ? (double)w->rect.h : -1.0;
}

/* ============================================================================
 * 100% parity WindowManager.cs:1321 — desktop/status/drag/resize/select/tile/ctrl
 * ============================================================================ */

void gmb_window_manager_set_statusbar(gmb_window_manager_t* m, const char* text)
{
    if (!m) return;
    if (!text) { m->status_text[0] = '\0'; return; }
    snprintf(m->status_text, sizeof(m->status_text), "%s", text);
}
bool gmb_window_manager_has_status(const gmb_window_manager_t* m)
{ return m && m->status_text[0] != '\0'; }

void gmb_window_manager_sync_workarea(gmb_window_manager_t* m, int width, int height)
{
    if (!m) return;
    if (width < 1) width = 1;
    if (height < 1) height = 1;
    m->work_area.w = width;
    m->work_area.h = height;
}

void gmb_window_manager_switch_desktop(gmb_window_manager_t* m, int desktop)
{
    if (!m) return;
    if (desktop < 1) desktop = 1;
    m->current_desktop = desktop;
    m->focus = -1;
    for (int i = 0; i < m->count; i++) m->windows[i].focused = false;
}

void gmb_window_manager_move_to_desktop(gmb_window_manager_t* m, int id, int desktop)
{
    gmb_managed_window_t* w = gmb_window_manager_get(m, id);
    if (!w) return;
    if (desktop < 1) desktop = 1;
    w->desktop = desktop;
    if (desktop != m->current_desktop) {
        w->focused = false;
        if (m->focus == id) m->focus = -1;
    }
}

int gmb_window_manager_select(gmb_window_manager_t* m, int id)
{
    gmb_managed_window_t* w = gmb_window_manager_get(m, id);
    if (!w) return -1;
    if (w->desktop != m->current_desktop) return -1;
    gmb_window_manager_raise(m, id);
    return id;
}

int gmb_window_manager_select_title(gmb_window_manager_t* m, const char* title)
{
    if (!m || !title) return -1;
    int id = gmb_window_manager_find_by_title(m, title);
    if (id < 0) return -1;
    return gmb_window_manager_select(m, id);
}

void gmb_window_manager_send_to_cell(gmb_window_manager_t* m, int id, int rows, int cols, int row, int col, int gap)
{
    gmb_managed_window_t* w = gmb_window_manager_get(m, id);
    if (!w || rows < 1 || cols < 1) return;
    if (row < 0) row = 0; if (col < 0) col = 0;
    if (row >= rows) row = rows - 1; if (col >= cols) col = cols - 1;
    int cw = (m->work_area.w - (cols - 1) * gap) / cols;
    int ch = (m->work_area.h - (rows - 1) * gap) / rows;
    if (cw < 1) cw = 1; if (ch < 1) ch = 1;
    w->rect.x = m->work_area.x + col * (cw + gap);
    w->rect.y = m->work_area.y + row * (ch + gap);
    w->rect.w = cw;
    w->rect.h = ch;
}

void gmb_window_manager_tile_all(gmb_window_manager_t* m, int rows, int cols, int gap)
{
    if (!m || rows < 1 || cols < 1) return;
    int idx = 0;
    for (int i = 0; i < m->count; i++) {
        gmb_managed_window_t* w = &m->windows[i];
        if (w->minimized || w->desktop != m->current_desktop) continue;
        int r = idx / cols, c = idx % cols;
        gmb_window_manager_send_to_cell(m, w->id, rows, cols, r, c, gap);
        idx++;
    }
}

int gmb_window_manager_snap_zone_tui(gmb_window_manager_t* m, int id, int zone)
{
    if (!m) return 0;
    gmb_managed_window_t* w = gmb_window_manager_get(m, id);
    if (!w) return 0;
    if (zone == 0 || zone == 1)
        gmb_window_manager_snap_zone(m, id, zone);
    else
        w->state = GMB_WSTATE_FLOATING;
    return 1;
}

int gmb_window_manager_send_to_cell_tui(gmb_window_manager_t* m, int id, int rows, int cols,
                                        int row, int col, int gap)
{
    if (!m) return 0;
    gmb_managed_window_t* w = gmb_window_manager_get(m, id);
    if (!w) return 0;
    gmb_window_manager_send_to_cell(m, id, rows, cols, row, col, gap);
    w->state = GMB_WSTATE_TILED;
    return 1;
}

int gmb_window_manager_tile_all_tui(gmb_window_manager_t* m, int rows, int cols, int gap,
                                    int* out_ids, int cap)
{
    if (!m) return 0;
    int ids[GMB_WM_MAX_WINDOWS];
    int z = gmb_window_manager_zordered_ids(m, m->current_desktop, 0, ids, GMB_WM_MAX_WINDOWS);
    int vis = 0;
    for (int i = 0; i < z; i++) {
        gmb_managed_window_t* w = gmb_window_manager_get(m, ids[i]);
        if (w && !w->minimized) ids[vis++] = ids[i];
    }
    if (vis == 0) return 0;
    gmb_window_manager_tile_all(m, rows, cols, gap);
    for (int i = 0; i < vis; i++) {
        gmb_managed_window_t* w = gmb_window_manager_get(m, ids[i]);
        if (w) w->state = GMB_WSTATE_TILED;
        if (out_ids && i < cap) out_ids[i] = ids[i];
    }
    return vis;
}

void gmb_window_manager_maximize_toggle(gmb_window_manager_t* m, int id)
{
    gmb_managed_window_t* w = gmb_window_manager_get(m, id);
    if (!w) return;
    if (w->rect.x == m->work_area.x && w->rect.y == m->work_area.y &&
        w->rect.w == m->work_area.w && w->rect.h == m->work_area.h) {
        gmb_window_manager_restore(m, id);
    } else {
        gmb_window_manager_maximize(m, id);
    }
}

void gmb_window_manager_unminimize(gmb_window_manager_t* m, int id)
{
    gmb_managed_window_t* w = gmb_window_manager_get(m, id);
    if (!w || !w->minimized) return;
    w->minimized = false;
    gmb_window_manager_raise(m, id);
}
bool gmb_window_manager_is_minimized(gmb_window_manager_t* m, int id)
{
    gmb_managed_window_t* w = gmb_window_manager_get(m, id);
    return w && w->minimized;
}

void gmb_window_manager_start_drag(gmb_window_manager_t* m, int id, int x, int y)
{
    gmb_managed_window_t* w = gmb_window_manager_get(m, id);
    if (!w) { m->drag_id = -1; return; }
    m->drag_id = id;
    m->drag_ox = x - w->rect.x;
    m->drag_oy = y - w->rect.y;
}
bool gmb_window_manager_update_drag(gmb_window_manager_t* m, int x, int y)
{
    if (m->drag_id < 0) return false;
    gmb_window_manager_move_to(m, m->drag_id, x - m->drag_ox, y - m->drag_oy);
    return true;
}

int gmb_window_manager_update_drag_tui(gmb_window_manager_t* m, int x, int y,
                                       int* out_id, int* out_changed)
{
    if (out_id) *out_id = -1;
    if (out_changed) *out_changed = 0;
    if (!m || m->drag_id < 0) return 0;
    int id = m->drag_id;
    gmb_managed_window_t* w = gmb_window_manager_get(m, id);
    if (!w) return 0;
    int ox = w->rect.x, oy = w->rect.y;
    if (!gmb_window_manager_update_drag(m, x, y)) return 0;
    w = gmb_window_manager_get(m, id);
    if (!w) return 0;
    if (out_id) *out_id = id;
    if (out_changed) *out_changed = (w->rect.x != ox || w->rect.y != oy) ? 1 : 0;
    return 1;
}

int gmb_window_manager_start_drag_checked(gmb_window_manager_t* m, int id, int x, int y)
{
    gmb_managed_window_t* w = gmb_window_manager_get(m, id);
    if (!w || !w->draggable || w->state != GMB_WSTATE_FLOATING) return 0;
    gmb_window_manager_start_drag(m, id, x, y);
    return 1;
}
int gmb_window_manager_end_drag(gmb_window_manager_t* m)
{
    int id = m->drag_id;
    m->drag_id = -1;
    return id;
}

int gmb_window_manager_window_at_titlebar(gmb_window_manager_t* m, int x, int y)
{
    if (!m) return -1;
    int best = -1, best_z = -1;
    for (int i = 0; i < m->count; i++) {
        gmb_managed_window_t* w = &m->windows[i];
        if (w->minimized || w->desktop != m->current_desktop) continue;
        if (x >= w->rect.x && x < w->rect.x + w->rect.w &&
            y >= w->rect.y && y < w->rect.y + 1 && w->z >= best_z) {
            best = w->id; best_z = w->z;
        }
    }
    return best;
}

bool gmb_window_manager_start_resize(gmb_window_manager_t* m, int id, int x, int y, const char* edges)
{
    gmb_managed_window_t* w = gmb_window_manager_get(m, id);
    if (!w) return false;
    int mask = 0;
    if (edges) for (const char* p = edges; *p; p++) {
        switch (*p) { case 'N': case 'n': mask |= 1; break; case 'S': case 's': mask |= 2; break;
                      case 'E': case 'e': mask |= 4; break; case 'W': case 'w': mask |= 8; break; }
    }
    if (mask == 0) return false;
    m->resize_id = id;
    m->resize_edges = mask;
    m->drag_ox = x; m->drag_oy = y;
    m->resize_ow = w->rect.w; m->resize_oh = w->rect.h;
    return true;
}
int gmb_window_manager_start_resize_checked(gmb_window_manager_t* m, int id, int x, int y,
                                            const char* edges, int require_resizable)
{
    gmb_managed_window_t* w = gmb_window_manager_get(m, id);
    if (!w || w->state != GMB_WSTATE_FLOATING) return 0;
    if (require_resizable && !w->resizable) return 0;
    return gmb_window_manager_start_resize(m, id, x, y, edges);
}

bool gmb_window_manager_update_resize(gmb_window_manager_t* m, int x, int y)
{
    gmb_managed_window_t* w = gmb_window_manager_get(m, m->resize_id);
    if (!w || m->resize_edges == 0) return false;
    /* Semantica WindowManager.cs: minW=12 minH=4, corner (2 edge), bound al work-area. */
    const int minW = 12, minH = 4;
    int dx = x - m->drag_ox, dy = y - m->drag_oy;
    int rx = w->rect.x, ry = w->rect.y;
    int rw = m->resize_ow, rh = m->resize_oh;
    if (m->resize_edges & 4) { int n = m->resize_ow + dx; rw = n > minW ? n : minW; }               /* E */
    if (m->resize_edges & 8) { int n = m->resize_ow - dx; if (n < minW) n = minW; rx = w->rect.x + (rw - n); rw = n; } /* W */
    if (m->resize_edges & 2) { int n = m->resize_oh + dy; rh = n > minH ? n : minH; }               /* S */
    if (m->resize_edges & 1) { int n = m->resize_oh - dy; if (n < minH) n = minH; ry = w->rect.y + (rh - n); rh = n; } /* N */
    int wx = m->work_area.x, wy = m->work_area.y, wr = wx + m->work_area.w, wb = wy + m->work_area.h;
    if (rx < wx) rx = wx;
    if (ry < wy) ry = wy;
    if (rx + rw > wr) rw = wr - rx;
    if (ry + rh > wb) rh = wb - ry;
    w->rect.x = rx; w->rect.y = ry; w->rect.w = rw; w->rect.h = rh;
    gmb_window_fire(w->id, "RESIZE");
    return true;
}

int gmb_window_manager_update_resize_tui(gmb_window_manager_t* m, int x, int y,
                                         int* out_id, int* out_changed)
{
    if (out_id) *out_id = -1;
    if (out_changed) *out_changed = 0;
    if (!m || m->resize_id < 0) return 0;
    int id = m->resize_id;
    gmb_managed_window_t* w = gmb_window_manager_get(m, id);
    if (!w) return 0;
    int ox = w->rect.x, oy = w->rect.y, ow = w->rect.w, oh = w->rect.h;
    if (!gmb_window_manager_update_resize(m, x, y)) return 0;
    w = gmb_window_manager_get(m, id);
    if (!w) return 0;
    w->state = GMB_WSTATE_FLOATING;
    if (out_id) *out_id = id;
    if (out_changed) *out_changed = (w->rect.x != ox || w->rect.y != oy || w->rect.w != ow || w->rect.h != oh) ? 1 : 0;
    return 1;
}
void gmb_window_manager_end_resize(gmb_window_manager_t* m)
{
    m->resize_id = -1;
    m->resize_edges = 0;
}

void gmb_window_manager_control_action(gmb_window_manager_t* m, int id, int ctrl)
{
    if (!m) return;
    switch (ctrl) {
        case GMB_WM_CTRL_CLOSE: gmb_window_manager_remove(m, id); break;
        case GMB_WM_CTRL_MIN:   gmb_window_manager_minimize(m, id); break;
        case GMB_WM_CTRL_MAX:   gmb_window_manager_maximize_toggle(m, id); break;
        default: break;
    }
}

int gmb_window_manager_focus_next(gmb_window_manager_t* m, int forward)
{
    if (!m || m->count == 0) return -1;
    /* ordina per z */
    int ids[GMB_WM_MAX_WINDOWS];
    int zs[GMB_WM_MAX_WINDOWS];
    int n = 0;
    for (int i = 0; i < m->count; i++)
        if (m->windows[i].desktop == m->current_desktop && !m->windows[i].minimized)
            { ids[n] = m->windows[i].id; zs[n] = m->windows[i].z; n++; }
    if (n == 0) return -1;
    for (int a = 0; a < n; a++)
        for (int b = a + 1; b < n; b++)
            if (zs[b] < zs[a]) { int t = zs[a]; zs[a] = zs[b]; zs[b] = t; t = ids[a]; ids[a] = ids[b]; ids[b] = t; }
    int cur = -1;
    for (int i = 0; i < n; i++) if (ids[i] == m->focus) { cur = i; break; }
    int nxt = forward ? (cur + 1) % n : (cur - 1 + n) % n;
    return gmb_window_manager_select(m, ids[nxt]);
}

int gmb_window_manager_taskbar_chip_at(gmb_window_manager_t* m, int x, int y)
{
    if (!m) return -1;
    /* Stesso layout del render (gmb_window_manager_render): chip delle finestre MINIMIZZATE
     * del desktop corrente, accodati da DESTRA, larghezza = lunghezza della label. */
    int W = m->work_area.w;
    if (W <= 0) return -1;
    if (y != m->work_area.y + m->work_area.h - 1) return -1;
    int x2 = W;
    for (int pass = 0; pass < m->count; pass++) {
        /* z-order crescente, come il render */
        gmb_managed_window_t* w = NULL;
        for (int i = 0; i < m->count; i++) {
            gmb_managed_window_t* c = &m->windows[i];
            if (c->desktop != m->current_desktop || !c->minimized) continue;
            int already = 0;
            for (int j = 0; j < i; j++) {
                gmb_managed_window_t* d = &m->windows[j];
                if (d->desktop != m->current_desktop || !d->minimized) continue;
                if (d->z <= c->z) already++;   /* conta i precedenti con z minore */
            }
            if (already == pass) { w = c; break; }
        }
        if (!w) break;
        char label[32];
        const char* t = w->title;
        int tl = (int)strlen(t); if (tl > 14) tl = 14;
        snprintf(label, sizeof(label), " %.*s ", tl, t);
        int ll = (int)strlen(label);
        int x0 = x2 - ll;
        if (x0 < 1) break;
        if (x >= x0 && x < x2) return w->id;
        x2 = x0 - 1;
    }
    return -1;
}

/* ---- Query per il client C# (P/Invoke). Lo stato vive SOLO in C. ---- */
int gmb_window_manager_window_count(gmb_window_manager_t* m, int desktop)
{
    if (!m) return 0;
    int n = 0;
    for (int i = 0; i < m->count; i++)
        if (desktop <= 0 || m->windows[i].desktop == desktop) n++;
    return n;
}
int gmb_window_manager_window_id_at(gmb_window_manager_t* m, int index)
{
    if (!m || index < 0 || index >= m->count) return -1;
    return m->windows[index].id;
}

/* Id libero successivo = max id esistente + 1 (parita' WindowManager.AddWindow). */
int gmb_window_manager_next_id(gmb_window_manager_t* m)
{
    if (!m) return 1;
    int max_id = 0;
    for (int i = 0; i < m->count; i++)
        if (m->windows[i].id > max_id) max_id = m->windows[i].id;
    return max_id + 1;
}

/* Id delle finestre di un desktop (desktop<=0 = tutti), filtrate opzionalmente alle
 * sole PIXEL, ordinati per z crescente (parita' WindowManager.ZOrdered/Gfx.ZOrdered). */
int gmb_window_manager_zordered_ids(gmb_window_manager_t* m, int desktop, int pixel_only,
                                    int* ids, int cap)
{
    if (!m || !ids || cap <= 0) return 0;
    int n = 0;
    for (int i = 0; i < m->count; i++)
    {
        gmb_managed_window_t* w = &m->windows[i];
        if (desktop > 0 && w->desktop != desktop) continue;
        if (pixel_only && !w->pixel) continue;
        if (n < cap) ids[n++] = w->id;
    }
    /* insertion sort per z crescente (n <= GMB_WM_MAX_WINDOWS) */
    for (int i = 1; i < n; i++)
    {
        int id = ids[i];
        gmb_managed_window_t* wi = gmb_window_manager_get(m, id);
        int z = wi ? wi->z : 0;
        int j = i - 1;
        while (j >= 0)
        {
            gmb_managed_window_t* wj = gmb_window_manager_get(m, ids[j]);
            int zj = wj ? wj->z : 0;
            if (zj <= z) break;
            ids[j + 1] = ids[j];
            j--;
        }
        ids[j + 1] = id;
    }
    return n;
}

int gmb_window_manager_pixel_count(gmb_window_manager_t* m, int desktop)
{
    if (!m) return 0;
    int n = 0;
    for (int i = 0; i < m->count; i++)
        if (m->windows[i].pixel && (desktop <= 0 || m->windows[i].desktop == desktop)) n++;
    return n;
}

int gmb_window_manager_pixel_ids(gmb_window_manager_t* m, int* ids, int cap)
{
    if (!m || !ids || cap <= 0) return 0;
    int n = 0;
    for (int i = 0; i < m->count && n < cap; i++)
        if (m->windows[i].pixel) ids[n++] = m->windows[i].id;
    return n;
}
void gmb_window_manager_init_pixel(gmb_window_manager_t* m, int id)
{
    gmb_managed_window_t* w = gmb_window_manager_get(m, id);
    if (!w) return;
    w->closable = true;
    w->draggable = true;
    w->resizable = true;
    w->radius = 6;
}
void gmb_window_manager_resize_pixel(gmb_window_manager_t* m, int id, int w, int h)
{
    gmb_managed_window_t* win = gmb_window_manager_get(m, id);
    if (!win) return;
    if (w < 16) w = 16;
    if (h < 24) h = 24;
    gmb_window_manager_resize_by(m, id, w - win->rect.w, h - win->rect.h);
}
int gmb_window_manager_current_desktop(gmb_window_manager_t* m) { return m ? m->current_desktop : 1; }
const char* gmb_window_manager_status_text(gmb_window_manager_t* m) { return m ? m->status_text : ""; }
void gmb_window_manager_set_title(gmb_window_manager_t* m, int id, const char* title)
{
    gmb_managed_window_t* w = gmb_window_manager_get(m, id);
    if (w && title) snprintf(w->title, sizeof(w->title), "%s", title);
}
int gmb_window_manager_is_dragging(gmb_window_manager_t* m) { return m && m->drag_id >= 0; }
int gmb_window_manager_is_resizing(gmb_window_manager_t* m) { return m && m->resize_id >= 0; }
int gmb_window_manager_drag_id(gmb_window_manager_t* m) { return m ? m->drag_id : -1; }
int gmb_window_manager_resize_id(gmb_window_manager_t* m) { return m ? m->resize_id : -1; }
void gmb_window_manager_clear_focus(gmb_window_manager_t* m)
{
    if (!m) return;
    m->focus = -1;
    for (int i = 0; i < m->count; i++) m->windows[i].focused = false;
}
void gmb_window_manager_work_area4(gmb_window_manager_t* m, int* out4)
{
    if (!out4) return;
    if (!m) { out4[0] = 0; out4[1] = 0; out4[2] = 80; out4[3] = 24; return; }
    out4[0] = m->work_area.x; out4[1] = m->work_area.y;
    out4[2] = m->work_area.w; out4[3] = m->work_area.h;
}

/* ============================================================================
 * Helper per il client C# (render): alloca/azzera/carica le finestre dal lato C#.
 * Il C# resta autoritativo sulla logica; questi servono a popolare la struct C
 * per `gmb_window_manager_render`.
 * ============================================================================ */
gmb_window_manager_t* gmb_window_manager_new(int x, int y, int w, int h)
{
    gmb_window_manager_t* m = (gmb_window_manager_t*)calloc(1, sizeof(gmb_window_manager_t));
    if (m) { gmb_rect_t work = { x, y, w, h }; gmb_window_manager_init(m, work); }
    return m;
}
void gmb_window_manager_free(gmb_window_manager_t* m) { free(m); }
void gmb_window_manager_clear_windows(gmb_window_manager_t* m) { if (m) { m->count = 0; m->focus = -1; } }
void gmb_window_manager_set_current_desktop(gmb_window_manager_t* m, int d) { if (m) m->current_desktop = d; }
int gmb_window_manager_push(gmb_window_manager_t* m, const char* title, int id,
                            int x, int y, int w, int h, int z, int state,
                            int minimized, int border, int focused, int desktop, int closable)
{
    if (!m || m->count >= GMB_WM_MAX_WINDOWS) return -1;
    gmb_managed_window_t* win = &m->windows[m->count];
    memset(win, 0, sizeof(*win));
    win->id = id > 0 ? id : m->next_id++;
    if (win->id >= m->next_id) m->next_id = win->id + 1;
    if (title) strncpy(win->title, title, sizeof(win->title) - 1);
    win->rect.x = x; win->rect.y = y; win->rect.w = w; win->rect.h = h;
    win->z = z; win->state = state; win->minimized = minimized != 0; win->border = border;
    win->focused = focused != 0; win->desktop = desktop; win->closable = closable != 0; win->draggable = 1;
    m->count++;
    return win->id;
}

/* Read-back per il client C#: trova la finestra per id e ritorna rect (out4=[x,y,w,h])/state. */
static gmb_managed_window_t* wm_find(gmb_window_manager_t* m, int id)
{
    if (!m) return NULL;
    for (int i = 0; i < m->count; i++) if (m->windows[i].id == id) return &m->windows[i];
    return NULL;
}
void gmb_window_manager_window_rect(gmb_window_manager_t* m, int id, int* out4)
{
    if (!out4) return;
    for (int i = 0; i < 4; i++) out4[i] = 0;
    gmb_managed_window_t* w = wm_find(m, id);
    if (!w) return;
    out4[0] = w->rect.x; out4[1] = w->rect.y; out4[2] = w->rect.w; out4[3] = w->rect.h;
}
int gmb_window_manager_window_state(gmb_window_manager_t* m, int id)
{
    gmb_managed_window_t* w = wm_find(m, id);
    return w ? w->state : 0;
}
int gmb_window_manager_window_focused(gmb_window_manager_t* m, int id)
{
    gmb_managed_window_t* w = wm_find(m, id);
    return (w && w->focused) ? 1 : 0;
}
int gmb_window_manager_window_desktop(gmb_window_manager_t* m, int id)
{
    gmb_managed_window_t* w = wm_find(m, id);
    return w ? w->desktop : 1;
}
int gmb_window_manager_window_z(gmb_window_manager_t* m, int id)
{
    gmb_managed_window_t* w = wm_find(m, id);
    return w ? w->z : 0;
}

/* ============================================================================
 * Render (port di WindowManager.cs: RenderDesktop/RenderWindow/RenderStatusBar).
 * Disegna sfondo + cornici + titlebar + statusbar. Il CONTENUTO delle finestre
 * è disegnato dal chiamante (split). Charset: codepoint (utf-32) come il buffer C.
 * ============================================================================ */
static void wmsc(gmb_screen_buffer_t* b, int x, int y, uint32_t ch, gmb_cell_color_t fg, gmb_cell_color_t bg)
{
    gmb_screen_setchar(b, x, y, ch, fg, bg);
}
static void wm_fill(gmb_screen_buffer_t* b, int x, int y, int w, int h, uint32_t ch, gmb_cell_color_t fg, gmb_cell_color_t bg)
{
    for (int yy = 0; yy < h; yy++)
        for (int xx = 0; xx < w; xx++) wmsc(b, x + xx, y + yy, ch, fg, bg);
}
/* primo codepoint di una stringa UTF-8 (per DesktopPattern). */
static uint32_t wm_first_cp(const char* s)
{
    if (!s || !*s) return ' ';
    const unsigned char* p = (const unsigned char*)s;
    if (p[0] < 0x80) return p[0];
    if ((p[0] & 0xE0) == 0xC0) return ((uint32_t)(p[0] & 0x1F) << 6) | (p[1] & 0x3F);
    if ((p[0] & 0xF0) == 0xE0) return ((uint32_t)(p[0] & 0x0F) << 12) | ((uint32_t)(p[1] & 0x3F) << 6) | (p[2] & 0x3F);
    return ' ';
}

static void wm_frame(gmb_screen_buffer_t* b, gmb_rect_t r, int style, gmb_cell_color_t frame, gmb_cell_color_t tbg)
{
    uint32_t tl, tr, bl, br, hz, vt;
    if (style == GMB_WM_BORDER_SINGLE)     { tl = 0x250C; tr = 0x2510; bl = 0x2514; br = 0x2518; hz = 0x2500; vt = 0x2502; }
    else if (style == GMB_WM_BORDER_ROUNDED) { tl = 0x256D; tr = 0x256E; bl = 0x2570; br = 0x256F; hz = 0x2500; vt = 0x2502; }
    else                                    { tl = 0x2554; tr = 0x2557; bl = 0x255A; br = 0x255D; hz = 0x2550; vt = 0x2551; }
    if (r.w < 2 || r.h < 2) { wm_fill(b, r.x, r.y, r.w, r.h, ' ', frame, tbg); return; }
    for (int x = r.x + 1; x < r.x + r.w - 1; x++) { wmsc(b, x, r.y, hz, frame, tbg); wmsc(b, x, r.y + r.h - 1, hz, frame, tbg); }
    for (int y = r.y + 1; y < r.y + r.h - 1; y++) { wmsc(b, r.x, y, vt, frame, tbg); wmsc(b, r.x + r.w - 1, y, vt, frame, tbg); }
    wmsc(b, r.x, r.y, tl, frame, tbg);
    wmsc(b, r.x + r.w - 1, r.y, tr, frame, tbg);
    wmsc(b, r.x, r.y + r.h - 1, bl, frame, tbg);
    wmsc(b, r.x + r.w - 1, r.y + r.h - 1, br, frame, tbg);
}

static void wm_titlebar(gmb_screen_buffer_t* b, gmb_rect_t r, gmb_cell_color_t frame, gmb_cell_color_t closeFg,
                        gmb_cell_color_t tbg, gmb_cell_color_t dim, const char* title, int focused, const gmb_theme_t* th)
{
    if (r.w < 6) return;
    /* [■] chiudi */
    wmsc(b, r.x + 2, r.y, '[', frame, tbg);
    wmsc(b, r.x + 3, r.y, 0x25A0, focused ? closeFg : dim, tbg);
    wmsc(b, r.x + 4, r.y, ']', frame, tbg);
    /* [▼][▲] riduci/ingrandisci */
    if (r.w >= 12) {
        int mnx = r.x + r.w - 8;
        wmsc(b, mnx, r.y, '[', frame, tbg); wmsc(b, mnx + 1, r.y, 0x25BC, focused ? th->title_fg : dim, tbg); wmsc(b, mnx + 2, r.y, ']', frame, tbg);
        int mxx = r.x + r.w - 5;
        wmsc(b, mxx, r.y, '[', frame, tbg); wmsc(b, mxx + 1, r.y, 0x25B2, focused ? th->title_fg : dim, tbg); wmsc(b, mxx + 2, r.y, ']', frame, tbg);
    }
    int left = r.x + 6, right = (r.w >= 12) ? r.x + r.w - 9 : r.x + r.w - 2;
    int avail = right - left; if (avail < 0) avail = 0;
    if (title && *title && avail >= 4) {
        int tl = (int)strlen(title);
        int maxlen = avail - 4; if (maxlen < 0) maxlen = 0;
        if (tl > maxlen) tl = maxlen;
        /* "╡ Titolo ╞" (focused) / "[ Titolo ]" : larghezza = tl + 4 */
        int fullw = tl + 4;
        int start = left + (avail - fullw) / 2; if (start < left) start = left;
        uint32_t open = focused ? 0x2561 : '[';   /* ╡ */
        uint32_t close = focused ? 0x255E : ']';  /* ╞ */
        gmb_cell_color_t decorFg = frame;
        gmb_cell_color_t titleFg = focused ? th->accent : dim;
        gmb_cell_color_t titleBg = focused ? th->title_focus : tbg;
        wmsc(b, start, r.y, open, decorFg, titleBg);
        wmsc(b, start + 1, r.y, ' ', decorFg, titleBg);
        for (int i = 0; i < tl && start + 2 + i < r.x + r.w - 1; i++)
            wmsc(b, start + 2 + i, r.y, (uint32_t)(unsigned char)title[i], titleFg, titleBg);
        wmsc(b, start + 2 + tl, r.y, ' ', decorFg, titleBg);
        wmsc(b, start + 3 + tl, r.y, close, decorFg, titleBg);
    }
}

static void wm_render_content(gmb_screen_buffer_t* b, gmb_managed_window_t* w, const gmb_theme_t* th)
{
    if (w->lines_count <= 0) return;
    gmb_rect_t cr = gmb_managed_window_content_rect(w);
    if (cr.w <= 0 || cr.h <= 0) return;

    int show_scroll = w->lines_count > cr.h;
    int cw = show_scroll ? cr.w - 1 : cr.w;
    if (cw < 1) cw = 1;

    for (int row = 0; row < cr.h; row++)
    {
        int idx = w->scroll_offset + row;
        if (idx < 0) continue;
        if (idx >= w->lines_count) break;
        const char* line = w->lines[idx];
        int col = 0;
        while (line[col] && col < cw)
        {
            unsigned cp;
            int adv;
            const unsigned char* p = (const unsigned char*)(line + col);
            if (p[0] < 0x80) { cp = p[0]; adv = 1; }
            else if ((p[0] & 0xE0) == 0xC0 && (p[1] & 0xC0) == 0x80)
            { cp = ((unsigned)(p[0] & 0x1F) << 6) | (unsigned)(p[1] & 0x3F); adv = 2; }
            else if ((p[0] & 0xF0) == 0xE0 && (p[1] & 0xC0) == 0x80 && (p[2] & 0xC0) == 0x80)
            { cp = ((unsigned)(p[0] & 0x0F) << 12) | ((unsigned)(p[1] & 0x3F) << 6) | (unsigned)(p[2] & 0x3F); adv = 3; }
            else { cp = p[0]; adv = 1; }
            wmsc(b, cr.x + col, cr.y + row, cp, th->text, th->window_bg);
            col += adv;
        }
    }

    if (show_scroll)
    {
        int barX = cr.x + cr.w - 1;
        int page = cr.h > 0 ? cr.h : 1;
        int total = w->lines_count;
        int max = total - page; if (max < 0) max = 0;
        int thumb = (int)((double)cr.h * (double)page / (double)(total > 0 ? total : 1) + 0.5);
        if (thumb < 1) thumb = 1;
        if (thumb > cr.h) thumb = cr.h;
        int maxpos = cr.h - thumb; if (maxpos < 0) maxpos = 0;
        int startThumb = max > 0 ? (int)((double)w->scroll_offset * (double)maxpos / (double)max + 0.5) : 0;

        wmsc(b, barX, cr.y, 0x25B2, th->accent, th->window_bg);                 /* ▲ */
        wmsc(b, barX, cr.y + cr.h - 1, 0x25BC, th->accent, th->window_bg);     /* ▼ */
        for (int row = 1; row < cr.h - 1; row++)
        {
            int is_thumb = (row > startThumb && row <= startThumb + thumb - 1);
            wmsc(b, barX, cr.y + row, is_thumb ? 0x2588 : 0x2591,               /* █ / ░ */
                 is_thumb ? th->accent : th->dim, th->window_bg);
        }
    }

    if (w->editable && w->focused)
    {
        int visY = w->cursor_line - w->scroll_offset;
        if (visY >= 0 && visY < cr.h)
        {
            int line_len = (w->cursor_line >= 0 && w->cursor_line < w->lines_count)
                         ? (int)strlen(w->lines[w->cursor_line]) : 0;
            unsigned ch = ' ';
            int col = w->cursor_col;
            if (col < line_len)
            {
                const unsigned char* p = (const unsigned char*)(w->lines[w->cursor_line] + col);
                if (p[0] < 0x80) ch = p[0];
                else ch = ' ';
            }
            int maxcol = (show_scroll ? cr.w - 1 : cr.w) - 1;
            if (maxcol < 0) maxcol = 0;
            if (col > maxcol) col = maxcol;
            wmsc(b, cr.x + col, cr.y + visY, ch, th->accent, th->text);   /* caret inverso */
        }
    }
}

static void wm_render_window(gmb_screen_buffer_t* b, gmb_managed_window_t* w, const gmb_theme_t* th, int desktop)
{
    if (w->minimized || w->desktop != desktop) return;
    if (w->pixel) return;   /* finestra PIXEL: la disegna il compositor gfx, non il renderer a celle */
    gmb_rect_t r = w->rect;
    int focused = w->focused;
    gmb_cell_color_t frame = focused ? th->border : th->dim;
    gmb_cell_color_t tbg = th->window_bg;

    /* ombra 3D */
    if (r.w >= 6 && r.h >= 3) {
        for (int y = r.y + 1; y <= r.y + r.h; y++)
            for (int sx = r.x + r.w; sx < r.x + r.w + 2; sx++) wmsc(b, sx, y, ' ', th->shadow, th->shadow);
        int by = r.y + r.h;
        for (int sx = r.x + 2; sx < r.x + r.w + 2; sx++) wmsc(b, sx, by, ' ', th->shadow, th->shadow);
    }
    /* corpo */
    wm_fill(b, r.x, r.y, r.w, r.h, ' ', th->text, th->window_bg);
    /* cornice */
    int style = w->border;
    if (style == GMB_WM_BORDER_ROUNDED) wm_frame(b, r, GMB_WM_BORDER_ROUNDED, frame, tbg);
    else if (style == GMB_WM_BORDER_SINGLE || (!focused && style != GMB_WM_BORDER_DOUBLE)) wm_frame(b, r, GMB_WM_BORDER_SINGLE, frame, tbg);
    else wm_frame(b, r, GMB_WM_BORDER_DOUBLE, frame, tbg);
    /* titlebar */
    wm_titlebar(b, r, frame, th->close_fg, tbg, th->dim, w->title, focused, th);
    /* contenuto (Lines + scrollbar + caret): parte della finestra, non del client */
    wm_render_content(b, w, th);
}

void gmb_window_manager_render(gmb_window_manager_t* m, gmb_screen_buffer_t* buf, const gmb_theme_t* th, const char* header)
{
    if (!m || !buf || !th) return;
    int W = gmb_screen_width(buf), H = gmb_screen_height(buf);
    /* desktop */
    uint32_t pat = wm_first_cp(th->desktop_pattern);
    for (int y = 0; y < H - 1; y++)
        for (int x = 0; x < W; x++) wmsc(buf, x, y, pat, th->dim, th->desktop_bg);
    if (header && *header) gmb_screen_setstring(buf, 2, 0, header, th->accent, th->desktop_bg);
    /* finestre in ordine z (dietro→davanti) */
    int order[GMB_WM_MAX_WINDOWS];
    for (int i = 0; i < m->count; i++) order[i] = i;
    for (int i = 0; i < m->count; i++)
        for (int j = i + 1; j < m->count; j++)
            if (m->windows[order[j]].z < m->windows[order[i]].z) { int t = order[i]; order[i] = order[j]; order[j] = t; }
    for (int i = 0; i < m->count; i++)
        wm_render_window(buf, &m->windows[order[i]], th, m->current_desktop);
    /* statusbar */
    int y = H - 1;
    for (int x = 0; x < W; x++) wmsc(buf, x, y, ' ', th->text, th->desktop_bg);
    int x2 = W;
    for (int i = 0; i < m->count; i++) {
        gmb_managed_window_t* w = &m->windows[order[i]];
        if (w->desktop != m->current_desktop || !w->minimized) continue;
        char label[32];
        const char* t = w->title;
        int tl = (int)strlen(t); if (tl > 14) tl = 14;
        snprintf(label, sizeof(label), " %.*s ", tl, t);
        int ll = (int)strlen(label);
        int x0 = x2 - ll;
        if (x0 < 1) break;
        gmb_screen_setstring(buf, x0, y, label, th->title_fg, th->border);
        x2 = x0 - 1;
    }
    int maxd = m->current_desktop;
    for (int i = 0; i < m->count; i++) if (m->windows[i].desktop > maxd) maxd = m->windows[i].desktop;
    char status[256]; status[0] = '\0';
    if (maxd > 1) {
        for (int d = 1; d <= maxd; d++) { char p[16]; snprintf(p, sizeof(p), d == m->current_desktop ? "[D%d*]" : "[D%d]", d); strncat(status, p, sizeof(status) - strlen(status) - 1); }
        strncat(status, " ", sizeof(status) - strlen(status) - 1);
    }
    strncat(status, m->status_text, sizeof(status) - strlen(status) - 1);
    if (status[0]) gmb_screen_setstring(buf, 1, y, status, th->text, th->desktop_bg);
}

void gmb_window_manager_render_named(gmb_window_manager_t* m, gmb_screen_buffer_t* buf, const char* theme_name, const char* header)
{
    gmb_theme_t th = gmb_theme_named((theme_name && *theme_name) ? theme_name : "turbovision");
    gmb_window_manager_render(m, buf, &th, header);
}

void gmb_window_manager_render_named_opts(gmb_window_manager_t* m, gmb_screen_buffer_t* buf,
                                          const char* theme_name, const char* header, const char* status)
{
    if (status && *status) gmb_window_manager_set_statusbar(m, status);
    gmb_window_manager_render_named(m, buf, theme_name, header);
}

void gmb_window_manager_render_wm_tui(gmb_window_manager_t* m, gmb_screen_buffer_t* buf,
                                      const char* theme_name, const char* header, const char* status)
{
    gmb_ui_set_theme_name(theme_name);
    gmb_window_manager_render_named_opts(m, buf, theme_name, header, status);
}

/* ============================================================================
 * Modello di CONTENUTO della finestra (parità ManagedWindow.cs): Lines/ScrollOffset/
 * Cursor + SayAt/BoxAt/AppendLine/SetLines/ScrollTo/ScrollBy/Snapshot/RestoreFrom.
 * Geometria gia' presente sopra. Il testo vive NELLA finestra (non su stdout).
 * ============================================================================ */
gmb_rect_t gmb_managed_window_titlebar_rect(const gmb_managed_window_t* w)
{
    gmb_rect_t r; r.x = w ? w->rect.x : 0; r.y = w ? w->rect.y : 0; r.w = w ? w->rect.w : 0; r.h = 1; return r;
}
void gmb_managed_window_append_line(gmb_managed_window_t* w, const char* line)
{
    if (!w) return;
    int ch = gmb_managed_window_content_rect(w).h; if (ch < 1) ch = 1;
    bool at_bottom = (w->scroll_offset + ch >= w->lines_count) || w->lines_count == 0;
    if (w->lines_count < 256) snprintf(w->lines[w->lines_count], 256, "%s", line ? line : "");
    if (w->lines_count < 256) w->lines_count++;
    if (at_bottom && w->lines_count > ch) w->scroll_offset = w->lines_count - ch;
}
void gmb_managed_window_set_lines(gmb_managed_window_t* w, const char* const* lines, int n)
{
    if (!w) return;
    w->lines_count = 0;
    for (int i = 0; i < n && i < 256; i++) { snprintf(w->lines[i], 256, "%s", lines && lines[i] ? lines[i] : ""); w->lines_count++; }
    w->scroll_offset = 0; w->cursor_line = 0; w->cursor_col = 0;
}
void gmb_managed_window_scroll_to(gmb_managed_window_t* w, int offset)
{
    if (!w) return;
    int ch = gmb_managed_window_content_rect(w).h; if (ch < 1) ch = 1;
    int max = w->lines_count - ch; if (max < 0) max = 0;
    if (offset < 0) offset = 0;
    if (offset > max) offset = max;
    w->scroll_offset = offset;
}
void gmb_managed_window_scroll_by(gmb_managed_window_t* w, int delta) { if (w) gmb_managed_window_scroll_to(w, w->scroll_offset + delta); }
void gmb_managed_window_page_scroll(gmb_managed_window_t* w, int direction)
{
    if (!w) return;
    int ch = gmb_managed_window_content_rect(w).h; if (ch < 1) ch = 1;
    int delta = direction < 0 ? -ch : ch;
    gmb_managed_window_scroll_to(w, w->scroll_offset + delta);
}
const char* gmb_managed_window_say_at(gmb_managed_window_t* w, int row, int col, const char* text)
{
    if (!w || row < 0 || col < 0 || col >= 255) return "";
    int abs = w->scroll_offset + row;
    if (abs < 0 || abs >= 256) return "";
    while (w->lines_count <= abs && w->lines_count < 256) { w->lines[w->lines_count][0] = 0; w->lines_count++; }
    char* line = w->lines[abs];
    int ll = (int)strlen(line);
    while (ll < col && ll < 255) line[ll++] = ' ';
    line[ll] = 0;
    const char* t = text ? text : "";
    int tl = (int)strlen(t);
    int remov = tl; if (remov > ll - col) remov = ll - col; if (remov < 0) remov = 0;
    int tail = ll - col - remov; if (tail < 0) tail = 0;
    int newlen = col + tl + tail;
    if (newlen > 255) { tl = 255 - col - tail; if (tl < 0) tl = 0; newlen = col + tl + tail; }
    memmove(line + col + tl, line + col + remov, (size_t)tail + 1);
    memcpy(line + col, t, (size_t)tl);
    return line;
}
void gmb_managed_window_box_at(gmb_managed_window_t* w, int top, int left, int bottom, int right, const char* border)
{
    if (!w) return;
    /* "single"/"double"/"none" (parità ManagedWindow.BoxAt). Multi-byte UTF-8: si usa SayAt
     * (best-effort: le colonne si riferiscono ai byte del carattere singolo). */
    const char* tl = "\xE2\x94\x8C", *th = "\xE2\x94\x80", *tr = "\xE2\x94\x90";
    const char* vl = "\xE2\x94\x82", *vr = "\xE2\x94\x82", *bl = "\xE2\x94\x94", *bh = "\xE2\x94\x80", *br = "\xE2\x94\x98";
    if (border && strcmp(border, "double") == 0)
    { tl = "\xE2\x95\x94"; th = "\xE2\x95\x90"; tr = "\xE2\x95\x97"; vl = "\xE2\x95\x91"; vr = "\xE2\x95\x91"; bl = "\xE2\x95\x9A"; bh = "\xE2\x95\x90"; br = "\xE2\x95\x9D"; }
    else if (border && strcmp(border, "none") == 0) return;
    for (int x = left; x <= right; x++) { gmb_managed_window_say_at(w, top, x, th); gmb_managed_window_say_at(w, bottom, x, bh); }
    for (int y = top; y <= bottom; y++) { gmb_managed_window_say_at(w, y, left, vl); gmb_managed_window_say_at(w, y, right, vr); }
    gmb_managed_window_say_at(w, top, left, tl);
    gmb_managed_window_say_at(w, top, right, tr);
    gmb_managed_window_say_at(w, bottom, left, bl);
    gmb_managed_window_say_at(w, bottom, right, br);
}
void gmb_managed_window_snapshot(const gmb_managed_window_t* w, gmb_managed_window_t* out)
{ if (w && out) memcpy(out, w, sizeof(*out)); }
void gmb_managed_window_restore_from(gmb_managed_window_t* w, const gmb_managed_window_t* snap)
{ if (w && snap) memcpy(w, snap, sizeof(*w)); }
gmb_managed_window_t* gmb_managed_window_snapshot_new(const gmb_managed_window_t* w)
{
    if (!w) return NULL;
    gmb_managed_window_t* out = (gmb_managed_window_t*)malloc(sizeof(*out));
    if (!out) return NULL;
    memcpy(out, w, sizeof(*out));
    return out;
}
void gmb_managed_window_snapshot_free(gmb_managed_window_t* snap) { free(snap); }
/* Restore dello stato di CONTENUTO (parità ManagedWindow.RestoreFrom: lines, scroll,
 * cursore, editable), senza toccare geometria/titolo/stato della finestra. */
void gmb_managed_window_restore_content(gmb_managed_window_t* w, const gmb_managed_window_t* snap)
{
    if (!w || !snap) return;
    memcpy(w->lines, snap->lines, sizeof(w->lines));
    w->lines_count = snap->lines_count;
    w->scroll_offset = snap->scroll_offset;
    w->editable = snap->editable;
    w->cursor_line = snap->cursor_line;
    w->cursor_col = snap->cursor_col;
}

/* ---- Layout testo delle finestre PIXEL (client rect in pixel, metrica font) ---- */
static size_t wm_px_utf8_advance(const char* s, size_t len, size_t pos)
{
    if (pos >= len) return 0;
    unsigned char c = (unsigned char)s[pos];
    if (c < 0x80) return 1;
    size_t n = 0;
    if ((c & 0xE0) == 0xC0) n = 1;
    else if ((c & 0xF0) == 0xE0) n = 2;
    else if ((c & 0xF8) == 0xF0) n = 3;
    if (n == 0 || pos + n >= len) return 1;
    return n + 1;
}

static int wm_px_offsets(const char* s, size_t len, size_t* offs, int max_cps)
{
    size_t pos = 0;
    int n = 0;
    if (max_cps > 0) offs[0] = 0;
    while (pos < len && n < max_cps)
    {
        size_t adv = wm_px_utf8_advance(s, len, pos);
        if (adv == 0) break;
        pos += adv;
        n++;
        offs[n] = pos;
    }
    return n;
}

static void wm_px_append(char* out, size_t* olen, const char* src, size_t n)
{
    if (!out || !olen || *olen >= 255 || !src || n == 0) return;
    if (*olen + n > 255) n = 255 - *olen;
    memcpy(out + *olen, src, n);
    *olen += n;
    out[*olen] = '\0';
}

void gmb_managed_window_pixel_append_line(gmb_managed_window_t* w, const char* line, int char_h)
{
    if (!w) return;
    int r[4];
    gmb_managed_window_client_rect_px(w, r);
    int row_h = char_h < 1 ? 1 : char_h;
    int visible = r[3] / row_h;
    if (visible < 1) visible = 1;
    bool at_bottom = (w->scroll_offset + r[3] >= w->lines_count * row_h) || w->lines_count == 0;
    if (w->lines_count < 256)
    {
        snprintf(w->lines[w->lines_count], 256, "%s", line ? line : "");
        w->lines_count++;
    }
    if (at_bottom && w->lines_count > visible)
        w->scroll_offset = w->lines_count - visible;
}

const char* gmb_managed_window_pixel_say_at(gmb_managed_window_t* w, int row, int col,
                                            const char* text, int char_w)
{
    if (!w) return "";
    int r[4];
    gmb_managed_window_client_rect_px(w, r);
    int cw = char_w < 1 ? 1 : char_w;
    int max_cols = r[2] / cw;
    if (max_cols < 1) max_cols = 1;
    int abs_row = w->scroll_offset + row;
    if (abs_row < 0 || abs_row >= 256) return "";
    while (w->lines_count <= abs_row && w->lines_count < 256)
    {
        w->lines[w->lines_count][0] = '\0';
        w->lines_count++;
    }
    if (abs_row >= w->lines_count) return "";

    char cur[256];
    snprintf(cur, sizeof(cur), "%s", w->lines[abs_row]);
    size_t cur_len = strlen(cur);
    size_t loffs[257];
    int lcps = wm_px_offsets(cur, cur_len, loffs, 256);

    int start = col;
    if (start < 0) start = 0;
    if (start > max_cols - 1) start = max_cols - 1;
    if (start < 0) start = 0;

    const char* t = text ? text : "";
    size_t tlen = strlen(t);
    int max_piece = max_cols - start;
    if (max_piece < 0) max_piece = 0;
    int tcp = 0;
    size_t tpos = 0;
    while (tpos < tlen && tcp < max_piece)
    {
        size_t adv = wm_px_utf8_advance(t, tlen, tpos);
        if (adv == 0) break;
        tpos += adv;
        tcp++;
    }

    char out[256];
    out[0] = '\0';
    size_t olen = 0;
    for (int i = 0; i < start; i++)
    {
        if (i < lcps)
            wm_px_append(out, &olen, cur + loffs[i], loffs[i + 1] - loffs[i]);
        else
            wm_px_append(out, &olen, " ", 1);
    }
    wm_px_append(out, &olen, t, tpos);
    int removed = tcp;
    int avail = start < lcps ? lcps - start : 0;
    if (removed > avail) removed = avail;
    int rem_cp = start + removed;
    if (rem_cp < lcps)
        wm_px_append(out, &olen, cur + loffs[rem_cp], cur_len - loffs[rem_cp]);
    snprintf(w->lines[abs_row], 256, "%s", out);
    return w->lines[abs_row];
}

void gmb_managed_window_pixel_box_at(gmb_managed_window_t* w, int top, int left, int bottom,
                                     int right, const char* border, int char_w)
{
    if (!w) return;
    const char* tl = "\xE2\x94\x8C", *th = "\xE2\x94\x80", *tr = "\xE2\x94\x90";
    const char* vl = "\xE2\x94\x82", *vr = "\xE2\x94\x82", *bl = "\xE2\x94\x94", *bh = "\xE2\x94\x80", *br = "\xE2\x94\x98";
    if (border && strcmp(border, "double") == 0)
    { tl = "\xE2\x95\x94"; th = "\xE2\x95\x90"; tr = "\xE2\x95\x97"; vl = "\xE2\x95\x91"; vr = "\xE2\x95\x91"; bl = "\xE2\x95\x9A"; bh = "\xE2\x95\x90"; br = "\xE2\x95\x9D"; }
    else if (border && strcmp(border, "none") == 0) return;
    for (int x = left; x <= right; x++)
    {
        gmb_managed_window_pixel_say_at(w, top, x, th, char_w);
        gmb_managed_window_pixel_say_at(w, bottom, x, bh, char_w);
    }
    for (int y = top; y <= bottom; y++)
    {
        gmb_managed_window_pixel_say_at(w, y, left, vl, char_w);
        gmb_managed_window_pixel_say_at(w, y, right, vr, char_w);
    }
    gmb_managed_window_pixel_say_at(w, top, left, tl, char_w);
    gmb_managed_window_pixel_say_at(w, top, right, tr, char_w);
    gmb_managed_window_pixel_say_at(w, bottom, left, bl, char_w);
    gmb_managed_window_pixel_say_at(w, bottom, right, br, char_w);
}

/* ---- Hit-test della titlebar (parità ManagedWindow.ControlAt/ResizeEdgeAt) ---- */
int gmb_managed_window_control_at(const gmb_managed_window_t* w, int x, int y)
{
    if (!w || y != w->rect.y) return 0;
    int lx = x - w->rect.x, ww = w->rect.w;
    if (w->closable && ww >= 7 && lx >= 2 && lx <= 4) return 1;         /* Close */
    if (ww >= 12 && lx >= ww - 8 && lx <= ww - 6) return 2;             /* Minimize */
    if (ww >= 10 && lx >= ww - 5 && lx <= ww - 3) return 3;             /* Maximize */
    return 0;
}
void gmb_managed_window_control_columns(const gmb_managed_window_t* w, int* out3)
{
    if (!out3) return;
    int ww = w ? w->rect.w : 0;
    out3[0] = 2;
    out3[1] = ww - 8;
    out3[2] = ww - 5;
}
int gmb_managed_window_resize_edge_at(const gmb_managed_window_t* w, int x, int y)
{
    if (!w) return 0;
    const int edge = 1;
    if (x < w->rect.x - edge || x >= w->rect.x + w->rect.w + edge) return 0;
    if (y < w->rect.y - edge || y >= w->rect.y + w->rect.h + edge) return 0;
    int onN = (y == w->rect.y), onS = (y == w->rect.y + w->rect.h - 1);
    int onE = (x == w->rect.x + w->rect.w - 1), onW = (x == w->rect.x);
    int m = (onN ? 1 : 0) | (onS ? 2 : 0) | (onE ? 4 : 0) | (onW ? 8 : 0);
    if (m == 1) return 0;   /* solo bordo nord (titlebar) → drag, non resize (parità C#) */
    return m;
}

static const char* wm_edge_str(int mask)
{
    switch (mask) {
        case 5: return "ne";
        case 9: return "nw";
        case 6: return "se";
        case 10: return "sw";
        case 2: return "s";
        case 4: return "e";
        case 8: return "w";
        default: return "";
    }
}

int gmb_managed_window_control_public_id(int hit)
{
    switch (hit) {
        case 1: return 3; /* Close */
        case 2: return 1; /* Minimize */
        case 3: return 2; /* Maximize */
        default: return 0;
    }
}

int gmb_managed_window_control_id(const gmb_managed_window_t* w, int x, int y)
{
    return gmb_managed_window_control_public_id(gmb_managed_window_control_at(w, x, y));
}

const char* gmb_managed_window_resize_edge_name(const gmb_managed_window_t* w, int x, int y)
{
    if (!w) return "";
    return wm_edge_str(gmb_managed_window_resize_edge_at(w, x, y));
}

int gmb_window_manager_handle_mouse_tui(gmb_window_manager_t* m, int kind, int x, int y,
                                        int* out_id, int* out_arg)
{
    if (out_id) *out_id = -1;
    if (out_arg) *out_arg = 0;
    if (!m) return GMB_WM_TUI_MOUSE_NONE;

    if (kind == GMB_MA_CLICK || kind == GMB_MA_DOUBLECLICK)
    {
        int chip = gmb_window_manager_taskbar_chip_at(m, x, y);
        if (chip >= 0)
        {
            if (out_id) *out_id = chip;
            return GMB_WM_TUI_MOUSE_RESTORE;
        }
        int top = gmb_window_manager_topmost_at(m, x, y);
        if (top < 0) return GMB_WM_TUI_MOUSE_NONE;
        gmb_managed_window_t* w = gmb_window_manager_get(m, top);
        if (!w) return GMB_WM_TUI_MOUSE_NONE;

        gmb_window_manager_raise(m, top);
        int ctrl = gmb_managed_window_control_at(w, x, y);
        if (ctrl != 0)
        {
            if (out_id) *out_id = top;
            if (out_arg) *out_arg = ctrl;
            return GMB_WM_TUI_MOUSE_RAISE_CONTROL;
        }
        int mask = gmb_managed_window_resize_edge_at(w, x, y);
        const char* edges = wm_edge_str(mask);
        if (y == w->rect.y && w->state == GMB_WSTATE_FLOATING && w->draggable)
        {
            if (mask == 5 || mask == 9)
                gmb_window_manager_start_resize_checked(m, top, x, y, edges, 0);
            else
                gmb_window_manager_start_drag_checked(m, top, x, y);
            if (out_id) *out_id = top;
            return GMB_WM_TUI_MOUSE_RAISE;
        }
        if (mask != 0 && w->state == GMB_WSTATE_FLOATING)
            gmb_window_manager_start_resize_checked(m, top, x, y, edges, 0);
        if (out_id) *out_id = top;
        return GMB_WM_TUI_MOUSE_RAISE;
    }

    if (kind == GMB_MA_DRAG)
    {
        if (m->drag_id >= 0)
        {
            int id = -1, changed = 0;
            if (!gmb_window_manager_update_drag_tui(m, x, y, &id, &changed))
                return GMB_WM_TUI_MOUSE_NONE;
            if (out_id) *out_id = id;
            if (out_arg) *out_arg = changed;
            return GMB_WM_TUI_MOUSE_MOVED;
        }
        if (m->resize_id >= 0)
        {
            int id = -1, changed = 0;
            if (!gmb_window_manager_update_resize_tui(m, x, y, &id, &changed))
                return GMB_WM_TUI_MOUSE_NONE;
            if (out_id) *out_id = id;
            if (out_arg) *out_arg = changed;
            return GMB_WM_TUI_MOUSE_RESIZED;
        }
        return GMB_WM_TUI_MOUSE_NONE;
    }

    if (kind == GMB_MA_RELEASE)
    {
        int ended = 0;
        if (m->drag_id >= 0) { gmb_window_manager_end_drag(m); ended = 1; }
        if (m->resize_id >= 0)
        {
            int rid = m->resize_id;
            gmb_window_manager_end_resize(m);
            if (out_id) *out_id = rid;
            return GMB_WM_TUI_MOUSE_END_RESIZE;
        }
        return ended ? GMB_WM_TUI_MOUSE_HANDLED : GMB_WM_TUI_MOUSE_NONE;
    }

    if (kind == GMB_MA_SCROLLUP || kind == GMB_MA_SCROLLDOWN)
    {
        int top = gmb_window_manager_topmost_at(m, x, y);
        if (top >= 0)
        {
            gmb_managed_window_t* w = gmb_window_manager_get(m, top);
            if (w && w->lines_count > 0)
            {
                gmb_managed_window_scroll_by(w, kind == GMB_MA_SCROLLUP ? -3 : 3);
                return GMB_WM_TUI_MOUSE_HANDLED;
            }
        }
        return GMB_WM_TUI_MOUSE_NONE;
    }

    return GMB_WM_TUI_MOUSE_NONE;
}

int gmb_window_manager_handle_key_tui(gmb_window_manager_t* m, int key, int mods,
                                      int allow_shortcuts, int* out_id, int* out_arg)
{
    if (out_id) *out_id = -1;
    if (out_arg) *out_arg = 0;
    if (!m) return GMB_WM_TUI_KEY_NONE;

    gmb_managed_window_t* fw = m->focus >= 0 ? gmb_window_manager_get(m, m->focus) : NULL;
    if ((mods & 2) != 0 && fw)
    {
        int upper = (key >= 'a' && key <= 'z') ? key - 32 : key;
        int clip = GMB_WM_TUI_CLIP_NONE;
        if (upper == 'C') clip = GMB_WM_TUI_CLIP_COPY;
        else if ((upper == 'V' || upper == 'X') && fw->editable)
            clip = upper == 'V' ? GMB_WM_TUI_CLIP_PASTE : GMB_WM_TUI_CLIP_CUT;
        if (clip != GMB_WM_TUI_CLIP_NONE)
        {
            if (out_id) *out_id = m->focus;
            if (out_arg) *out_arg = clip;
            return GMB_WM_TUI_KEY_CLIPBOARD;
        }
    }
    if (fw && gmb_managed_window_handle_edit_key(fw, key))
        return GMB_WM_TUI_KEY_HANDLED;

    if (!allow_shortcuts) return GMB_WM_TUI_KEY_NONE;

    switch (key)
    {
        case 9:   /* K_TAB */
        case 305: /* K_F6 */
        {
            int id = gmb_window_manager_focus_next(m, 1);
            if (id < 0) return GMB_WM_TUI_KEY_NONE;
            if (out_id) *out_id = id;
            return GMB_WM_TUI_KEY_FOCUS;
        }
        case 15:  /* K_BTAB */
        {
            int id = gmb_window_manager_focus_next(m, 0);
            if (id < 0) return GMB_WM_TUI_KEY_NONE;
            if (out_id) *out_id = id;
            return GMB_WM_TUI_KEY_FOCUS;
        }
        case 18:  /* K_PGUP */
            if (fw) { gmb_managed_window_page_scroll(fw, -1); return GMB_WM_TUI_KEY_HANDLED; }
            return GMB_WM_TUI_KEY_NONE;
        case 3:   /* K_PGDN */
            if (fw) { gmb_managed_window_page_scroll(fw, 1); return GMB_WM_TUI_KEY_HANDLED; }
            return GMB_WM_TUI_KEY_NONE;
        case 'n':
        case 'N':
            return GMB_WM_TUI_KEY_NEW_WINDOW;
        case 7:   /* K_DEL */
            if (m->focus >= 0)
            {
                if (out_id) *out_id = m->focus;
                return GMB_WM_TUI_KEY_CLOSE;
            }
            return GMB_WM_TUI_KEY_NONE;
        case 'm':
        case 'M':
            if (m->focus >= 0)
            {
                if (out_id) *out_id = m->focus;
                return GMB_WM_TUI_KEY_MAXIMIZE;
            }
            return GMB_WM_TUI_KEY_NONE;
        default:
            return GMB_WM_TUI_KEY_NONE;
    }
}

gmb_managed_window_t* gmb_window_manager_get_pixel(gmb_window_manager_t* m, int id)
{
    gmb_managed_window_t* w = gmb_window_manager_get(m, id);
    return (w && w->pixel) ? w : NULL;
}

int gmb_window_manager_focused_pixel(gmb_window_manager_t* m)
{
    if (!m || m->focus < 0) return -1;
    gmb_managed_window_t* w = gmb_window_manager_get(m, m->focus);
    return (w && w->pixel) ? w->id : -1;
}

int gmb_window_manager_set_focused_title_tui(gmb_window_manager_t* m, const char* title)
{
    if (!m || m->focus < 0) return -1;
    if (!gmb_window_manager_get(m, m->focus)) return -1;
    gmb_window_manager_set_title(m, m->focus, title ? title : "");
    return m->focus;
}

int gmb_window_manager_raise_tui(gmb_window_manager_t* m, int id)
{
    if (!m || !gmb_window_manager_get(m, id)) return 0;
    gmb_window_manager_raise(m, id);
    return 1;
}

int gmb_window_manager_deactivate_tui(gmb_window_manager_t* m, int id)
{
    if (!m || m->focus != id) return -1;
    gmb_managed_window_t* w = gmb_window_manager_get(m, id);
    if (!w) return -1;
    gmb_window_manager_deactivate(m, id);
    return id;
}

int gmb_window_manager_select_tui(gmb_window_manager_t* m, int id, int* out_changed)
{
    if (out_changed) *out_changed = 0;
    if (!m) return -1;
    int was = m->focus;
    int sel = gmb_window_manager_select(m, id);
    if (sel < 0) return -1;
    if (out_changed) *out_changed = (was != sel) ? 1 : 0;
    return sel;
}

int gmb_window_manager_select_by_title_tui(gmb_window_manager_t* m, const char* title, int* out_changed)
{
    if (out_changed) *out_changed = 0;
    if (!m) return -1;
    int id = gmb_window_manager_find_by_title(m, title);
    if (id < 0) { gmb_window_manager_clear_focus(m); return -1; }
    return gmb_window_manager_select_tui(m, id, out_changed);
}

int gmb_window_manager_move_to_desktop_by_title_tui(gmb_window_manager_t* m, const char* title, int desktop)
{
    if (!m) return -1;
    int id = gmb_window_manager_find_by_title(m, title);
    if (id < 0) return -1;
    gmb_window_manager_move_to_desktop(m, id, desktop);
    return id;
}

int gmb_window_manager_end_resize_tui(gmb_window_manager_t* m)
{
    if (!m) return -1;
    int id = gmb_window_manager_resize_id(m);
    gmb_window_manager_end_resize(m);
    if (id < 0 || !gmb_window_manager_raise_tui(m, id)) return -1;
    return id;
}

int gmb_window_manager_maximize_toggle_tui(gmb_window_manager_t* m, int id)
{
    if (!m || !gmb_window_manager_get(m, id)) return 0;
    gmb_window_manager_maximize_toggle(m, id);
    return 1;
}

int gmb_window_manager_minimize_tui(gmb_window_manager_t* m, int id,
                                    int* out_was_focused, int* out_new_focus)
{
    if (out_was_focused) *out_was_focused = 0;
    if (out_new_focus) *out_new_focus = -1;
    if (!m || !gmb_window_manager_get(m, id)) return 0;
    int was = m->focus;
    gmb_window_manager_minimize(m, id);
    if (out_was_focused) *out_was_focused = (was == id) ? 1 : 0;
    if (out_new_focus) *out_new_focus = m->focus;
    return 1;
}

int gmb_window_manager_unminimize_tui(gmb_window_manager_t* m, int id)
{
    if (!m || !gmb_window_manager_get(m, id)) return 0;
    gmb_window_manager_unminimize(m, id);
    return 1;
}

/* Factory "ricca" (parità WindowManager.AddWindow + proprieta' ManagedWindow): nome logico,
 * border (PanelBorder), FrameStyle, shadow, desktop. Ritorna l'id (o -1). */
int gmb_window_manager_add_ex(gmb_window_manager_t* m, const char* name, const char* title,
                              gmb_rect_t rect, int border, int frame_style, int shadow, int desktop)
{
    int id = gmb_window_manager_add(m, title ? title : "", rect);
    gmb_managed_window_t* w = gmb_window_manager_get(m, id);
    if (w)
    {
        snprintf(w->name, sizeof(w->name), "%s", name ? name : "");
        w->border = border;
        w->frame_style = frame_style;
        w->shadow = shadow ? 1 : 0;
        if (desktop > 0) w->desktop = desktop;
    }
    return id;
}

/* Client rect in pixel logici di una finestra PIXEL (title 24, padding 6). */
void gmb_managed_window_client_rect_px(const gmb_managed_window_t* w, int* out4)
{
    if (!out4) return;
    out4[0] = out4[1] = out4[2] = out4[3] = 0;
    if (!w) return;
    int titleh = 24; if (titleh > w->rect.h / 2) titleh = w->rect.h / 2;
    out4[0] = w->rect.x + 6;
    out4[1] = w->rect.y + titleh;
    out4[2] = w->rect.w - 12;
    out4[3] = w->rect.h - titleh - 6;
}

/* ---- Accessor generici per il binding C# (evita decine di P/Invoke per-campo) ---- */
enum {
    GMB_MWF_X=0, GMB_MWF_Y, GMB_MWF_W, GMB_MWF_H, GMB_MWF_Z, GMB_MWF_STATE,
    GMB_MWF_BORDER, GMB_MWF_FRAME_STYLE, GMB_MWF_SHADOW, GMB_MWF_FOCUSED,
    GMB_MWF_MINIMIZED, GMB_MWF_DESKTOP, GMB_MWF_CURSOR_LINE, GMB_MWF_CURSOR_COL,
    GMB_MWF_SCROLL, GMB_MWF_LINES_COUNT, GMB_MWF_CLOSABLE, GMB_MWF_DRAGGABLE, GMB_MWF_ID,
    GMB_MWF_RX, GMB_MWF_RY, GMB_MWF_RW, GMB_MWF_RH, GMB_MWF_EDITABLE,
    GMB_MWF_BODY_COLOR, GMB_MWF_FG_COLOR, GMB_MWF_TITLE_COLOR, GMB_MWF_PIXEL, GMB_MWF_RADIUS,
    GMB_MWF_RESIZABLE
};
int gmb_managed_window_get_int(const gmb_managed_window_t* w, int field)
{
    if (!w) return 0;
    switch (field) {
        case GMB_MWF_X: return w->rect.x;
        case GMB_MWF_Y: return w->rect.y;
        case GMB_MWF_W: return w->rect.w;
        case GMB_MWF_H: return w->rect.h;
        case GMB_MWF_Z: return w->z;
        case GMB_MWF_STATE: return w->state;
        case GMB_MWF_BORDER: return w->border;
        case GMB_MWF_FRAME_STYLE: return w->frame_style;
        case GMB_MWF_SHADOW: return w->shadow;
        case GMB_MWF_FOCUSED: return w->focused ? 1 : 0;
        case GMB_MWF_MINIMIZED: return w->minimized ? 1 : 0;
        case GMB_MWF_DESKTOP: return w->desktop;
        case GMB_MWF_CURSOR_LINE: return w->cursor_line;
        case GMB_MWF_CURSOR_COL: return w->cursor_col;
        case GMB_MWF_SCROLL: return w->scroll_offset;
        case GMB_MWF_LINES_COUNT: return w->lines_count;
        case GMB_MWF_CLOSABLE: return w->closable ? 1 : 0;
        case GMB_MWF_DRAGGABLE: return w->draggable ? 1 : 0;
        case GMB_MWF_ID: return w->id;
        case GMB_MWF_RX: return w->restore_rect.x;
        case GMB_MWF_RY: return w->restore_rect.y;
        case GMB_MWF_RW: return w->restore_rect.w;
        case GMB_MWF_RH: return w->restore_rect.h;
        case GMB_MWF_EDITABLE: return w->editable ? 1 : 0;
        case GMB_MWF_BODY_COLOR: return (int)w->body_color;
        case GMB_MWF_FG_COLOR: return (int)w->fg_color;
        case GMB_MWF_TITLE_COLOR: return (int)w->title_color;
        case GMB_MWF_PIXEL: return w->pixel;
        case GMB_MWF_RADIUS: return w->radius;
        case GMB_MWF_RESIZABLE: return w->resizable;
    }
    return 0;
}
void gmb_managed_window_set_int(gmb_managed_window_t* w, int field, int v)
{
    if (!w) return;
    switch (field) {
        case GMB_MWF_X: w->rect.x = v; break;
        case GMB_MWF_Y: w->rect.y = v; break;
        case GMB_MWF_W: w->rect.w = v; break;
        case GMB_MWF_H: w->rect.h = v; break;
        case GMB_MWF_Z: w->z = v; break;
        case GMB_MWF_STATE: w->state = v; break;
        case GMB_MWF_BORDER: w->border = v; break;
        case GMB_MWF_FRAME_STYLE: w->frame_style = v; break;
        case GMB_MWF_SHADOW: w->shadow = v; break;
        case GMB_MWF_FOCUSED: w->focused = v != 0; break;
        case GMB_MWF_MINIMIZED: w->minimized = v != 0; break;
        case GMB_MWF_DESKTOP: w->desktop = v; break;
        case GMB_MWF_CURSOR_LINE: w->cursor_line = v; break;
        case GMB_MWF_CURSOR_COL: w->cursor_col = v; break;
        case GMB_MWF_SCROLL: w->scroll_offset = v; break;
        case GMB_MWF_CLOSABLE: w->closable = v != 0; break;
        case GMB_MWF_DRAGGABLE: w->draggable = v != 0; break;
        case GMB_MWF_RX: w->restore_rect.x = v; break;
        case GMB_MWF_RY: w->restore_rect.y = v; break;
        case GMB_MWF_RW: w->restore_rect.w = v; break;
        case GMB_MWF_RH: w->restore_rect.h = v; break;
        case GMB_MWF_EDITABLE: w->editable = v != 0; break;
        case GMB_MWF_BODY_COLOR: w->body_color = (unsigned int)v; break;
        case GMB_MWF_FG_COLOR: w->fg_color = (unsigned int)v; break;
        case GMB_MWF_TITLE_COLOR: w->title_color = (unsigned int)v; break;
        case GMB_MWF_PIXEL: w->pixel = v != 0; break;
        case GMB_MWF_RADIUS: w->radius = v; break;
        case GMB_MWF_RESIZABLE: w->resizable = v != 0; break;
    }
}
int gmb_managed_window_get_gfx_state(const gmb_managed_window_t* w)
{
    if (!w) return 0;
    if (w->minimized) return 5; /* GfxWindowState.Minimized */
    switch (w->state) {
        case 1: return 3; /* Maximized */
        case 3: return 1; /* SnappedLeft */
        case 4: return 2; /* SnappedRight */
        case 5: return 4; /* Tiled */
        default: return 0; /* Floating */
    }
}
void gmb_managed_window_set_gfx_state(gmb_managed_window_t* w, int state)
{
    if (!w) return;
    w->minimized = (state == 5);
    switch (state) {
        case 3: w->state = 1; break; /* Maximized */
        case 1: w->state = 3; break; /* SnappedLeft */
        case 2: w->state = 4; break; /* SnappedRight */
        case 4: w->state = 5; break; /* Tiled */
        default: w->state = 0; break; /* Floating/Minimized */
    }
}
int gmb_managed_window_get_tui_state(const gmb_managed_window_t* w)
{
    if (!w) return 0;
    switch (w->state) {
        case GMB_WSTATE_MAXIMIZED: return 3;
        case GMB_WSTATE_SNAPPED_LEFT: return 1;
        case GMB_WSTATE_SNAPPED_RIGHT: return 2;
        case GMB_WSTATE_TILED: return 4;
        default: return 0;
    }
}

void gmb_managed_window_set_tui_state(gmb_managed_window_t* w, int state)
{
    if (!w) return;
    switch (state) {
        case 3: w->state = GMB_WSTATE_MAXIMIZED; break;
        case 1: w->state = GMB_WSTATE_SNAPPED_LEFT; break;
        case 2: w->state = GMB_WSTATE_SNAPPED_RIGHT; break;
        case 4: w->state = GMB_WSTATE_TILED; break;
        default: w->state = GMB_WSTATE_FLOATING; break;
    }
}

/* field 0 = title, 1 = name */
const char* gmb_managed_window_get_str(const gmb_managed_window_t* w, int field)
{ if (!w) return ""; return field == 1 ? w->name : w->title; }
void gmb_managed_window_set_str(gmb_managed_window_t* w, int field, const char* v)
{
    if (!w) return;
    if (field == 1) snprintf(w->name, sizeof(w->name), "%s", v ? v : "");
    else snprintf(w->title, sizeof(w->title), "%s", v ? v : "");
}
int gmb_managed_window_line_at(const gmb_managed_window_t* w, int index)
{ (void)w; (void)index; return 0; }
const char* gmb_managed_window_get_line(const gmb_managed_window_t* w, int index)
{ if (!w || index < 0 || index >= w->lines_count) return ""; return w->lines[index]; }

/* ---- Editing righe del ManagedWindow (parità List<string>.Lines usata dal backend) ---- */
int gmb_managed_window_lines_count(const gmb_managed_window_t* w) { return w ? w->lines_count : 0; }
const char* gmb_managed_window_line_get(const gmb_managed_window_t* w, int i)
{ if (!w || i < 0 || i >= w->lines_count) return ""; return w->lines[i]; }
void gmb_managed_window_line_set(gmb_managed_window_t* w, int i, const char* s)
{ if (!w || i < 0 || i >= w->lines_count) return; snprintf(w->lines[i], 256, "%s", s ? s : ""); }
void gmb_managed_window_line_insert(gmb_managed_window_t* w, int i, const char* s)
{
    if (!w || w->lines_count >= 256) return;
    if (i < 0) i = 0; if (i > w->lines_count) i = w->lines_count;
    for (int k = w->lines_count; k > i; k--) memcpy(w->lines[k], w->lines[k - 1], 256);
    snprintf(w->lines[i], 256, "%s", s ? s : "");
    w->lines_count++;
}
void gmb_managed_window_line_remove(gmb_managed_window_t* w, int i)
{
    if (!w || i < 0 || i >= w->lines_count) return;
    for (int k = i; k < w->lines_count - 1; k++) memcpy(w->lines[k], w->lines[k + 1], 256);
    w->lines_count--;
}
int gmb_managed_window_line_index_of(const gmb_managed_window_t* w, const char* s, int start)
{
    if (!w || !s) return -1;
    if (start < 0) start = 0;
    for (int i = start; i < w->lines_count; i++)
        if (strcmp(w->lines[i], s) == 0) return i;
    return -1;
}
void gmb_managed_window_lines_clear(gmb_managed_window_t* w)
{ if (w) { w->lines_count = 0; w->scroll_offset = 0; w->cursor_line = 0; w->cursor_col = 0; } }

/* Editing da tastiera del contenuto di una finestra TUI editabile (parità
 * WindowManager.HandleEditKey): cursore, invio/backspace, home/end e caratteri stampabili. */
int gmb_managed_window_handle_edit_key(gmb_managed_window_t* w, int key)
{
    if (!w || !w->editable) return 0;
    int crh = gmb_managed_window_content_rect(w).h;
    switch (key)
    {
        case GMB_K_UP:
            if (w->cursor_line > 0) w->cursor_line--;
            {
                int len = (w->lines_count > 0 && w->cursor_line < w->lines_count)
                          ? (int)strlen(w->lines[w->cursor_line]) : 0;
                if (w->cursor_col > len) w->cursor_col = len;
            }
            if (w->cursor_line < w->scroll_offset) w->scroll_offset = w->cursor_line;
            return 1;
        case GMB_K_DOWN:
            if (w->cursor_line < w->lines_count - 1) w->cursor_line++;
            {
                int len = (w->lines_count > 0 && w->cursor_line < w->lines_count)
                          ? (int)strlen(w->lines[w->cursor_line]) : 0;
                if (w->cursor_col > len) w->cursor_col = len;
            }
            if (w->cursor_line >= w->scroll_offset + crh) w->scroll_offset = w->cursor_line - crh + 1;
            return 1;
        case GMB_K_LEFT:
            if (w->cursor_col > 0) w->cursor_col--;
            return 1;
        case GMB_K_RIGHT:
            if (w->lines_count > 0 && w->cursor_line < w->lines_count &&
                w->cursor_col < (int)strlen(w->lines[w->cursor_line]))
                w->cursor_col++;
            return 1;
        case GMB_K_ENTER:
        {
            if (w->lines_count == 0 && w->lines_count < 256)
            {
                w->lines[0][0] = '\0';
                w->lines_count = 1;
            }
            if (w->cursor_line < 0 || w->cursor_line >= w->lines_count) return 1;
            int len = (int)strlen(w->lines[w->cursor_line]);
            int col = w->cursor_col;
            if (col < 0) col = 0;
            if (col > len) col = len;
            char rest[256];
            memcpy(rest, w->lines[w->cursor_line] + col, (size_t)(len - col) + 1);
            w->lines[w->cursor_line][col] = '\0';
            if (w->lines_count < 256)
            {
                for (int k = w->lines_count; k > w->cursor_line + 1; k--)
                    memcpy(w->lines[k], w->lines[k - 1], 256);
                memcpy(w->lines[w->cursor_line + 1], rest, 256);
                w->lines_count++;
            }
            w->cursor_line++;
            w->cursor_col = 0;
            if (w->cursor_line >= w->scroll_offset + crh) w->scroll_offset = w->cursor_line - crh + 1;
            return 1;
        }
        case GMB_K_BS:
        {
            if (w->lines_count == 0) return 1;
            if (w->cursor_line < 0 || w->cursor_line >= w->lines_count) return 1;
            if (w->cursor_col > 0)
            {
                int len = (int)strlen(w->lines[w->cursor_line]);
                int col = w->cursor_col > len ? len : w->cursor_col;
                if (col > 0)
                {
                    memmove(w->lines[w->cursor_line] + col - 1,
                            w->lines[w->cursor_line] + col,
                            (size_t)(len - col) + 1);
                }
                w->cursor_col--;
            }
            else if (w->cursor_line > 0)
            {
                int prev_len = (int)strlen(w->lines[w->cursor_line - 1]);
                int cur_len = (int)strlen(w->lines[w->cursor_line]);
                if (prev_len + cur_len > 255) cur_len = 255 - prev_len;
                if (cur_len < 0) cur_len = 0;
                memcpy(w->lines[w->cursor_line - 1] + prev_len,
                       w->lines[w->cursor_line], (size_t)cur_len);
                w->lines[w->cursor_line - 1][prev_len + cur_len] = '\0';
                for (int k = w->cursor_line; k < w->lines_count - 1; k++)
                    memcpy(w->lines[k], w->lines[k + 1], 256);
                w->lines_count--;
                w->cursor_line--;
                w->cursor_col = prev_len;
            }
            return 1;
        }
        case GMB_K_HOME:
            w->cursor_col = 0;
            return 1;
        case GMB_K_END:
            if (w->lines_count > 0 && w->cursor_line < w->lines_count)
                w->cursor_col = (int)strlen(w->lines[w->cursor_line]);
            return 1;
        default:
            if (key >= 32 && key <= 126)
            {
                if (w->lines_count == 0 && w->lines_count < 256)
                {
                    w->lines[0][0] = '\0';
                    w->lines_count = 1;
                }
                if (w->cursor_line < 0 || w->cursor_line >= w->lines_count) return 1;
                int len = (int)strlen(w->lines[w->cursor_line]);
                int col = w->cursor_col;
                if (col < 0) col = 0;
                if (col > len) col = len;
                if (len < 255)
                {
                    memmove(w->lines[w->cursor_line] + col + 1,
                            w->lines[w->cursor_line] + col,
                            (size_t)(len - col) + 1);
                    w->lines[w->cursor_line][col] = (char)key;
                }
                w->cursor_col++;
                return 1;
            }
            break;
    }
    return 0;
}

/* Helpers clipboard per WindowManager.HandleClipboardKey (join/paste/clear contenuto). */
char* gmb_managed_window_join_lines(gmb_managed_window_t* w, const char* newline)
{
    if (!w) return strdup("");
    const char* nl = newline ? newline : "\n";
    size_t nll = strlen(nl);
    size_t cap = 64, len = 0;
    char* out = (char*)malloc(cap);
    if (!out) return NULL;
    out[0] = '\0';
    for (int i = 0; i < w->lines_count; i++)
    {
        const char* line = w->lines[i];
        size_t ll = strlen(line);
        if (i > 0)
        {
            while (len + nll + 1 > cap) { cap *= 2; char* nr = (char*)realloc(out, cap); if (!nr) { free(out); return NULL; } out = nr; }
            memcpy(out + len, nl, nll); len += nll;
        }
        while (len + ll + 1 > cap) { cap *= 2; char* nr = (char*)realloc(out, cap); if (!nr) { free(out); return NULL; } out = nr; }
        memcpy(out + len, line, ll); len += ll;
    }
    out[len] = '\0';
    return out;
}

void gmb_managed_window_clear_content(gmb_managed_window_t* w)
{
    if (!w) return;
    w->lines_count = 0;
    w->scroll_offset = 0;
    w->cursor_line = 0;
    w->cursor_col = 0;
}

void gmb_managed_window_paste_text(gmb_managed_window_t* w, const char* text)
{
    if (!w) return;
    if (!text) text = "";
    const char* p = text;
    for (;;)
    {
        const char* nl = strchr(p, '\n');
        size_t len = nl ? (size_t)(nl - p) : strlen(p);
        if (!nl && len == 0)
        {
            gmb_managed_window_append_line(w, "");
            break;
        }
        char line[256];
        if (len > sizeof(line) - 1) len = sizeof(line) - 1;
        memcpy(line, p, len);
        line[len] = '\0';
        while (len > 0 && line[len - 1] == '\r') line[--len] = '\0';
        gmb_managed_window_append_line(w, line);
        if (!nl) break;
        p = nl + 1;
    }
}

void gmb_managed_window_free_str(char* s) { free(s); }
