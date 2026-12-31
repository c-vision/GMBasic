/* gmb_screen_buffer.c — buffer di schermo a celle (era in gmb_tui.c).
 *
 * ESTRATTO in file/target separato: la console testuale (C# ScreenBuffer/CClipperBuffer) usa
 * SOLO queste funzioni. Tenendole in gmb_tui.c, per avere un buffer di schermo il processo
 * doveva caricare `libgmb_gfx` e con essa SDL2/SDL3/SDL2_ttf/freetype/harfbuzz/MoltenVK
 * (~8 MB) anche per un `PRINT`. Ora: `libgmb_screen.dylib` (~30 KB, zero terze parti).
 */
#include "gmb_tui.h"
#include "gmb_screen_internal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

bool gmb_cellcolor_eq(gmb_cell_color_t a, gmb_cell_color_t b)
{
    return a.r == b.r && a.g == b.g && a.b == b.b && a.is_default == b.is_default;
}

size_t gmb_cellcolor_tostr(gmb_cell_color_t c, char* out, size_t out_cap)
{
    if (c.is_default)
    {
        static const char def[] = "default";
        size_t n = sizeof(def) - 1;
        if (out_cap < n + 1) return 0;
        memcpy(out, def, n + 1);
        return n;
    }
    if (out_cap < 8) return 0;   /* "#RRGGBB\0" = 8 */
    snprintf(out, out_cap, "#%02X%02X%02X", c.r, c.g, c.b);
    return 7;
}

bool gmb_cell_eq(gmb_screen_cell_t a, gmb_screen_cell_t b)
{
    if (a.character != b.character) return false;
    if (a.fg_palette != b.fg_palette || a.bg_palette != b.bg_palette) return false;
    if (a.attrs != b.attrs) return false;
    if (!gmb_cellcolor_eq(a.fg_rgb, b.fg_rgb)) return false;
    if (!gmb_cellcolor_eq(a.bg_rgb, b.bg_rgb)) return false;
    return true;
}

size_t gmb_ansi_fgrgb(uint8_t r, uint8_t g, uint8_t b, char* out, size_t out_cap)
{
    int n = snprintf(out, out_cap, "\x1b[38;2;%u;%u;%um", (unsigned)r, (unsigned)g, (unsigned)b);
    if (n < 0) return 0;
    return (size_t)n >= out_cap ? (out_cap ? out_cap - 1 : 0) : (size_t)n;
}

size_t gmb_ansi_bgrgb(uint8_t r, uint8_t g, uint8_t b, char* out, size_t out_cap)
{
    int n = snprintf(out, out_cap, "\x1b[48;2;%u;%u;%um", (unsigned)r, (unsigned)g, (unsigned)b);
    if (n < 0) return 0;
    return (size_t)n >= out_cap ? (out_cap ? out_cap - 1 : 0) : (size_t)n;
}

size_t gmb_ansi_fg256(int idx, char* out, size_t out_cap)
{
    int n = snprintf(out, out_cap, "\x1b[38;5;%dm", idx);
    if (n < 0) return 0;
    return (size_t)n >= out_cap ? (out_cap ? out_cap - 1 : 0) : (size_t)n;
}

size_t gmb_ansi_bg256(int idx, char* out, size_t out_cap)
{
    int n = snprintf(out, out_cap, "\x1b[48;5;%dm", idx);
    if (n < 0) return 0;
    return (size_t)n >= out_cap ? (out_cap ? out_cap - 1 : 0) : (size_t)n;
}

size_t gmb_ansi_moveto(int col, int row, char* out, size_t out_cap)
{
    int n = snprintf(out, out_cap, "\x1b[%d;%dH", row, col);
    if (n < 0) return 0;
    return (size_t)n >= out_cap ? (out_cap ? out_cap - 1 : 0) : (size_t)n;
}

/* ============================================================================
 * ScreenBuffer
 * ============================================================================ */

gmb_screen_buffer_t* gmb_screen_new(int width, int height)
{
    if (width <= 0 || height <= 0) return NULL;
    gmb_screen_buffer_t* b = (gmb_screen_buffer_t*)calloc(1, sizeof(gmb_screen_buffer_t));
    if (!b) return NULL;
    b->width = width;
    b->height = height;
    b->cells = (gmb_screen_cell_t*)calloc((size_t)width * height, sizeof(gmb_screen_cell_t));
    if (!b->cells) { free(b); return NULL; }
    gmb_screen_clear(b, GMB_CELLCOLOR_WHITE, GMB_CELLCOLOR_BLACK);
    return b;
}

void gmb_screen_free(gmb_screen_buffer_t* b)
{
    if (!b) return;
    free(b->cells);
    free(b);
}

int gmb_screen_width(const gmb_screen_buffer_t* b) { return b ? b->width : 0; }
int gmb_screen_height(const gmb_screen_buffer_t* b) { return b ? b->height : 0; }
gmb_screen_cell_t* gmb_screen_cells(gmb_screen_buffer_t* b) { return b ? b->cells : NULL; }

void gmb_screen_set_sink(gmb_screen_buffer_t* b, gmb_screen_sink_t* sink)
{
    if (!b) return;
    if (b->sink && b->sink != sink && b->sink->destroy) b->sink->destroy(b->sink->user);
    b->sink = sink;
}
gmb_screen_sink_t* gmb_screen_get_sink(gmb_screen_buffer_t* b) { return b ? b->sink : NULL; }
bool gmb_screen_has_sink(const gmb_screen_buffer_t* b) { return b && b->sink != NULL; }
void gmb_screen_detach_sink(gmb_screen_buffer_t* b)
{
    if (!b || !b->sink) return;
    if (b->sink->destroy) b->sink->destroy(b->sink->user);
    b->sink = NULL;
}

void gmb_screen_resize(gmb_screen_buffer_t* b, int width, int height)
{
    if (!b || width <= 0 || height <= 0) return;
    gmb_screen_cell_t* old = b->cells;
    int ow = b->width, oh = b->height;
    gmb_screen_cell_t* nc = (gmb_screen_cell_t*)calloc((size_t)width * height, sizeof(gmb_screen_cell_t));
    if (!nc) return;
    for (int y = 0; y < height && y < oh; y++)
        for (int x = 0; x < width && x < ow; x++)
            nc[(size_t)y * width + x] = old[(size_t)y * ow + x];
    /* celle nuove restano a zero (attributi/color default, char 0) */
    free(old);
    b->cells = nc;
    b->width = width;
    b->height = height;
}

void gmb_screen_clear(gmb_screen_buffer_t* b, gmb_cell_color_t fg, gmb_cell_color_t bg)
{
    if (!b) return;
    if (b->sink) { b->sink->fill(b->sink->user, 0, 0, b->width, b->height, bg); return; }
    if (!b->cells) return;
    gmb_screen_cell_t empty;
    empty.character = ' ';
    empty.fg_palette = -1; empty.bg_palette = -1;
    empty.attrs = 0;
    empty.fg_rgb = fg;
    empty.bg_rgb = bg;
    for (int i = 0; i < b->width * b->height; i++)
        b->cells[i] = empty;
}

void gmb_screen_setchar(gmb_screen_buffer_t* b, int x, int y, uint32_t ch,
                        gmb_cell_color_t fg, gmb_cell_color_t bg)
{
    if (!b) return;
    if (x < 0 || x >= b->width || y < 0 || y >= b->height) return;
    if (b->sink) { b->sink->put_cell(b->sink->user, x, y, ch, fg, bg); return; }
    if (!b->cells) return;
    gmb_screen_cell_t* c = &b->cells[(size_t)y * b->width + x];
    c->character = ch;
    c->fg_palette = -1; c->bg_palette = -1;
    c->fg_rgb = fg;
    c->bg_rgb = bg;
}

/* Converte una stringa UTF-8 in codepoint (il primo carattere). */
static uint32_t utf8_first(const char* s)
{
    const unsigned char* u = (const unsigned char*)s;
    if (u[0] < 0x80) return u[0];
    if ((u[0] & 0xE0) == 0xC0 && (u[1] & 0xC0) == 0x80)
        return ((uint32_t)(u[0] & 0x1F) << 6) | (u[1] & 0x3F);
    if ((u[0] & 0xF0) == 0xE0 && (u[1] & 0xC0) == 0x80 && (u[2] & 0xC0) == 0x80)
        return ((uint32_t)(u[0] & 0x0F) << 12) | ((uint32_t)(u[1] & 0x3F) << 6) | (u[2] & 0x3F);
    if ((u[0] & 0xF8) == 0xF0 && (u[1] & 0xC0) == 0x80 && (u[2] & 0xC0) == 0x80 && (u[3] & 0xC0) == 0x80)
        return ((uint32_t)(u[0] & 0x07) << 18) | ((uint32_t)(u[1] & 0x3F) << 12)
             | ((uint32_t)(u[2] & 0x3F) << 6) | (u[3] & 0x3F);
    return 0xFFFD; /* replacement char */
}

/* Larghezza in byte del primo carattere UTF-8. */
static int utf8_len(const char* s)
{
    const unsigned char* u = (const unsigned char*)s;
    if (u[0] < 0x80) return 1;
    if ((u[0] & 0xE0) == 0xC0) return 2;
    if ((u[0] & 0xF0) == 0xE0) return 3;
    if ((u[0] & 0xF8) == 0xF0) return 4;
    return 1;
}

int gmb_screen_setstring(gmb_screen_buffer_t* b, int x, int y, const char* s,
                         gmb_cell_color_t fg, gmb_cell_color_t bg)
{
    if (!b || !s) return x;
    int cx = x;
    const char* p = s;
    while (*p)
    {
        gmb_screen_setchar(b, cx, y, utf8_first(p), fg, bg);
        p += utf8_len(p);
        cx++;
    }
    return cx;
}

/* @ row,col PROMPT text: se la riga e' quella di SET MESSAGE, cancella il vecchio
 * messaggio da *message_col e scrive text in (col,row); aggiorna *message_col.
 * Algoritmo unico condiviso da gmb_clipper_scrn_prompt e TuiClipper.Prompt. */
void gmb_screen_prompt_message(gmb_screen_buffer_t* b, int has_message_row, int message_row,
                               int row, int col, const char* text, const char* old_message_text,
                               int* message_col, gmb_cell_color_t fg, gmb_cell_color_t bg)
{
    if (!b) return;
    const char* t = text ? text : "";
    if (has_message_row && message_row == row)
    {
        int mcol = message_col ? *message_col : 0;
        if (old_message_text && old_message_text[0])
        {
            size_t bl = strlen(old_message_text);
            char* blank = (char*)malloc(bl + 1);
            if (blank)
            {
                memset(blank, ' ', bl);
                blank[bl] = '\0';
                gmb_screen_setstring(b, mcol, message_row, blank, fg, bg);
                free(blank);
            }
        }
        gmb_screen_setstring(b, col, message_row, t, fg, bg);
        if (message_col) *message_col = col;
    }
}

int gmb_screen_setstring_n(gmb_screen_buffer_t* b, int x, int y, const char* s,
                           int max_chars, gmb_cell_color_t fg, gmb_cell_color_t bg)
{
    if (!b || !s) return x;
    int cx = x;
    const char* p = s;
    int n = 0;
    while (*p && n < max_chars)
    {
        gmb_screen_setchar(b, cx, y, utf8_first(p), fg, bg);
        p += utf8_len(p);
        cx++;
        n++;
    }
    return cx;
}

/* Varianti "keep colors" per ScreenBuffer C#: se use_fg/use_bg e' 0 conserva il colore
 * esistente della cella (semantica SetChar con fg/bg nullable). */
static void screen_setchar_opts(gmb_screen_buffer_t* b, int x, int y, uint32_t ch,
                                gmb_cell_color_t fg, int use_fg,
                                gmb_cell_color_t bg, int use_bg)
{
    if (!b) return;
    if ((!use_fg || !use_bg) && b->cells && x >= 0 && x < b->width && y >= 0 && y < b->height)
    {
        const gmb_screen_cell_t* c = &b->cells[(size_t)y * b->width + x];
        if (!use_fg) fg = c->fg_rgb;
        if (!use_bg) bg = c->bg_rgb;
    }
    gmb_screen_setchar(b, x, y, ch, fg, bg);
}

void gmb_screen_setchar_opts(gmb_screen_buffer_t* b, int x, int y, uint32_t ch,
                             gmb_cell_color_t fg, int use_fg, gmb_cell_color_t bg, int use_bg)
{
    screen_setchar_opts(b, x, y, ch, fg, use_fg, bg, use_bg);
}

int gmb_screen_setstring_opts(gmb_screen_buffer_t* b, int x, int y, const char* s,
                              gmb_cell_color_t fg, int use_fg, gmb_cell_color_t bg, int use_bg)
{
    if (!b || !s) return x;
    int cx = x;
    const char* p = s;
    while (*p)
    {
        screen_setchar_opts(b, cx, y, utf8_first(p), fg, use_fg, bg, use_bg);
        p += utf8_len(p);
        cx++;
    }
    return cx;
}

int gmb_screen_setstring_n_opts(gmb_screen_buffer_t* b, int x, int y, const char* s, int max_chars,
                                gmb_cell_color_t fg, int use_fg, gmb_cell_color_t bg, int use_bg)
{
    if (!b || !s) return x;
    int cx = x, n = 0;
    const char* p = s;
    while (*p && n < max_chars)
    {
        screen_setchar_opts(b, cx, y, utf8_first(p), fg, use_fg, bg, use_bg);
        p += utf8_len(p);
        cx++;
        n++;
    }
    return cx;
}

void gmb_screen_fillrect_opts(gmb_screen_buffer_t* b, int top, int left, int bottom, int right,
                              uint32_t ch, gmb_cell_color_t fg, int use_fg, gmb_cell_color_t bg, int use_bg)
{
    if (!b) return;
    for (int y = top; y <= bottom && y < b->height; y++)
        for (int x = left; x <= right && x < b->width; x++)
            screen_setchar_opts(b, x, y, ch, fg, use_fg, bg, use_bg);
}

void gmb_screen_fillrect(gmb_screen_buffer_t* b, int top, int left, int bottom, int right,
                         uint32_t ch, gmb_cell_color_t fg, gmb_cell_color_t bg)
{
    if (!b) return;
    for (int y = top; y <= bottom && y < b->height; y++)
        for (int x = left; x <= right && x < b->width; x++)
            gmb_screen_setchar(b, x, y, ch, fg, bg);
}

gmb_screen_buffer_t* gmb_screen_clone(const gmb_screen_buffer_t* b)
{
    if (!b) return NULL;
    gmb_screen_buffer_t* n = gmb_screen_new(b->width, b->height);
    if (!n) return NULL;
    memcpy(n->cells, b->cells, (size_t)b->width * b->height * sizeof(gmb_screen_cell_t));
    return n;
}

void gmb_screen_get_cell(const gmb_screen_buffer_t* b, int x, int y, int* out)
{
    if (!out) return;
    for (int i = 0; i < 10; i++) out[i] = 0;
    if (!b || x < 0 || y < 0 || x >= b->width || y >= b->height) return;
    const gmb_screen_cell_t* c = &b->cells[(size_t)y * b->width + x];
    out[0] = (int)c->character;
    out[1] = c->fg_rgb.r; out[2] = c->fg_rgb.g; out[3] = c->fg_rgb.b;
    out[4] = c->fg_rgb.is_default ? 1 : 0;
    out[5] = c->bg_rgb.r; out[6] = c->bg_rgb.g; out[7] = c->bg_rgb.b;
    out[8] = c->bg_rgb.is_default ? 1 : 0;
    out[9] = (int)c->attrs;
}

int gmb_screen_copy_clamped_alloc(const gmb_screen_buffer_t* b, int max_w, int max_h,
                                  int** out_cells, int* out_h)
{
    if (out_cells) *out_cells = NULL;
    if (out_h) *out_h = 0;
    if (!b || !out_cells || max_w <= 0 || max_h <= 0) return 0;
    int cw = b->width < max_w ? b->width : max_w;
    int ch = b->height < max_h ? b->height : max_h;
    if (cw <= 0 || ch <= 0) return 0;
    int* cells = (int*)malloc((size_t)cw * (size_t)ch * 10 * sizeof(int));
    if (!cells) return 0;
    for (int y = 0; y < ch; y++)
        for (int x = 0; x < cw; x++)
            gmb_screen_get_cell(b, x, y, cells + ((size_t)y * (size_t)cw + (size_t)x) * 10);
    *out_cells = cells;
    if (out_h) *out_h = ch;
    return cw;
}

void gmb_screen_copy_free(void* p) { free(p); }

void gmb_screen_set_cell(gmb_screen_buffer_t* b, int x, int y, int ch, int attrs,
                         int fg_r, int fg_g, int fg_b, int fg_def,
                         int bg_r, int bg_g, int bg_b, int bg_def)
{
    if (!b || x < 0 || y < 0 || x >= b->width || y >= b->height) return;
    gmb_screen_cell_t* c = &b->cells[(size_t)y * b->width + x];
    c->character = (uint32_t)ch;
    c->attrs = (uint8_t)attrs;
    c->fg_rgb.r = (uint8_t)fg_r; c->fg_rgb.g = (uint8_t)fg_g; c->fg_rgb.b = (uint8_t)fg_b;
    c->fg_rgb.is_default = fg_def != 0;
    c->bg_rgb.r = (uint8_t)bg_r; c->bg_rgb.g = (uint8_t)bg_g; c->bg_rgb.b = (uint8_t)bg_b;
    c->bg_rgb.is_default = bg_def != 0;
    c->fg_palette = -1; c->bg_palette = -1;
}

/* ── ConsoleRenderer.Write: frame ANSI completo (stessa logica del C#) ─────────────────── */
typedef struct { char* out; size_t cap; size_t len; int ok; } cr_buf_t;

static void cr_put(cr_buf_t* w, const char* s, size_t n)
{
    if (!w->ok) return;
    if (w->len + n >= w->cap) { w->ok = 0; return; }
    memcpy(w->out + w->len, s, n);
    w->len += n;
}
static void cr_puts(cr_buf_t* w, const char* s) { cr_put(w, s, strlen(s)); }
static void cr_putc(cr_buf_t* w, char c) { cr_put(w, &c, 1); }
static void cr_spaces(cr_buf_t* w, int n) { while (n-- > 0) cr_putc(w, ' '); }
static void cr_put_utf8(cr_buf_t* w, uint32_t ch)
{
    if (ch == 0) ch = ' ';
    if (ch < 0x80) cr_putc(w, (char)ch);
    else if (ch <= 0x7FF) {
        char b[2] = { (char)(0xC0 | (ch >> 6)), (char)(0x80 | (ch & 0x3F)) };
        cr_put(w, b, 2);
    } else if (ch <= 0xFFFF) {
        char b[3] = { (char)(0xE0 | (ch >> 12)), (char)(0x80 | ((ch >> 6) & 0x3F)), (char)(0x80 | (ch & 0x3F)) };
        cr_put(w, b, 3);
    } else {
        char b[4] = { (char)(0xF0 | (ch >> 18)), (char)(0x80 | ((ch >> 12) & 0x3F)),
                      (char)(0x80 | ((ch >> 6) & 0x3F)), (char)(0x80 | (ch & 0x3F)) };
        cr_put(w, b, 4);
    }
}
static void cr_ansi_fg(cr_buf_t* w, gmb_cell_color_t c)
{
    if (c.is_default) { cr_puts(w, "\x1b[39m"); return; }
    char b[32]; snprintf(b, sizeof(b), "\x1b[38;2;%u;%u;%um", (unsigned)c.r, (unsigned)c.g, (unsigned)c.b);
    cr_puts(w, b);
}
static void cr_ansi_bg(cr_buf_t* w, gmb_cell_color_t c)
{
    if (c.is_default) { cr_puts(w, "\x1b[49m"); return; }
    char b[32]; snprintf(b, sizeof(b), "\x1b[48;2;%u;%u;%um", (unsigned)c.r, (unsigned)c.g, (unsigned)c.b);
    cr_puts(w, b);
}

size_t gmb_screen_render_ansi_frame(const gmb_screen_buffer_t* b, int term_w, int term_h,
                                    char* out, size_t out_cap)
{
    if (!b || !out || out_cap == 0) return 0;
    if (term_w <= 0) term_w = b->width;
    if (term_h <= 0) term_h = b->height;
    int h = b->height < term_h ? b->height : term_h;
    int w = b->width < term_w ? b->width : term_w;
    cr_buf_t wbuf = { out, out_cap, 0, 1 };
    cr_puts(&wbuf, "\x1b[1;1H");
    gmb_cell_color_t prev_fg = GMB_CELLCOLOR_DEFAULT;
    gmb_cell_color_t prev_bg = GMB_CELLCOLOR_DEFAULT;
    char mov[32];
    for (int y = 0; y < h; y++)
    {
        snprintf(mov, sizeof(mov), "\x1b[%d;1H", y + 1);
        cr_puts(&wbuf, mov);
        for (int x = 0; x < w; x++)
        {
            const gmb_screen_cell_t* c = &b->cells[(size_t)y * b->width + x];
            gmb_cell_color_t fg = c->fg_rgb;
            gmb_cell_color_t bg = c->bg_rgb;
            if (!gmb_cellcolor_eq(fg, prev_fg)) { cr_ansi_fg(&wbuf, fg); prev_fg = fg; }
            if (!gmb_cellcolor_eq(bg, prev_bg)) { cr_ansi_bg(&wbuf, bg); prev_bg = bg; }
            cr_put_utf8(&wbuf, c->character);
        }
        if (w < term_w)
        {
            if (!prev_bg.is_default) { cr_puts(&wbuf, "\x1b[49m"); prev_bg = GMB_CELLCOLOR_DEFAULT; }
            if (!prev_fg.is_default) { cr_puts(&wbuf, "\x1b[39m"); prev_fg = GMB_CELLCOLOR_DEFAULT; }
            cr_spaces(&wbuf, term_w - w);
        }
    }
    for (int y = h; y < term_h; y++)
    {
        snprintf(mov, sizeof(mov), "\x1b[%d;1H", y + 1);
        cr_puts(&wbuf, mov);
        cr_puts(&wbuf, "\x1b[0m");
        cr_spaces(&wbuf, term_w);
    }
    cr_puts(&wbuf, "\x1b[0m");
    if (!wbuf.ok) return 0;
    out[wbuf.len] = '\0';
    return wbuf.len;
}

char* gmb_screen_render_ansi_frame_alloc(const gmb_screen_buffer_t* b, int term_w, int term_h,
                                         size_t* out_len)
{
    if (out_len) *out_len = 0;
    if (!b) return NULL;
    size_t tw = term_w > 0 ? (size_t)term_w : 0;
    size_t th = term_h > 0 ? (size_t)term_h : 1;
    size_t cap = tw * th * 24 + 1024;
    if (cap < 4096) cap = 4096;
    for (int attempt = 0; attempt < 8; attempt++)
    {
        char* out = (char*)malloc(cap + 1);
        if (!out) return NULL;
        size_t n = gmb_screen_render_ansi_frame(b, term_w, term_h, out, cap);
        if (n > 0)
        {
            out[n] = '\0';
            if (out_len) *out_len = n;
            return out;
        }
        free(out);
        cap *= 2;
    }
    return NULL;
}

void gmb_screen_ansi_free(char* p) { free(p); }

/* ---- Stato message/prompt del Clipper TUI (TuiClipperState) ---- */
struct gmb_clipmsg {
    int has_row;
    int row;
    int col;
    char* text;
    int set_bell;
    int set_confirm;
    int set_century;
    int cursor_visible;
    int mouse_x;
    int mouse_y;
    int mouse_shift[3];
    int mouse_ctrl[3];
    gmb_cell_color_t fg;
    gmb_cell_color_t bg;
};

gmb_clipmsg_t* gmb_clipmsg_new(void)
{
    gmb_clipmsg_t* m = (gmb_clipmsg_t*)calloc(1, sizeof(*m));
    if (!m) return NULL;
    m->text = strdup("");
    if (!m->text) { free(m); return NULL; }
    m->set_bell = 1;
    m->cursor_visible = 1;
    m->fg = GMB_CELLCOLOR_WHITE;
    m->bg = GMB_CELLCOLOR_BLACK;
    return m;
}

void gmb_clipmsg_free(gmb_clipmsg_t* m)
{
    if (!m) return;
    free(m->text);
    free(m);
}

void gmb_clipmsg_set_row(gmb_clipmsg_t* m, int row)
{
    if (!m) return;
    if (row == 0) { m->has_row = 0; m->row = 0; }
    else { m->has_row = 1; m->row = row; }
}

int gmb_clipmsg_has_row(const gmb_clipmsg_t* m) { return m ? m->has_row : 0; }
int gmb_clipmsg_row(const gmb_clipmsg_t* m) { return m ? m->row : 0; }
int gmb_clipmsg_col(const gmb_clipmsg_t* m) { return m ? m->col : 0; }
void gmb_clipmsg_set_col(gmb_clipmsg_t* m, int col) { if (m) m->col = col; }
int gmb_clipmsg_get_flag(const gmb_clipmsg_t* m, int id)
{
    if (!m) return 0;
    switch (id) {
        case 0: return m->set_bell;
        case 1: return m->set_confirm;
        case 2: return m->set_century;
        case 3: return m->cursor_visible;
        default: return 0;
    }
}
void gmb_clipmsg_set_flag(gmb_clipmsg_t* m, int id, int value)
{
    if (!m) return;
    int v = value ? 1 : 0;
    switch (id) {
        case 0: m->set_bell = v; break;
        case 1: m->set_confirm = v; break;
        case 2: m->set_century = v; break;
        case 3: m->cursor_visible = v; break;
        default: break;
    }
}
int gmb_clipmsg_get_int(const gmb_clipmsg_t* m, int id)
{
    if (!m) return 0;
    if (id == 0) return m->mouse_x;
    if (id == 1) return m->mouse_y;
    return 0;
}
void gmb_clipmsg_set_int(gmb_clipmsg_t* m, int id, int value)
{
    if (!m) return;
    if (id == 0) m->mouse_x = value;
    else if (id == 1) m->mouse_y = value;
}
int gmb_clipmsg_get_mouse_mod(const gmb_clipmsg_t* m, int ctrl, int index)
{
    if (!m || index < 0 || index > 2) return 0;
    return ctrl ? m->mouse_ctrl[index] : m->mouse_shift[index];
}
void gmb_clipmsg_set_mouse_mod(gmb_clipmsg_t* m, int ctrl, int index, int value)
{
    if (!m || index < 0 || index > 2) return;
    int v = value ? 1 : 0;
    if (ctrl) m->mouse_ctrl[index] = v;
    else m->mouse_shift[index] = v;
}
uint32_t gmb_clipmsg_get_color(const gmb_clipmsg_t* m, int which)
{
    if (!m) return 0;
    gmb_cell_color_t c = which ? m->bg : m->fg;
    return (uint32_t)c.r | ((uint32_t)c.g << 8) | ((uint32_t)c.b << 16) |
           ((uint32_t)(c.is_default ? 1 : 0) << 24);
}
void gmb_clipmsg_set_color(gmb_clipmsg_t* m, int which, uint32_t packed)
{
    if (!m) return;
    gmb_cell_color_t c;
    c.r = (uint8_t)(packed & 0xFF);
    c.g = (uint8_t)((packed >> 8) & 0xFF);
    c.b = (uint8_t)((packed >> 16) & 0xFF);
    c.is_default = ((packed >> 24) & 1) != 0;
    if (which) m->bg = c;
    else m->fg = c;
}
const char* gmb_clipmsg_text(const gmb_clipmsg_t* m)
{
    return (m && m->text) ? m->text : "";
}

void gmb_clipmsg_set_text(gmb_clipmsg_t* m, const char* text)
{
    if (!m) return;
    char* copy = strdup(text ? text : "");
    if (!copy) return;
    free(m->text);
    m->text = copy;
}

int gmb_clipmsg_prompt(gmb_clipmsg_t* m, gmb_screen_buffer_t* b, int row, int col,
                       const char* text)
{
    if (!m || !b) return 0;
    gmb_screen_prompt_message(b, m->has_row ? 1 : 0, m->row, row, col,
                              text ? text : "", m->text ? m->text : "", &m->col, m->fg, m->bg);
    gmb_clipmsg_set_text(m, text ? text : "");
    return 1;
}

void gmb_screen_clamp_cursor_pos(int x, int y, int* out_x, int* out_y)
{
    if (out_x) *out_x = x < 0 ? 0 : x;
    if (out_y) *out_y = y < 0 ? 0 : y;
}

char* gmb_clipmsg_error_text(int kind)
{
    const char* s = NULL;
    switch (kind) {
        case 1: s = "TuiClipperState: allocazione stato message C fallita."; break;
        case 2: s = "ManagedWindow: snapshot C non allocato."; break;
        case 3: s = "PixelWindow: snapshot C non allocato."; break;
        case 4: s = "EventDispatcher: dispatcher C (libgmb_gfx) non disponibile."; break;
        default: s = ""; break;
    }
    size_t n = strlen(s) + 1;
    char* out = (char*)malloc(n);
    if (out) memcpy(out, s, n);
    return out;
}

void gmb_clipmsg_error_free(void* p) { free(p); }

/* ============================================================================
 * GridLayout — suddivisione rettangolare (specchio GridLayout.cs, puro).
 * ============================================================================ */
