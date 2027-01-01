#include "gmb_runtime.h"
/* gmb_form.c — vedi gmb_form.h per il contratto GPM. */
#include "gmb_form.h"
#include "gmb_tui_widgets.h"
#include "gmb_graphics.h"
#include "gmb_gfx_input.h"
#include "gmb_ui_gfx.h"
#include "gmb_mouse_input.h"
#include "gmb_c99gpm.h"
#include "gmb_clock.h"
#include <stdint.h>
#include <time.h>
static long long form_now_ms(void){ struct timespec ts; clock_gettime(CLOCK_MONOTONIC,&ts); return (long long)ts.tv_sec*1000 + ts.tv_nsec/1000000; }
#include "gmb_tui_widgets.h"   /* gmb_widget_style_t + tema corrente */
#include "gmb_textview.h"      /* LISTBOX STYLE "mode=markdown|diff" / "virtual=1" */
/* Definite in gmb_tui_listbox.c (UI): servono anche al percorso PIXEL/ombra. */
void gmb_listbox_set_text(gmb_listbox_t*, const char*, int);
void gmb_listbox_sync(gmb_listbox_t*, int);
#include "gmb_theme_roles.h"    /* ruoli semantici del tema (STYLE "role=…") */
#include "gmb_anim.h"          /* motore di animazione tick-driven (CONTROL SET "anim") */
#include "gmb_ui_inspector.h"  /* overlay ui.inspector (albero dei controlli, costo frame) */
#include "gmb_ui_palette.h"    /* overlay comandi (Ctrl+K), esecuzione via GPM */
#include "gmb_a11y.h"          /* ui.reduce_motion: le animazioni diventano snap */
#include "gmb_tui_tbrowse.h"   /* gmb_browse_t (props CONTROL SET/GET TBROWSE) */
#ifdef GMB_GFX_SDL_PRESENT
#include "gmb_gfx_present.h"
#endif
/* Il MODALE (gmb_form_modal_open) usa active_page()/gmb_gfx_page_t anche con GMB_WITH_UI
 * SENZA SDL (build monolitica dei MiniTest): l'header serve sempre, non solo con SDL. */
#include "gmb_graphics_internal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <dirent.h>

/* ── UI OPZIONALE: riferimenti DEBOLI ──────────────────────────────────────────────────────────
 * FORM/READ usano i controlli TUI e il present grafico (SDL/Vulkan). In un eseguibile
 * TESTUALE quelle librerie non devono entrare nel link (SDL2/SDL2_ttf/MoltenVK = ~8 MB):
 * con riferimenti deboli gli oggetti UI non vengono trascinati dentro. Se l'UI non è linkata
 * le funzioni valgono NULL e si avvisa ESPLICITAMENTE (mai un no-op silenzioso). */
extern void gmb_gfx_drop_shadow_rounded(int,int,int,int,int,unsigned int,int,int);
#ifdef GMB_WITH_UI
#define GMB_UI_PRESENT(fn) 1
#else
#define GMB_UI_PRESENT(fn) 0
#endif
static void gmb_ui_missing_warn(void)
{
    static int warned;
    if (!warned) { warned = 1; fprintf(stderr, "[form] UI non inclusa in questa build: controlli TUI/ombra non disponibili.\n"); }
}

/* FORZATURA DEL REGISTRO (solo per test/harness C). L'emitter NON la imposta:
 * form_wants_form() legge GMB_GFX_SCREEN_ON() a ogni creazione (come le gambe
 * managed). Un tempo l'emitter C99 la callava prima del programma con lo stato
 * schermo iniziale (0) e fissava ogni programma grafico sul registry TUI.
 * `gmb_form_set_registry_forced(-1)` = nessuna forzatura (default). */
static int g_registry_forced = -1;   /* -1 = non forzato, 0 = TUI, 1 = FORM/PIXEL */
void gmb_form_set_registry_forced(int which) { g_registry_forced = which; }
static int form_wants_form(void)
{
    if (g_registry_forced >= 0) return g_registry_forced;
    return GMB_GFX_SCREEN_ON();
}


/* TUI flush (dichiarazione esplicita: evita di includere l'intero gmb_tui.h). */
extern void gmb_tui_screen_flush(void);

#define GMB_FORM_MAX_BUTTONS 32

typedef struct {
    gmb_control_t base;         /* base Control UNICA (geometry/visible/enabled/tab/eventi/handle) */
    char name[32], tag[32], tooltip[64];   /* proprietà base (VB) del Control */
    char label[64];
    gmb_form_cb cb;
    int hover, pressed;
    gmb_widget_style_t style;   /* default dal tema corrente al momento della creazione */
} gmb_form_btn_t;

static gmb_form_btn_t g_btns[GMB_FORM_MAX_BUTTONS];
static int g_nbtn = 0;
static int g_closed = 0;   /* headless / richiesta di chiusura */
static int g_dirty = 1;    /* ridisegna solo quando serve (niente repaint continuo) */
int gmb_form_layout_reflow(void);   /* vedi definizione (LAYOUT: EXPAND/ANCHOR/ALIGN) */
static int g_form_exclusive = 0;   /* il render del form non tocca la pagina (READ attivo) */
static int g_last_added = -1;      /* ultimo widget/bottone aggiunto (per STYLE) */
static int g_focus_wid = -1;       /* widget col focus (edit inline) */
static int g_read_mode = 0;        /* READ Clipper: Enter/ESC/Tab gestiti dal loop READ */
static int g_read_pending_key = 0;
void gmb_form_set_read_mode(int on) { g_read_mode = on; g_read_pending_key = 0; }
int  gmb_form_take_read_key(void) { int k = g_read_pending_key; g_read_pending_key = 0; return k; }
static int g_focus_btn = -1;       /* Control BUTTON con focus (SetFocus) */
static int g_last_click_btn = -1;   /* ultimo pulsante FORM cliccato (per READ) */
static int g_last_click_wid = -1;   /* ultimo widget FORM cliccato col mouse */
static int g_click_wid = -1; static long g_click_ms = 0; static int g_down_wid = -1; static int g_dragging = 0;
static int g_firing_control = -1;  /* controllo il cui evento sta scattando (per il thunk managed) */
static int g_firing_event = 0;    /* evento in corso */
static int g_last_mouse_event = 0; /* ultimo evento mouse globale (polling MOUSECLICKED/...) */
static int g_last_key_event = 0;   /* ultimo evento tastiera globale (polling KEYPRESSED) */

void gmb_form_set_exclusive(int on) { g_form_exclusive = on; }

/* ---- Widget pixel (checkbox/radio/track/dropdown/progress) ---- */
#define GMB_FORM_MAX_WIDGETS 256

static int grid_cell(const gmb_widget_t* wd, int r, int c, char* out, int cap);
static gmb_widget_t g_wid[GMB_FORM_MAX_WIDGETS];
static int g_nwid = 0;
static int g_last_handle = -1;   /* ID handle del controllo appena creato (widget=i, button=1000+i) */
static int g_last_is_tui = 0;    /* 1 = l'ultimo controllo creato vive nel registry TUI (handle 0..63) */

/* ── DAMAGE REGION / REPAINT INCREMENTALE ─────────────────────────────────────
 * Come in una UI toolkit vera: chi cambia si INVALIDA (rettangolo), e il frame
 * ridipinge SOLO i rettangoli sporchi — non tutta la pagina. Senza questo ogni
 * singolo cambiamento (hover, click, valore) ridisegnava l'intero schermo: con
 * 96 controlli e le ombre a 2x era la causa del "cambio scheda lentissimo".
 * `g_dam_full` = ridisegno totale (primo frame, cambio scala, CLS, resize). */
#define GMB_DAMAGE_MAX 64
typedef struct { int x, y, w, h; } gmb_dam_t;
static gmb_dam_t g_dam[GMB_DAMAGE_MAX];
static int g_ndam = 0;
static int g_dam_full = 1;
/* margine per ombre/glow: il rettangolo invalidato deve coprire l'ombra */
#define GMB_DAM_MARGIN 16

void gmb_form_invalidate_all(void) { g_dam_full = 1; g_ndam = 0; g_dirty = 1; }
int  gmb_form_damage_active(void) { return (g_dam_full || g_ndam > 0) ? 1 : 0; }
static int g_in_form_draw = 0;
int  gmb_form_in_form_draw(void) { return g_in_form_draw; }

void gmb_form_invalidate(int x, int y, int w, int h)
{
    if (w <= 0 || h <= 0) return;
    if (g_dam_full) return;                    /* già tutto sporco */
    x -= GMB_DAM_MARGIN; y -= GMB_DAM_MARGIN;
    w += 2 * GMB_DAM_MARGIN; h += 2 * GMB_DAM_MARGIN;
    int sw = GMB_GFX_SCREEN_W(), sh = GMB_GFX_SCREEN_H();
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (sw > 0 && x + w > sw) w = sw - x;
    if (sh > 0 && y + h > sh) h = sh - y;
    if (w <= 0 || h <= 0) return;
    for (int i = 0; i < g_ndam; i++)
    {
        gmb_dam_t* d = &g_dam[i];
        if (x < d->x + d->w && x + w > d->x && y < d->y + d->h && y + h > d->y)
        {
            int x2 = d->x + d->w, y2 = d->y + d->h;
            if (x < d->x) d->x = x;
            if (y < d->y) d->y = y;
            if (x + w > x2) x2 = x + w;
            if (y + h > y2) y2 = y + h;
            d->w = x2 - d->x; d->h = y2 - d->y;
            g_dirty = 1;
            return;
        }
    }
    if (g_ndam < GMB_DAMAGE_MAX) { g_dam[g_ndam].x = x; g_dam[g_ndam].y = y; g_dam[g_ndam].w = w; g_dam[g_ndam].h = h; g_ndam++; }
    else { gmb_form_invalidate_all(); return; }
    g_dirty = 1;
}

/* 1 se il rettangolo interseca la zona sporca (o se è tutto sporco). */
int gmb_form_damage_hits(int x, int y, int w, int h)
{
    if (g_dam_full) return 1;
    if (w <= 0 || h <= 0) return 1;
    for (int i = 0; i < g_ndam; i++)
    {
        const gmb_dam_t* d = &g_dam[i];
        if (x < d->x + d->w && x + w > d->x && y < d->y + d->h && y + h > d->y) return 1;
    }
    return 0;
}

/* ── MODALE VERO ─────────────────────────────────────────────────────────────
 * Un dialogo modale non è una card nella pagina: è un LIVELLO sopra il resto,
 * con velo (scrim), ombra, input catturato e nessun controllo sotto raggiungibile.
 * La pagina sotto viene salvata all'apertura: ogni frame si riparte da quella
 * copia pulita, così il velo non si somma a se stesso. */
static gmb_control_t* g_modal = NULL;
static uint32_t* g_modal_snap = NULL;
static int g_modal_sw = 0, g_modal_sh = 0;
static int g_skip_cls = 0;

int  gmb_form_modal_active(void)   { return g_modal ? 1 : 0; }
struct gmb_control* gmb_form_modal_control(void) { return g_modal; }

void gmb_form_modal_open(gmb_control_t* c)
{
    if (!c) return;
    gmb_gfx_page_t* p = active_page();
    g_modal = c;
    free(g_modal_snap); g_modal_snap = NULL; g_modal_sw = g_modal_sh = 0;
    if (p && p->pixels && p->w > 0 && p->h > 0)
    {
        size_t n = (size_t)p->w * (size_t)p->h;
        g_modal_snap = (uint32_t*)malloc(n * sizeof(uint32_t));
        if (g_modal_snap) { memcpy(g_modal_snap, p->pixels, n * sizeof(uint32_t)); g_modal_sw = p->w; g_modal_sh = p->h; }
    }
    gmb_form_invalidate_all();
}

void gmb_form_modal_close(void)
{
    if (!g_modal) return;
    /* Un dialogo modale non e. una card della pagina: alla chiusura torna nascosto. */
    g_modal->visible = 0;
    g_modal = NULL;
    free(g_modal_snap); g_modal_snap = NULL; g_modal_sw = g_modal_sh = 0;
    gmb_form_invalidate_all();
}

/* Riporta la pagina alla copia scattata all'apertura (senza velo). */
static void modal_restore(void)
{
    gmb_gfx_page_t* p = active_page();
    if (!p || !g_modal_snap || p->w != g_modal_sw || p->h != g_modal_sh) return;
    memcpy(p->pixels, g_modal_snap, (size_t)p->w * (size_t)p->h * sizeof(uint32_t));
}

/* Velo scuro semitrasparente su TUTTA la pagina (una volta per frame). */
static void modal_scrim(void)
{
    /* Velo: si OSCURA la pagina (moltiplicazione dei canali). Deterministico e senza
     * accumulo: si parte sempre dallo snapshot pulito. */
    gmb_gfx_dim_page(0.52f);
}

/* Disegna il dialogo modale SOPRA il velo, con ombra. */
static void modal_draw(void)
{
    if (!g_modal) return;
    gmb_control_t* c = g_modal;
    int x = (c->px_w > 0) ? c->px_x : c->x;
    int y = (c->px_h > 0) ? c->px_y : c->y;
    int w = (c->px_w > 0) ? c->px_w : c->width;
    int h = (c->px_h > 0) ? c->px_h : c->height;
    if (w <= 0 || h <= 0) return;
    gmb_gfx_drop_shadow(x + 4, y + 6, w, h, 0, 0x55000000u, 14);
    /* Base OPACA: un dialogo non deve far trasparire la pagina sotto (il tema
     * glass ha fill semitrasparente: sopra il velo il testo diventava illeggibile). */
    { gmb_widget_style_t st = gmb_widget_style_current();
      unsigned base = 0xFF000000u | (st.fill & 0xFFFFFFu);
      gmb_gfx_fill_rounded_rect(x, y, w, h, st.radius > 0 ? st.radius : 12, base); }
    if (c->draw_px_fn) c->draw_px_fn(c->user, c);
    else { gmb_gfx_fill_rounded_rect(x, y, w, h, 10, 0xFF1B2B45u); gmb_gfx_stroke_rounded_rect(x, y, w, h, 10, 0x60FFFFFFu); }
}


static void set_focus_wid(int i);
static const char* form_stristr(const char* h, const char* n)
{
    size_t nl = strlen(n);
    if (!nl) return h;
    for (; *h; h++) if (strncasecmp(h, n, nl) == 0) return h;
    return NULL;
}
static void apply_base_props(gmb_widget_t* wd, const char* spec, int idx);

/* ---- LAYOUT MANAGER: EXPAND/ANCHOR/ALIGN dei controlli FORM (percorso PIXEL) ----
 * Il rect e la finestra di riferimento sono in PIXEL (unità del form grafico). */
static int layout_form_win_w(void) { int w = GMB_GFX_SCREEN_W(); return w > 0 ? w : gmb_gfx_screen_width(); }
static int layout_form_win_h(void) { int h = GMB_GFX_SCREEN_H(); return h > 0 ? h : gmb_gfx_screen_height(); }

/* FLOW (WrapBox/Grid) nel percorso PIXEL: stesso solver del runtime condiviso
 * (`gmb_layout_flow_apply`), così TUI e grafica dispongono i figli allo stesso
 * modo. Il contenitore è un controllo con `flow=`; i figli hanno `group=<nome>`. */
static int form_flow_reflow(void)
{
    int moved = 0;
    for (int pass = 0; pass < 2; pass++) {
        int cnt = (pass == 0) ? g_nbtn : g_nwid;
        for (int a = 0; a < cnt; a++) {
            gmb_control_t* anc = (pass == 0) ? &g_btns[a].base : &g_wid[a].base;
            const char* aname = (pass == 0) ? g_btns[a].name : g_wid[a].name;
            if (!anc->layout_flow || !aname || !*aname) continue;
            struct gmb_control* kids[GMB_FORM_MAX_WIDGETS];
            int kn = 0;
            for (int i = 0; i < g_nbtn && kn < GMB_FORM_MAX_WIDGETS; i++)
                if (&g_btns[i].base != anc && g_btns[i].base.layout_group[0]
                    && strcmp(g_btns[i].base.layout_group, aname) == 0)
                    kids[kn++] = (struct gmb_control*)&g_btns[i].base;
            for (int i = 0; i < g_nwid && kn < GMB_FORM_MAX_WIDGETS; i++)
                if (&g_wid[i].base != anc && g_wid[i].base.layout_group[0]
                    && strcmp(g_wid[i].base.layout_group, aname) == 0)
                    kids[kn++] = (struct gmb_control*)&g_wid[i].base;
            moved += gmb_layout_flow_apply(kids, kn, anc->x, anc->y, anc->width, anc->height,
                                           anc->layout_flow, anc->layout_cols,
                                           anc->layout_gap, anc->layout_pad);
        }
    }
    return moved;
}

static void layout_apply_btn(gmb_form_btn_t* b, const gmb_layout_spec_t* ls)
{
    gmb_layout_configure((struct gmb_control*)&b->base, 0, ls, layout_form_win_w(), layout_form_win_h());
    if (ls->flow >= 0 || ls->has_group) form_flow_reflow();
}
static void layout_apply_wid(gmb_widget_t* wd, const gmb_layout_spec_t* ls)
{
    gmb_layout_configure((struct gmb_control*)&wd->base, 0, ls, layout_form_win_w(), layout_form_win_h());
    if (ls->flow >= 0 || ls->has_group) form_flow_reflow();
}

/* ---- ANIMAZIONE (classe C: solo stato + frame, nessun thread) -----------------
 * `CONTROL SET nome, "anim", 0, "left:300:400:out"`: anima una proprietà del rect
 * dal valore corrente al target in `ms`, con easing. Con `ui.reduce_motion` attivo
 * (o durata 0) il valore va SUBITO al target: stessa semantica, nessun movimento.
 * L'avanzamento è del frame (`gmb_anim_tick`), quindi non serve un secondo
 * esecutore e il worker GPM non viene mai bloccato. */
static int anim_round(double v) { return (int)(v >= 0.0 ? v + 0.5 : v - 0.5); }

static void ctrl_anim_start(gmb_control_t* c, int handle, int is_tui, const char* spec)
{
    if (!c || !spec) return;
    int prop, ms, easing; double to;
    if (!gmb_anim_parse_spec(spec, &prop, &to, &ms, &easing)) return;
    double from = (prop == GMB_ANIM_LEFT)   ? (double)c->x
                : (prop == GMB_ANIM_TOP)    ? (double)c->y
                : (prop == GMB_ANIM_WIDTH)  ? (double)c->width
                                            : (double)c->height;
    if (ms <= 0 || !gmb_a11y_motion() || from == to) {
        int v = anim_round(to);
        if (prop == GMB_ANIM_LEFT) c->x = v;
        else if (prop == GMB_ANIM_TOP) c->y = v;
        else if (prop == GMB_ANIM_WIDTH) c->width = v;
        else c->height = v;
        return;
    }
    gmb_anim_start(handle, is_tui, prop, from, to, ms, easing);
}

/* Applica al percorso PIXEL i valori correnti delle animazioni. Chiamata a ogni
 * frame da gmb_form_layout_reflow (dopo il reflow, così l'animazione vince). */
static void form_anim_apply(void)
{
    int n = gmb_anim_count();
    if (n <= 0) return;
    for (int i = 0; i < GMB_ANIM_MAX; i++) {
        int h, tui, prop, done; double v;
        if (!gmb_anim_get(i, &h, &tui, &prop, &done, &v) || tui) continue;
        gmb_control_t* c = NULL;
        for (int k = 0; k < g_nbtn && !c; k++) if (g_btns[k].base.handle == h) c = &g_btns[k].base;
        for (int k = 0; k < g_nwid && !c; k++) if (g_wid[k].base.handle == h) c = &g_wid[k].base;
        if (!c) { gmb_anim_forget(h, 0); continue; }
        int nv = anim_round(v);
        if (prop == GMB_ANIM_LEFT) c->x = nv;
        else if (prop == GMB_ANIM_TOP) c->y = nv;
        else if (prop == GMB_ANIM_WIDTH) c->width = nv;
        else c->height = nv;
        g_dirty = 1;
    }
}

/* ---- INSPECTOR (percorso PIXEL) ---------------------------------------------
 * Raccolta delle voci del FORM e pannello disegnato sopra tutto. Come nel
 * percorso TUI non è un controllo: nessun registro, nessun evento, nessun BASIC. */
static const char* form_widget_kind_name(int kind)
{
    switch (kind) {
        case W_CHECK:      return "CHECK";
        case W_RADIO:      return "RADIO";
        case W_TRACK:      return "TRACK";
        case W_DROPDOWN:   return "DROPDOWN";
        case W_PROGRESS:   return "PROGRESS";
        case W_TOGGLE:     return "TOGGLE";
        case W_SPINNER:    return "SPINNER";
        case W_STATUSBAR:  return "STATUSBAR";
        case W_TABS:       return "TABS";
        case W_LISTBOX:    return "LISTBOX";
        case W_COLORPICKER:return "COLORPCK";
        case W_DATE:       return "DATE";
        case W_GRID:       return "GRID";
        case W_FILE:       return "FILE";
        case W_TREE:       return "TREE";
        case W_MENUBAR:    return "MENUBAR";
        case W_TEXT:       return "TEXT";
        case W_CANVAS:     return "CANVAS";
        case W_IMAGE:      return "IMAGE";
        case W_IMAGEBUTTON:return "IMAGEBTN";
        case W_QR:         return "QR";
        case W_RICHTEXT:   return "RICHTEXT";
        case W_HALFBLOCK:  return "HALFBLOCK";
        case W_TILING:     return "TILING";
        case W_PANEL:      return "PANEL";
        case W_STAR:       return "STAR";
        case W_NUMERIC:    return "NUMERIC";
        case W_SCROLLBAR:  return "SCROLLBAR";
        default:           return "WIDGET";
    }
}

static int form_item_flags(gmb_control_t* c, int focused)
{
    int flags = 0;
    if (c->visible)  flags |= GMB_INSPECT_VISIBLE;
    if (c->enabled)  flags |= GMB_INSPECT_ENABLED;
    if (focused)     flags |= GMB_INSPECT_FOCUSED;
    if (c->layout_on) flags |= GMB_INSPECT_LAYOUT;
    if (c->layout_flow) flags |= GMB_INSPECT_FLOW;
    if (c->layout_group[0]) flags |= GMB_INSPECT_GROUP;
    if (gmb_anim_active_for(c->handle, 0)) flags |= GMB_INSPECT_ANIMATED;
    return flags;
}

static void form_inspector(void)
{
    if (!gmb_inspector_enabled()) return;
    gmb_inspector_reset();
    for (int i = 0; i < g_nbtn; i++) {
        gmb_control_t* c = &g_btns[i].base;
        const char* nm = g_btns[i].name[0] ? g_btns[i].name : g_btns[i].label;
        gmb_inspector_add(nm, "BUTTON", c->x, c->y, c->width, c->height,
                          form_item_flags(c, g_focus_btn == i), c->layout_cols);
    }
    for (int i = 0; i < g_nwid; i++) {
        gmb_control_t* c = &g_wid[i].base;
        const char* nm = g_wid[i].name[0] ? g_wid[i].name : g_wid[i].label;
        gmb_inspector_add(nm, form_widget_kind_name(g_wid[i].kind),
                          c->x, c->y, c->width, c->height,
                          form_item_flags(c, g_focus_wid == i), c->layout_cols);
    }
    gmb_inspector_draw_pixels();
}

/* VISTA TESTUALE — il modello resta aggiornato anche senza frame.
 *
 * Le righe di una LISTBOX in `mode=markdown|diff|plain` e il numero in `listcount`
 * nascono dal LAYOUT della vista, che dipende dalla larghezza del controllo. Il
 * frame lo fa a ogni giro, ma un programma lineare (o un MiniTest) legge con
 * `CONTROL GET … "listcount"` SUBITO DOPO `CONTROL SET … "text"`, senza aver mai
 * disegnato: prima restava 0 sulle gambe managed e su quella pixel. Qui la vista
 * viene riallineata con la larghezza corrente: `gmb_textview_layout` ricalcola
 * solo quando la larghezza cambia davvero, quindi è idempotente e a costo zero
 * sul percorso caldo. */
static void form_sync_textview(gmb_widget_t* w)
{
#ifdef GMB_WITH_UI
    if (w && w->base.ctrl_kind == GMB_CK_LISTBOX && w->tv && w->base.width > 0)
        gmb_listbox_sync((gmb_listbox_t*)w, w->base.width);
#else
    (void)w;   /* variante MINIMA: la vista testuale è dell'UI (niente GMB_WITH_UI) */
#endif
}

/* COMANDI (`Ctrl+K`): overlay sopra il frame. Il pump gira QUI, nel frame, mai nel
 * percorso del tasto: l'azione scelta viene eseguita come TASK del GPM. */
static void form_palette(void)
{
    if (!gmb_ui_palette_wired()) return;
    gmb_palette_note_frame();   /* d'ora in poi le azioni le esegue QUESTO frame */
    gmb_palette_pump();
    if (gmb_palette_is_open()) gmb_palette_draw_pixels();
}
/* Ricalcola il layout dei controlli FORM sulla dimensione CORRENTE della pagina.
 * Idempotente: la si può chiamare a ogni frame. Ritorna quanti controlli mossi. */
int gmb_form_layout_reflow(void)
{
    int n = 0, w = layout_form_win_w(), h = layout_form_win_h();
    if (w <= 0 || h <= 0) return 0;
    for (int i = 0; i < g_nbtn; i++)
        if (g_btns[i].base.layout_on && gmb_layout_reflow((struct gmb_control*)&g_btns[i].base, 0, w, h)) n++;
    for (int i = 0; i < g_nwid; i++)
        if (g_wid[i].base.layout_on && gmb_layout_reflow((struct gmb_control*)&g_wid[i].base, 0, w, h)) n++;
    n += form_flow_reflow();
    /* ANIMAZIONE: il valore animato vince sul reflow (l'animazione è una scelta
     * esplicita del programma). Avanza col tempo di parete del frame. */
    gmb_anim_tick();
    form_anim_apply();
    if (n) g_dirty = 1;
    return n;
}

/* WINDOW RESIZE w, h — porta la pagina LOGICA alla dimensione voluta su ENTRAMBI
 * i percorsi (pixel + celle) e riapplica subito il LAYOUT. Unico punto di verità:
 * l'emitter C e il P/Invoke delle gambe gestite chiamano questa, non le singole
 * resize, così i due percorsi non possono divergere. */
void gmb_window_resize(int w, int h)
{
    if (w <= 0 || h <= 0) return;
    gmb_gfx_resize_screen(w, h);
    { extern void gmb_tui_resize_screen(int, int); gmb_tui_resize_screen(w, h); }
    gmb_form_layout_reflow();
}

static void fire_ev(int widx, int ev);
/* ---- valore interno + coda eventi (pull) per le gambe gestite ---- */
static double wd_num(const gmb_widget_t* wd) { return wd->var ? *(wd->var) : wd->ival; }
static const char* wd_str(const gmb_widget_t* wd) { if (wd->strptr && ((gmb_string_t*)wd->strptr)->data) return ((gmb_string_t*)wd->strptr)->data; return wd->itext; }
static void wd_set_num(gmb_widget_t* wd, double v) { wd->ival = v; if (wd->var) *(wd->var) = v; }
static void wd_add_num(gmb_widget_t* wd, double d) { wd->ival += d; if (wd->var) *(wd->var) = wd->ival; }
static void wd_set_str(gmb_widget_t* wd, const char* s) { snprintf(wd->itext, sizeof(wd->itext), "%s", s ? s : ""); if (wd->strptr) *(gmb_string_t*)wd->strptr = gmb_string_alloc(wd->itext); }
#define GMB_FORM_EVQ 512
static int g_evq_ev[GMB_FORM_EVQ], g_evq_wid[GMB_FORM_EVQ];
static int g_evq_head = 0, g_evq_tail = 0;
int gmb_form_poll_event(int* ev, int* widx) {
    if (g_evq_head == g_evq_tail) return 0;
    if (ev) *ev = g_evq_ev[g_evq_head];
    if (widx) *widx = g_evq_wid[g_evq_head];
    g_evq_head = (g_evq_head + 1) % GMB_FORM_EVQ;
    return 1;
}

/* --- tree: percorso "a/b", ESEMPIO di nodo = item (intero path) ----------------- */
static int tree_depth(const char* p){ int d=0; for(const char* s=p; s&&*s; s++) if(*s=='/') d++; return d; }
static const char* tree_name(const char* p){ const char* s=strrchr(p,'/'); return s? s+1 : p; }
static int tree_pfx(const char* a, const char* b){ size_t la=strlen(a); return strncmp(a,b,la)==0 && (b[la]==0 || b[la]=='/'); }
static int tree_has_children(const gmb_widget_t* wd, int j){ for(int k=0;k<wd->nitems;k++){ if(k==j) continue; if(strlen(wd->items[k])>strlen(wd->items[j]) && tree_pfx(wd->items[j], wd->items[k])) return 1; } return 0; }
static int tree_hidden(const gmb_widget_t* wd, int j){ for(int k=0;k<wd->nitems;k++){ if(k==j) continue; if(strlen(wd->items[k])<strlen(wd->items[j]) && wd->tcol[k] && tree_pfx(wd->items[k], wd->items[j])) return 1; } return 0; }
static int tree_row_at(gmb_widget_t* wd, int ly, int rh){ if(rh<=0) return -1; int vr=ly/rh, seen=0; for(int j=0;j<wd->nitems;j++){ if(tree_hidden(wd,j)) continue; if(seen==vr) return j; seen++; } return -1; }

static void date_format(const char* fmt, int y, int m, int d, char* out, int cap)
{
    char f[16]; snprintf(f, sizeof(f), "%s", (fmt && *fmt) ? fmt : "dd/mm/yyyy");
    int j = 0;
    for (int i = 0; f[i] && j < cap - 1; ) {
        if (!strncmp(f + i, "yyyy", 4)) { j += snprintf(out + j, cap - j, "%04d", y); i += 4; }
        else if (!strncmp(f + i, "dd", 2)) { j += snprintf(out + j, cap - j, "%02d", d); i += 2; }
        else if (!strncmp(f + i, "mm", 2)) { j += snprintf(out + j, cap - j, "%02d", m); i += 2; }
        else out[j++] = f[i++];
    }
    out[j] = 0;
}
static void date_mask(const char* fmt, char* out, int cap)
{
    char f[16]; snprintf(f, sizeof(f), "%s", (fmt && *fmt) ? fmt : "dd/mm/yyyy");
    int j = 0;
    for (int i = 0; f[i] && j < cap - 1; i++) {
        char ch = f[i];
        if (ch == 'd' || ch == 'm' || ch == 'y') out[j++] = '_';
        else out[j++] = ch;
    }
    out[j] = 0;
}
static void date_mask_fill(gmb_widget_t* wd)
{
    date_mask(wd->dfmt, wd->dmask, sizeof(wd->dmask));
    char fv[32]; date_format(wd->dfmt, wd->sy, wd->sm, wd->sd, fv, sizeof(fv));
    for (int i = 0; wd->dmask[i] && fv[i]; i++) if (fv[i] >= '0' && fv[i] <= '9') wd->dmask[i] = fv[i];
    wd->dcur = 0;
}
static int date_dim(int y, int m);
static int date_mask_valid(const gmb_widget_t* wd)
{
    int dd = 0, mm = 0, yy = 0;
    const char* f = wd->dfmt;
    for (int i = 0; f[i]; ) {
        char ch = f[i];
        if (ch == 'd' || ch == 'm' || ch == 'y') {
            int j = i; while (f[j] == ch) j++;
            if (wd->dmask[i] == '_') return 0;
            int num = atoi(&wd->dmask[i]);
            if (ch == 'd') dd = num; else if (ch == 'm') mm = num; else yy = num;
            i = j;
        } else i++;
    }
    if (mm < 1 || mm > 12 || yy < 1) return 0;
    if (dd < 1 || dd > date_dim(yy, mm)) return 0;
    return 1;
}
static int date_mask_complete(const char* m) { for (const char* p = m; *p; p++) if (*p == '_') return 0; return 1; }
static void date_from_mask(gmb_widget_t* wd)
{
    int dd = 0, mm = 0, yy = 0;
    const char* f = wd->dfmt;
    for (int i = 0; f[i]; ) {
        char ch = f[i];
        if (ch == 'd' || ch == 'm' || ch == 'y') {
            int j = i; while (f[j] == ch) j++;
            int num = atoi(&wd->dmask[i]);   /* dmask[i..] è cifre (stessa posizione) */
            if (ch == 'd') dd = num; else if (ch == 'm') mm = num; else yy = num;
            i = j;
        } else i++;
    }
    if (dd < 1 || dd > 31 || mm < 1 || mm > 12) return;
    wd->sy = yy; wd->sm = mm; wd->sd = dd; wd->dy = yy; wd->dm = mm;
    char b[16]; snprintf(b, sizeof(b), "%04d-%02d-%02d", yy, mm, dd);
    wd_set_str(wd, b);
}
static int date_dim(int y, int m) { static const int d[] = {31,28,31,30,31,30,31,31,30,31,30,31}; if(m==2 && ((y%4==0&&y%100!=0)||y%400==0)) return 29; return d[m-1]; }
static int date_first_wday(int y, int m) { struct tm t; memset(&t,0,sizeof t); t.tm_year=y-1900; t.tm_mon=m-1; t.tm_mday=1; t.tm_hour=12; mktime(&t); return (t.tm_wday+6)%7; }

static int form_split_items(const char* items, char out[][256], int cap)
{
    int n = 0; const char* p = items ? items : "";
    while (*p && n < cap) {
        const char* s = p; while (*p && *p != '|') p++;
        int l = (int)(p - s); if (l > 255) l = 255;
        memcpy(out[n], s, (size_t)l); out[n][l] = 0; n++;
        if (*p == '|') p++;
    }
    return n;
}

void gmb_form_reset(void) { g_nbtn = 0; g_nwid = 0; g_closed = 0; g_dirty = 1; g_last_mouse_event = 0; g_last_key_event = 0; g_click_wid = -1; g_click_ms = 0; g_down_wid = -1; g_dragging = 0; g_last_click_btn = -1; gmb_form_opaque_cover_reset_stats(); }
int gmb_form_widget_count(void) { return g_nwid; }
int gmb_form_take_clicked_button(void) { int r = g_last_click_btn; g_last_click_btn = -1; return r; }
int gmb_form_take_clicked_widget(void) { int r = g_last_click_wid; g_last_click_wid = -1; return r; }
void gmb_form_truncate(int nwid, int nbtn)
{
    if (nwid >= 0 && nwid < g_nwid) g_nwid = nwid;
    if (nbtn >= 0 && nbtn < g_nbtn) g_nbtn = nbtn;
    if (g_focus_wid >= g_nwid) g_focus_wid = -1;
    g_last_click_wid = -1;
    g_dirty = 1;
}
void gmb_form_widget_set_caption(int i, const char* text)
{
    if (i >= 0 && i < g_nwid) { snprintf(g_wid[i].label, sizeof(g_wid[i].label), "%s", text ? text : ""); g_dirty = 1; }
}
void gmb_form_widget_set_visible(int i, int vis)
{
    if (i >= 0 && i < g_nwid) { g_wid[i].base.visible = vis ? 1 : 0; g_dirty = 1; }
}

int gmb_form_add_button(int x, int y, int w, int h, const char* label, gmb_form_cb cb)
{
    /* Dispatch polimorfico: in TEXT il bottone vive nel registry TUI (frame-driven).
     * Vale anche per i chiamanti C# (P/Invoke su questa funzione). */
    if (!form_wants_form())
    {
        extern gmb_control_t* gmb_tui_add_button(int, int, int, const char*);
        extern void gmb_tui_set_event_id(int, int, gmb_tui_cb);
        gmb_control_t* c = gmb_tui_add_button(x, y, w, label);
        if (!c) return -1;
        if (cb) gmb_tui_set_event_id(c->handle, GMB_EV_CLICK, (gmb_tui_cb)cb);
        gmb_form_note_handle(c->handle);
        return c->handle;
    }
    if (g_nbtn >= GMB_FORM_MAX_BUTTONS) return -1;
    gmb_form_btn_t* b = &g_btns[g_nbtn];
    b->base.x = x; b->base.y = y; b->base.width = w; b->base.height = h;
    b->cb = cb; b->hover = 0; b->pressed = 0; b->base.enabled = 1; b->base.visible = 1; b->base.tab_stop = 1;
    b->name[0] = b->tag[0] = b->tooltip[0] = 0;
    b->style = gmb_widget_style_current();
    snprintf(b->label, sizeof(b->label), "%s", label ? label : "");
    g_dirty = 1;
    g_last_handle = 1000 + g_nbtn;   /* handle bottone (spazio distinto dai widget) */
    g_last_is_tui = 0;               /* l'ultimo controllo creato è un FORM button */
    b->base.handle = 1000 + g_nbtn;  /* base Control: handle univoco */
    return g_nbtn++;
}

/* Factory polimorfica BUTTON: TEXT -> registry TUI (non bloccante, frame-driven),
 * GRAPHICS -> registry form. Stesso verbo, stesso handle unificato. */
int gmb_control_add_button(int x, int y, int w, int h, const char* label, gmb_form_cb cb)
{
    if (!form_wants_form())
    {
        extern gmb_control_t* gmb_tui_add_button(int, int, int, const char*);
        extern void gmb_tui_set_event_id(int, int, gmb_tui_cb);
        gmb_control_t* c = gmb_tui_add_button(x, y, w, label);
        if (!c) return -1;
        if (cb) gmb_tui_set_event_id(c->handle, GMB_EV_CLICK, (gmb_tui_cb)cb);
        gmb_form_note_handle(c->handle);
        return c->handle;
    }
    return gmb_form_add_button(x, y, w, h, label, cb);
}

/* Factory polimorfica CHECKBOX: TEXT -> registry TUI (+ bind INTO), GRAPHICS -> form. */
int gmb_control_add_checkbox(int x, int y, int w, const char* label, double* var)
{
    if (!form_wants_form())
    {
        extern gmb_control_t* gmb_tui_add_checkbox(int, int, int, const char*);
        extern void gmb_tui_bind_value(int, double*);
        gmb_control_t* c = gmb_tui_add_checkbox(x, y, w, label);
        if (!c) return -1;
        if (var) gmb_tui_bind_value(c->handle, var);
        gmb_form_note_handle(c->handle);
        return c->handle;
    }
    return gmb_form_add_checkbox(x, y, label, var);
}

/* Factory polimorfica TOGGLE: TEXT -> registry TUI (+ bind INTO), GRAPHICS -> form. */
int gmb_control_add_toggle(int x, int y, int w, const char* label, double* var)
{
    if (!form_wants_form())
    {
        extern gmb_control_t* gmb_tui_add_toggle(int, int, int, const char*);
        extern void gmb_tui_bind_value(int, double*);
        gmb_control_t* c = gmb_tui_add_toggle(x, y, w, label);
        if (!c) return -1;
        if (var) gmb_tui_bind_value(c->handle, var);
        gmb_form_note_handle(c->handle);
        return c->handle;
    }
    return gmb_form_add_toggle(x, y, label, var);
}


/* ---- Factory polimorfiche (TEXT -> registry TUI + bind INTO; GRAPHICS -> form) ---- */
extern gmb_control_t* gmb_tui_add_radiogroup(int, int, int, int, const char*);
extern gmb_control_t* gmb_tui_add_listbox(int, int, int, int, const char*);
extern gmb_control_t* gmb_tui_add_combobox(int, int, int, const char*);
extern gmb_control_t* gmb_tui_add_numericupdown(int, int, int, int, int, int);
extern gmb_control_t* gmb_tui_add_starrating(int, int, int, int, int);
extern gmb_control_t* gmb_tui_add_scrollbar(int, int, int, int, int, int);
extern void gmb_tui_bind_value(int, double*);

int gmb_control_add_radio(int x, int y, int w, const char* items, double* var)
{
    if (!form_wants_form())
    {
        gmb_control_t* c = gmb_tui_add_radiogroup(x, y, w, 1, items);
        if (!c) return -1;
        if (var) gmb_tui_bind_value(c->handle, var);
        gmb_form_note_handle(c->handle);
        return c->handle;
    }
    return gmb_form_add_radio(x, y, items, var);
}

int gmb_control_add_listbox(int x, int y, int w, int h, const char* items, double* var)
{
    if (!form_wants_form())
    {
        gmb_control_t* c = gmb_tui_add_listbox(x, y, w, h, items);
        if (!c) return -1;
        if (var) gmb_tui_bind_value(c->handle, var);
        gmb_form_note_handle(c->handle);
        g_last_is_tui = 0;   /* handle TUI (0..63) ≠ spazi dei widget: evita la collisione */
        return c->handle;
    }
    return gmb_form_add_listbox(x, y, w, h, items, var);
}

int gmb_control_add_combobox(int x, int y, int w, const char* items, double* var)
{
    if (!form_wants_form())
    {
        gmb_control_t* c = gmb_tui_add_combobox(x, y, w, items);
        if (!c) return -1;
        if (var) gmb_tui_bind_value(c->handle, var);
        gmb_form_note_handle(c->handle);
        return c->handle;
    }
    return gmb_form_add_dropdown(x, y, w, items, var);
}

int gmb_control_add_numericupdown(int x, int y, int w, double mn, double mx, double step, double* var)
{
    if (!form_wants_form())
    {
        gmb_control_t* c = gmb_tui_add_numericupdown(x, y, w, (int)mn, (int)mx, (int)(var ? *var : mn));
        if (!c) return -1;
        if (var) gmb_tui_bind_value(c->handle, var);
        gmb_form_note_handle(c->handle);
        return c->handle;
    }
    return gmb_form_add_spinner(x, y, w, mn, mx, step, var);
}

int gmb_control_add_starrating(int x, int y, int w, int mx, int val, double* var)
{
    gmb_control_t* c = gmb_tui_add_starrating(x, y, w, mx, val);
    if (!c) return -1;
    if (var) gmb_tui_bind_value(c->handle, var);
    gmb_form_note_handle(c->handle);
    return c->handle;
}

int gmb_control_add_scrollbar(int x, int y, int len, int mn, int mx, int val, double* var)
{
    gmb_control_t* c = gmb_tui_add_scrollbar(x, y, len, mn, mx, val);
    if (!c) return -1;
    if (var) gmb_tui_bind_value(c->handle, var);
    gmb_form_note_handle(c->handle);
    return c->handle;
}


int gmb_control_add_grid(int x, int y, int w, int h, const char* headers, const char* data, double* var)
{
    if (!form_wants_form())
    {
        extern gmb_control_t* gmb_tui_add_grid(int, int, int, int, int, const char*);
        extern void gmb_tui_bind_value(int, double*);
        int ncols = 1; for (const char* q = headers; q && *q; q++) if (*q == (char)124) ncols++;
        gmb_control_t* c = gmb_tui_add_grid(x, y, w, h, ncols, data);
        if (!c) return -1;
        if (var) gmb_tui_bind_value(c->handle, var);
        gmb_form_note_handle(c->handle);
        return c->handle;
    }
    return gmb_form_add_grid(x, y, w, h, headers, data, var);
}

int gmb_control_add_tree(int x, int y, int w, int h, const char* items, double* var)
{
    if (!form_wants_form())
    {
        extern gmb_control_t* gmb_tui_add_treeview(int, int, int, int, const char*);
        extern void gmb_tui_bind_value(int, double*);
        gmb_control_t* c = gmb_tui_add_treeview(x, y, w, h, items);
        if (!c) return -1;
        if (var) gmb_tui_bind_value(c->handle, var);
        gmb_form_note_handle(c->handle);
        return c->handle;
    }
    return gmb_form_add_tree(x, y, w, h, items, var);
}

int gmb_control_add_tab(int x, int y, int w, const char* items, double* var)
{
    if (!form_wants_form())
    {
        extern gmb_control_t* gmb_tui_add_tab(int, int, int, const char*);
        extern void gmb_tui_bind_value(int, double*);
        gmb_control_t* c = gmb_tui_add_tab(x, y, w, items);
        if (!c) return -1;
        if (var) gmb_tui_bind_value(c->handle, var);
        gmb_form_note_handle(c->handle);
        return c->handle;
    }
    return gmb_form_add_tabs(x, y, items, var);
}

int gmb_control_add_colorpicker(int x, int y, int w, const char* palette, double* var)
{
    if (!form_wants_form())
    {
        extern gmb_control_t* gmb_tui_add_colorpicker(int, int, int, int);
        extern void gmb_tui_bind_value(int, double*);
        gmb_control_t* c = gmb_tui_add_colorpicker(x, y, w, 8);
        if (!c) return -1;
        if (var) gmb_tui_bind_value(c->handle, var);
        gmb_form_note_handle(c->handle);
        return c->handle;
    }
    /* Grafica: widget PIXEL con la palette (default 8 colori). */
    return gmb_form_add_colorpicker(x, y, palette, var);
}

int gmb_form_closed(void)
{
#ifdef GMB_GFX_SDL_PRESENT
    if (GMB_GFX_SHOULD_QUIT()) return 1;
#endif
    return g_closed;
}

void gmb_form_request_close(void)
{
    /* Solo flag interno: chiude il loop (gmb_form_closed()). NON si chiama SDL da
     * qui (il worker non tocca SDL, regola GPM); la finestra si chiude allo shutdown. */
    g_closed = 1;
}

void gmb_form_clear_close(void) { g_closed = 0; }

int gmb_form_button_count(void) { return g_nbtn; }

/* Colore per le API che usano resolve_color (line/draw_text): flag RGB, senza segno.
 * (Passare 0xFFRRGGBB diretto = int NEGATIVO -> resolve_color lo tratta come "fg".) */
#define GFX_RGB(c) ((int)(GMB_GFX_RGB_FLAG | ((unsigned)(c) & 0xFFFFFFu)))

/* Luminanza/contiguita' colore per scegliere un riempimento che si stacchi dalla traccia. */
static int pix_lum(unsigned c)
{
    int r = (int)((c >> 16) & 0xFF), g = (int)((c >> 8) & 0xFF), b = (int)(c & 0xFF);
    return (r * 30 + g * 59 + b * 11) / 100;
}
static int pix_close(unsigned a, unsigned b)
{
    int dr = (int)((a >> 16) & 0xFF) - (int)((b >> 16) & 0xFF);
    int dg = (int)((a >> 8) & 0xFF) - (int)((b >> 8) & 0xFF);
    int db = (int)(a & 0xFF) - (int)(b & 0xFF);
    return dr * dr + dg * dg + db * db < 2500;
}


/* ---- Ricetta "soft UI": pillole, ombre morbide, accento ---- */
static int ui_soft(const gmb_widget_style_t* s) { return s->shape == 1 && s->radius >= 12; }
static unsigned ui_tint(unsigned c, unsigned a) { return (c & 0xFFFFFFu) | ((a & 0xFFu) << 24); }
static unsigned ui_accent(const gmb_widget_style_t* s) { return (s->accent & 0xFFFFFFu) ? s->accent : s->fill_press; }
static unsigned ui_card(const gmb_widget_style_t* s) { return s->skin == 2 ? s->fill : 0xFFFFFFFFu; }
static void ui_fill_accent(int x, int y, int w, int h, int r, const gmb_widget_style_t* s)
{
    if (s->skin != 0 && (s->grad_a & 0xFFFFFFu) && (s->grad_b & 0xFFFFFFu))
        GMB_GFX_FILL_RGRADIENT(x, y, w, h, r, s->grad_a, s->grad_b);
    else
        GMB_GFX_FILL_RRECT(x, y, w, h, r, ui_accent(s));
}
static void ui_fill_card(int x, int y, int w, int h, int r, const gmb_widget_style_t* s)
{
    GMB_GFX_FILL_RRECT(x, y, w, h, r, ui_card(s));
    GMB_GFX_STROKE_RRECT(x, y, w, h, r, s->border);
}

static void ui_soft_shadow(int x, int y, int w, int h, int r)
{
    if (w <= 0 || h <= 0) return;
    /* Ombra PROPORZIONATA all'elemento: sui campi bassi deve restare discreta. */
    /* Elementi bassi (campi): ombra corta e tenue; card grandi: piu' ampia. */
#ifdef GMB_WITH_UI
    { int blur2 = h <= 80 ? 4 : 10;
      gmb_gfx_drop_shadow_rounded(x, y, w, h, 1, ui_tint(0x000000u, 0x14u), r, blur2);
      if (h <= 80) return; }
#else
    (void)ui_tint; (void)r;
    if (h <= 80) return;
#endif
    int rh = r; if (rh > h / 3) rh = h / 3; if (rh < 2) rh = 2;
    int off = rh / 3; if (off < 1) off = 1; if (off > 4) off = 4;
    GMB_GFX_DROP_SHADOW(x, y, w, h, off, ui_tint(0x000000u, 0x16u), rh);
}

/* ---- Parsing colore ---- */
static int hx(char c) { if (c>='0'&&c<='9') return c-'0'; if (c>='a'&&c<='f') return c-'a'+10; if (c>='A'&&c<='F') return c-'A'+10; return -1; }
static unsigned int parse_color(const char* t)
{
    if (!t || !*t) return 0;
    if (t[0] == '#') {
        size_t n = strlen(t + 1);
        unsigned int v = (unsigned int)strtoul(t + 1, NULL, 16);
        if (n >= 8) return v;                       /* #AARRGGBB */
        if (n == 6) return 0xFF000000u | (v & 0xFFFFFFu);
        if (n == 3) { int r=hx(t[1]),g=hx(t[2]),b=hx(t[3]); if(r<0||g<0||b<0)return 0; return 0xFF000000u|(r*17<<16)|(g*17<<8)|(b*17); }
        return 0;
    }
    if (!strcasecmp(t, "white"))   return 0xFFFFFFFFu;
    if (!strcasecmp(t, "black"))   return 0xFF000000u;
    if (!strcasecmp(t, "red"))     return 0xFFFF0000u;
    if (!strcasecmp(t, "green"))   return 0xFF00C000u;
    if (!strcasecmp(t, "blue"))    return 0xFF3060FFu;
    if (!strcasecmp(t, "gray") || !strcasecmp(t, "grey")) return 0xFF808080u;
    if (!strcasecmp(t, "silver"))  return 0xFFC0C0C0u;
    if (!strcasecmp(t, "none") || !strcasecmp(t, "transparent")) return 0;
    { int r=0,g=0,b=0; if (sscanf(t, "%d,%d,%d", &r,&g,&b) >= 3)
        return 0xFF000000u | ((unsigned)(r&255)<<16) | ((unsigned)(g&255)<<8) | (unsigned)(b&255); }
    return 0;
}

/* Applica uno stile CSS-like ai default. Token separati da spazio: key | key=value. */
/* Applica SOLO le chiavi dell'area vista testuale (`mode=`/`virtual=`) a un widget:
 * lo STYLE di un controllo PIXEL passa anche di qui, così `LISTBOX … STYLE "mode=diff"`
 * vale identicamente nei due percorsi (TUI e FORM/ombra). */
static void style_apply_view_mode(gmb_widget_t* w, const char* spec)
{
    if (!w || !spec || w->base.ctrl_kind != GMB_CK_LISTBOX) return;
    if (!strcasestr(spec, "mode=") && !strcasestr(spec, "virtual=")) return;
    int nm = gmb_textview_style_mode(spec, w->tv_mode);
    if (nm == w->tv_mode) return;
#ifdef GMB_WITH_UI
    const char* keep = w->tv ? gmb_textview_source_text((gmb_textview_t*)w->tv) : NULL;
    gmb_listbox_set_text((gmb_listbox_t*)w, keep, nm);
#else
    (void)0;   /* variante MINIMA: vista testuale dell'UI (niente GMB_WITH_UI) */
#endif
    w->tv_mode = nm;
}

static void style_apply(gmb_widget_style_t* s, const char* spec)
{
    if (!spec || !*spec) return;
    char buf[512]; snprintf(buf, sizeof(buf), "%s", spec);
    char* save = NULL;
    for (char* tok = strtok_r(buf, " ", &save); tok; tok = strtok_r(NULL, " ", &save)) {
        char key[64] = ""; const char* val = "";
        char* eq = strchr(tok, '=');
        if (eq) { size_t kl = (size_t)(eq - tok); if (kl > 63) kl = 63; memcpy(key, tok, kl); key[kl] = 0; val = eq + 1; }
        else snprintf(key, sizeof(key), "%s", tok);

        if      (!strcasecmp(key,"primary")) { /* primario = accento del tema */
            unsigned a = (s->accent & 0xFFFFFFu) ? s->accent : s->fill_press;
            s->fill = (a & 0xFFFFFFu) | (0xFFu << 24); s->fill_hover = s->fill; s->fill_press = s->fill;
            s->text = 0xFFFFFFFFu;
        }
        else if (!strcasecmp(key,"flat"))      { s->shape = 0; s->radius = 0; }
        else if (!strcasecmp(key,"rounded"))   { s->shape = 1; if (s->radius <= 0) s->radius = 6; }
        else if (!strcasecmp(key,"radius"))    { s->shape = 1; s->radius = atoi(val); }
        else if (!strcasecmp(key,"shadow"))    { s->shadow_on = 1; if (*val) { int dx=0,dy=0; if (sscanf(val,"%d,%d",&dx,&dy)==2){s->shadow_dx=dx;s->shadow_dy=dy;} } }
        else if (!strcasecmp(key,"softshadow")){ s->shadow_on = 1; s->shadow_soft = 1; }
        else if (!strcasecmp(key,"noshadow"))  { s->shadow_on = 0; }
        else if (!strcasecmp(key,"raised"))    { s->bevel = 1; }
        else if (!strcasecmp(key,"sunken"))    { s->bevel = -1; }
        else if (!strcasecmp(key,"bevel"))     { s->bevel = 1; if (*val) s->bevel_depth = atoi(val); }
        else if (!strcasecmp(key,"emboss") || !strcasecmp(key,"embossed")) { s->emboss = 1; }
        else if (!strcasecmp(key,"noemboss"))  { s->emboss = 0; }
        else if (!strcasecmp(key,"gloss") || !strcasecmp(key,"glossy")) { s->gloss = 1; }
        else if (!strcasecmp(key,"nogloss"))   { s->gloss = 0; }
        else if (!strcasecmp(key,"gradient"))  { s->gradient_on = 1; if (*val) { char a[32]="",b[32]=""; if (sscanf(val,"%31[^,],%31s",a,b)==2){s->grad_top=parse_color(a);s->grad_bottom=parse_color(b);} } }
        else if (!strcasecmp(key,"nogradient")){ s->gradient_on = 0; }
        else if (!strcasecmp(key,"head"))      { s->head_bg = parse_color(val); }
        else if (!strcasecmp(key,"headfg"))    { s->head_fg = parse_color(val); }
        else if (!strcasecmp(key,"rowh"))      { s->row_h = atoi(val); }
        else if (!strcasecmp(key,"pad"))       { s->pad = atoi(val); }
        else if (!strcasecmp(key,"today"))     { s->today_bg = parse_color(val); }
        else if (!strcasecmp(key,"todayfg"))   { s->today_fg = parse_color(val); }
        else if (!strcasecmp(key,"sel"))       { s->sel_bg = parse_color(val); }
        else if (!strcasecmp(key,"selfg"))     { s->sel_fg = parse_color(val); }
        else if (!strcasecmp(key,"glow"))      { s->glow_on = 1; if (*val) s->glow = parse_color(val); }
        else if (!strcasecmp(key,"noglow"))    { s->glow_on = 0; }
        else if (!strcasecmp(key,"bg"))        { s->fill = parse_color(val); }
        else if (!strcasecmp(key,"hover"))     { s->fill_hover = parse_color(val); }
        else if (!strcasecmp(key,"press"))     { s->fill_press = parse_color(val); }
        else if (!strcasecmp(key,"disabled"))  { s->fill_disabled = parse_color(val); }
        else if (!strcasecmp(key,"fg") || !strcasecmp(key,"text")) { s->text = parse_color(val); }
        else if (!strcasecmp(key,"border"))    { int w=1; char c[32]=""; if (sscanf(val,"%d,%31s",&w,c)==2){ s->border_w=w; s->border=parse_color(c); } else if (*val) { s->border_w=1; s->border=parse_color(val); } }
        else if (!strcasecmp(key,"role") || !strcasecmp(key,"tone")) {
            /* Ruolo semantico nel percorso PIXEL: stessa semantica dello STYLE TUI
             * (gmb_theme_roles.h). Colori derivati dal tema corrente; forma, ombre,
             * raggi e gradienti già scelti restano quelli del widget. */
            int rl = gmb_theme_role_parse(val);
            if (rl > 0) { gmb_theme_t th = gmb_ui_theme(); gmb_theme_apply_role_px(s, &th, rl); }
        }
        else if (!strcasecmp(key,"font")) {
            const char* comma = strchr(val, ',');
            if (comma) {
                size_t pl = (size_t)(comma - val);
                if (pl >= sizeof(s->font_path)) pl = sizeof(s->font_path) - 1;
                memcpy(s->font_path, val, pl); s->font_path[pl] = 0;
                s->font_size = atoi(comma + 1);
            } else if (*val && isdigit((unsigned char)*val)) {
                s->font_size = atoi(val);            /* solo dimensione: "font=34" */
            } else snprintf(s->font_path, sizeof(s->font_path), "%s", val);
            if (s->font_path[0] == '"') { memmove(s->font_path, s->font_path + 1, strlen(s->font_path)); size_t l = strlen(s->font_path); if (l && s->font_path[l-1] == '"') s->font_path[l-1] = 0; }
        }
    }
}

static void fill_rect_style(int x,int y,int w,int h,unsigned int rgba) { GMB_GFX_LINE(x,y,x+w-1,y+h-1,GFX_RGB(rgba),"BF"); }
static void border_rect_style(int x,int y,int w,int h,unsigned int rgba) { GMB_GFX_LINE(x,y,x+w-1,y+h-1,GFX_RGB(rgba),"B"); }

/* Superficie di uno stato del puntatore. Il colore viene dal tema; se il tema non
 * distingue lo stato dal riposo (default turbovision: fill_hover == fill_press ==
 * fill) o usa lo STESSO colore per hover e press (qbasic: 008080), si deriva la
 * stessa tinta: piu' chiara per hover, piu' scura per press. Cambia SOLO il colore
 * dello stato: il disegno a riposo resta quello del tema e chi usa fill_hover come
 * tinta normale (spinner, tabs, halfblock) non cambia. */
static unsigned state_shade(unsigned c, int lighter)
{
    int a = (int)((c >> 24) & 0xFFu);
    int r = (int)((c >> 16) & 0xFFu), g = (int)((c >> 8) & 0xFFu), b = (int)(c & 0xFFu);
    if (lighter)
    { r += (255 - r) * 26 / 100; g += (255 - g) * 26 / 100; b += (255 - b) * 26 / 100; }
    else
    { r -= r * 26 / 100; g -= g * 26 / 100; b -= b * 26 / 100; }
    return ((unsigned)a << 24) | ((unsigned)r << 16) | ((unsigned)g << 8) | (unsigned)b;
}

/* Fondo per lo stato del puntatore: fill_press se premuto, altrimenti fill_hover.
 * `base` e' il fill a riposo: se il tema non distingue lo stato (dal riposo o fra
 * hover e press) si deriva la tinta del tema. */
static unsigned state_fill(unsigned base, unsigned hover, unsigned press, int pressed)
{
    unsigned themed = pressed ? press : hover;
    if (((themed ^ base) & 0xFFFFFFu) == 0 || ((hover ^ press) & 0xFFFFFFu) == 0)
        return state_shade(themed, !pressed);
    return themed;
}

/* Disegna UN bottone (tutti gli effetti). sc = render scale (layout logico). */
static void draw_button_body(gmb_form_btn_t* b, float sc)
{
    {   /* centratura sempre corretta: usa la scala CORRENTE, non quella passata (puo' essere stale) */
        sc = GMB_GFX_RENDER_SCALE(); if (sc <= 0.0f) sc = 1.0f;
        gmb_widget_style_t* s = &b->style;
        int x = b->base.x, y = b->base.y, w = b->base.width, h = b->base.height;
        unsigned int fill = !b->base.enabled ? s->fill_disabled
                          : ((b->pressed || b->hover)
                             ? state_fill(s->fill, s->fill_hover, s->fill_press, b->pressed != 0)
                             : s->fill);
        unsigned int tcol = b->base.enabled ? s->text : s->text_disabled;
        int rounded = (s->shape == 1);
        /* SOFT UI: i bottoni sono PILLOLE (radius = h/2). */
        int rad = s->radius;
        if (rounded && rad >= 12) { rad = h / 2; if (rad > 26) rad = 26; }

        /* Font per-bottone (default del tema = 0 -> font corrente). Salvato e RIPRISTINATO:
         * senza ripristino il font del bottone restava attivo per tutti i controlli
         * disegnati dopo (testo enorme/piccolo a caso). */
        char prev_font[256]; int prev_size = 0, restore_font = 0;
        if (s->font_size > 0) {
            const char* fp = s->font_path[0] ? s->font_path : GMB_GFX_FONT_PATH();
            const char* cp = GMB_GFX_FONT_PATH();
            snprintf(prev_font, sizeof(prev_font), "%s", (cp && *cp) ? cp : "");
            prev_size = gmb_gfx_font_logical_size();
            GMB_GFX_FONT(fp, s->font_size);
            restore_font = 1;
        }
        int th = (int)(GMB_GFX_TEXT_H() / sc + 0.5f); if (th <= 0) th = 14;

        /* 1) ombra PROPORZIONATA (blur reale). Prima, sui temi non "soft", era una
         * COPIA NERA dura offsettata della stessa dimensione: si vedeva come un
         * rettangolo scuro dietro al bottone ("ombra sbagliata"). */
        if (s->shadow_on) {
#ifdef GMB_WITH_UI
            int blur = (h <= 60) ? 4 : 8;
            gmb_gfx_drop_shadow_rounded(x, y, w, h, 1,
                                        ui_tint(0x000000u, s->shadow_soft ? 0x20u : 0x16u),
                                        rounded ? rad : 0, blur);
#else
            int layers = s->shadow_soft ? 3 : 2;
            for (int L = layers; L >= 1; L--) {
                unsigned int sh = s->shadow;
                unsigned a = ((sh >> 24) & 0xFF) / (unsigned)(L + 1);
                sh = (a << 24) | (sh & 0xFFFFFFu);
                int sx = x + s->shadow_dx + (L - 1), sy = y + s->shadow_dy + (L - 1);
                if (rounded) GMB_GFX_FILL_RRECT(sx, sy, w, h, rad, sh); else fill_rect_style(sx, sy, w, h, sh);
            }
#endif
        }
        /* 2) glow (anello esterno). */
        if (s->glow_on) {
            for (int g = s->bevel_depth + 2; g >= 1; g--) {
                unsigned int col = s->glow;
                int xx = x - g, yy = y - g, ww = w + 2 * g, hh = h + 2 * g;
                if (rounded) GMB_GFX_STROKE_RRECT(xx, yy, ww, hh, s->radius + g, col);
                else         border_rect_style(xx, yy, ww, hh, col);
            }
        }
        /* 3) riempimento (gradient se flat, altrimenti pieno). */
        if (s->gradient_on && !rounded) GMB_GFX_GRADIENT_RECT(x, y, w, h, s->grad_top, s->grad_bottom, 1);
        else if (rounded)               GMB_GFX_FILL_RRECT(x, y, w, h, rad, s->gradient_on ? s->grad_top : fill);
        else                            fill_rect_style(x, y, w, h, fill);

        /* 3b) GLOSS: riflesso BIANCO TRASLUCIDO che sfuma nel pieno (alpha-blend reale),
         * non un blocco di colore più chiaro: la tinta del riflesso non dipende dal fill,
         * quindi funziona su qualunque colore (navy, accent, grigio) e non crea scalini. */
        if (s->gloss) {
            gmb_gfx_fill_rounded_gradient(x, y, w, h, rounded ? rad : 0, 0x50FFFFFFu, 0x00FFFFFFu);
            int rr2 = rounded ? rad : 0;   /* filo di luce sul bordo alto */
            if (w > 2 * rr2 + 6)
                GMB_GFX_LINE(x + rr2, y + 1, x + w - 1 - rr2, y + 1, GFX_RGB(0x38FFFFFFu), "");
        }
        /* 4) bevel 3D (raised/sunken): luci/ombre sui bordi. */
        if (s->bevel != 0) {
            int d = s->bevel_depth > 0 ? s->bevel_depth : 1;
            int up = (s->bevel > 0);
            unsigned int lt = up ? s->bevel_light : s->bevel_dark;
            unsigned int dk = up ? s->bevel_dark : s->bevel_light;
            for (int k = 0; k < d; k++) {
                /* alto+sinistra */
                GMB_GFX_LINE(x + k, y + k, x + w - 1 - k, y + k, GFX_RGB(lt), "");
                GMB_GFX_LINE(x + k, y + k, x + k, y + h - 1 - k, GFX_RGB(lt), "");
                /* basso+destra */
                GMB_GFX_LINE(x + k, y + h - 1 - k, x + w - 1 - k, y + h - 1 - k, GFX_RGB(dk), "");
                GMB_GFX_LINE(x + w - 1 - k, y + k, x + w - 1 - k, y + h - 1 - k, GFX_RGB(dk), "");
            }
        }
        /* 5) bordo. */
        if (s->border_w > 0) {
            if (rounded) GMB_GFX_STROKE_RRECT(x, y, w, h, rad, s->border);
            else         border_rect_style(x, y, w, h, s->border);
        }
        /* 6) testo (emboss = incisione: ombra chiara sotto, testo sopra). */
        int tx = x + w / 2, ty = y + (h - th) / 2;
        if (s->emboss) {
            GMB_GFX_DRAW_TEXT(b->label, tx + 1, ty + 1, 1, GFX_RGB(s->bevel_light & 0xFFFFFFu ? s->bevel_light : 0x40FFFFFFu));
            GMB_GFX_DRAW_TEXT(b->label, tx - 1, ty - 1, 1, GFX_RGB(s->bevel_dark & 0xFFFFFFu ? s->bevel_dark : 0x80000000u));
        }
        GMB_GFX_DRAW_TEXT(b->label, tx, ty, 1, GFX_RGB(tcol));
        if (restore_font && prev_font[0]) GMB_GFX_FONT(prev_font, prev_size > 0 ? prev_size : 14);
    }
}

static void grid_sort(gmb_widget_t* wd, int col)
{
    if (wd->gsort_col == col) wd->gsort_dir = !wd->gsort_dir; else { wd->gsort_col = col; wd->gsort_dir = 0; }
    for (int i = 0; i < wd->gnr; i++) for (int j = i + 1; j < wd->gnr; j++) {
        char a[64], b[64]; grid_cell(wd, wd->gorder[i], col, a, sizeof(a)); grid_cell(wd, wd->gorder[j], col, b, sizeof(b));
        int cmp;
        if (a[0] && b[0] && (isdigit((unsigned char)a[0]) || a[0] == '-') && (isdigit((unsigned char)b[0]) || b[0] == '-')) { double da = atof(a), db = atof(b); cmp = da < db ? -1 : (da > db ? 1 : 0); }
        else cmp = strcasecmp(a, b);
        if (wd->gsort_dir ? cmp < 0 : cmp > 0) { int t = wd->gorder[i]; wd->gorder[i] = wd->gorder[j]; wd->gorder[j] = t; }
    }
    g_dirty = 1;
}

/* Larghezza della fascia frecce: BLOCCO SEPARATO ATTACCATO al campo.
 * Regola (2026-11-06): fra il campo di input e il blocco frecce non ci sono spazi;
 * il blocco finisce sul bordo destro del controllo. La larghezza e' una cella di
 * testo + respiro, cosi' la freccia resta centrata e leggibile con ogni font. */
static int px_arrow_band_w(int cwl)
{
    int aw;
    if (cwl <= 0) cwl = 8;
    aw = cwl + 10;
    if (aw < 16) aw = 16;
    if (aw > 30) aw = 30;
    return aw;
}

/* Disegna la fascia frecce a filo del bordo destro.
 * arrows: 1 = singola (select), 2 = due frecce impilate (datetime).
 * Nessun margine fra il campo e la fascia: il bordo sinistro della fascia e' il
 * confine del campo (linea condivisa), e la fascia termina sul bordo del controllo. */
static void px_draw_arrow_band(int x, int y, int w, int h, int tl,
                               gmb_widget_style_t* s, int arrows, int open)
{
    int aw = px_arrow_band_w((int)(GMB_GFX_TEXT_END_X("M", 0, 0)));
    int bx, rr;
    if (aw > w / 2) aw = w / 2;
    bx = x + w - aw;
    rr = ui_soft(s) ? 12 : 6;
    GMB_GFX_FILL_RRECT(bx, y, aw, h, rr, s->fill_hover);
    GMB_GFX_STROKE_RRECT(bx, y, aw, h, rr, s->border);
    GMB_GFX_LINE(bx, y + 1, bx, y + h - 2, GFX_RGB(s->border), "");   /* attacco campo|blocco */
    /* Frecce DISEGNATE (chevron), non i caratteri "^"/"v": in un font di UI la "v"
     * si legge come una lettera e sembrava testo, non un controllo. */
    unsigned ac = GFX_RGB(s->text);
    int cx = bx + aw / 2, half = 4, d = 3;
    if (arrows >= 2)
    {
        int hh = h / 2;
        GMB_GFX_LINE(bx + 1, y + hh, bx + aw - 1, y + hh, GFX_RGB(s->border), "");
        int uy = y + hh / 2, dy = y + hh + hh / 2;
        GMB_GFX_LINE(cx - half, uy + d, cx, uy - d, ac, "");
        GMB_GFX_LINE(cx, uy - d, cx + half, uy + d, ac, "");
        GMB_GFX_LINE(cx - half, dy - d, cx, dy + d, ac, "");
        GMB_GFX_LINE(cx, dy + d, cx + half, dy - d, ac, "");
    }
    else
    {
        int cy = y + h / 2;
        if (open)   /* aperto: freccia verso l'alto */
        {
            GMB_GFX_LINE(cx - half, cy + d, cx, cy - d, ac, "");
            GMB_GFX_LINE(cx, cy - d, cx + half, cy + d, ac, "");
        }
        else
        {
            GMB_GFX_LINE(cx - half, cy - d, cx, cy + d, ac, "");
            GMB_GFX_LINE(cx, cy + d, cx + half, cy - d, ac, "");
        }
    }
}

/* Colore del testo di una riga della vista testuale nel percorso PIXEL. 0 = usa
 * il colore normale del widget. */
static unsigned tv_style_text_color(int st, const gmb_widget_style_t* s)
{
    switch (st)
    {
        case GMB_TV_S_HEAD1:
        case GMB_TV_S_HEAD2:
        case GMB_TV_S_HEAD3:
        case GMB_TV_S_HUNK:  return (s->accent & 0xFFFFFFu) ? s->accent : s->text;
        case GMB_TV_S_CODE:  return (s->head_fg & 0xFFFFFFu) ? s->head_fg : s->text;
        case GMB_TV_S_QUOTE:
        case GMB_TV_S_RULE:
        case GMB_TV_S_META:  return s->text_disabled;
        case GMB_TV_S_ADD:   return 0xFF16A34Au;
        case GMB_TV_S_DEL:   return 0xFFDC2626u;
        default:             return 0;
    }
}

/* Disegna i widget pixel (checkbox/radio/track/dropdown/progress). */
static void draw_one_widget(gmb_widget_t* wd, float sc)
{
    int tl = (int)(GMB_GFX_TEXT_H() / sc + 0.5f); if (tl <= 0) tl = 14;
    int cwl = GMB_GFX_TEXT_END_X("M", 0, 0); if (cwl <= 0) cwl = 8;
    {
        int i = (wd >= g_wid && wd < g_wid + GMB_FORM_MAX_WIDGETS) ? (int)(wd - g_wid) : -1;   /* solo per i confronti con g_focus_wid */
        wd->style = gmb_widget_style_current();   /* tema corrente (row_h, radius... sempre aggiornati) */
        gmb_widget_style_t* s = &wd->style;
        /* HOVER/PRESS: il tema ha già i colori (fill_hover/fill_press, anche dai
         * ruoli); qui si sceglie la superficie per lo stato del puntatore. A
         * riposo i due flag sono 0 e il disegno è identico a prima. */
        if (wd->base.pressed || wd->base.hovered)
            s->fill = state_fill(s->fill, s->fill_hover, s->fill_press, wd->base.pressed != 0);
        int x = wd->base.x, y = wd->base.y, w = wd->base.width, h = wd->base.height;
        if (wd->kind == W_PANEL) {
            /* Card di sezione: stessa ricetta delle card del tema. */
            int soft = ui_soft(s);
            int rr = soft ? 16 : 4;
            if (soft) ui_soft_shadow(x, y, w, h, rr);
            gmb_gfx_fill_rounded_rect(x, y, w, h, rr, (s->skin == 2) ? s->fill : 0xFFFFFFFFu);
            gmb_gfx_stroke_rounded_rect(x, y, w, h, rr, s->border);
            if (wd->label[0]) gmb_gfx_draw_text(wd->label, x + 20, y + 14, 0, (int)(0x40000000u | (s->text_disabled & 0xFFFFFFu)));
        } else if (wd->kind == W_CHECK) {
            int soft = ui_soft(s);
            int bs = soft ? 22 : 18, by = y + (h - bs) / 2;
            int on = wd_num(wd) != 0;
            if (soft)
            {
                unsigned acc = (s->accent & 0xFFFFFFu) ? s->accent : s->fill_press;
                ui_soft_shadow(x, by, bs, bs, 7);
                if (on) ui_fill_accent(x, by, bs, bs, 7, s); else GMB_GFX_FILL_RRECT(x, by, bs, bs, 7, ui_card(s));
                if (!on) GMB_GFX_STROKE_RRECT(x, by, bs, bs, 7, s->border);
                if (on)
                {
                    GMB_GFX_LINE(x + 5, by + 11, x + 9, by + 15, 0x40FFFFFFu, "");
                    GMB_GFX_LINE(x + 9, by + 15, x + 17, by + 6, 0x40FFFFFFu, "");
                }
            }
            else
            {
                GMB_GFX_FILL_RRECT(x, by, bs, bs, 4, s->fill);
                GMB_GFX_STROKE_RRECT(x, by, bs, bs, 4, s->border);
                if (on) {
                    GMB_GFX_LINE(x + 4, by + 9, x + 7, by + 13, GFX_RGB(s->text), "");
                    GMB_GFX_LINE(x + 7, by + 13, x + 14, by + 4, GFX_RGB(s->text), "");
                }
            }
            GMB_GFX_DRAW_TEXT(wd->label, x + bs + 10, y + (h - tl) / 2, 0, GFX_RGB(s->text));
        } else if (wd->kind == W_RADIO) {
            int soft = ui_soft(s);
            int sel = (int)(wd_num(wd) + 0.5);
            int dia = soft ? 22 : 16, rowH = soft ? 26 : 22;
            unsigned acc = (s->accent & 0xFFFFFFu) ? s->accent : s->fill_press;
            for (int j = 0; j < wd->nitems; j++) {
                int cy = y + j * rowH + dia / 2;
                if (soft) {
                    if (j == sel) { GMB_GFX_FILL_CIRCLE(x + dia / 2, cy, dia, ui_accent(s)); GMB_GFX_FILL_CIRCLE(x + dia / 2, cy, dia - 10, 0xFFFFFFFFu); }
                    else { GMB_GFX_FILL_CIRCLE(x + dia / 2, cy, dia, 0xFFFFFFFFu); GMB_GFX_FILL_CIRCLE(x + dia / 2, cy, dia - 3, s->border); GMB_GFX_FILL_CIRCLE(x + dia / 2, cy, dia - 4, 0xFFFFFFFFu); }
                } else {
                    GMB_GFX_FILL_CIRCLE(x + 9, cy, 16, s->border);
                    GMB_GFX_FILL_CIRCLE(x + 9, cy, 12, s->fill);
                    if (j == sel) GMB_GFX_FILL_CIRCLE(x + 9, cy, 7, s->text);
                }
                GMB_GFX_DRAW_TEXT(wd->items[j], x + dia + 10, cy - tl / 2, 0, GFX_RGB(s->text));
            }
        } else if (wd->kind == W_TRACK) {
            int soft = ui_soft(s);
            int gy = y + h / 2;
            double v = wd_num(wd);
            double t = (wd->vmax > wd->vmin) ? (v - wd->vmin) / (wd->vmax - wd->vmin) : 0;
            if (t < 0) t = 0; if (t > 1) t = 1;
            int kx = x + (int)(t * (w - 1));
            int tk = soft ? 6 : 6, kr = soft ? 10 : 9;
            unsigned acc = (s->accent & 0xFFFFFFu) ? s->accent : s->fill_hover;
            GMB_GFX_FILL_RRECT(x, gy - tk / 2, w, tk, tk / 2, soft ? s->border : s->border);
            if (soft && kx > x) GMB_GFX_FILL_RRECT(x, gy - tk / 2, kx - x, tk, tk / 2, acc);
            if (soft) ui_soft_shadow(kx - kr, gy - kr, kr * 2, kr * 2, kr);
            GMB_GFX_FILL_CIRCLE(kx, gy, kr * 2, 0xFFFFFFFFu);
            GMB_GFX_FILL_CIRCLE(kx, gy, kr * 2 - 2, soft ? 0xFFFFFFFFu : s->fill_hover);
        } else if (wd->kind == W_DROPDOWN) {
            int soft = ui_soft(s);
            int rr = soft ? 12 : 6;
            if (soft) ui_soft_shadow(x, y, w, h, rr);
            ui_fill_card(x, y, w, h, rr, s);
            GMB_GFX_STROKE_RRECT(x, y, w, h, rr, s->border);
            int sel = (int)(wd_num(wd) + 0.5); if (sel < 0) sel = 0; if (sel >= wd->nitems) sel = wd->nitems ? wd->nitems - 1 : 0;
            if (wd->nitems) GMB_GFX_DRAW_TEXT(wd->items[sel], x + (soft ? 14 : 8), y + (h - tl) / 2, 0, GFX_RGB(s->text));
            /* Fascia frecce attaccata al campo (nessuno spazio fra input e freccia). */
            px_draw_arrow_band(x, y, w, h, tl, s, 1, wd->open);
        } else if (wd->kind == W_PROGRESS) {
            /* Barra OS-style guidata dal tema: pill (shape/radius), traccia fill, riempimento
             * accent (fallback head_bg/title_bg quando coincide con la traccia, es. Turbo),
             * bordo e percentuale con colore a contrasto rispetto a cio' che sta sotto. */
            int prad = (s->shape == 1) ? h / 2 : 0;
            unsigned pfill = s->accent;
            if (!(pfill & 0xFFFFFFu) || pix_close(pfill, s->fill)) pfill = s->head_bg;
            if (!(pfill & 0xFFFFFFu) || pix_close(pfill, s->fill)) pfill = s->title_bg;
            if (!(pfill & 0xFFFFFFu) || pix_close(pfill, s->fill)) pfill = s->sel_bg;
            GMB_GFX_FILL_RRECT(x, y, w, h, prad, s->fill);
            GMB_GFX_STROKE_RRECT(x, y, w, h, prad, s->border);
            double v = wd_num(wd); if (v < 0) v = 0; if (v > 100) v = 100;
            int fw = (int)(w * v / 100.0 + 0.5);
            if (fw > 0) { if (s->skin != 0 && (s->grad_a & 0xFFFFFFu)) GMB_GFX_FILL_RGRADIENT(x, y, fw, h, prad, s->grad_a, s->grad_b); else GMB_GFX_FILL_RRECT(x, y, fw, h, prad, pfill); }
            if (wd->show_percent) {
                char pb[16]; snprintf(pb, sizeof(pb), "%.0f%%", v);
                unsigned lbl = s->text;
                if (w / 2 < fw) lbl = pix_lum(pfill) < 128 ? 0xFFFFFFu : 0x000000u;
                GMB_GFX_DRAW_TEXT(pb, x + w / 2, y + (h - tl) / 2, 1, GFX_RGB(lbl));
            }
        } else if (wd->kind == W_TOGGLE) {
            int soft = ui_soft(s);
            int on = wd_num(wd) != 0;
            int th2 = soft ? 28 : 24, tw = soft ? 66 : 46;
            if (soft)
            {
                unsigned acc = (s->accent & 0xFFFFFFu) ? s->accent : s->fill_hover;
                ui_soft_shadow(x, y, tw, th2, th2 / 2);
                if (on) ui_fill_accent(x, y, tw, th2, th2 / 2, s); else GMB_GFX_FILL_RRECT(x, y, tw, th2, th2 / 2, s->border);
                int kd = th2 - 6, kx = on ? x + tw - kd - 3 : x + 3;
                ui_soft_shadow(kx, y + 3, kd, kd, kd / 2);
                GMB_GFX_FILL_CIRCLE(kx + kd / 2, y + th2 / 2, kd, 0xFFFFFFFFu);
                /* NIENTE testo ON/OFF dentro la pillola: si sovrapponeva al cursore.
                 * Lo stato lo dicono posizione del cursore + colore. */
            }
            else
            {
                GMB_GFX_FILL_RRECT(x, y, tw, th2, th2 / 2, on ? s->fill_hover : s->fill);
                GMB_GFX_STROKE_RRECT(x, y, tw, th2, th2 / 2, s->border);
                GMB_GFX_FILL_CIRCLE(on ? x + tw - th2 / 2 : x + th2 / 2, y + th2 / 2, th2 - 6, on ? s->text : s->border);
            }
            GMB_GFX_DRAW_TEXT(wd->label, x + tw + 12, y + (th2 - tl) / 2, 0, GFX_RGB(s->text));
        } else if (wd->kind == W_SPINNER) {
            GMB_GFX_FILL_RRECT(x, y, w, h, 6, s->fill);
            GMB_GFX_STROKE_RRECT(x, y, w, h, 6, s->border);
            char vb[32]; double v = wd_num(wd); snprintf(vb, sizeof(vb), "%.0f", v);
            GMB_GFX_DRAW_TEXT(vb, x + 10, y + (h - tl) / 2, 0, GFX_RGB(s->text));
            int bwd = 26;
            GMB_GFX_FILL_RRECT(x + w - 2 * bwd, y, bwd, h, 0, s->fill_hover);
            GMB_GFX_STROKE_RRECT(x + w - 2 * bwd, y, bwd, h, 0, s->border);
            GMB_GFX_FILL_RRECT(x + w - bwd, y, bwd, h, 0, s->fill_hover);
            GMB_GFX_STROKE_RRECT(x + w - bwd, y, bwd, h, 0, s->border);
            /* Segni DISEGNATI (linee): con il font di sistema il glifo "-"/"+" era
             * troppo sottile e sembrava parte del testo. */
            { unsigned ic = GFX_RGB(s->text);
              int mcx = x + w - 2 * bwd + bwd / 2, mcy = y + h / 2, arm = 5;
              GMB_GFX_LINE(mcx - arm, mcy, mcx + arm, mcy, ic, "");
              int pcx = x + w - bwd + bwd / 2;
              GMB_GFX_LINE(pcx - arm, mcy, pcx + arm, mcy, ic, "");
              GMB_GFX_LINE(pcx, mcy - arm, pcx, mcy + arm, ic, ""); }
        } else if (wd->kind == W_STATUSBAR) {
            int soft = ui_soft(s);
            int rr = soft ? 12 : 4;
            if (soft) ui_soft_shadow(x, y, w, h, rr);
            ui_fill_card(x, y, w, h, rr, s);
            GMB_GFX_STROKE_RRECT(x, y, w, h, rr, s->border);
            GMB_GFX_DRAW_TEXT(wd->label, x + (soft ? 16 : 8), y + (h - tl) / 2, 0, GFX_RGB(soft ? s->text_disabled : s->text));
        } else if (wd->kind == W_MENUBAR) {
            int soft = ui_soft(s);
            int sel = (int)(wd_num(wd) + 0.5), mx = x + (soft ? 6 : 4);
            int total = soft ? 12 : 8;
            for (int j = 0; j < wd->nitems; j++) total += (int)(GMB_GFX_TEXT_END_X(wd->items[j], 0, 0) - GMB_GFX_TEXT_END_X("", 0, 0)) + (soft ? 26 : 18);
            if (soft) { ui_soft_shadow(x, y, total, h, 12); ui_fill_card(x, y, total, h, 12, s); }
            else { GMB_GFX_FILL_RRECT(x, y, total, h, 0, s->title_bg); }
            for (int j = 0; j < wd->nitems; j++) {
                int iw = (int)(GMB_GFX_TEXT_END_X(wd->items[j], 0, 0) - GMB_GFX_TEXT_END_X("", 0, 0)) + (soft ? 26 : 18);
                int hot = (j == sel || j == wd->hover);
                if (hot) {
                    if (soft) ui_fill_accent(mx, y + 3, iw - 4, h - 6, (h - 6) / 2, s);
                    else GMB_GFX_LINE(mx, y, mx + iw - 1, y + h - 1, GFX_RGB(s->title_fg), "BF");
                }
                GMB_GFX_DRAW_TEXT(wd->items[j], mx + (soft ? 11 : 9), y + (h - tl) / 2, 0,
                                  GFX_RGB(hot ? (soft ? 0x40FFFFFFu : s->title_bg) : s->text));
                mx += iw;
            }
        } else if (wd->kind == W_TABS) {
            int soft = ui_soft(s);
            int rr = soft ? 14 : 6;
            int sel = (int)(wd_num(wd) + 0.5);
            unsigned acc = (s->accent & 0xFFFFFFu) ? s->accent : s->fill_hover;
            int total = 0;
            for (int j = 0; j < wd->nitems; j++) { int tw0 = (int)(GMB_GFX_TEXT_W(wd->items[j]) / sc) + 24; if (tw0 < 64) tw0 = 64; total += tw0 + (soft ? 2 : 4); }
            if (soft) { ui_soft_shadow(x, y, total, h, rr); ui_fill_card(x, y, total, h, rr, s); }
            int tx = x + (soft ? 4 : 0);
            for (int j = 0; j < wd->nitems; j++) {
                int tw = (int)(GMB_GFX_TEXT_W(wd->items[j]) / sc) + (soft ? 24 : 20); if (tw < (soft ? 64 : 60)) tw = soft ? 64 : 60;
                int act = (j == sel);
                if (soft)
                {
                    if (act) ui_fill_accent(tx, y + 4, tw, h - 8, (h - 8) / 2, s);
                    GMB_GFX_DRAW_TEXT(wd->items[j], tx + tw / 2, y + (h - tl) / 2, 1, GFX_RGB(act ? 0x40FFFFFFu : s->text_disabled));
                }
                else
                {
                    GMB_GFX_FILL_RRECT(tx, y, tw, h, 6, act ? s->fill_hover : s->fill);
                    GMB_GFX_STROKE_RRECT(tx, y, tw, h, 6, s->border);
                    GMB_GFX_DRAW_TEXT(wd->items[j], tx + tw / 2, y + (h - tl) / 2, 1, GFX_RGB(s->text));
                }
                tx += tw + (soft ? 2 : 4);
            }
        } else if (wd->kind == W_LISTBOX) {
            int soft = ui_soft(s);
            int rr = soft ? 12 : 6;
            unsigned acc = (s->accent & 0xFFFFFFu) ? s->accent : s->fill_hover;
            /* Vista testuale virtuale: la larghezza utile è in CELLE (il rect qui
             * è in pixel) — la stessa che usa il renderer a celle. */
#ifdef GMB_WITH_UI
            if (wd->tv) gmb_listbox_sync(wd, cwl > 0 ? w / cwl : w);
#endif
            if (soft) ui_soft_shadow(x, y, w, h, rr);
            ui_fill_card(x, y, w, h, rr, s);
            GMB_GFX_STROKE_RRECT(x, y, w, h, rr, s->border);
            int rowH = soft ? 26 : 22, rows = h / rowH;
            double lsv = wd_num(wd);
            int sel = (lsv < 0.0) ? -1 : (int)(lsv + 0.5);   /* -1 = nessuna riga selezionata */
            if (rows < 1) rows = 1;
            int rail = (wd->nitems > rows) ? 6 : 0;   /* spazio per la barra di scorrimento */
            for (int r = 0; r < rows && wd->first + r < wd->nitems; r++) {
                int j = wd->first + r, ry = y + r * rowH;
                unsigned int tcol = s->text;
                /* Zebra: righe alternate, per leggere la lista a colpo d'occhio. */
                if (j != sel && (r & 1))
                    GMB_GFX_FILL_RRECT(x + 2, ry, w - 4, rowH, 0, (s->border & 0xFFFFFFu) | 0x14000000u);
                if (j == sel) {
                    if (soft) GMB_GFX_FILL_RRECT(x + 4, ry + 1, w - 8, rowH - 2, (rowH - 2) / 2, ui_tint(acc, 0x2A));
                    else {
                        /* selezione classica: se sel_bg coincide con lo sfondo della card
                         * (turbovision) si schiarisce lo sfondo: altrimenti è invisibile. */
                        unsigned selbg = s->sel_bg;
                        if ((selbg & 0xFFFFFFu) == (s->fill & 0xFFFFFFu))
                        {
                            unsigned b = s->fill & 0xFFFFFFu;
                            unsigned lr = (((b >> 16) & 0xFF) + 255) / 2;
                            unsigned lg = (((b >> 8) & 0xFF) + 255) / 2;
                            unsigned lb = ((b & 0xFF) + 255) / 2;
                            selbg = (lr << 16) | (lg << 8) | lb;
                        }
                        GMB_GFX_LINE(x + 1, ry, x + w - 2, ry + rowH - 1, GFX_RGB(selbg), "BF");
                        if ((s->sel_fg & 0xFFFFFFu) == (selbg & 0xFFFFFFu)) tcol = s->text;
                        else tcol = s->sel_fg;
                    }
                }
                const char* it = wd->tv ? gmb_textview_row((gmb_textview_t*)wd->tv, j) : wd->items[j];
                if (wd->tv)
                {
                    unsigned tc = tv_style_text_color(gmb_textview_row_style((gmb_textview_t*)wd->tv, j), s);
                    if (tc) tcol = tc;
                }
                else if (it[0] == '@' && (it[1] == 'g' || it[1] == 'G')) { tcol = 0xFF16A34Au; it += 2; if (*it == ' ') it++; }
                else if (it[0] == '@' && (it[1] == 'r' || it[1] == 'R')) { tcol = 0xFFDC2626u; it += 2; if (*it == ' ') it++; }
                GMB_GFX_DRAW_TEXT(it, x + (soft ? 14 : 8), ry + (rowH - tl) / 2, 0, GFX_RGB(tcol));
            }
            /* Barra di scorrimento: rail + thumb proporzionale (solo se serve). */
            if (rail) {
                int rx = x + w - 8, ry2 = y + 4, rh2 = h - 8;
                GMB_GFX_FILL_RRECT(rx, ry2, 4, rh2, 2, (s->border & 0xFFFFFFu) | 0x33000000u);
                int th2 = rh2 * rows / wd->nitems; if (th2 < 14) th2 = 14;
                int maxf = wd->nitems - rows; if (maxf < 1) maxf = 1;
                int f = wd->first > maxf ? maxf : wd->first;
                int ty2 = ry2 + (rh2 - th2) * f / maxf;
                GMB_GFX_FILL_RRECT(rx, ty2, 4, th2, 2, acc);
            }
        } else if (wd->kind == W_COLORPICKER) {
            int sel = (int)(wd_num(wd) + 0.5);
            for (int j = 0; j < wd->ncolors; j++) {
                int cx = x + (j % 8) * 26, cy = y + (j / 8) * 26;
                GMB_GFX_FILL_RRECT(cx, cy, 24, 24, 4, wd->colors[j]);
                if (j == sel) GMB_GFX_STROKE_RRECT(cx - 1, cy - 1, 26, 26, 5, s->text);
                else GMB_GFX_STROKE_RRECT(cx, cy, 24, 24, 4, s->border);
            }
        } else if (wd->kind == W_TREE) {
            int soft = ui_soft(s);
            int rr = soft ? 12 : 6;
            unsigned acc = (s->accent & 0xFFFFFFu) ? s->accent : s->fill_hover;
            if (soft) ui_soft_shadow(x, y, w, h, rr);
            ui_fill_card(x, y, w, h, rr, s);
            GMB_GFX_STROKE_RRECT(x, y, w, h, rr, s->border);
            int rh = s->row_h > 0 ? s->row_h : 22, sel = (int)(wd_num(wd) + 0.5), vr = 0;
            for (int j = 0; j < wd->nitems; j++) {
                if (tree_hidden(wd, j)) continue;
                int depth = tree_depth(wd->items[j]); const char* nm = tree_name(wd->items[j]);
                int ry = y + vr * rh; vr++;
                if (ry + rh > y + h) break;
                int bx = x + (soft ? 12 : 6) + depth * (tl / 2 + 4);
                if (j == sel) {
                    if (soft) GMB_GFX_FILL_RRECT(x + 4, ry, w - 8, rh - 1, (rh - 1) / 2, ui_tint(acc, 0x2A));
                    else      GMB_GFX_LINE(x + 1, ry, x + w - 2, ry + rh - 1, GFX_RGB(s->fill_hover), "BF");
                }
                if (tree_has_children(wd, j))
                {
                    /* triangolino DISEGNATO (aperto = in giu, chiuso = a destra):
                     * con il font di sistema "+"/"-" si leggeva come testo. */
                    int cx0 = bx + tl / 2 - 2, cy0 = ry + rh / 2;
                    int acol = GFX_RGB(s->text_disabled);
                    if (wd->tcol[j]) { GMB_GFX_LINE(cx0 - 3, cy0 - 4, cx0 + 3, cy0, acol, ""); GMB_GFX_LINE(cx0 + 3, cy0, cx0 - 3, cy0 + 4, acol, ""); }
                    else { GMB_GFX_LINE(cx0 - 4, cy0 - 3, cx0, cy0, acol, ""); GMB_GFX_LINE(cx0, cy0, cx0 - 4, cy0 + 3, acol, ""); }
                }
                GMB_GFX_DRAW_TEXT(nm, bx + tl + 2, ry + (rh - tl) / 2, 0, GFX_RGB(s->text));
            }
        } else if (wd->kind == W_TEXT) {
            int soft = ui_soft(s);
            int rr = soft ? 12 : 4;
            if (soft) ui_soft_shadow(x, y, w, h, rr);
            ui_fill_card(x, y, w, h, rr, s);
            if (i == g_focus_wid) gmb_gfx_stroke_rounded_rect(x - 2, y - 2, w + 4, h + 4, rr + 2, 0x406C5CE7u);
            const char* tv = wd_str(wd);
            GMB_GFX_DRAW_TEXT(tv, x + 6, y + (h - tl) / 2, 0, GFX_RGB(s->text));
            if (i == g_focus_wid) {   /* caret alla posizione del cursore */
                int tc = wd->tcur; size_t L = strlen(tv); if ((size_t)tc > L) tc = (int)L; if (tc > 255) tc = 255;
                char pre[256]; memcpy(pre, tv, (size_t)tc); pre[tc] = 0;
                int cx = x + 6 + (int)(GMB_GFX_TEXT_W(pre) / sc);
                GMB_GFX_LINE(cx, y + 5, cx, y + h - 5, GFX_RGB(s->text), "");
            }
        } else if (wd->kind == W_FILE) {
            GMB_GFX_FILL_RRECT(x, y, w, h, 6, s->fill);
            GMB_GFX_STROKE_RRECT(x, y, w, h, 6, s->border);
            int rh = tl + 4, vis = h / rh;
            for (int vr = 0; vr < vis && wd->bfirst + vr < wd->nbig; vr++) {
                int r = wd->bfirst + vr, ry = y + vr * rh;
                if (r == wd->bsel) GMB_GFX_LINE(x + 1, ry, x + w - 2, ry + rh - 1, GFX_RGB(s->fill_hover), "BF");
                GMB_GFX_DRAW_TEXT(wd->big[r], x + 6, ry + 1, 0, GFX_RGB(s->text));
            }
        } else if (wd->kind == W_GRID) {
            int rh = s->row_h > 0 ? s->row_h : 22, cwd = wd->gnc > 0 ? w / wd->gnc : w, pd = s->pad > 0 ? s->pad : 6;
            GMB_GFX_LINE(x, y, x + w - 1, y + rh - 1, GFX_RGB(s->head_bg), "BF");
            for (int c2 = 0; c2 < wd->gnc; c2++) GMB_GFX_DRAW_TEXT(wd->ghead[c2], x + c2 * cwd + pd, y + 2, 0, GFX_RGB(s->head_fg));
            GMB_GFX_LINE(x, y + rh - 1, x + w - 1, y + rh - 1, GFX_RGB(s->border), "");   /* separatore header (colore tema) */
            int vis = (h - rh) / rh, sel = (int)(wd_num(wd) + 0.5);
            for (int vr = 0; vr < vis && wd->first + vr < wd->gnr; vr++) {
                int r = wd->gorder[wd->first + vr], ry = y + rh + vr * rh;
                if (r == sel) GMB_GFX_LINE(x + 1, ry, x + w - 2, ry + rh - 1, GFX_RGB(s->fill_hover), "BF");
                for (int c2 = 0; c2 < wd->gnc; c2++) { char cell[64]; grid_cell(wd, r, c2, cell, sizeof(cell)); GMB_GFX_DRAW_TEXT(cell, x + c2 * cwd + pd, ry + 2, 0, GFX_RGB(s->text)); }
                GMB_GFX_LINE(x, ry + rh - 1, x + w - 1, ry + rh - 1, GFX_RGB(s->border), "");
            }
            GMB_GFX_LINE(x, y, x + w - 1, y + h - 1, GFX_RGB(s->border), "B");
        } else if (wd->kind == W_DATE) {
            {   /* larghezza: testo + FASCIA FRECCE + padding, nessuno spazio interno */
                int aw = px_arrow_band_w(cwl);
                int padl = (ui_soft(s) ? 14 : 8);
                char mv[32]; if (wd->sd > 0) date_format(wd->dfmt, wd->sy, wd->sm, wd->sd, mv, sizeof(mv)); else date_mask(wd->dfmt, mv, sizeof(mv));
                w = GMB_GFX_TEXT_END_X(mv, 0, 0) + aw + padl + 4; wd->base.width = w;
            }
            GMB_GFX_FILL_RRECT(x, y, w, h, 6, s->fill);
            GMB_GFX_STROKE_RRECT(x, y, w, h, 6, s->border);
            char dbuf[32]; if (wd->sd > 0) date_format(wd->dfmt, wd->sy, wd->sm, wd->sd, dbuf, sizeof(dbuf)); else dbuf[0] = 0;
            int fld_focused = (i == g_focus_wid && wd->kind == W_DATE);
            const char* shown = fld_focused ? wd->dmask : dbuf;
            unsigned int tcol = s->text;
            if (fld_focused && !date_mask_valid(wd)) tcol = 0xFFFF3B30u;   /* rosso finche' invalida */
            {   int padl = (ui_soft(s) ? 14 : 8);
                /* testo a sinistra: il campo termina esattamente dove inizia la fascia */
                GMB_GFX_DRAW_TEXT(shown, x + padl, y + (h - tl) / 2, 0, GFX_RGB(tcol));
                if (fld_focused) { char pre[16]; int dc = wd->dcur; if (dc < 0) dc = 0; if (dc > (int)strlen(shown)) dc = (int)strlen(shown); memcpy(pre, shown, (size_t)dc); pre[dc] = 0; int wp = GMB_GFX_TEXT_END_X(pre, 0, 0); int cx = x + padl + wp; GMB_GFX_LINE(cx, y + 3, cx, y + h - 3, GFX_RGB(s->text), ""); }
            }
            /* Fascia frecce attaccata al campo (apre/chiude il calendario). */
            px_draw_arrow_band(x, y, w, h, tl, s, 1, wd->open);
        } else if (wd->kind == W_CANVAS) {
            GMB_GFX_FILL_RRECT(x, y, w, h, 6, s->fill);
            GMB_GFX_STROKE_RRECT(x, y, w, h, 6, s->border);
        } else if (wd->kind == W_IMAGE) {
            GMB_GFX_FILL_RRECT(x, y, w, h, 4, s->fill);
            GMB_GFX_STROKE_RRECT(x, y, w, h, 4, s->border);
            GMB_GFX_LINE(x + 2, y + 2, x + w - 3, y + h - 3, GFX_RGB(s->border), "");
            GMB_GFX_LINE(x + w - 3, y + 2, x + 2, y + h - 3, GFX_RGB(s->border), "");
            if (wd->label[0]) GMB_GFX_DRAW_TEXT(wd->label, x + 6, y + (h - tl) / 2, 0, GFX_RGB(s->text));
        } else if (wd->kind == W_IMAGEBUTTON) {
            GMB_GFX_FILL_RRECT(x, y, w, h, 6, s->fill);
            GMB_GFX_STROKE_RRECT(x, y, w, h, 6, s->border);
            int iw = h - 8; if (iw < 8) iw = 8; if (iw > 40) iw = 40;
            GMB_GFX_STROKE_RRECT(x + 4, y + 4, iw, iw, 3, s->border);
            GMB_GFX_DRAW_TEXT(wd->label, x + 6 + iw + 4, y + (h - tl) / 2, 0, GFX_RGB(s->text));
        } else if (wd->kind == W_QR) {
            GMB_GFX_FILL_RRECT(x, y, w, h, 2, s->fill);
            int side = (w < h ? w : h) - 8; if (side < 8) side = 8;
            int nq = 21, cell = side / nq; if (cell < 1) cell = 1;
            unsigned hsh = 2166136261u; for (const char* q = wd->label; q && *q; q++) hsh = (hsh ^ (unsigned char)*q) * 16777619u;
            for (int qy = 0; qy < nq; qy++)
                for (int qx = 0; qx < nq; qx++) {
                    int finder = (qx < 7 && qy < 7) || (qx >= nq - 7 && qy < 7) || (qx < 7 && qy >= nq - 7);
                    int mod;
                    if (finder) {
                        int lx = qx < 7 ? qx : qx - (nq - 7);
                        int ly2 = qy < 7 ? qy : qy - (nq - 7);
                        mod = (lx == 0 || lx == 6 || ly2 == 0 || ly2 == 6 || (lx >= 2 && lx <= 4 && ly2 >= 2 && ly2 <= 4)) ? 1 : 0;
                    } else mod = (int)((hsh >> ((qx * 7 + qy) & 31)) & 1u);
                    if (mod) GMB_GFX_FILL_RRECT(x + 4 + qx * cell, y + 4 + qy * cell, cell, cell, 0, s->text);
                }
            GMB_GFX_STROKE_RRECT(x, y, w, h, 2, s->border);
        } else if (wd->kind == W_RICHTEXT) {
            GMB_GFX_FILL_RRECT(x, y, w, h, 4, s->fill);
            GMB_GFX_STROKE_RRECT(x, y, w, h, 4, s->border);
            int ly2 = y + 4;
            for (int r = 0; r < wd->nitems; r++) { GMB_GFX_DRAW_TEXT(wd->items[r], x + 6, ly2, 0, GFX_RGB(r == 0 ? s->head_fg : s->text)); ly2 += tl + 2; }
            if (wd->nitems == 0 && wd->label[0]) GMB_GFX_DRAW_TEXT(wd->label, x + 6, y + 4, 0, GFX_RGB(s->text));
        } else if (wd->kind == W_HALFBLOCK) {
            int bw2 = 6, bh2 = 6;
            for (int by2 = y; by2 < y + h; by2 += bh2)
                for (int bx2 = x; bx2 < x + w; bx2 += bw2) {
                    unsigned cap = (((bx2 - x) / bw2) + ((by2 - y) / bh2)) & 1u;
                    GMB_GFX_FILL_RRECT(bx2, by2, bw2 - 1, bh2 - 1, 0, cap ? s->fill_hover : s->fill);
                }
            if (wd->label[0]) GMB_GFX_DRAW_TEXT(wd->label, x + 6, y + (h - tl) / 2, 0, GFX_RGB(s->text));
        } else if (wd->kind == W_TILING) {
            int tw2 = 16, th2 = 16;
            for (int by2 = y; by2 < y + h; by2 += th2)
                for (int bx2 = x; bx2 < x + w; bx2 += tw2) {
                    GMB_GFX_FILL_RRECT(bx2, by2, tw2 - 2, th2 - 2, 3, s->fill);
                    GMB_GFX_STROKE_RRECT(bx2, by2, tw2 - 2, th2 - 2, 3, s->border);
                }
            if (wd->label[0]) GMB_GFX_DRAW_TEXT(wd->label, x + 6, y + (h - tl) / 2, 0, GFX_RGB(s->text));
        }
    }
}

void gmb_px_draw_ex(int wkind, int x, int y, int w, int h, const char* label,
                    const char* const* items, int nitems, double value, double vmin, double vmax,
                    const double* var, int first, const unsigned* colors, int ncolors,
                    int hovered, int pressed)
{
    gmb_widget_t wd; memset(&wd, 0, sizeof(wd));
    wd.kind = wkind;
    wd.base.x = x; wd.base.y = y; wd.base.width = w; wd.base.height = h;
    if (label) snprintf(wd.label, sizeof(wd.label), "%s", label);
    wd.nitems = nitems > 8 ? 8 : nitems;
    for (int i = 0; i < wd.nitems; i++) snprintf(wd.items[i], sizeof(wd.items[i]), "%s", items && items[i] ? items[i] : "");
    wd.ival = value; wd.vmin = vmin; wd.vmax = vmax; wd.first = first; wd.var = (double*)var; wd.first = first;
    wd.ncolors = ncolors > 16 ? 16 : ncolors; for (int i = 0; i < wd.ncolors; i++) wd.colors[i] = colors ? colors[i] : 0;
    wd.style = gmb_widget_style_current();
    wd.base.hovered = hovered != 0;
    wd.base.pressed = pressed != 0;
    float sc = GMB_GFX_RENDER_SCALE(); if (sc <= 0.0f) sc = 1.0f;
    draw_one_widget(&wd, sc);
}

static int g_draw_full = 1;   /* il frame corrente e. totale (nessun damage) */

/* Copertura opaca (ottimizzazione): 1 = attiva (default), 0 = disabilitata (test A/B). */
static int g_opaque_cover_skip = 1;
/* Quanti controlli sono stati saltati nell'ultimo form_draw (per i selfcheck). */
static int g_opaque_cover_skipped = 0;

void gmb_form_set_opaque_cover_skip(int on) { g_opaque_cover_skip = on ? 1 : 0; }
int  gmb_form_opaque_cover_skipped(void) { return g_opaque_cover_skipped; }
void gmb_form_opaque_cover_reset_stats(void) { g_opaque_cover_skipped = 0; }

/* ---- COPERTURA OPACA: skip dei controlli nascosti sotto un riempimento pieno ----
 * Un controllo COPRE quando il suo renderer riempie TUTTO il base rect con un colore
 * opaco (alpha 255), senza angoli arrotondati e senza popup aperto (il popup disegna
 * fuori dal rect). Un controllo PIU' IN BASSO nel z-order che sta interamente dentro
 * quel rect non puo' contribuire a nessun pixel: si salta. Non cambia il risultato,
 * cambia solo il lavoro: con le stesse condizioni i pixel sono identici.
 * Le ombre/glow e il testo possono uscire dal rect: il copritore deve contenere anche
 * quell'ingombro (pad), altrimenti si continua a disegnare. */
static int cover_col_opaque(unsigned c) { return ((c >> 24) & 0xFFu) == 0xFFu; }

/* Un bottone piatto e non arrotondato: fill_rect_style su tutto il rect (o gradiente
 * pieno). Ombra, gloss, bevel e testo stanno DENTRO il rect o sopra il riempimento,
 * quindi non lasciano trasparire il controllo sotto. */
static int btn_covers(const gmb_form_btn_t* b)
{
    const gmb_widget_style_t* s = &b->style;
    if (!b->base.visible || b->base.width <= 0 || b->base.height <= 0) return 0;
    if (s->shape == 1) return 0;                     /* pillola: gli angoli mostrano sotto */
    unsigned fill = !b->base.enabled ? s->fill_disabled
                  : (b->pressed ? s->fill_press : (b->hover ? s->fill_hover : s->fill));
    if (s->gradient_on) return cover_col_opaque(s->grad_top) && cover_col_opaque(s->grad_bottom);
    return cover_col_opaque(fill);
}

static int widget_covers(const gmb_widget_t* wd, const gmb_widget_style_t* s)
{
    if (!wd->base.visible || wd->base.width <= 0 || wd->base.height <= 0) return 0;
    if (wd->open) return 0;                          /* lista/calendario: dipinge fuori */
    if (wd->kind != W_PROGRESS) return 0;            /* gli altri kind hanno angoli, ombre o buchi */
    /* W_PROGRESS: FILL_RRECT raggio 0 su tutto il rect */
    unsigned fill = wd->base.pressed ? s->fill_press : (wd->base.hovered ? s->fill_hover : s->fill);
    return s->shape != 1 && cover_col_opaque(fill);
}

/* Ingombro che il renderer del widget puo' disegnare fuori dal suo rect (ombre soft,
 * anello di focus, testo piu' largo del campo). Conservativo: in eccesso non e' un
 * problema, in difetto si perderebbero pixel. */
static int widget_paint_pad(const gmb_widget_t* wd, const gmb_widget_style_t* s, float sc)
{
    int pad = 0;
    if (ui_soft(s))
    {
        switch (wd->kind)
        {
        case W_PANEL: case W_CHECK: case W_DROPDOWN: case W_TOGGLE: case W_STATUSBAR:
        case W_TABS: case W_LISTBOX: case W_TREE: case W_TEXT: case W_MENUBAR: case W_DATE:
            pad = 14;   /* ui_soft_shadow: blur 10 + offset 4 */
            break;
        default: break;
        }
    }
    if (wd->kind == W_TEXT && pad < 2) pad = 2;   /* anello di focus fuori dal campo */
    {   /* testo piu' largo del rect: si allarga in entrambe le direzioni (abbondante) */
        int tw = 0;
        if (wd->label[0]) tw = (int)(GMB_GFX_TEXT_W(wd->label) / sc + 0.5f);
        for (int k = 0; k < wd->nitems; k++)
        { int t2 = (int)(GMB_GFX_TEXT_W(wd->items[k]) / sc + 0.5f); if (t2 > tw) tw = t2; }
        if (tw > wd->base.width + 4)
        { int ex = tw - wd->base.width; if (ex > pad) pad = ex; }
    }
    return pad;
}

static int btn_paint_pad(const gmb_form_btn_t* b)
{
    const gmb_widget_style_t* s = &b->style;
    int pad = 0;
    if (s->shadow_on) pad = 12;                       /* blur 8 + offset */
    if (s->glow_on) { int g = s->bevel_depth + 2; if (g > pad) pad = g; }
    if (b->label[0])
    {
        float sc = GMB_GFX_RENDER_SCALE(); if (sc <= 0.0f) sc = 1.0f;
        int tw = (int)(GMB_GFX_TEXT_W(b->label) / sc + 0.5f);
        if (tw > b->base.width + 4)
        { int ex = tw - b->base.width; if (ex > pad) pad = ex; }
    }
    return pad;
}

/* `in` sta dentro `cov` con il suo ingombro extra `pad`. */
static int base_contains(const gmb_control_t* cov, const gmb_control_t* in, int pad)
{
    return in->x - pad >= cov->x && in->y - pad >= cov->y &&
           in->x + in->width + pad <= cov->x + cov->width &&
           in->y + in->height + pad <= cov->y + cov->height;
}

/* Un widget e' nascosto se un controllo piu' in alto (bottoni: SOPRA tutti i widget;
 * widget: indice maggiore) e' coprente e lo contiene. */
static int covered_at(int i, const gmb_widget_style_t* cur, int pad)
{
    const gmb_widget_t* wd = &g_wid[i];
    for (int b = 0; b < g_nbtn; b++)
        if (btn_covers(&g_btns[b]) && base_contains(&g_btns[b].base, &wd->base, pad)) return 1;
    for (int j = i + 1; j < g_nwid; j++)
    {
        const gmb_widget_t* c = &g_wid[j];
        if (c->open || !widget_covers(c, cur)) continue;
        if (base_contains(&c->base, &wd->base, pad)) return 1;
    }
    return 0;
}

static int widget_occluded(int i, float sc, const gmb_widget_style_t* cur)
{
    if (!g_opaque_cover_skip) return 0;
    const gmb_widget_t* wd = &g_wid[i];
    if (wd->open) return 0;   /* la lista aperta e' un overlay: si disegna comunque */
    /* prima il rect nudo (costo zero): la misura del testo serve solo se un copritore
     * c'e' gia', altrimenti ogni widget pagherebbe una misura di font per frame. */
    if (!covered_at(i, cur, 0)) return 0;
    if (covered_at(i, cur, widget_paint_pad(wd, cur, sc))) { g_opaque_cover_skipped++; return 1; }
    return 0;
}

/* Bottone nascosto da un bottone successivo (i bottoni si disegnano in ordine). */
static int btn_occluded(int i)
{
    if (!g_opaque_cover_skip) return 0;
    const gmb_form_btn_t* b = &g_btns[i];
    int pad = btn_paint_pad(b);
    for (int j = i + 1; j < g_nbtn; j++)
    {
        const gmb_form_btn_t* c = &g_btns[j];
        if (!btn_covers(c)) continue;
        if (base_contains(&c->base, &b->base, pad)) { g_opaque_cover_skipped++; return 1; }
    }
    return 0;
}

static void draw_widgets(float sc)
{
    gmb_widget_style_t cur = gmb_widget_style_current();   /* una volta: la usa anche il skip */
    for (int i = 0; i < g_nwid; i++)
    {
        if (!g_wid[i].base.visible) continue;
        /* il controllo modale lo disegna il livello MODALE, non la pagina */
        if (g_modal && &g_wid[i].base == g_modal) continue;
        /* AREA del widget = rettangolo ∪ lista aperta (la dropdown dipinge fuori). */
        int fx = g_wid[i].base.x, fy = g_wid[i].base.y;
        int fw = g_wid[i].base.width, fh = g_wid[i].base.height;
        if (g_wid[i].kind == W_DROPDOWN && g_wid[i].open && g_wid[i].nitems > 0)
            fh += g_wid[i].base.height * g_wid[i].nitems;
        /* skip dei widget che non toccano la zona sporca (repaint incrementale) */
        if (!g_draw_full && !gmb_form_damage_hits(fx, fy, fw, fh)) continue;
        /* skip dei widget interamente coperti da un riempimento opaco piu' in alto */
        if (widget_occluded(i, sc, &cur)) continue;
        draw_one_widget(&g_wid[i], sc);
    }
}
/* Popup dei dropdown aperti: disegnato per ULTIMO (sopra ogni altro controllo). */
static void draw_open_dropdowns(float sc)
{
    int tl = (int)(GMB_GFX_TEXT_H() / sc + 0.5f); if (tl <= 0) tl = 14;
    for (int i = 0; i < g_nwid; i++) {
        gmb_widget_t* wd = &g_wid[i];
        if (wd->kind == W_DATE && wd->open) {
            gmb_widget_style_t* s = &wd->style;
            int x = wd->base.x, y = wd->base.y, h = wd->base.height, cell = tl + 6;
            int prx = x, pry = y + h, pw = 7 * cell, ph = 8 * cell;
            GMB_GFX_LINE(prx, pry, prx + pw - 1, pry + ph - 1, GFX_RGB(s->fill), "BF");
            char mt[32]; snprintf(mt, sizeof(mt), "%02d/%04d", wd->dm, wd->dy);
            GMB_GFX_LINE(prx, pry, prx + pw - 1, pry + cell - 1, GFX_RGB(s->text), "BF");   /* header invertito */
            GMB_GFX_DRAW_TEXT("<<", prx + 2, pry + 2, 0, GFX_RGB(s->fill));
            GMB_GFX_DRAW_TEXT("<", prx + cell + 2, pry + 2, 0, GFX_RGB(s->fill));
            GMB_GFX_DRAW_TEXT(">", prx + pw - 2 * cell + 2, pry + 2, 0, GFX_RGB(s->fill));
            GMB_GFX_DRAW_TEXT(">>", prx + pw - cell, pry + 2, 0, GFX_RGB(s->fill));
            GMB_GFX_DRAW_TEXT(mt, prx + pw / 2, pry + 2, 1, GFX_RGB(s->fill));
            { const char* wdl[7] = { "L", "M", "M", "G", "V", "S", "D" };
              for (int wi = 0; wi < 7; wi++) GMB_GFX_DRAW_TEXT(wdl[wi], prx + wi * cell + cell / 2, pry + cell + 1, 1, GFX_RGB(s->text)); }
            int fw = date_first_wday(wd->dy, wd->dm), dim = date_dim(wd->dy, wd->dm);
            time_t tn = time(NULL); struct tm* ltn = localtime(&tn);
            int ty = ltn->tm_year + 1900, tmn = ltn->tm_mon + 1, tdn = ltn->tm_mday;
            for (int d = 1; d <= dim; d++) {
                int idx = fw + d - 1, r = idx / 7, c2 = idx % 7;
                int dx = prx + c2 * cell, dy2 = pry + (2 + r) * cell;
                char db[8]; snprintf(db, sizeof(db), "%d", d);
                int is_today = (wd->dy == ty && wd->dm == tmn && d == tdn);
                int is_sel = (wd->dy == wd->sy && wd->dm == wd->sm && d == wd->sd);
                if (is_today) GMB_GFX_LINE(dx + 1, dy2, dx + cell - 2, dy2 + cell - 2, GFX_RGB(s->today_bg), "BF");   /* oggi: sfondo */
                if (is_sel) GMB_GFX_LINE(dx + 1, dy2, dx + cell - 2, dy2 + cell - 2, GFX_RGB(s->sel_bg), "BF");       /* selezionato: sfondo (sopra) */
                if (is_today && is_sel) GMB_GFX_LINE(dx + 1, dy2, dx + cell - 2, dy2 + cell - 2, GFX_RGB(s->today_bg), "B");   /* oggi==sel: bordo oggi */
                GMB_GFX_DRAW_TEXT(db, dx + cell / 2, dy2 + 1, 1, GFX_RGB(is_sel ? s->sel_fg : (is_today ? s->today_fg : s->text)));
            }
            GMB_GFX_LINE(prx, pry, prx + pw - 1, pry + ph - 1, GFX_RGB(s->border), "B");
            continue;
        }
        if (wd->kind != W_DROPDOWN || !wd->open || !wd->nitems) continue;
        gmb_widget_style_t* s = &wd->style;
        int x = wd->base.x, y = wd->base.y, w = wd->base.width, h = wd->base.height;
        /* Sfondo OPACO della lista (il tema glass ha fill semitrasparente: la lista
         * lasciava trasparire i controlli sotto e sembrava "in secondo piano"). */
        { gmb_widget_style_t vs = gmb_widget_style_current();
          unsigned base = 0xFF000000u | (vs.fill & 0xFFFFFFu);
          gmb_gfx_fill_rounded_rect(x, y + h, w, h * wd->nitems, 8, base);
          gmb_gfx_stroke_rounded_rect(x, y + h, w, h * wd->nitems, 8, vs.border); }
        for (int j = 0; j < wd->nitems; j++) {
            int iy = y + h + j * h;
            unsigned int bg = (j == wd->hover) ? s->fill_hover : s->fill;
            if (j == wd->hover) { unsigned hb = 0xFF000000u | (bg & 0xFFFFFFu);
                                  gmb_gfx_fill_rounded_rect(x + 2, iy, w - 4, h - 1, 5, hb); }
            GMB_GFX_DRAW_TEXT(wd->items[j], x + 8, iy + (h - tl) / 2, 0, GFX_RGB(s->text));
        }
    }
}

/* Disegna tutti i bottoni del form (no-op in TUI/headless). Salva/ripristina il font
 * se qualche bottone usa un font proprio. */
/* Rect PIXEL effettivo di un controllo del FORM secondo lo spazio coordinate DICHIARATO:
 * 0 = nessuna conversione (default: pixel in grafica), 1 = celle → pixel (USE CELLS).
 * La dimensione della cella viene dal buffer TUI e dalla pagina grafica (font/renderScale),
 * quindi la conversione si ricalcola a ogni frame (nessuna cache da invalidare). */
static void form_control_px_rect(gmb_control_t* c, int* x, int* y, int* w, int* h)
{
    /* Unità LOGICHE (le stesse del disegno gfx: gmb_gfx_* applica la render-scale al suo
     * interno). La cella si ricava dalla griglia del buffer TUI sulla pagina LOGICA: usare
     * il drawable fisico la raddoppiava su Retina (pillola schiacciata, non ovale). */
    int cw = GMB_CELL_PX_W, ch = GMB_CELL_PX_H;
    { extern gmb_clipper_state_t* gmb_clipper_peek_state(void);
      gmb_clipper_state_t* st = gmb_clipper_peek_state();
      if (st && st->buffer) {
          int bw = gmb_screen_width(st->buffer), bh = gmb_screen_height(st->buffer);
          int pw = GMB_GFX_SCREEN_W(), ph = GMB_GFX_SCREEN_H();
          if (bw > 0 && pw > 0) cw = pw / bw;
          if (bh > 0 && ph > 0) ch = ph / bh;
      } }
    if (cw < 1) cw = GMB_CELL_PX_W;
    if (ch < 1) ch = GMB_CELL_PX_H;
    int tr = gmb_control_coord_transform(c);
    if (x) *x = (tr > 0) ? c->x * cw : c->x;
    if (y) *y = (tr > 0) ? c->y * ch : c->y;
    if (w) *w = (tr > 0 && !c->coord_auto_w) ? c->width * cw : c->width;
    if (h) *h = (tr > 0 && !c->coord_auto_h) ? c->height * ch : c->height;
}

static void form_draw(void)
{
    if (!GMB_GFX_SCREEN_ON()) return;
    g_in_form_draw = 1;
    g_opaque_cover_skipped = 0;
    /* Repaint INCREMENTALE: se ci sono zone sporche si ripuliscono e ridisegnano
     * solo quelle; altrimenti (primo frame, cambio scala, CLS) si ripulisce tutto.
     * Il colore di sfondo è quello di pagina (stesso di CLS senza argomento). */
    int full = (g_dam_full || g_ndam <= 0) ? 1 : 0;
    if (full) { if (!g_skip_cls) GMB_GFX_CLS(-1); }
    else
    {
        /* ATTENZIONE al formato colore: clear_rect passa da resolve_color(), dove
         * i colori RGB hanno il flag 0x40000000; 0xFFxxxxxx è NEGATIVO e verrebbe
         * letto come "foreground" (bianco) — era il motivo delle zone che diventavano
         * bianche passandoci sopra col mouse. */
        int bg = (int)(0x40000000u | ((unsigned)gmb_gfx_page_bg_color() & 0xFFFFFFu));
        for (int i = 0; i < g_ndam; i++)
            gmb_gfx_clear_rect(g_dam[i].x, g_dam[i].y, g_dam[i].x + g_dam[i].w - 1,
                               g_dam[i].y + g_dam[i].h - 1, bg);
    }
    float sc = GMB_GFX_RENDER_SCALE(); if (sc <= 0.0f) sc = 1.0f;
    const char* op = GMB_GFX_FONT_PATH(); char ops[160]; snprintf(ops, sizeof(ops), "%s", op ? op : "");
    int os = gmb_gfx_font_logical_size(); int fc = 0;
    /* Spazio coordinate DICHIARATO (SCREEN ... USE CELLS / metric=1): il FORM disegna in
     * pixel, quindi le coordinate in CELLE si convertono QUI, per il frame, e si ripristinano.
     * Default (metric 0 + SCREEN auto): nessuna conversione. */
    int sw[GMB_FORM_MAX_WIDGETS], sh[GMB_FORM_MAX_WIDGETS], sx[GMB_FORM_MAX_WIDGETS], sy[GMB_FORM_MAX_WIDGETS];
    int sbw[GMB_FORM_MAX_BUTTONS], sbh[GMB_FORM_MAX_BUTTONS], sbx[GMB_FORM_MAX_BUTTONS], sby[GMB_FORM_MAX_BUTTONS];
    for (int i = 0; i < g_nwid; i++) {
        gmb_control_t* c = &g_wid[i].base;
        int nx, ny, nw, nh; form_control_px_rect(c, &nx, &ny, &nw, &nh);
        int conv = gmb_control_coord_transform(c) > 0;
        sx[i] = c->x; sy[i] = c->y; sw[i] = c->width; sh[i] = c->height;
        if (conv) { c->x = nx; c->y = ny; c->width = nw; c->height = nh; }
    }
    for (int i = 0; i < g_nbtn; i++) {
        gmb_control_t* c = &g_btns[i].base;
        int nx, ny, nw, nh; form_control_px_rect(c, &nx, &ny, &nw, &nh);
        int conv = gmb_control_coord_transform(c) > 0;
        sbx[i] = c->x; sby[i] = c->y; sbw[i] = c->width; sbh[i] = c->height;
        if (conv) { c->x = nx; c->y = ny; c->width = nw; c->height = nh; }
    }
    g_draw_full = full;
    draw_widgets(sc);
    /* Bottoni SOPRA i widget: il pannello-card (draw_widgets) copriva i bottoni
     * aggiunti prima di lui. Le dropdown restano l'overlay più alto. */
    for (int i = 0; i < g_nbtn; i++)
    {
        if (!g_btns[i].base.visible) continue;
        if (!full && !gmb_form_damage_hits(g_btns[i].base.x, g_btns[i].base.y, g_btns[i].base.width, g_btns[i].base.height)) continue;
        if (btn_occluded(i)) continue;   /* coperto da un bottone disegnato dopo */
        if (g_btns[i].style.font_size > 0) fc = 1;
        draw_button_body(&g_btns[i], sc);
    }
    /* Ripristino le coordinate DICHIARATE (il controllo resta nella sua metrica). */
    for (int i = 0; i < g_nwid; i++) { g_wid[i].base.x = sx[i]; g_wid[i].base.y = sy[i]; g_wid[i].base.width = sw[i]; g_wid[i].base.height = sh[i]; }
    for (int i = 0; i < g_nbtn; i++) { g_btns[i].base.x = sbx[i]; g_btns[i].base.y = sby[i]; g_btns[i].base.width = sbw[i]; g_btns[i].base.height = sbh[i]; }
    if (fc) GMB_GFX_FONT(ops, os);
    g_in_form_draw = 0;
}

int gmb_form_poll_mouse(int* type, int* x, int* y, int* button, int* wheel)
{
    if (!GMB_UI_MOUSE_POLL(type, x, y, button, wheel)) return 0;
    /* Le coordinate arrivano GIA' LOGICHE di finestra (map_mouse non le rimappa:
     * SDL con ALLOW_HIGHDPI riporta punti-finestra). Nessuna scala qui: dividere
     * per renderScale dimezzava i click su Retina (150,70 -> 75,35). */
    /* Touch: il form pixel ragiona solo in vocaboli mouse. Un dito che tocca e
     * alza e' un click. LONGPRESS non si inoltra: il controllo ha gia' ricevuto
     * MOUSEDOWN dal TOUCH_DOWN, e mapparlo su MOVE segnerebbe un falso drag
     * (g_dragging=1) facendo perdere il CLICK all'UP che chiude il gesto. Il
     * long-press e' quindi assorbito qui: il gesto resta un click completo
     * (l'evento long-press resta leggibile via gmb_gfx_input_take_longpress). */
    *type = gmb_gfx_input_touch_to_mouse(*type);
    if (*type < 0) return 0;   /* LONGPRESS: niente da inoltrare */
    if (*type == GMB_GFX_MOUSE_DOWN || *type == GMB_GFX_MOUSE_UP) *button = 1;
    if (*type == GMB_GFX_MOUSE_DOWN) g_last_mouse_event = GMB_EV_MOUSEDOWN;
    else if (*type == GMB_GFX_MOUSE_UP) g_last_mouse_event = GMB_EV_MOUSEUP;
    else if (*type == GMB_GFX_MOUSE_MOVE) g_last_mouse_event = GMB_EV_MOUSEMOVE;
    return 1;
}
void gmb_form_set_event(int ev, gmb_form_cb cb)
{
    if (g_last_added >= 0 && g_last_added < g_nwid && ev > 0 && ev < GMB_EV_COUNT)
        g_wid[g_last_added].base.ev_cb[ev] = cb;
}

/* Nome evento -> indice GMB_EV_* (per ON ... CONTROL emesso per nome). 0 se sconosciuto. */
int gmb_form_ev_index(const char* name)
{
    if (!name || !*name) return 0;
    static const struct { const char* n; int ev; } m[] = {
        {"CLICK",GMB_EV_CLICK},{"DBLCLICK",GMB_EV_DBLCLICK},{"CHANGE",GMB_EV_CHANGE},
        {"GOTFOCUS",GMB_EV_GOTFOCUS},{"LOSTFOCUS",GMB_EV_LOSTFOCUS},
        {"MOUSEDOWN",GMB_EV_MOUSEDOWN},{"MOUSEUP",GMB_EV_MOUSEUP},{"MOUSEMOVE",GMB_EV_MOUSEMOVE},
        {"KEYDOWN",GMB_EV_KEYDOWN},{"KEYPRESS",GMB_EV_KEYPRESS},{"KEYUP",GMB_EV_KEYUP},
        {"DRAGDROP",GMB_EV_DRAGDROP},{"DRAGOVER",GMB_EV_DRAGOVER},{"VALIDATE",GMB_EV_VALIDATE},
        {"SCROLL",GMB_EV_SCROLL},{"DROPDOWN",GMB_EV_DROPDOWN},{"UPCLICK",GMB_EV_UPCLICK},
        {"DOWNCLICK",GMB_EV_DOWNCLICK},{"NODECLICK",GMB_EV_NODECLICK},{"EXPAND",GMB_EV_EXPAND},
        {"COLLAPSE",GMB_EV_COLLAPSE},{"SELCHANGE",GMB_EV_SELCHANGE},{"ROWCOLCHANGE",GMB_EV_ROWCOLCHANGE},{"WHEN",GMB_EV_WHEN}
    };
    for (size_t i = 0; i < sizeof(m)/sizeof(m[0]); i++) if (strcasecmp(name, m[i].n) == 0) return m[i].ev;
    return 0;
}
/* Registra un gestore su un controllo per HANDLE (widget=indice, bottone=1000+indice).
 * cb NULL = rimuove (STOP). Sovrascrive l'inline. */
void gmb_form_set_event_id(int handle, int ev, gmb_form_cb cb)
{
    if (ev <= 0 || ev >= GMB_EV_COUNT) return;
    if (handle >= 1000) { int i = handle - 1000; if (i >= 0 && i < g_nbtn) { g_btns[i].base.ev_cb[ev] = cb; return; } }
    else if (handle >= 0 && handle < g_nwid) { g_wid[handle].base.ev_cb[ev] = cb; return; }
    /* Fallback registro TUI: i controlli gmb_control_t usano lo stesso spazio-handle. */
    { extern void gmb_tui_set_event_id(int, int, gmb_form_cb); gmb_tui_set_event_id(handle, ev, cb); }
}
static void fire_ev(int widx, int ev);

static void set_focus_wid(int i)
{
    if (i == g_focus_wid) return;
    if (g_focus_wid >= 0) { fire_ev(g_focus_wid, GMB_EV_LOSTFOCUS); fire_ev(g_focus_wid, GMB_EV_VALIDATE); }
    g_focus_wid = i;
    if (i >= 0) fire_ev(i, GMB_EV_GOTFOCUS);
}
static int ev_is_mouse(int ev) { return ev==GMB_EV_CLICK||ev==GMB_EV_DBLCLICK||ev==GMB_EV_MOUSEDOWN||ev==GMB_EV_MOUSEUP||ev==GMB_EV_MOUSEMOVE||ev==GMB_EV_DRAGOVER||ev==GMB_EV_DRAGDROP; }
static int ev_is_key(int ev) { return ev==GMB_EV_KEYDOWN||ev==GMB_EV_KEYPRESS||ev==GMB_EV_KEYUP; }
static int handle_last_event(int handle)
{
    if (handle >= 1000) { int i = handle - 1000; return (i >= 0 && i < g_nbtn) ? g_btns[i].base.last_event : 0; }
    return (handle >= 0 && handle < g_nwid) ? g_wid[handle].base.last_event : 0;
}
static void fire_ev(int widx, int ev)
{
    if (g_evq_head != (g_evq_tail + 1) % GMB_FORM_EVQ) { g_evq_ev[g_evq_tail] = ev; g_evq_wid[g_evq_tail] = widx; g_evq_tail = (g_evq_tail + 1) % GMB_FORM_EVQ; }
    if (ev_is_mouse(ev)) g_last_mouse_event = ev; else if (ev == GMB_EV_KEYPRESS) g_last_key_event = ev;   /* KEYPRESSED: sticky sul KEYPRESS (UP non lo azzera) */
    if (widx >= 0 && widx < g_nwid && ev > 0) g_wid[widx].base.last_event = ev;
    if (widx >= 0 && widx < g_nwid && ev > 0 && ev < GMB_EV_COUNT && g_wid[widx].base.ev_cb[ev]) {
        g_firing_control = widx; g_firing_event = ev;
        g_wid[widx].base.ev_cb[ev]();
        g_firing_control = -1; g_firing_event = 0;
    }
}
/* ---- Polling di stato (NON consuma): CLICKED/CHANGED/... + globali ---- */
extern double gmb_tui_clicked(int);
extern double gmb_tui_changed(int);
extern double gmb_tui_gotfocused(int);
extern double gmb_tui_lostfocused(int);
double gmb_form_clicked(int handle)     { return (handle_last_event(handle) == GMB_EV_CLICK || gmb_tui_clicked(handle) != 0.0) ? 1.0 : 0.0; }
double gmb_form_dblclicked(int handle)  { return handle_last_event(handle) == GMB_EV_DBLCLICK ? 1.0 : 0.0; }
double gmb_form_changed(int handle)     { return (handle_last_event(handle) == GMB_EV_CHANGE || gmb_tui_changed(handle) != 0.0) ? 1.0 : 0.0; }
double gmb_form_gotfocused(int handle)  { return (handle_last_event(handle) == GMB_EV_GOTFOCUS || gmb_tui_gotfocused(handle) != 0.0) ? 1.0 : 0.0; }
double gmb_form_lostfocused(int handle) { return (handle_last_event(handle) == GMB_EV_LOSTFOCUS || gmb_tui_lostfocused(handle) != 0.0) ? 1.0 : 0.0; }
double gmb_mouse_clicked(void)          { return g_last_mouse_event == GMB_EV_CLICK ? 1.0 : 0.0; }double gmb_mouse_dblclicked(void)       { return g_last_mouse_event == GMB_EV_DBLCLICK ? 1.0 : 0.0; }
double gmb_mouse_pressed(void)          { return g_last_mouse_event == GMB_EV_MOUSEDOWN ? 1.0 : 0.0; }
double gmb_key_pressed(void)            { return g_last_key_event == GMB_EV_KEYPRESS ? 1.0 : 0.0; }
/* Contesto "evento in corso" (letto dal thunk managed durante la callback). */
int gmb_form_firing_control(void) { return g_firing_control; }
int gmb_form_firing_event(void)   { return g_firing_event; }
/* Innalza programmaticamente un evento su un controllo per handle (test/bridge managed).
 * Aggiorna last_event/globale e invoca la callback registrata (se presente). */
void gmb_form_set_last_event(int handle, int ev)
{
    if (ev <= 0 || ev >= GMB_EV_COUNT) return;
    if (handle >= 1000) { int i = handle - 1000; if (i >= 0 && i < g_nbtn) g_btns[i].base.last_event = ev; }
    else if (handle >= 0 && handle < g_nwid) g_wid[handle].base.last_event = ev;
    else return;
    if (ev_is_mouse(ev)) g_last_mouse_event = ev; else if (ev == GMB_EV_KEYPRESS) g_last_key_event = ev;
}
void gmb_form_fire_event(int handle, int ev)
{
    if (ev <= 0 || ev >= GMB_EV_COUNT) return;
    gmb_form_cb cb = NULL;
    if (handle >= 1000) { int i = handle - 1000; if (i >= 0 && i < g_nbtn) { g_btns[i].base.last_event = ev; cb = g_btns[i].base.ev_cb[ev] ? g_btns[i].base.ev_cb[ev] : (ev == GMB_EV_CLICK ? g_btns[i].cb : NULL); } }
    else if (handle >= 0 && handle < g_nwid) { g_wid[handle].base.last_event = ev; cb = g_wid[handle].base.ev_cb[ev]; }
    if (ev_is_mouse(ev)) g_last_mouse_event = ev; else if (ev == GMB_EV_KEYPRESS) g_last_key_event = ev;
    if (cb) { g_firing_control = handle; g_firing_event = ev; cb(); g_firing_control = -1; g_firing_event = 0; }
    else { extern void gmb_tui_fire(int, int); gmb_tui_fire(handle, ev); }   /* fallback registro TUI */
}
/* Proprieta' base per handle quando il controllo vive nel registry FORM (pixel):
 * usata come fallback da gmb_control_apply_props_handle (che cerca nel registry TUI). */
void gmb_form_apply_props_handle(int handle, unsigned flags, const char* name, const char* tag, const char* tooltip,
                                 int tabindex, int visible, int enabled, int tabstop)
{    for (int i = 0; i < g_nwid; i++) {
        gmb_control_t* c = &g_wid[i].base;
        if (c->handle != handle) continue;
        if (flags & 1u)  { snprintf(c->name, sizeof(c->name), "%s", name ? name : ""); snprintf(g_wid[i].name, sizeof(g_wid[i].name), "%s", name ? name : ""); }
        if (flags & 2u)  { snprintf(c->tag, sizeof(c->tag), "%s", tag ? tag : ""); snprintf(g_wid[i].tag, sizeof(g_wid[i].tag), "%s", tag ? tag : ""); }
        if (flags & 4u)  { snprintf(c->tooltip, sizeof(c->tooltip), "%s", tooltip ? tooltip : ""); snprintf(g_wid[i].tooltip, sizeof(g_wid[i].tooltip), "%s", tooltip ? tooltip : ""); }
        if (flags & 8u)  c->tab_index = tabindex;
        if (flags & 16u) c->visible = visible ? true : false;
        if (flags & 32u) c->enabled = enabled ? true : false;
        if (flags & 64u) c->tab_stop = tabstop ? true : false;
        if (flags & 128u) c->focused = true;
        g_dirty = 1;
        return;
    }
    for (int i = 0; i < g_nbtn; i++) {
        if (g_btns[i].base.handle != handle) continue;
        if (flags & 1u)  { snprintf(g_btns[i].base.name, sizeof(g_btns[i].base.name), "%s", name ? name : ""); snprintf(g_btns[i].name, sizeof(g_btns[i].name), "%s", name ? name : ""); }
        if (flags & 2u)  { snprintf(g_btns[i].base.tag, sizeof(g_btns[i].base.tag), "%s", tag ? tag : ""); snprintf(g_btns[i].tag, sizeof(g_btns[i].tag), "%s", tag ? tag : ""); }
        if (flags & 4u)  { snprintf(g_btns[i].base.tooltip, sizeof(g_btns[i].base.tooltip), "%s", tooltip ? tooltip : ""); snprintf(g_btns[i].tooltip, sizeof(g_btns[i].tooltip), "%s", tooltip ? tooltip : ""); }
        if (flags & 8u)  g_btns[i].base.tab_index = tabindex;
        if (flags & 16u) g_btns[i].base.visible = visible ? true : false;
        if (flags & 32u) g_btns[i].base.enabled = enabled ? true : false;
        if (flags & 64u) g_btns[i].base.tab_stop = tabstop ? true : false;
        if (flags & 128u) g_btns[i].base.focused = true;
        g_dirty = 1;
        return;
    }
}

static void apply_base_props_btn(gmb_form_btn_t* b, const char* spec);

/* Nota l'ultimo controllo creato (usato dagli emitter per applicare le clausole per handle).
 * Chiamato anche dal registry TUI: una sola nozione di "ultimo controllo" per entrambi. */
void gmb_form_note_handle(int handle) { g_last_handle = handle; g_last_added = -1; g_last_is_tui = 1; }

/* Lo stesso controllo può vivere in DUE registri: il widget PIXEL (g_wid/g_btns) e il
 * control TUI (g_reg_ctrl), che è quello che il reflow TUI muove (`gmb_tui_layout_reflow`).
 * Gli handle dei due registri si SOVRAPPONGONO (entrambi partono da 0), quindi il match
 * per handle non basta a identificare il control TUI: la chiave comune è il NOME.
 *
 * Senza questa sincronizzazione una spec con `minw=/maxw=/grow=` applicata per handle
 * restava solo sul widget pixel e il reflow TUI la ignorava (il controllo si allargava
 * oltre maxw o non assorbiva la sua quota di delta). La spec è riapplicata SOLO al
 * layout: i colori di un controllo a celle in modalità grafica hanno un altro renderer
 * (fallback a celle) e non vanno forzati da qui. */
static void sync_layout_to_tui(const char* name, const char* spec)
{
    if (!name || !*name || !spec) return;
#ifdef GMB_WITH_UI
    { extern gmb_control_t* gmb_tui_control_find_by_name(const char*);
      extern void gmb_control_apply_layout_spec(gmb_control_t*, const char*);
      gmb_control_t* t = gmb_tui_control_find_by_name(name);
      if (t) gmb_control_apply_layout_spec(t, spec); }
#endif
}

/* Applica le clausole dichiarate (NAME/STYLE/metric/…) all'ULTIMO controllo creato,
 * nel registry giusto: form (widget/button) o TUI. Gli handle dei due registry si
 * sovrappongono (0..31 / 0..63), quindi il registry NON si può dedurre dall'handle. */
void gmb_form_apply_last_style(const char* spec)
{
    if (!spec) return;
    /* Il flag `g_last_is_tui` dice dove sta il controllo per le factory dirette
     * (widget/button pixel -> 0; label/BIGTEXT/... registrati nel registry TUI -> 1):
     * gli handle dei due registri si sovrappongono (0..N in entrambi), quindi NON si
     * può cercare prima nel form senza guardare il flag — un BIGTEXT handle 0 finiva
     * addosso al PANEL handle 0 e lo STYLE sul font andava perso.
     * Le factory polimorfiche LISTBOX/COMBOBOX azzerano il flag dopo il note_handle:
     * per quelle (flag 0) si cerca nel form e, se non c'è, si ripiega sul TUI. */
    {
        extern void gmb_control_apply_style_handle(int, const char*);
        if (g_last_is_tui) { gmb_control_apply_style_handle(g_last_handle, spec); return; }
        int in_form = 0;
        for (int i = 0; i < g_nwid && !in_form; i++) if (g_wid[i].base.handle == g_last_handle) in_form = 1;
        for (int i = 0; i < g_nbtn && !in_form; i++) if (g_btns[i].base.handle == g_last_handle) in_form = 1;
        if (!in_form) { gmb_control_apply_style_handle(g_last_handle, spec); return; }
    }
    for (int i = 0; i < g_nwid; i++) if (g_wid[i].base.handle == g_last_handle) {
        style_apply(&g_wid[i].style, spec); apply_base_props(&g_wid[i], spec, i); style_apply_view_mode(&g_wid[i], spec);
        sync_layout_to_tui(g_wid[i].name, spec); g_dirty = 1; return;
    }
    for (int i = 0; i < g_nbtn; i++) if (g_btns[i].base.handle == g_last_handle) {
        style_apply(&g_btns[i].style, spec); apply_base_props_btn(&g_btns[i], spec);
        sync_layout_to_tui(g_btns[i].name, spec); g_dirty = 1; return;
    }
    { extern void gmb_control_apply_style_handle(int, const char*);
      gmb_control_apply_style_handle(g_last_handle, spec); }
}

void gmb_form_apply_style_handle(int handle, const char* spec)
{
    /* Form widget/button per handle: stile + proprietà base (NAME/TAG/…/metric). Poi TUI.
     * In OGNI ramo la spec di layout va anche al control TUI OMONIMO (stesso nome):
     * è lui che il reflow TUI muove, e gli handle dei due registri si sovrappongono. */
    for (int i = 0; i < g_nwid; i++) if (g_wid[i].base.handle == handle) {
        style_apply(&g_wid[i].style, spec); apply_base_props(&g_wid[i], spec, i); style_apply_view_mode(&g_wid[i], spec);
        sync_layout_to_tui(g_wid[i].name, spec); g_dirty = 1; return;
    }
    for (int i = 0; i < g_nbtn; i++) if (g_btns[i].base.handle == handle) {
        style_apply(&g_btns[i].style, spec); apply_base_props_btn(&g_btns[i], spec);
        sync_layout_to_tui(g_btns[i].name, spec); g_dirty = 1; return;
    }
    { extern void gmb_control_apply_style_handle(int, const char*);
      gmb_control_apply_style_handle(handle, spec); }
}

void gmb_form_set_last_style(const char* spec)
{
    /* Il controllo appena creato può vivere in DUE registri: i widget/button PIXEL
     * (g_wid/g_btns, handle assegnato da form_add_widget) oppure il registry TUI.
     * La ricerca è per HANDLE sul registro FORM e SOLO DOPO su quello TUI.
     * Prima si decideva dal MODO schermo: con SCREEN OFF (TEXT) lo stile/le proprietà
     * destinate a un widget pixel finivano solo nel registry TUI → NAME perso e
     * `CONTROL GET "nome", …` falliva (controls/pixel_controls: px-no su IL/PCode/VM-C,
     * px-ok su C99, che usa gmb_control_apply_props_handle). Idem TAG/TOOLTIP/VISIBLE/
     * ENABLED/TABINDEX/TABSTOP, che viaggiano nella stessa spec. */
    /* `g_last_is_tui` distingue i due registri: gli handle dei widget/button PIXEL e quelli
     * TUI partono entrambi da 0, quindi un match per handle senza questo flag potrebbe
     * applicare la spec al controllo SBAGLIATO. */
    if (!g_last_is_tui) {
        for (int i = 0; i < g_nwid; i++) if (g_wid[i].base.handle == g_last_handle) {
            style_apply(&g_wid[i].style, spec); apply_base_props(&g_wid[i], spec, i); style_apply_view_mode(&g_wid[i], spec);
            sync_layout_to_tui(g_wid[i].name, spec); g_dirty = 1; return;
        }
        for (int i = 0; i < g_nbtn; i++) if (g_btns[i].base.handle == g_last_handle) {
            style_apply(&g_btns[i].style, spec); apply_base_props_btn(&g_btns[i], spec);
            sync_layout_to_tui(g_btns[i].name, spec); g_dirty = 1; return;
        }
    }
    if (g_last_handle >= 0) {
        extern void gmb_control_apply_style_handle(int handle, const char* spec);
        gmb_control_apply_style_handle(g_last_handle, spec);
    }
}

/* Proprieta' base VB (Name/Tag/ToolTip/Visible/Enabled/TabIndex/TabStop/Focus) passate
 * nella STESSA spec CSS-like dello stile: "name=OkButton visible=1 tabindex=2 focus". */
static void apply_base_props(gmb_widget_t* wd, const char* spec, int idx)
{
    if (!wd || !spec) return;
    static const char* keys[] = { "name", "tag", "tooltip", "visible", "enabled", "tabindex", "tabstop", "metric", "font", NULL };
    for (int k = 0; keys[k]; k++) {
        char pat[16]; snprintf(pat, sizeof(pat), "%s=", keys[k]); size_t pl = strlen(pat);
        const char* p = spec;
        while ((p = form_stristr(p, pat))) {
            if (p != spec && p[-1] != ' ') { p += pl; continue; }
            const char* v = p + pl; int q = (*v == '"'); if (q) v++;
            char tmp[80]; size_t n;
            if (q) { const char* e = strchr(v, '"'); n = e ? (size_t)(e - v) : strlen(v); }
            else { n = 0; while (v[n] && v[n] != ' ') n++; }
            if (n > 79) n = 79; memcpy(tmp, v, n); tmp[n] = 0;
            if      (!strcasecmp(keys[k], "name"))    snprintf(wd->name, sizeof(wd->name), "%s", tmp);
            else if (!strcasecmp(keys[k], "tag"))     snprintf(wd->tag, sizeof(wd->tag), "%s", tmp);
            else if (!strcasecmp(keys[k], "tooltip")) snprintf(wd->tooltip, sizeof(wd->tooltip), "%s", tmp);
            else if (!strcasecmp(keys[k], "visible")) wd->base.visible = atoi(tmp);
            else if (!strcasecmp(keys[k], "enabled")) wd->base.enabled = atoi(tmp);
            else if (!strcasecmp(keys[k], "tabindex")) wd->base.tab_index = atoi(tmp);
            else if (!strcasecmp(keys[k], "tabstop")) wd->base.tab_stop = atoi(tmp);
            else if (!strcasecmp(keys[k], "metric"))  wd->base.coord_mode = atoi(tmp);
            else if (!strcasecmp(keys[k], "font"))    wd->base.font_size = atoi(tmp);
            break;
        }
    }
    for (const char* f = spec; (f = strstr(f, "focus")); f += 5)
        if ((f == spec || f[-1] == ' ') && (f[5] == 0 || f[5] == ' ')) { set_focus_wid(idx); break; }
    /* LAYOUT (EXPAND/ANCHOR/ALIGN): proprietà del controllo come le altre. */
    { gmb_layout_spec_t ls; if (gmb_layout_parse(spec, &ls)) layout_apply_wid(wd, &ls); }
}

static void apply_base_props_btn(gmb_form_btn_t* b, const char* spec)
{
    if (!b || !spec) return;
    static const char* keys[] = { "name", "tag", "tooltip", "visible", "enabled", "tabindex", "tabstop", "metric", "font", NULL };
    for (int k = 0; keys[k]; k++) {
        char pat[16]; snprintf(pat, sizeof(pat), "%s=", keys[k]); size_t pl = strlen(pat);
        const char* p = spec;
        while ((p = form_stristr(p, pat))) {
            if (p != spec && p[-1] != ' ') { p += pl; continue; }
            const char* v = p + pl; int q = (*v == '"'); if (q) v++;
            char tmp[80]; size_t n;
            if (q) { const char* e = strchr(v, '"'); n = e ? (size_t)(e - v) : strlen(v); }
            else { n = 0; while (v[n] && v[n] != ' ') n++; }
            if (n > 79) n = 79; memcpy(tmp, v, n); tmp[n] = 0;
            if      (!strcasecmp(keys[k], "name"))    snprintf(b->name, sizeof(b->name), "%s", tmp);
            else if (!strcasecmp(keys[k], "tag"))     snprintf(b->tag, sizeof(b->tag), "%s", tmp);
            else if (!strcasecmp(keys[k], "tooltip")) snprintf(b->tooltip, sizeof(b->tooltip), "%s", tmp);
            else if (!strcasecmp(keys[k], "visible")) b->base.visible = atoi(tmp);
            else if (!strcasecmp(keys[k], "enabled")) b->base.enabled = atoi(tmp);
            else if (!strcasecmp(keys[k], "tabindex")) b->base.tab_index = atoi(tmp);
            else if (!strcasecmp(keys[k], "tabstop")) b->base.tab_stop = atoi(tmp);
            else if (!strcasecmp(keys[k], "metric"))  b->base.coord_mode = atoi(tmp);
            else if (!strcasecmp(keys[k], "font"))    b->base.font_size = atoi(tmp);
            break;
        }
    }
    /* LAYOUT (EXPAND/ANCHOR/ALIGN): proprietà del controllo come le altre. */
    { gmb_layout_spec_t ls; if (gmb_layout_parse(spec, &ls)) layout_apply_btn(b, &ls); }
}
const char* gmb_form_button_name(int i)    { return (i >= 0 && i < g_nbtn) ? g_btns[i].name : ""; }
const char* gmb_form_button_tooltip(int i) { return (i >= 0 && i < g_nbtn) ? g_btns[i].tooltip : ""; }
int gmb_form_button_visible(int i)         { return (i >= 0 && i < g_nbtn) ? g_btns[i].base.visible : 0; }
int gmb_form_button_enabled(int i)         { return (i >= 0 && i < g_nbtn) ? g_btns[i].base.enabled : 0; }
int gmb_form_button_tabindex(int i)        { return (i >= 0 && i < g_nbtn) ? g_btns[i].base.tab_index : 0; }

/* ---- Metodi a RUNTIME per nome (VB): SET/GET/MOVE/FOCUS/ZORDER ---- */
static int ctrl_find(const char* name, int* isbtn)
{
    if (!name || !*name) return -1;
    for (int i = 0; i < g_nwid; i++) if (strcmp(g_wid[i].name, name) == 0) { *isbtn = 0; return i; }
    for (int i = 0; i < g_nbtn; i++) if (strcmp(g_btns[i].name, name) == 0) { *isbtn = 1; return i; }
    return -1;
}
int gmb_form_control_find(const char* name) { int b; int i = ctrl_find(name, &b); return i < 0 ? -1 : (b ? 1000 + i : i); }

/* ---- Accessor generici sui controlli TUI (CONTROL SET/GET per nome) ---- */
extern gmb_control_t* gmb_tui_control_find_by_name(const char* name);
static double tui_ctrl_value(gmb_control_t* c)
{
    void* u = c->user;
    switch (c->ctrl_kind) {
        case GMB_CK_CHECKBOX:    return ((gmb_widget_t*)u)->ival != 0 ? 1.0 : 0.0;
        case GMB_CK_TOGGLE:      return ((gmb_widget_t*)u)->ival != 0 ? 1.0 : 0.0;
        case GMB_CK_RADIO:       return (double)(int)((gmb_widget_t*)u)->ival;
        case GMB_CK_SLIDER:      return ((gmb_widget_t*)u)->ival;
        case GMB_CK_COMBOBOX:    return (double)(int)((gmb_widget_t*)u)->ival;
        case GMB_CK_LISTBOX:     return (double)(int)((gmb_widget_t*)u)->ival;
        case GMB_CK_SPINNER:     return (double)(int)(((gmb_widget_t*)u)->ival);
        case GMB_CK_TAB:         return (double)(int)((gmb_widget_t*)u)->ival;
        case GMB_CK_GRID:        return (double)(int)((gmb_widget_t*)u)->ival;
        case GMB_CK_TREE:        return (double)(int)((gmb_widget_t*)u)->ival;
        case GMB_CK_COLORPICKER: return (double)(int)((gmb_widget_t*)u)->ival;
        case GMB_CK_NUMERICUPDOWN: return ((gmb_widget_t*)u)->ival;
        case GMB_CK_STARRATING:    return ((gmb_widget_t*)u)->ival;
        case GMB_CK_SCROLLBAR:     return ((gmb_widget_t*)u)->ival;
        case GMB_CK_SCROLLVIEW:    return (double)((gmb_widget_t*)u)->first;
        case GMB_CK_DATALIST:      return (double)(int)((gmb_widget_t*)u)->ival;
        case GMB_CK_REORDERLISTBOX:return (double)(int)((gmb_widget_t*)u)->ival;
        case GMB_CK_HEXVIEW:       return (double)((gmb_widget_t*)u)->first;
        case GMB_CK_LOGVIEW:       return (double)((gmb_widget_t*)u)->first;
        case GMB_CK_DASHBOARD:     return (double)(int)((gmb_widget_t*)u)->ival;
        case GMB_CK_PROPERTYGRID:  return (double)(int)((gmb_widget_t*)u)->ival;
        default: return 0.0;
    }
}
/* Area d'ingombro del POPUP aperto, in pixel (0 = nessun popup).
 * Un controllo non occupa solo il suo rettangolo: la lista aperta di una dropdown,
 * il menu, il calendario dipingono FUORI. Se l'area non include il popup, il repaint
 * incrementale non lo ripulisce (restano i pixel della lista chiusa) e non lo ridisegna.
 * Questa è l'unica fonte della geometria "extra" per TUTTI i controlli con popup. */
static int popup_area(gmb_control_t* c, int only_if_open, int* x, int* y, int* w, int* h)
{
    if (!c || !c->user) return 0;
    int rx = (c->px_w > 0) ? c->px_x : c->x;
    int ry = (c->px_h > 0) ? c->px_y : c->y;
    int rw = (c->px_w > 0) ? c->px_w : c->width;
    int rh0 = (c->px_h > 0) ? c->px_h : c->height;
    int row = gmb_widget_style_current().row_h; if (row < 14) row = 24;
    switch (c->ctrl_kind)
    {
        case GMB_CK_COMBOBOX:
        {
            gmb_combobox_t* cb = (gmb_combobox_t*)c->user;
            if ((only_if_open && !cb->open) || cb->nitems <= 0) return 0;
            int n = cb->drop_down_height > 0 ? cb->drop_down_height : cb->nitems;
            if (n > cb->nitems) n = cb->nitems;
            *x = rx; *y = ry + rh0; *w = rw; *h = row * n;
            return 1;
        }
        case GMB_CK_CONTEXTMENU:
        {
            gmb_context_menu_t* m = (gmb_context_menu_t*)c->user;
            if ((only_if_open && !m->open) || m->n <= 0) return 0;
            *x = rx; *y = ry; *w = rw; *h = m->n * row + 12;
            return 1;
        }
        case GMB_CK_MENU:
        {
            gmb_widget_t* m = (gmb_widget_t*)c->user;
            if (only_if_open && !m->open) return 0;
            if (m->nitems <= 0) return 0;
            /* dropdown del menu selezionato (sotto la barra) */
            int idx = ((int)m->ival >= 0 && (int)m->ival < m->nitems) ? (int)m->ival : 0;
            gmb_menu_item_t* mit = gmb_menu_item_at((gmb_menu_t*)m, idx);
            int nsub = mit ? mit->sub_count : 0;
            if (nsub <= 0) return 0;
            *x = rx; *y = ry + row + 2; *w = 180; *h = row * nsub + 8;
            return 1;
        }
        case GMB_CK_DATEPICKER:
        {
            gmb_date_picker_t* d = (gmb_date_picker_t*)c->user;
            if (only_if_open && !d->open) return 0;
            int cw = rw > 210 ? rw : 210;
            int cell = (cw - 8) / 7; if (cell < 24) cell = 24;
            int cal_h = row + 6 + 7 * cell;
            int cal_y = ry + rh0 + 2;
            if (cal_y + cal_h > gmb_gfx_screen_height()) cal_y = ry - cal_h - 2;
            *x = rx; *w = cw;
            if (cal_y < ry) { *y = cal_y; *h = (ry + rh0) - cal_y; }
            else { *y = ry; *h = rh0 + 2 + cal_h; }
            return 1;
        }
        default: return 0;
    }
}

int gmb_control_popup_paint_rect(gmb_control_t* c, int* x, int* y, int* w, int* h)
{ return popup_area(c, 1, x, y, w, h); }

/* Rect di HIT-TEST: rettangolo ∪ popup aperto (senza il padding del testo, che
 * allargherebbe la zona di click e ruberebbe eventi ai controlli vicini).
 * Stessa regola del disegno: l.area che il controllo puo. occupare. */
void gmb_control_hit_rect(gmb_control_t* c, int* x, int* y, int* w, int* h)
{
    int px = (c->px_w > 0) ? c->px_x : c->x;
    int py = (c->px_h > 0) ? c->px_y : c->y;
    int pw = (c->px_w > 0) ? c->px_w : c->width;
    int ph = (c->px_h > 0) ? c->px_h : c->height;
    /* controlli dichiarati alti 1 (celle) ma disegnati in pixel: altezza = una riga */
    { int _th = gmb_gfx_text_height_logical(); if (_th <= 0) _th = 16; if (ph <= 2) ph = _th + 8; }
    *x = px; *y = py; *w = pw; *h = ph;
    int ux, uy, uw, uh;
    if (popup_area(c, 1, &ux, &uy, &uw, &uh))
    {
        int x2 = *x + *w, y2 = *y + *h, ux2 = ux + uw, uy2 = uy + uh;
        if (ux < *x) *x = ux;
        if (uy < *y) *y = uy;
        if (ux2 > x2) x2 = ux2;
        if (uy2 > y2) y2 = uy2;
        *w = x2 - *x; *h = y2 - *y;
    }
}

/* Sporca TUTTA l.area che il controllo puo. occupare: rettangolo + popup (anche se
 * chiuso). Si usa quando il popup si apre o si chiude: in quei due istanti l.area
 * cambia, e con una sola delle due si lasciano pixel vecchi (lista fantasma). */
void gmb_control_paint_rect(gmb_control_t* c, int* x, int* y, int* w, int* h);   /* fwd: usata qui sotto */
void gmb_control_invalidate_paint(gmb_control_t* c)
{
    int x, y, w, h; gmb_control_paint_rect(c, &x, &y, &w, &h);
    int ux, uy, uw, uh;
    if (popup_area(c, 0, &ux, &uy, &uw, &uh))
    {
        int x2 = x + w, y2 = y + h, ux2 = ux + uw, uy2 = uy + uh;
        if (ux < x) x = ux;
        if (uy < y) y = uy;
        if (ux2 > x2) x2 = ux2;
        if (uy2 > y2) y2 = uy2;
        w = x2 - x; h = y2 - y;
    }
    /* Un controllo con POPUP non si puo. invalidare "a modo": aprire/chiudere cambia
     * l.ingombro e le ombre/liste si sovrappongono a piu. controlli. Questi eventi
     * sono rari: si ridisegna la pagina intera, che e. l.unica cosa che garantisce
     * pixel identici prima e dopo (verificato con gmbimgdiff). */
    if (popup_area(c, 0, &ux, &uy, &uw, &uh)) { gmb_form_invalidate_all(); return; }
    gmb_form_invalidate(x, y, w, h);
}

void gmb_control_paint_rect(gmb_control_t* c, int* x, int* y, int* w, int* h)
{
    int px = (c->px_w > 0) ? c->px_x : c->x;
    int py = (c->px_h > 0) ? c->px_y : c->y;
    int pw = (c->px_w > 0) ? c->px_w : c->width;
    int ph = (c->px_h > 0) ? c->px_h : c->height;
    int th = gmb_gfx_text_height_logical(); if (th <= 0) th = 16;
    if (ph <= 2) ph = th + 8;   /* height=1 in celle → una riga di testo */
    /* LABEL/BIGTEXT hanno height=1 ma dipingono il testo: il rect "vero" e. alto
     * almeno una riga di testo, altrimenti il repaint incrementale li salta. */
    if (ph < th + 6) ph = th + 6;
    if (pw <= 0) pw = 8;
    *x = px - 2; *y = py - 4; *w = pw + 4; *h = ph + 8;
    /* AREA = rettangolo ∪ popup aperto. */
    int ux, uy, uw, uh;
    if (gmb_control_popup_paint_rect(c, &ux, &uy, &uw, &uh))
    {
        int x2 = *x + *w, y2 = *y + *h;
        int ux2 = ux + uw, uy2 = uy + uh;
        if (ux < *x) *x = ux;
        if (uy < *y) *y = uy;
        if (ux2 > x2) x2 = ux2;
        if (uy2 > y2) y2 = uy2;
        *w = x2 - *x; *h = y2 - *y;
    }
}
static void tui_ctrl_set_value(gmb_control_t* c, double v)
{
    void* u = c->user;
    switch (c->ctrl_kind) {
        case GMB_CK_CHECKBOX:    ((gmb_widget_t*)u)->ival = (v != 0.0) ? 1.0 : 0.0; break;
        case GMB_CK_TOGGLE:      ((gmb_widget_t*)u)->ival = (v != 0.0) ? 1.0 : 0.0; break;
        case GMB_CK_RADIO:       ((gmb_widget_t*)u)->ival = (int)v; break;
        case GMB_CK_SLIDER:      ((gmb_widget_t*)u)->ival = (int)v; break;
        case GMB_CK_COMBOBOX:    ((gmb_widget_t*)u)->ival = (int)v; break;
        case GMB_CK_LISTBOX:     ((gmb_widget_t*)u)->ival = (int)v; break;
        case GMB_CK_SPINNER:     ((gmb_widget_t*)u)->ival = (int)v; break;
        case GMB_CK_TAB:         ((gmb_widget_t*)u)->ival = (int)v; break;
        case GMB_CK_GRID:        ((gmb_widget_t*)u)->ival = (int)v; break;
        case GMB_CK_TREE:        ((gmb_widget_t*)u)->ival = (int)v; break;
        case GMB_CK_COLORPICKER: ((gmb_widget_t*)u)->ival = (int)v; break;
        case GMB_CK_NUMERICUPDOWN: ((gmb_widget_t*)u)->ival = (int)v; break;
        case GMB_CK_STARRATING:    ((gmb_widget_t*)u)->ival = (int)v; break;
        case GMB_CK_SCROLLBAR:     ((gmb_widget_t*)u)->ival = (int)v; break;
        case GMB_CK_SCROLLVIEW:    ((gmb_widget_t*)u)->first = (int)v; break;
        case GMB_CK_DATALIST:      ((gmb_widget_t*)u)->ival = (int)v; break;
        case GMB_CK_REORDERLISTBOX:((gmb_widget_t*)u)->ival = (int)v; break;
        case GMB_CK_HEXVIEW:       ((gmb_widget_t*)u)->first = (int)v; break;
        case GMB_CK_LOGVIEW:       ((gmb_widget_t*)u)->first = (int)v; break;
        case GMB_CK_DASHBOARD:     ((gmb_widget_t*)u)->ival = (int)v; break;
        case GMB_CK_PROPERTYGRID:  ((gmb_widget_t*)u)->ival = (int)v; break;
        default: break;
    }
}
/* 1 = controllo del MODELLO UNICO (renderer a celle del modello). Nel runtime MINIMO
 * (senza UI) gmb_widget_model.c non è compilato: il predicato è costante 0, così il
 * core non porta un riferimento all'UI (il link testuale non cerca i render_line). */
#ifdef GMB_WITH_UI
static int is_model_ctrl(gmb_control_t* c)
{ return c && c->draw_fn == gmb_widget_draw_cells; }
#else
static int is_model_ctrl(gmb_control_t* c) { (void)c; return 0; }
#endif
static const char* tui_ctrl_text(gmb_control_t* c)
{
    static char _buf[256]; void* u = c->user; _buf[0] = 0;
    if (is_model_ctrl(c)) return ((gmb_widget_t*)c)->label;
    switch (c->ctrl_kind) {
        case GMB_CK_CHECKBOX: snprintf(_buf, sizeof(_buf), "%s", ((gmb_checkbox_t*)u)->label); break;
        case GMB_CK_BUTTON:   snprintf(_buf, sizeof(_buf), "%s", ((gmb_button_t*)u)->label); break;
        case GMB_CK_TEXTBOX:  snprintf(_buf, sizeof(_buf), "%s", ((gmb_widget_t*)u)->itext); break;
        case GMB_CK_TOGGLE:   snprintf(_buf, sizeof(_buf), "%s", ((gmb_toggle_button_t*)u)->caption); break;
        case GMB_CK_LABEL:    snprintf(_buf, sizeof(_buf), "%s", ((gmb_label_t*)u)->text); break;
        case GMB_CK_BIGTEXT:  snprintf(_buf, sizeof(_buf), "%s", ((gmb_big_text_t*)u)->text); break;
        default: return "";
    }
    return _buf;
}
static void tui_ctrl_set_text(gmb_control_t* c, const char* str)
{
    if (is_model_ctrl(c)) { snprintf(((gmb_widget_t*)c)->label, sizeof(((gmb_widget_t*)c)->label), "%s", str ? str : ""); g_dirty = 1; return; }
    void* u = c->user;
    switch (c->ctrl_kind) {
        case GMB_CK_CHECKBOX: snprintf(((gmb_checkbox_t*)u)->label, sizeof(((gmb_checkbox_t*)u)->label), "%s", str); break;
        case GMB_CK_BUTTON:   snprintf(((gmb_button_t*)u)->label, sizeof(((gmb_button_t*)u)->label), "%s", str); break;
        case GMB_CK_TEXTBOX:  snprintf(((gmb_widget_t*)u)->itext, sizeof(((gmb_widget_t*)u)->itext), "%s", str); ((gmb_widget_t*)u)->tcur = (int)strlen(((gmb_widget_t*)u)->itext); break;
        case GMB_CK_TOGGLE:   snprintf(((gmb_toggle_button_t*)u)->caption, sizeof(((gmb_toggle_button_t*)u)->caption), "%s", str); break;
        case GMB_CK_LABEL:    snprintf(((gmb_label_t*)u)->text, sizeof(((gmb_label_t*)u)->text), "%s", str); break;
        case GMB_CK_BIGTEXT:  snprintf(((gmb_big_text_t*)u)->text, sizeof(((gmb_big_text_t*)u)->text), "%s", str); break;
        case GMB_CK_SPINNER:  if (str) gmb_spinner_set_preset((gmb_spinner_t*)u, str); break;
        default: break;
    }
}
static void control_extra_set(gmb_control_t* c, const char* key, double num, const char* str)
{
    if (!c || !key || !*key) return;
    for (int i = 0; i < c->extra_count; i++) {
        if (strcasecmp(c->extra_keys[i], key) == 0) {
            if (str && *str) snprintf(c->extra_values[i], sizeof(c->extra_values[i]), "%s", str);
            else snprintf(c->extra_values[i], sizeof(c->extra_values[i]), "%g", num);
            return;
        }
    }
    if (c->extra_count >= (int)(sizeof(c->extra_keys) / sizeof(c->extra_keys[0]))) return;
    snprintf(c->extra_keys[c->extra_count], sizeof(c->extra_keys[c->extra_count]), "%s", key);
    if (str && *str) snprintf(c->extra_values[c->extra_count], sizeof(c->extra_values[c->extra_count]), "%s", str);
    else snprintf(c->extra_values[c->extra_count], sizeof(c->extra_values[c->extra_count]), "%g", num);
    c->extra_count++;
}

static const char* control_extra_get(gmb_control_t* c, const char* key)
{
    if (!c || !key) return NULL;
    for (int i = 0; i < c->extra_count; i++)
        if (strcasecmp(c->extra_keys[i], key) == 0) return c->extra_values[i];
    return NULL;
}

/* Lookup di un controllo TUI per NOME o per HANDLE. `LISTBOX … INTO h` restituisce
 * l'HANDLE del controllo (parità con C99Native), quindi le gambe managed usano spesso
 * `CONTROL GET h, …` con h numerico: senza questo ramo la ricerca per nome falliva
 * (nome "" = nessun controllo) e letture/scritture restavano mute. Il nome simbolico
 * resta prioritario; il ramo numerico scatta solo su una stringa di sole cifre. */
static gmb_control_t* tui_find_by_name_or_handle(const char* name)
{
    if (!name || !*name) return NULL;
    gmb_control_t* by_name = gmb_tui_control_find_by_name(name);
    if (by_name) return by_name;
    int all_digits = 1;
    for (const char* q = name; *q; q++) if (*q < '0' || *q > '9') { all_digits = 0; break; }
    if (!all_digits) return NULL;
    /* handle numerico: solo con l'UI (registro TUI). La variante MINIMA (senza
     * GMB_WITH_UI) ha i rami TUI compilati fuori e non deve referenziare quei simboli. */
#ifdef GMB_WITH_UI
    { extern gmb_control_t* gmb_tui_control_by_handle_any(int); return gmb_tui_control_by_handle_any(atoi(name)); }
#else
    return NULL;
#endif
}

static void tui_ctrl_set(const char* name, const char* prop, double num, const char* str)
{
    gmb_control_t* c = tui_find_by_name_or_handle(name); if (!c || !prop) return;
    /* rect PRIMA della modifica: se il controllo si sposta/nasconde va ripulito anche
     * il vecchio rettangolo (repaint incrementale). */
    int ox0, oy0, ow0, oh0; gmb_control_paint_rect(c, &ox0, &oy0, &ow0, &oh0);
    if (!strcasecmp(prop,"left")||!strcasecmp(prop,"x")) c->x=(int)num;
    else if (!strcasecmp(prop,"top")||!strcasecmp(prop,"y")) c->y=(int)num;
    else if (!strcasecmp(prop,"width")||!strcasecmp(prop,"w")) c->width=(int)num;
    else if (!strcasecmp(prop,"height")||!strcasecmp(prop,"h")) c->height=(int)num;
    else if (!strcasecmp(prop,"visible")) c->visible=(num!=0);
    else if (!strcasecmp(prop,"enabled")) c->enabled=(num!=0);
    else if (!strcasecmp(prop,"tabindex")) c->tab_index=(int)num;
    else if (!strcasecmp(prop,"tabstop")) c->tab_stop=(num!=0);
    /* Spazio coordinate DICHIARATO (0=default/segue SCREEN, 1=CellsToPixel, 2=PixelToCells). */
    else if (!strcasecmp(prop,"metric")||!strcasecmp(prop,"coordmode")) c->coord_mode=(int)num;
    else if (!strcasecmp(prop,"value")||!strcasecmp(prop,"selected")||!strcasecmp(prop,"index")||!strcasecmp(prop,"listindex")) tui_ctrl_set_value(c,num);
    else if (!strcasecmp(prop,"items")||!strcasecmp(prop,"list")) {
        if (str && c->ctrl_kind==GMB_CK_LISTBOX) {
            char buf[2048], *save=NULL; char* arr[128]; int n=0;
            snprintf(buf,sizeof(buf),"%s",str);
            for (char* tk=strtok_r(buf,"|",&save); tk && n<128; tk=strtok_r(NULL,"|",&save)) arr[n++]=tk;
#ifdef GMB_WITH_UI
            gmb_listbox_set_items((gmb_listbox_t*)c->user,(const char* const*)arr,n);
            /* righe subito leggibili anche senza frame (vedi form_sync_textview):
             * una lista TUI non ha `tv`, ma `gmb_listbox_set_items` aggiorna
             * `nitems` del widget, che è quello che `listcount` restituisce. */
            if (c->width > 0) gmb_listbox_sync((gmb_listbox_t*)c->user, c->width);
#else
            gmb_ui_missing_warn();
#endif
        } else if (str && c->ctrl_kind==GMB_CK_COMBOBOX) {
            char buf[2048], *save=NULL; char* arr[128]; int n=0;
            snprintf(buf,sizeof(buf),"%s",str);
            for (char* tk=strtok_r(buf,"|",&save); tk && n<128; tk=strtok_r(NULL,"|",&save)) arr[n++]=tk;
#ifdef GMB_WITH_UI
            gmb_combobox_set_items((gmb_combobox_t*)c->user,(const char* const*)arr,n);
#else
            gmb_ui_missing_warn();
#endif
        }
    }
    else if (!strcasecmp(prop,"text")||!strcasecmp(prop,"content")||!strcasecmp(prop,"markdown")||!strcasecmp(prop,"diff")) {
        /* LISTBOX: il testo diventa la VISTA VIRTUALE (markdown/diff/lista grande).
         * Ogni altro controllo mantiene il significato storico di "text" = etichetta. */
        int tv_mode = !strcasecmp(prop,"markdown") ? GMB_TV_MARKDOWN
                    : !strcasecmp(prop,"diff")     ? GMB_TV_DIFF : -1;
        if (c->ctrl_kind==GMB_CK_LISTBOX && c->user) {
#ifdef GMB_WITH_UI
            gmb_widget_t* lw = (gmb_widget_t*)c->user;
            /* `mode` non dichiarato: vale quello dello STYLE (`tv_mode`), mai 0. */
            gmb_listbox_set_text((gmb_listbox_t*)lw, str, tv_mode < 0 ? lw->tv_mode : tv_mode);
            /* righe e listcount subito leggibili, senza attendere un frame */
            if (c->width > 0) gmb_listbox_sync((gmb_listbox_t*)c->user, c->width);
#else
            gmb_ui_missing_warn();
#endif
        }
        else if (str) tui_ctrl_set_text(c,str);
    }
    else if (!strcasecmp(prop,"caption")||!strcasecmp(prop,"label")) { if (str) tui_ctrl_set_text(c,str); }
    else if (!strcasecmp(prop,"tooltip")) { if (str) snprintf(c->tooltip,sizeof(c->tooltip),"%s",str); }
    else if (!strcasecmp(prop,"tag")) { if (str) snprintf(c->tag,sizeof(c->tag),"%s",str); }
    else if (!strcasecmp(prop,"name")) { if (str) snprintf(c->name,sizeof(c->name),"%s",str); }
    else if (!strcasecmp(prop,"uppercase")) c->uppercase=(num!=0);
    else if (!strcasecmp(prop,"haserror")||!strcasecmp(prop,"error")) c->has_error=(num!=0);
    else if (!strcasecmp(prop,"color")||!strcasecmp(prop,"colors")) { if (str) { char b[160]; snprintf(b,sizeof(b),"color=%s",str); gmb_control_apply_style(c,b); } }
    else if (!strcasecmp(prop,"focuscolor")) { if (str) { char b[160]; snprintf(b,sizeof(b),"focuscolor=%s",str); gmb_control_apply_style(c,b); } }
    else if (!strcasecmp(prop,"selcolor")||!strcasecmp(prop,"selectcolor")) { if (str) { char b[160]; snprintf(b,sizeof(b),"selcolor=%s",str); gmb_control_apply_style(c,b); } }
    else if (!strcasecmp(prop,"errorcolor")) { if (str) { char b[160]; snprintf(b,sizeof(b),"errorcolor=%s",str); gmb_control_apply_style(c,b); } }
    else if (!strcasecmp(prop,"forecolor")||!strcasecmp(prop,"fg")||!strcasecmp(prop,"foreground")) { if (str) { char b[160]; snprintf(b,sizeof(b),"fg=%s",str); gmb_control_apply_style(c,b); } }
    else if (!strcasecmp(prop,"backcolor")||!strcasecmp(prop,"bg")||!strcasecmp(prop,"background")) { if (str) { char b[160]; snprintf(b,sizeof(b),"bg=%s",str); gmb_control_apply_style(c,b); } }
    else if (!strcasecmp(prop,"min")||!strcasecmp(prop,"minvalue")) { if (c->ctrl_kind==GMB_CK_SLIDER) ((gmb_widget_t*)c->user)->vmin=(double)(int)num; else if (c->ctrl_kind==GMB_CK_NUMERICUPDOWN) ((gmb_widget_t*)c->user)->vmin=(double)(int)num; else if (c->ctrl_kind==GMB_CK_SCROLLBAR) ((gmb_widget_t*)c->user)->vmin=(double)(int)num; }
    else if (!strcasecmp(prop,"max")||!strcasecmp(prop,"maxvalue")) { if (c->ctrl_kind==GMB_CK_SLIDER) ((gmb_widget_t*)c->user)->vmax=(double)(int)num; else if (c->ctrl_kind==GMB_CK_NUMERICUPDOWN) ((gmb_widget_t*)c->user)->vmax=(double)(int)num; else if (c->ctrl_kind==GMB_CK_STARRATING) ((gmb_widget_t*)c->user)->vmax=(int)num; else if (c->ctrl_kind==GMB_CK_SCROLLBAR) ((gmb_widget_t*)c->user)->vmax=(double)(int)num; }
    else if (!strcasecmp(prop,"step")) { if (c->ctrl_kind==GMB_CK_SLIDER) ((gmb_widget_t*)c->user)->vstep=(double)(int)num; else if (c->ctrl_kind==GMB_CK_NUMERICUPDOWN) ((gmb_widget_t*)c->user)->vstep=(double)(int)num; }
    else if (!strcasecmp(prop,"toprow")) { if (c->ctrl_kind==GMB_CK_LISTBOX) ((gmb_widget_t*)c->user)->first=(int)num; else if (c->ctrl_kind==GMB_CK_REORDERLISTBOX) ((gmb_widget_t*)c->user)->first=(int)num; else if (c->ctrl_kind==GMB_CK_TBROWSE) ((gmb_browse_t*)c->user)->top_row=(int)num; }
    else if (!strcasecmp(prop,"multi")||!strcasecmp(prop,"multiselect")) { if (c->ctrl_kind==GMB_CK_DATALIST) ((gmb_widget_t*)c->user)->multi_select=(num!=0); else if (c->ctrl_kind==GMB_CK_REORDERLISTBOX) ((gmb_widget_t*)c->user)->multi_select=(num!=0); }
    else if (!strcasecmp(prop,"searchable")) { if (c->ctrl_kind==GMB_CK_DATALIST) ((gmb_widget_t*)c->user)->searchable=(num!=0); }
    else if (!strcasecmp(prop,"scrolloffset")) { if (c->ctrl_kind==GMB_CK_DATALIST) ((gmb_widget_t*)c->user)->first=(int)num; else if (c->ctrl_kind==GMB_CK_PROPERTYGRID) ((gmb_widget_t*)c->user)->first=(int)num; else if (c->ctrl_kind==GMB_CK_TREE) ((gmb_widget_t*)c->user)->first=(int)num; }
    else if (!strcasecmp(prop,"open")) { if (c->ctrl_kind==GMB_CK_MENU) ((gmb_widget_t*)c->user)->open=(num!=0); else if (c->ctrl_kind==GMB_CK_COMBOBOX) ((gmb_widget_t*)c->user)->open=(num!=0); else if (c->ctrl_kind==GMB_CK_DATEPICKER) ((gmb_date_picker_t*)c->user)->open=(num!=0); else if (c->ctrl_kind==GMB_CK_CONTEXTMENU) ((gmb_context_menu_t*)c->user)->open=(num!=0); }
    else if (!strcasecmp(prop,"subselected")||!strcasecmp(prop,"subselectedindex")) { if (c->ctrl_kind==GMB_CK_MENU) ((gmb_widget_t*)c->user)->sub_sel=(int)num; }
    else if (!strcasecmp(prop,"columns")) { if (c->ctrl_kind==GMB_CK_COLORPICKER) ((gmb_widget_t*)c->user)->columns=(int)num; }
    else if (!strcasecmp(prop,"highlight")) { if (c->ctrl_kind==GMB_CK_COMBOBOX) ((gmb_widget_t*)c->user)->highlight=(int)num; }
    else if (!strcasecmp(prop,"dropdownheight")) { if (c->ctrl_kind==GMB_CK_COMBOBOX) ((gmb_widget_t*)c->user)->drop_down_height=(int)num; }
    else if (!strcasecmp(prop,"day")) { if (c->ctrl_kind==GMB_CK_DATEPICKER) ((gmb_widget_t*)c->user)->sd=(int)num; }
    else if (!strcasecmp(prop,"month")) { if (c->ctrl_kind==GMB_CK_DATEPICKER) ((gmb_widget_t*)c->user)->sm=(int)num; }
    else if (!strcasecmp(prop,"year")) { if (c->ctrl_kind==GMB_CK_DATEPICKER) ((gmb_widget_t*)c->user)->sy=(int)num; }
    else if (!strcasecmp(prop,"bytesperrow")) { if (c->ctrl_kind==GMB_CK_HEXVIEW) ((gmb_widget_t*)c->user)->bytes_per_row=(int)num; }
    else if (!strcasecmp(prop,"showaddress")) { if (c->ctrl_kind==GMB_CK_HEXVIEW) ((gmb_hex_view_t*)c->user)->show_address=(num!=0); }
    else if (!strcasecmp(prop,"showascii")) { if (c->ctrl_kind==GMB_CK_HEXVIEW) ((gmb_widget_t*)c->user)->show_ascii=(num!=0); }
    else if (!strcasecmp(prop,"minlevel")) { if (c->ctrl_kind==GMB_CK_LOGVIEW) ((gmb_widget_t*)c->user)->min_level=(int)num; }
    else if (!strcasecmp(prop,"capacity")) { if (c->ctrl_kind==GMB_CK_LOGVIEW) ((gmb_widget_t*)c->user)->capacity=(int)num; }
    else if (!strcasecmp(prop,"barwidth")) { if (c->ctrl_kind==GMB_CK_DASHBOARD) ((gmb_widget_t*)c->user)->bar_width=(int)num; }
    else if (!strcasecmp(prop,"ctrlheld")) { if (c->ctrl_kind==GMB_CK_REORDERLISTBOX) ((gmb_widget_t*)c->user)->ctrl_held=(num!=0); }
    else if (!strcasecmp(prop,"leftcol")) { if (c->ctrl_kind==GMB_CK_TBROWSE) ((gmb_browse_t*)c->user)->left_col=(int)num; }
    else if (!strcasecmp(prop,"showheader")) { if (c->ctrl_kind==GMB_CK_TBROWSE) ((gmb_browse_t*)c->user)->show_header=(num!=0); }
    else if (!strcasecmp(prop,"autolite")) { if (c->ctrl_kind==GMB_CK_TBROWSE) ((gmb_browse_t*)c->user)->auto_lite=(num!=0); else if (c->ctrl_kind==GMB_CK_GRID) ((gmb_widget_t*)c->user)->auto_lite=(num!=0); }
    /* TBROWSE sort/filter: espone il motore già presente (gmb_browse_sort/set_filter).
       `sort` = colonna (col), `sortdir` = 0/1 asc/desc, `filter` = testo. */
    else if (!strcasecmp(prop,"sort")||!strcasecmp(prop,"sortcol")) { if (c->ctrl_kind==GMB_CK_TBROWSE) { gmb_browse_t* br=(gmb_browse_t*)c->user; gmb_browse_sort(br,(int)num,gmb_browse_sort_dir(br)); } }
    else if (!strcasecmp(prop,"sortdir")||!strcasecmp(prop,"sortdesc")) { if (c->ctrl_kind==GMB_CK_TBROWSE) { gmb_browse_t* br=(gmb_browse_t*)c->user; gmb_browse_sort(br,gmb_browse_sort_col(br),(int)num); } }
    else if (!strcasecmp(prop,"filter")) { if (c->ctrl_kind==GMB_CK_TBROWSE) gmb_browse_set_filter((gmb_browse_t*)c->user, str); }
    else if (!strcasecmp(prop,"sortkeys")||!strcasecmp(prop,"sortmulti")) { if (c->ctrl_kind==GMB_CK_TBROWSE && str) gmb_browse_set_sortkeys((gmb_browse_t*)c->user, str); }
    else if (!strcasecmp(prop,"align")||!strcasecmp(prop,"alignment")) { if (c->ctrl_kind==GMB_CK_LABEL) ((gmb_label_t*)c->user)->align=(int)num; else if (c->ctrl_kind==GMB_CK_GRID) ((gmb_grid_t*)c->user)->align=(int)num; }
    else if (!strcasecmp(prop,"preset")) { if (str && c->ctrl_kind==GMB_CK_SPINNER) gmb_spinner_set_preset((gmb_spinner_t*)c->user, str); }
    else if (!strcasecmp(prop,"format")||!strcasecmp(prop,"picture")) { if (str && c->ctrl_kind==GMB_CK_TEXTBOX) snprintf(((gmb_text_input_t*)c->user)->format, sizeof(((gmb_text_input_t*)c->user)->format), "%s", str); }
    else if (!strcasecmp(prop,"valid")||!strcasecmp(prop,"isvalid")) { if (c->ctrl_kind==GMB_CK_TEXTBOX) ((gmb_text_input_t*)c->user)->is_valid=(num!=0); }
    else if (!strcasecmp(prop,"readonly")||!strcasecmp(prop,"read_only")) { if (c->ctrl_kind==GMB_CK_TEXTBOX) ((gmb_text_input_t*)c->user)->read_only=(num!=0); }
    else if (!strcasecmp(prop,"password")||!strcasecmp(prop,"passwordmode")) { if (c->ctrl_kind==GMB_CK_TEXTBOX) ((gmb_text_input_t*)c->user)->password_mode=(num!=0); }
    else if (!strcasecmp(prop,"maxlength")||!strcasecmp(prop,"max_length")) { if (c->ctrl_kind==GMB_CK_TEXTBOX) ((gmb_text_input_t*)c->user)->max_length=(int)num; }
    else if (!strcasecmp(prop,"cursorrow")) { if (c->ctrl_kind==GMB_CK_GRID) ((gmb_widget_t*)c->user)->cursor_row=(int)num; }
    else if (!strcasecmp(prop,"cursorcol")) { if (c->ctrl_kind==GMB_CK_GRID) ((gmb_widget_t*)c->user)->cursor_col=(int)num; }
    else if (!strcasecmp(prop,"selrow")) { if (c->ctrl_kind==GMB_CK_GRID) { ((gmb_widget_t*)c->user)->ival=(int)num; ((gmb_grid_t*)c->user)->has_selected=true; } }
    else if (!strcasecmp(prop,"selcol")) { if (c->ctrl_kind==GMB_CK_GRID) ((gmb_widget_t*)c->user)->sel_col=(int)num; }
    else if (!strcasecmp(prop, "modal")) {
        if (num != 0) gmb_form_modal_open(c);
        else if (gmb_form_modal_control() == c) gmb_form_modal_close();
    }
    /* ANIMAZIONE: `CONTROL SET nome, "anim", 0, "left:300:400:out"`. Avanza il
     * frame, non un thread: vedi gmb_anim.h. Con `ui.reduce_motion` va al target. */
    else if (!strcasecmp(prop, "anim")) { if (str) ctrl_anim_start(c, c->handle, 1, str); }
    else control_extra_set(c, prop, num, str);
    /* Ogni modifica a un controllo TUI deve riflettersi al frame successivo: il livello
     * pixel è ridisegnato solo su dirty (senza, `visible=0` lasciava i pixel vecchi).
     * g_dirty fa anche ripulire la pagina dal form (altrimenti restano i pixel del controllo). */
    g_dirty = 1;
    { extern void gmb_tui_mark_dirty(void); gmb_tui_mark_dirty(); }
    /* Sporca SOLO il rettangolo del controllo (prima e dopo): non tutto lo schermo. */
    (void)ox0; (void)oy0; (void)ow0; (void)oh0;
    gmb_control_invalidate_paint(c);   /* rettangolo + area popup (prima e dopo) */
}
static double tui_ctrl_get(const char* name, const char* prop)
{
    gmb_control_t* c = tui_find_by_name_or_handle(name); if (!c || !prop) return 0;
    if (!strcasecmp(prop,"left")||!strcasecmp(prop,"x")) return c->x;
    if (!strcasecmp(prop,"top")||!strcasecmp(prop,"y")) return c->y;
    if (!strcasecmp(prop,"width")||!strcasecmp(prop,"w")) return c->width;
    if (!strcasecmp(prop,"height")||!strcasecmp(prop,"h")) return c->height;
    if (!strcasecmp(prop,"visible")) return c->visible;
    if (!strcasecmp(prop,"enabled")) return c->enabled;
    if (!strcasecmp(prop,"focused")) return c->focused;
    if (!strcasecmp(prop,"handle")) return (double)c->handle;
    if (!strcasecmp(prop,"tabindex")) return c->tab_index;
    if (!strcasecmp(prop,"tabstop")) return c->tab_stop;
    if (!strcasecmp(prop,"metric")||!strcasecmp(prop,"coordmode")) return c->coord_mode;
    if (!strcasecmp(prop,"value")||!strcasecmp(prop,"selected")||!strcasecmp(prop,"index")||!strcasecmp(prop,"listindex")) return tui_ctrl_value(c);
    if (!strcasecmp(prop,"listcount")) {
        if (c->ctrl_kind==GMB_CK_LISTBOX) { gmb_widget_t* lw=(gmb_widget_t*)c->user;
            /* Vista testuale: il numero di righe DELLA VISTA si conosce solo dopo
             * un giro di layout (che dipende dalla larghezza del controllo e che il
             * frame faceva, ma che prima del primo frame non avveniva → listcount=0).
             * Qui è idempotente: fino a `gmb_listbox_sync` non si materializza nulla. */
#ifdef GMB_WITH_UI
            extern void gmb_listbox_sync(gmb_listbox_t*, int);
            if (lw->tv && c->width > 0) gmb_listbox_sync((gmb_listbox_t*)lw, c->width);
#else
            (void)lw;
#endif
            return (double)lw->nitems; }
        if (c->ctrl_kind==GMB_CK_COMBOBOX) return (double)((gmb_widget_t*)c->user)->nitems;
        return 0;
    }
    /* Stile della riga corrente di una LISTBOX in vista virtuale: GMB_TV_S_*
     * (0 normale, 1..3 titoli, 4 codice, 5 citazione, 6 regola, 7/8/9/10 diff). */
    if (!strcasecmp(prop,"rowstyle")) {
        if (c->ctrl_kind==GMB_CK_LISTBOX) { gmb_widget_t* lw=(gmb_widget_t*)c->user;
            return lw->tv ? (double)gmb_textview_row_style((const gmb_textview_t*)lw->tv,(int)lw->ival) : 0.0; }
        return 0;
    }
    if (!strcasecmp(prop,"uppercase")) return c->uppercase;
    if (!strcasecmp(prop,"haserror")||!strcasecmp(prop,"error")) return c->has_error;
    if (!strcasecmp(prop,"min")||!strcasecmp(prop,"minvalue")) { if (c->ctrl_kind==GMB_CK_SLIDER) return ((gmb_widget_t*)c->user)->vmin; if (c->ctrl_kind==GMB_CK_NUMERICUPDOWN) return ((gmb_widget_t*)c->user)->vmin; if (c->ctrl_kind==GMB_CK_SCROLLBAR) return ((gmb_widget_t*)c->user)->vmin; return 0; }
    if (!strcasecmp(prop,"max")||!strcasecmp(prop,"maxvalue")) { if (c->ctrl_kind==GMB_CK_SLIDER) return ((gmb_widget_t*)c->user)->vmax; if (c->ctrl_kind==GMB_CK_NUMERICUPDOWN) return ((gmb_widget_t*)c->user)->vmax; if (c->ctrl_kind==GMB_CK_STARRATING) return ((gmb_widget_t*)c->user)->vmax; if (c->ctrl_kind==GMB_CK_SCROLLBAR) return ((gmb_widget_t*)c->user)->vmax; return 0; }
    if (!strcasecmp(prop,"step")) { if (c->ctrl_kind==GMB_CK_SLIDER) return ((gmb_widget_t*)c->user)->vstep; if (c->ctrl_kind==GMB_CK_NUMERICUPDOWN) return ((gmb_widget_t*)c->user)->vstep; return 0; }
    if (!strcasecmp(prop,"toprow")) { if (c->ctrl_kind==GMB_CK_LISTBOX) return ((gmb_widget_t*)c->user)->first; if (c->ctrl_kind==GMB_CK_REORDERLISTBOX) return ((gmb_widget_t*)c->user)->first; if (c->ctrl_kind==GMB_CK_TBROWSE) return ((gmb_browse_t*)c->user)->top_row; return 0; }
    if (!strcasecmp(prop,"leftcol")) return c->ctrl_kind==GMB_CK_TBROWSE ? ((gmb_browse_t*)c->user)->left_col : 0;
    if (!strcasecmp(prop,"showheader")) return c->ctrl_kind==GMB_CK_TBROWSE ? ((gmb_browse_t*)c->user)->show_header : 0;
    if (!strcasecmp(prop,"autolite")) { if (c->ctrl_kind==GMB_CK_TBROWSE) return ((gmb_browse_t*)c->user)->auto_lite; if (c->ctrl_kind==GMB_CK_GRID) return ((gmb_widget_t*)c->user)->auto_lite; return 0; }
    if (!strcasecmp(prop,"sort")||!strcasecmp(prop,"sortcol")) return c->ctrl_kind==GMB_CK_TBROWSE ? gmb_browse_sort_col((gmb_browse_t*)c->user) : -1;
    if (!strcasecmp(prop,"sortdir")||!strcasecmp(prop,"sortdesc")) return c->ctrl_kind==GMB_CK_TBROWSE ? gmb_browse_sort_dir((gmb_browse_t*)c->user) : 0;
    if (!strcasecmp(prop,"align")||!strcasecmp(prop,"alignment")) { if (c->ctrl_kind==GMB_CK_LABEL) return ((gmb_label_t*)c->user)->align; if (c->ctrl_kind==GMB_CK_GRID) return ((gmb_grid_t*)c->user)->align; return 0; }
    if (!strcasecmp(prop,"valid")||!strcasecmp(prop,"isvalid")) return c->ctrl_kind==GMB_CK_TEXTBOX ? ((gmb_text_input_t*)c->user)->is_valid : 0;
    if (!strcasecmp(prop,"readonly")||!strcasecmp(prop,"read_only")) return c->ctrl_kind==GMB_CK_TEXTBOX ? ((gmb_text_input_t*)c->user)->read_only : 0;
    if (!strcasecmp(prop,"password")||!strcasecmp(prop,"passwordmode")) return c->ctrl_kind==GMB_CK_TEXTBOX ? ((gmb_text_input_t*)c->user)->password_mode : 0;
    if (!strcasecmp(prop,"maxlength")||!strcasecmp(prop,"max_length")) return c->ctrl_kind==GMB_CK_TEXTBOX ? ((gmb_text_input_t*)c->user)->max_length : 0;
    if (!strcasecmp(prop,"cursorrow")) return c->ctrl_kind==GMB_CK_GRID ? (double)((gmb_widget_t*)c->user)->cursor_row : 0;
    if (!strcasecmp(prop,"cursorcol")) return c->ctrl_kind==GMB_CK_GRID ? (double)((gmb_widget_t*)c->user)->cursor_col : 0;
    if (!strcasecmp(prop,"bytesperrow")) return c->ctrl_kind==GMB_CK_HEXVIEW ? ((gmb_widget_t*)c->user)->bytes_per_row : 0;
    if (!strcasecmp(prop,"showaddress")) return c->ctrl_kind==GMB_CK_HEXVIEW ? ((gmb_hex_view_t*)c->user)->show_address : 0;
    if (!strcasecmp(prop,"showascii")) return c->ctrl_kind==GMB_CK_HEXVIEW ? ((gmb_widget_t*)c->user)->show_ascii : 0;
    if (!strcasecmp(prop,"minlevel")) return c->ctrl_kind==GMB_CK_LOGVIEW ? ((gmb_widget_t*)c->user)->min_level : 0;
    if (!strcasecmp(prop,"barwidth")) return c->ctrl_kind==GMB_CK_DASHBOARD ? ((gmb_widget_t*)c->user)->bar_width : 0;
    if (!strcasecmp(prop,"columns")) return c->ctrl_kind==GMB_CK_COLORPICKER ? ((gmb_widget_t*)c->user)->columns : 0;
    if (!strcasecmp(prop,"highlight")) return c->ctrl_kind==GMB_CK_COMBOBOX ? ((gmb_widget_t*)c->user)->highlight : 0;
    if (!strcasecmp(prop,"day")) return c->ctrl_kind==GMB_CK_DATEPICKER ? ((gmb_widget_t*)c->user)->sd : 0;
    if (!strcasecmp(prop,"month")) return c->ctrl_kind==GMB_CK_DATEPICKER ? ((gmb_widget_t*)c->user)->sm : 0;
    if (!strcasecmp(prop,"year")) return c->ctrl_kind==GMB_CK_DATEPICKER ? ((gmb_widget_t*)c->user)->sy : 0;
    { const char* extra = control_extra_get(c, prop); if (extra) return atof(extra); }
    return 0;
}
static const char* tui_ctrl_get_str(const char* name, const char* prop)
{
    gmb_control_t* c = tui_find_by_name_or_handle(name); if (!c || !prop) return "";
    if (!strcasecmp(prop,"caption")||!strcasecmp(prop,"text")||!strcasecmp(prop,"label")) {
        /* LISTBOX in vista virtuale: "text" = riga CORRENTE della vista (markdown
         * ripulito / riga di diff) — è così che si legge ciò che l'utente vede. */
        if (c->ctrl_kind == GMB_CK_LISTBOX && c->user) {
            gmb_widget_t* lw = (gmb_widget_t*)c->user;
            if (lw->tv) {
                static char _tvr[1024];
                const char* r = gmb_textview_row((const gmb_textview_t*)lw->tv, (int)lw->ival);
                snprintf(_tvr, sizeof _tvr, "%s", r ? r : "");
                return _tvr;
            }
        }
        return tui_ctrl_text(c);
    }
    if (!strcasecmp(prop,"tooltip")) return c->tooltip;
    if (!strcasecmp(prop,"tag")) return c->tag;
    if (!strcasecmp(prop,"name")) return c->name;
    if (!strcasecmp(prop,"items")||!strcasecmp(prop,"list")) {
        static char _ib[4096]; _ib[0] = 0; void* u = c->user; int off = 0;
        if (c->ctrl_kind == GMB_CK_LISTBOX) { gmb_listbox_t* l = (gmb_listbox_t*)u;
            for (int i = 0; i < l->nitems; i++) { if (i) off += snprintf(_ib + off, sizeof(_ib) - off, "|"); off += snprintf(_ib + off, sizeof(_ib) - off, "%s", l->items[i]); } return _ib; }
        if (c->ctrl_kind == GMB_CK_COMBOBOX) { gmb_combobox_t* l = (gmb_combobox_t*)u;
            for (int i = 0; i < l->nitems; i++) { if (i) off += snprintf(_ib + off, sizeof(_ib) - off, "|"); off += snprintf(_ib + off, sizeof(_ib) - off, "%s", l->items[i]); } return _ib; }
        if (c->ctrl_kind == GMB_CK_TAB) { gmb_tab_t* l = (gmb_tab_t*)u;
            for (int i = 0; i < l->nitems; i++) { if (i) off += snprintf(_ib + off, sizeof(_ib) - off, "|"); off += snprintf(_ib + off, sizeof(_ib) - off, "%s", l->items[i]); } return _ib; }
        if (c->ctrl_kind == GMB_CK_GRID) { gmb_grid_t* l = (gmb_grid_t*)u;
            for (int i = 0; i < l->cells_count; i++) { if (i) off += snprintf(_ib + off, sizeof(_ib) - off, "|"); off += snprintf(_ib + off, sizeof(_ib) - off, "%s", l->cells[i]); } return _ib; }
        return "";
    }
    if (c->ctrl_kind == GMB_CK_SPINNER && !strcasecmp(prop,"preset")) { gmb_spinner_t* s = (gmb_spinner_t*)c->user; static char _sp[256]; int off=0; _sp[0]=0; for (int i=0;i<s->frames_count && off<(int)sizeof _sp-1;i++){ off += snprintf(_sp+off, sizeof _sp - off, "%s%s", i?"|":"", s->frames[i]); } return _sp; }
    if ((!strcasecmp(prop,"format")||!strcasecmp(prop,"picture")) && c->ctrl_kind==GMB_CK_TEXTBOX) return ((gmb_text_input_t*)c->user)->format;
    if (!strcasecmp(prop,"filter") && c->ctrl_kind==GMB_CK_TBROWSE) return gmb_browse_filter((gmb_browse_t*)c->user);
    if ((!strcasecmp(prop,"sortkeys")||!strcasecmp(prop,"sortmulti")) && c->ctrl_kind==GMB_CK_TBROWSE) { static char _sk[128]; _sk[0]=0; gmb_browse_sortkeys((gmb_browse_t*)c->user, _sk, sizeof _sk); return _sk; }
    if (!strcasecmp(prop,"csv") && c->ctrl_kind==GMB_CK_TBROWSE) { static char _cv[16384]; _cv[0]=0; gmb_browse_csv((gmb_browse_t*)c->user, _cv, sizeof _cv); return _cv; }
    if (!strcasecmp(prop,"forecolor")||!strcasecmp(prop,"fg")||!strcasecmp(prop,"foreground")) { static char _fc[16]; if (!c->style.has_fg) return ""; snprintf(_fc,sizeof _fc,"#%02X%02X%02X", c->style.fg.r, c->style.fg.g, c->style.fg.b); return _fc; }
    if (!strcasecmp(prop,"backcolor")||!strcasecmp(prop,"bg")||!strcasecmp(prop,"background")) { static char _bc[16]; if (!c->style.has_bg) return ""; snprintf(_bc,sizeof _bc,"#%02X%02X%02X", c->style.bg.r, c->style.bg.g, c->style.bg.b); return _bc; }
    { const char* extra = control_extra_get(c, prop); if (extra) return extra; }
    return "";
}


void gmb_form_control_set(const char* name, const char* prop, double num, const char* str)
{
    int b; int i = ctrl_find(name, &b);
    if (!prop) return;
    /* Controllo non nel registro FORM: lo cerca il registro TUI (nomi e handle). Prima
     * si tornava subito e il ramo "text" più sotto (vista testuale della LISTBOX TUI)
     * restava irraggiungibile, e senza l'uscita anticipata `i = -1` faceva indicizzare
     * `g_wid[-1]`. */
    if (i < 0) { tui_ctrl_set(name, prop, num, str); return; }
    /* rect prima della modifica (per il repaint incrementale) */
    int ox0, oy0, ow0, oh0; form_control_px_rect(b ? &g_btns[i].base : &g_wid[i].base, &ox0, &oy0, &ow0, &oh0);
    gmb_widget_t* w = b ? NULL : &g_wid[i];
    gmb_form_btn_t* t = b ? &g_btns[i] : NULL;
    if      (!strcasecmp(prop, "left") || !strcasecmp(prop, "x"))      { if (w) w->base.x = (int)num; else t->base.x = (int)num; }
    else if (!strcasecmp(prop, "top") || !strcasecmp(prop, "y"))       { if (w) w->base.y = (int)num; else t->base.y = (int)num; }
    else if (!strcasecmp(prop, "width") || !strcasecmp(prop, "w"))     { if (w) w->base.width = (int)num; else t->base.width = (int)num; }
    else if (!strcasecmp(prop, "height") || !strcasecmp(prop, "h"))    { if (w) w->base.height = (int)num; else t->base.height = (int)num; }
    else if (!strcasecmp(prop, "visible"))                            { if (w) w->base.visible = (int)num; else t->base.visible = (int)num; }
    else if (!strcasecmp(prop, "enabled"))                            { if (w) w->base.enabled = (int)num; else t->base.enabled = (int)num; }
    else if (!strcasecmp(prop, "tabindex"))                           { if (w) w->base.tab_index = (int)num; else t->base.tab_index = (int)num; }
    else if (!strcasecmp(prop, "tabstop"))                            { if (w) w->base.tab_stop = (int)num; else t->base.tab_stop = (int)num; }
    else if (!strcasecmp(prop, "metric") || !strcasecmp(prop, "coordmode")) { if (w) w->base.coord_mode = (int)num; else t->base.coord_mode = (int)num; }
    else if (!strcasecmp(prop, "value") || !strcasecmp(prop, "listindex")) { if (w) wd_set_num(w, num); }
    else if (!strcasecmp(prop, "selected") || !strcasecmp(prop, "index")) { if (w) wd_set_num(w, num); }
    else if ((!strcasecmp(prop, "items") || !strcasecmp(prop, "list")) && str && w) {
        /* Stessa capacità del modello (items[64][256]): la lista di un controllo
         * FORM non si tronca più a 8 voci (era una divergenza col percorso TUI). */
        char buf[8192], *save = NULL; int n = 0;
        snprintf(buf, sizeof(buf), "%s", str);
        for (char* tk = strtok_r(buf, "|", &save); tk && n < (int)(sizeof(w->items) / sizeof(w->items[0])); tk = strtok_r(NULL, "|", &save))
            snprintf(w->items[n++], sizeof(w->items[0]), "%s", tk);
        w->nitems = n;
        wd_set_num(w, 0);
    }
    else if (!strcasecmp(prop, "text") || !strcasecmp(prop, "content") || !strcasecmp(prop, "markdown") || !strcasecmp(prop, "diff")) {
        /* LISTBOX: vista virtuale (markdown/diff/lista grande); gli altri controlli
         * conservano il significato storico di "text" = etichetta. */
        int tv_mode = !strcasecmp(prop, "markdown") ? GMB_TV_MARKDOWN
                    : !strcasecmp(prop, "diff")     ? GMB_TV_DIFF : -1;
        /* Il registro FORM può contenere un widget STATICO soltanto (g_wid). Se il nome non
         * c'è oppure il controllo è nel registro TUI, il testo va alla vista della LISTBOX
         * TUI: la ricerca di `tui_ctrl_set` è per NOME (qui `ctrl_find` ha già fallito). */
        extern gmb_control_t* gmb_tui_control_find_by_name(const char*);
        if (!w) {
            gmb_control_t* tc = name ? gmb_tui_control_find_by_name(name) : NULL;
            if (tc) { tui_ctrl_set(name, prop, num, str); g_dirty = 1; return; }
        }
        if (w && w->base.ctrl_kind == GMB_CK_LISTBOX) {
            /* Variante MINIMA (senza GMB_WITH_UI): `gmb_listbox_*` non c'è, come nel
             * gemello TUI qui sopra (`gmb_ui_missing_warn`). */
#ifdef GMB_WITH_UI
            /* `mode` non dichiarato: vale quello dello STYLE (`tv_mode`), mai 0. */
            if (str) gmb_listbox_set_text((gmb_listbox_t*)w, str, tv_mode < 0 ? w->tv_mode : tv_mode);
            /* il modello va riallineato SUBITO: le gambe managed leggono il
             * `listcount` senza passare da un frame (vedi form_sync_textview). */
            form_sync_textview(w);
#else
            (void)str; (void)tv_mode;
            gmb_ui_missing_warn();
#endif
        }
        else if (str) { if (w) { snprintf(w->label, sizeof(w->label), "%s", str); if (w->strptr || w->kind == W_TEXT) wd_set_str(w, str); } else snprintf(t->label, sizeof(t->label), "%s", str); }
    }
    else if (!strcasecmp(prop, "caption") || !strcasecmp(prop, "label")) {
        if (str) { if (w) { snprintf(w->label, sizeof(w->label), "%s", str); if (w->strptr || w->kind == W_TEXT) wd_set_str(w, str); } else snprintf(t->label, sizeof(t->label), "%s", str); } }
    else if (!strcasecmp(prop, "tooltip")) { if (str) { if (w) snprintf(w->tooltip, sizeof(w->tooltip), "%s", str); else snprintf(t->tooltip, sizeof(t->tooltip), "%s", str); } }
    else if (!strcasecmp(prop, "tag"))     { if (str) { if (w) snprintf(w->tag, sizeof(w->tag), "%s", str); else snprintf(t->tag, sizeof(t->tag), "%s", str); } }
    else if (!strcasecmp(prop, "name"))    { if (str) { if (w) snprintf(w->name, sizeof(w->name), "%s", str); else snprintf(t->name, sizeof(t->name), "%s", str); } }
    else if (!strcasecmp(prop, "min") || !strcasecmp(prop, "minvalue")) { if (w) w->vmin = num; }
    else if (!strcasecmp(prop, "max") || !strcasecmp(prop, "maxvalue")) { if (w) w->vmax = num; }
    else if (!strcasecmp(prop, "step"))    { if (w) w->vstep = num; }
    else if (!strcasecmp(prop, "format"))  { if (str && w) snprintf(w->dfmt, sizeof(w->dfmt), "%s", str); }
    else if (!strcasecmp(prop, "mask"))    { if (str && w) snprintf(w->dmask, sizeof(w->dmask), "%s", str); }
    else if (!strcasecmp(prop, "showpercent")) { if (w) w->show_percent = (num != 0); }
    else if (!strcasecmp(prop, "open")) { if (w) { w->open = (num != 0); g_dirty = 1; } }
    else if (!strcasecmp(prop, "barstyle")) { if (str && w) snprintf(w->bar_style, sizeof(w->bar_style), "%s", str); }
    else if (!strcasecmp(prop, "align") || !strcasecmp(prop, "alignment")) { if (w) w->align = (int)num; }
    else if (!strcasecmp(prop, "valid") || !strcasecmp(prop, "isvalid")) { if (w) w->is_valid = (num != 0); }
    /* MODALE: apre/chiude il dialogo come livello sopra la pagina (velo + input catturato). */
    else if (!strcasecmp(prop, "modal")) {
        if (num != 0) { if (w) gmb_form_modal_open(&w->base); else gmb_form_modal_open(&t->base); }
        else if (gmb_form_modal_control() == (w ? &w->base : &t->base)) gmb_form_modal_close();
    }
    /* ANIMAZIONE (percorso PIXEL): stessa superficie del percorso TUI. */
    else if (!strcasecmp(prop, "anim")) {
        if (str) {
            if (w) ctrl_anim_start(&w->base, w->base.handle, 0, str);
            else   ctrl_anim_start(&t->base, t->base.handle, 0, str);
        }
    }
    else control_extra_set(w ? &w->base : &t->base, prop, num, str);
    g_dirty = 1;
    /* Sporca il controllo modificato (prima e dopo): senza, un cambio di valore/
     * visibilita. su un widget FORM non veniva ridipinto quando il frame era
     * incrementale (es. la pillola del TAB restava sulla scheda vecchia). */
    /* Un widget con POPUP (dropdown/date) cambia ingombro: si ridisegna tutto. */
    if (w && (w->kind == W_DROPDOWN || w->kind == W_DATE)) gmb_form_invalidate_all();
    else { int nx0, ny0, nw0, nh0; form_control_px_rect(b ? &g_btns[i].base : &g_wid[i].base, &nx0, &ny0, &nw0, &nh0);
           (void)ox0; (void)oy0; (void)ow0; (void)oh0;
           gmb_form_invalidate(ox0, oy0, ow0, oh0);
           gmb_form_invalidate(nx0, ny0, nw0, nh0); }
}

double gmb_form_control_get(const char* name, const char* prop)
{
    int b; int i = ctrl_find(name, &b); if (i < 0) return tui_ctrl_get(name, prop); if (!prop) return 0;
    gmb_widget_t* w = b ? NULL : &g_wid[i];
    gmb_form_btn_t* t = b ? &g_btns[i] : NULL;
    if      (!strcasecmp(prop, "left") || !strcasecmp(prop, "x"))   return w ? w->base.x : t->base.x;
    else if (!strcasecmp(prop, "top") || !strcasecmp(prop, "y"))    return w ? w->base.y : t->base.y;
    else if (!strcasecmp(prop, "width") || !strcasecmp(prop, "w"))  return w ? w->base.width : t->base.width;
    else if (!strcasecmp(prop, "height") || !strcasecmp(prop, "h")) return w ? w->base.height : t->base.height;
    else if (!strcasecmp(prop, "visible"))                          return w ? w->base.visible : t->base.visible;
    else if (!strcasecmp(prop, "enabled"))                          return w ? w->base.enabled : t->base.enabled;
    else if (!strcasecmp(prop, "tabindex"))                         return w ? w->base.tab_index : t->base.tab_index;
    else if (!strcasecmp(prop, "tabstop"))                          return w ? w->base.tab_stop : t->base.tab_stop;
    else if (!strcasecmp(prop, "metric") || !strcasecmp(prop, "coordmode")) return w ? w->base.coord_mode : t->base.coord_mode;
    /* "handle" come nel percorso TUI (tui_ctrl_get): era l'unica proprietà comune ai
     * due registry che il percorso pixel non esponeva → CONTROL GET … "handle" = 0. */
    else if (!strcasecmp(prop, "handle"))                           return (double)(w ? w->base.handle : t->base.handle);
    else if (!strcasecmp(prop, "value") || !strcasecmp(prop, "selected") || !strcasecmp(prop, "index") || !strcasecmp(prop, "listindex")) return w ? wd_num(w) : 0;
    else if (!strcasecmp(prop, "listcount")) {
        /* Vedi form_sync_textview: idempotente, nessun costo sul percorso caldo. */
        form_sync_textview(w);
        return w ? w->nitems : 0;
    }
    /* Stile della riga corrente di una LISTBOX in vista virtuale (GMB_TV_S_*). */
    else if (!strcasecmp(prop, "rowstyle"))
        return (w && w->base.ctrl_kind == GMB_CK_LISTBOX && w->tv)
             ? (double)gmb_textview_row_style((const gmb_textview_t*)w->tv, (int)w->ival) : 0;
    else if (!strcasecmp(prop, "min") || !strcasecmp(prop, "minvalue")) return w ? w->vmin : 0;
    else if (!strcasecmp(prop, "max") || !strcasecmp(prop, "maxvalue")) return w ? w->vmax : 0;
    else if (!strcasecmp(prop, "step")) return w ? w->vstep : 0;
    else if (!strcasecmp(prop, "showpercent")) return w ? w->show_percent : 0;
    else if (!strcasecmp(prop, "align") || !strcasecmp(prop, "alignment")) return w ? w->align : 0;
    else if (!strcasecmp(prop, "valid") || !strcasecmp(prop, "isvalid")) return w ? w->is_valid : 0;
    { const char* extra = control_extra_get(w ? &w->base : &t->base, prop); if (extra) return atof(extra); }
    return 0;
}
const char* gmb_form_control_get_str(const char* name, const char* prop)
{
    int b; int i = ctrl_find(name, &b); if (i < 0) return tui_ctrl_get_str(name, prop); if (!prop) return "";
    if (!strcasecmp(prop, "caption") || !strcasecmp(prop, "text") || !strcasecmp(prop, "label")) {
        /* LISTBOX con vista virtuale: "text" = riga corrente della VISTA (markdown
         * ripulito / riga di diff), non l'etichetta. Stessa lettura del percorso TUI. */
        if (!b && g_wid[i].base.ctrl_kind == GMB_CK_LISTBOX && g_wid[i].tv) {
            static char _tvrow[1024];
            extern const char* gmb_textview_row(const gmb_textview_t*, int);
            const char* r = gmb_textview_row((const gmb_textview_t*)g_wid[i].tv, g_wid[i].ival);
            snprintf(_tvrow, sizeof _tvrow, "%s", r ? r : "");
            return _tvrow;
        }
        if (b) return g_btns[i].label; if (g_wid[i].strptr || g_wid[i].kind == W_TEXT) return wd_str(&g_wid[i]); return g_wid[i].label; }
    if (!strcasecmp(prop, "tooltip")) return b ? g_btns[i].tooltip : g_wid[i].tooltip;
    if (!strcasecmp(prop, "tag"))     return b ? g_btns[i].tag : g_wid[i].tag;
    if (!strcasecmp(prop, "name"))    return b ? g_btns[i].name : g_wid[i].name;
    if (!strcasecmp(prop, "format"))  return b ? "" : g_wid[i].dfmt;
    if (!strcasecmp(prop, "mask"))    return b ? "" : g_wid[i].dmask;
    if (!strcasecmp(prop, "barstyle")) return b ? "" : g_wid[i].bar_style;
    if ((!strcasecmp(prop, "items") || !strcasecmp(prop, "list")) && !b) {
        static char _it[1024]; int off = 0; _it[0] = 0;
        for (int k = 0; k < g_wid[i].nitems && off < (int)sizeof(_it) - 1; k++)
            off += snprintf(_it + off, sizeof(_it) - off, "%s%s", k ? "|" : "", g_wid[i].items[k]);
        return _it;
    }
    { const char* extra = control_extra_get(b ? &g_btns[i].base : &g_wid[i].base, prop); if (extra) return extra; }
    return "";
}
void gmb_form_control_move(const char* name, int x, int y, int ww, int hh)
{
    int b; int i = ctrl_find(name, &b); if (i < 0) { gmb_control_t* tc = gmb_tui_control_find_by_name(name); if (tc) { tc->x=x; tc->y=y; if (ww>0) tc->width=ww; if (hh>0) tc->height=hh; } return; }
    int* px; int* py; int* pw; int* ph;
    if (b) { px=&g_btns[i].base.x; py=&g_btns[i].base.y; pw=&g_btns[i].base.width; ph=&g_btns[i].base.height; }
    else   { px=&g_wid[i].base.x;  py=&g_wid[i].base.y;  pw=&g_wid[i].base.width;  ph=&g_wid[i].base.height;  }
    *px = x; *py = y; if (ww > 0) *pw = ww; if (hh > 0) *ph = hh;
    g_dirty = 1;
}
void gmb_form_control_focus(const char* name)
{
    int b; int i = ctrl_find(name, &b); if (i < 0) { gmb_control_t* tc = gmb_tui_control_find_by_name(name); if (tc) tc->focused = true; return; }
    if (b) { g_focus_btn = i; }
    else   { set_focus_wid(i); }
    g_dirty = 1;
}
void gmb_form_control_zorder(const char* name, int front)
{
    int b; int i = ctrl_find(name, &b); if (i < 0) return;
    if (!b && g_nwid > 1) {
        gmb_widget_t tmp = g_wid[i];
        if (front) { for (int k = i; k < g_nwid - 1; k++) g_wid[k] = g_wid[k + 1]; g_wid[g_nwid - 1] = tmp; }
        else       { for (int k = i; k > 0; k--) g_wid[k] = g_wid[k - 1]; g_wid[0] = tmp; }
    } else if (b && g_nbtn > 1) {
        gmb_form_btn_t tmp = g_btns[i];
        if (front) { for (int k = i; k < g_nbtn - 1; k++) g_btns[k] = g_btns[k + 1]; g_btns[g_nbtn - 1] = tmp; }
        else       { for (int k = i; k > 0; k--) g_btns[k] = g_btns[k - 1]; g_btns[0] = tmp; }
    }
    g_dirty = 1;
}

/* §11.7 Control: Invalidate/Refresh. Nel modello "draw-all" (ogni frame ridisegna i controlli)
 * entrambi marcano la form "sporca" → il prossimo paint ridisegna. (Refresh non forza un loop
 * qui: il frame successivo del loop applicativo è il repaint.) */
void gmb_form_control_invalidate(const char* name) { (void)name; g_dirty = 1; }
void gmb_form_control_refresh(const char* name)    { (void)name; g_dirty = 1; }

/* Chip/bottone pixel "virtuale" (barra tasti, toolbar): riusa draw_button_body con lo
 * stile del TEMA. state: 0=normale, 1=hover, 2=premuto. Serve ai draw_px_fn dei
 * controlli TUI-first per avere lo stesso rendering (centratura testo inclusa). */
void gmb_form_draw_chip(int x, int y, int w, int h, const char* label, int state)
{
    gmb_form_btn_t b; memset(&b, 0, sizeof(b));
    b.base.x = x; b.base.y = y; b.base.width = w; b.base.height = h;
    b.base.enabled = 1; b.base.visible = 1;
    b.style = gmb_widget_style_current();
    b.hover = (state == 1); b.pressed = (state == 2);
    snprintf(b.label, sizeof(b.label), "%s", label ? label : "");
    float sc = GMB_GFX_RENDER_SCALE(); if (sc <= 0.0f) sc = 1.0f;
    draw_button_body(&b, sc);
}

const char* gmb_form_widget_name(int i)    { return (i >= 0 && i < g_nwid) ? g_wid[i].name : ""; }
const char* gmb_form_widget_tooltip(int i) { return (i >= 0 && i < g_nwid) ? g_wid[i].tooltip : ""; }
const char* gmb_form_widget_tag(int i)     { return (i >= 0 && i < g_nwid) ? g_wid[i].tag : ""; }
int gmb_form_widget_visible(int i)         { return (i >= 0 && i < g_nwid) ? g_wid[i].base.visible : 0; }
int gmb_form_widget_enabled(int i)         { return (i >= 0 && i < g_nwid) ? g_wid[i].base.enabled : 0; }
int gmb_form_widget_tabindex(int i)        { return (i >= 0 && i < g_nwid) ? g_wid[i].base.tab_index : 0; }
int gmb_form_widget_tabstop(int i)         { return (i >= 0 && i < g_nwid) ? g_wid[i].base.tab_stop : 0; }
int gmb_form_add_button_css(int x, int y, int w, int h, const char* label, gmb_form_cb cb, const char* spec)
{
    int idx = gmb_form_add_button(x, y, w, h, label, cb);
    if (idx >= 0) {
        /* In TEXT il bottone vive nel registry TUI (vedi gmb_form_add_button): `idx` è
         * l'HANDLE TUI, non un indice in g_btns → la spec va applicata per handle. */
        if (!GMB_GFX_SCREEN_ON()) {
            extern void gmb_control_apply_style_handle(int handle, const char* spec);
            gmb_control_apply_style_handle(idx, spec);
            return idx;
        }
        style_apply(&g_btns[idx].style, spec); apply_base_props_btn(&g_btns[idx], spec);
        if (spec && strstr(spec, "primary")) {   /* primario = accento del tema (esplicito) */
            gmb_widget_style_t st = gmb_widget_style_current();
            unsigned a = (st.accent & 0xFFFFFFu) ? st.accent : st.fill_press;
            g_btns[idx].style.fill = (a & 0xFFFFFFu) | (0xFFu << 24);
            g_btns[idx].style.fill_hover = g_btns[idx].style.fill;
            g_btns[idx].style.fill_press = g_btns[idx].style.fill;
            g_btns[idx].style.text = 0xFFFFFFFFu;
        }
        g_dirty = 1; }
    return idx;
}

static int form_add_widget(int kind, int x, int y, int w, int h, const char* items, double* var)
{
    if (g_nwid >= GMB_FORM_MAX_WIDGETS)
    {
        /* MAI silenzioso: un controllo che non entrava nel registro semplicemente
         * non veniva disegnato ("alcuni controlli non si vedono"). */
        static int warned = 0;
        if (!warned) { warned = 1; fprintf(stderr, "[gmb_form] registro PIENO: GMB_FORM_MAX_WIDGETS=%d (controllo ignorato)\n", GMB_FORM_MAX_WIDGETS); }
        return -1;
    }
    gmb_widget_t* wd = &g_wid[g_nwid];
    memset(wd, 0, sizeof(*wd));
    wd->kind = kind; wd->base.x = x; wd->base.y = y; wd->base.width = w; wd->base.height = h; wd->var = var; wd->ival = var ? *var : 0.0;
    wd->base.visible = 1; wd->base.enabled = 1; wd->base.tab_stop = 1;
    g_last_is_tui = 0;   /* l'ultimo controllo creato è un FORM widget */
    /* Controlli a CONTENUTO: la dimensione la calcola il runtime, il programma ha dichiarato
     * solo la posizione → non va convertita (vedi gmb_control_t.coord_auto_w/h). */
    switch (kind) {
        case W_CHECK: case W_TOGGLE: case W_RADIO: case W_TABS: case W_MENUBAR:
        case W_DATE: case W_COLORPICKER:
            wd->base.coord_auto_w = 1; wd->base.coord_auto_h = 1; break;
        case W_TRACK: case W_DROPDOWN: case W_PROGRESS: case W_STATUSBAR: case W_SPINNER:
            wd->base.coord_auto_h = 1; break;
        default: break;
    }
    wd->style = gmb_widget_style_current();
    if (items) wd->nitems = form_split_items(items, wd->items, 32);
    g_dirty = 1;
    g_last_added = g_nwid;
    g_last_handle = g_nwid;   /* handle widget */
    wd->base.handle = g_nwid;  /* base Control: handle univoco */
    return g_nwid++;
}

int gmb_form_add_checkbox(int x, int y, const char* label, double* var)
{
    int i = form_add_widget(W_CHECK, x, y, 200, 22, NULL, var);
    if (i >= 0) snprintf(g_wid[i].label, sizeof(g_wid[i].label), "%s", label ? label : "");
    return i;
}
int gmb_form_add_radio(int x, int y, const char* items, double* var)
{
    if (!GMB_GFX_SCREEN_ON())
    {
        extern gmb_control_t* gmb_tui_add_radiogroup(int, int, int, int, const char*);
        extern void gmb_tui_bind_value(int, double*);
        gmb_control_t* c = gmb_tui_add_radiogroup(x, y, 200, 22, items);
        if (!c) return -1;
        if (var) gmb_tui_bind_value(c->handle, var);
        gmb_form_note_handle(c->handle);
        return c->handle;
    }
    int i = form_add_widget(W_RADIO, x, y, 200, 22, items, var);
    if (i >= 0) g_wid[i].base.height = g_wid[i].nitems * 22;
    return i;
}
void gmb_form_set_last_value(double v)
{
    int i = g_last_added;
    if (i >= 0 && i < g_nwid) { g_wid[i].ival = v; if (g_wid[i].var) *(g_wid[i].var) = v; g_dirty = 1; }
}
int gmb_form_add_track(int x, int y, int w, double vmin, double vmax, double* var)
{
    if (!GMB_GFX_SCREEN_ON())
    {
        extern gmb_control_t* gmb_tui_add_slider(int, int, int, int, int, int);
        extern void gmb_tui_bind_value(int, double*);
        gmb_control_t* c = gmb_tui_add_slider(x, y, w, (int)vmin, (int)vmax, (int)(var ? *var : vmin));
        if (!c) return -1;
        if (var) gmb_tui_bind_value(c->handle, var);
        gmb_form_note_handle(c->handle);
        return c->handle;
    }
    int i = form_add_widget(W_TRACK, x, y, w, 24, NULL, var);
    if (i >= 0) { g_wid[i].vmin = vmin; g_wid[i].vmax = vmax; }
    return i;
}
int gmb_form_add_dropdown(int x, int y, int w, const char* items, double* var)
{
    if (!GMB_GFX_SCREEN_ON())
    {
        extern gmb_control_t* gmb_tui_add_combobox(int, int, int, const char*);
        extern void gmb_tui_bind_value(int, double*);
        gmb_control_t* c = gmb_tui_add_combobox(x, y, w, items);
        if (!c) return -1;
        if (var) gmb_tui_bind_value(c->handle, var);
        gmb_form_note_handle(c->handle);
        return c->handle;
    }
    return form_add_widget(W_DROPDOWN, x, y, w, 28, items, var);
}

/* Factory PIXEL esplicita (senza dispatch polimorfico TUI/GRAPHICS): serve ai test
 * headless e a chi vuole il widget pixel anche senza screen attivo. kind = GMB_PX_*. */
int gmb_form_add_widget_px(int kind, int x, int y, int w, int h, const char* items, double* var)
{
    return form_add_widget(kind, x, y, w, h, items, var);
}

/* Factory PIXEL del checkbox: imposta il caption (test: il testo accanto al quadratino). */
int gmb_form_add_checkbox_px(int x, int y, const char* label, double* var)
{
    int i = form_add_widget(W_CHECK, x, y, 200, 22, NULL, var);
    if (i >= 0) snprintf(g_wid[i].label, sizeof(g_wid[i].label), "%s", label ? label : "");
    return i;
}

/* Caption corrente di un widget pixel (per i test: il testo deve essere quello
 * dichiarato, non la larghezza o una stringa vuota). */
const char* gmb_form_widget_caption(int i)
{
    return (i >= 0 && i < g_nwid) ? g_wid[i].label : "";
}

/* PANEL: card di sezione (sfondo) con titolo opzionale. Va creato PRIMA dei
 * controlli che ospita, cosi' resta dietro (ordine di registrazione). */
int gmb_form_add_panel(int x, int y, int w, int h, const char* title)
{
    int i = form_add_widget(W_PANEL, x, y, w, h, NULL, NULL);
    if (i >= 0) snprintf(g_wid[i].label, sizeof(g_wid[i].label), "%s", title ? title : "");
    return i;
}

int gmb_form_add_progress(int x, int y, int w, const double* var)
{
    int h = form_add_widget(W_PROGRESS, x, y, w, 16, NULL, (double*)var);
    if (h >= 0 && h < g_nwid) g_wid[h].show_percent = 1;   /* default: mostra la % (come Clipper) */
    return h;
}
int gmb_form_add_progress_v(int x, int y, int w, double value)
{
    int h = gmb_form_add_progress(x, y, w, NULL);
    if (h >= 0 && h < g_nwid) { g_wid[h].ival = value; if (g_wid[h].var) *(g_wid[h].var) = value; g_dirty = 1; }
    return h;
}
static int gfx_add_widget(int kind, int x, int y, int w, int h, const char* label, const char* items)
{
    int idx = form_add_widget(kind, x, y, w, h, items, NULL);
    if (idx >= 0) snprintf(g_wid[idx].label, sizeof(g_wid[idx].label), "%s", label ? label : "");
    return idx;
}
int gmb_form_add_canvas(int x, int y, int w, int h) { return gfx_add_widget(W_CANVAS, x, y, w, h, NULL, NULL); }
int gmb_form_add_image(int x, int y, int w, int h, const char* label) { return gfx_add_widget(W_IMAGE, x, y, w, h, label, NULL); }
int gmb_form_add_imagebutton(int x, int y, int w, int h, const char* label) { return gfx_add_widget(W_IMAGEBUTTON, x, y, w, h, label, NULL); }
int gmb_form_add_qr(int x, int y, int w, int h, const char* text) { return gfx_add_widget(W_QR, x, y, w, h, text, NULL); }
int gmb_form_add_richtext(int x, int y, int w, int h, const char* text) { return gfx_add_widget(W_RICHTEXT, x, y, w, h, text, text); }
int gmb_form_add_halfblock(int x, int y, int w, int h, const char* label) { return gfx_add_widget(W_HALFBLOCK, x, y, w, h, label, NULL); }
int gmb_form_add_tiling(int x, int y, int w, int h, const char* label) { return gfx_add_widget(W_TILING, x, y, w, h, label, NULL); }
static int grid_cell(const gmb_widget_t* wd, int r, int c, char* out, int cap)
{
    const char* p = wd->gdata; int row = 0;
    while (*p && row < r) { if (*p == ';') row++; p++; }
    if (row != r) { out[0] = 0; return 0; }
    int col = 0;
    while (*p && *p != ';' && col < c) { if (*p == '|') col++; p++; }
    if (col != c) { out[0] = 0; return 0; }
    int i = 0; while (*p && *p != ';' && *p != '|' && i < cap - 1) out[i++] = *p++;
    out[i] = 0; return 1;
}
/* ── RENDERER PIXEL DEL MODELLO UNICO ───────────────────────────────────────
 * Il controllo TUI *è* un gmb_widget_t: qui non si converte nulla e non si
 * costruisce un widget temporaneo. Si dipinge lo stato esistente con
 * draw_one_widget(), l'unico renderer grafico dei controlli. */
void gmb_widget_draw_px(void* u, gmb_control_t* c)
{
    gmb_widget_t* g = (gmb_widget_t*)(u ? u : c);
    if (!g || !c) return;
    /* Stato del puntatore dal controllo REALE (registry TUI): il renderer condiviso
     * legge i flag dalla base, così hover/press arrivano anche da questo percorso. */
    if ((gmb_control_t*)g != c) { g->base.hovered = c->hovered; g->base.pressed = c->pressed; }
    float sc = GMB_GFX_RENDER_SCALE(); if (sc <= 0.0f) sc = 1.0f;
    /* Le factory TUI posizionano in CELLE finché il frame non calcola il rect
     * PIXEL: qui si usa il rect pixel, come ogni altro renderer grafico. La
     * geometria LOGICA (dichiarata dal programma) si ripristina subito dopo:
     * il transform del frame riparte sempre da x/y/w/h, mai dal pixel. */
    int lx = c->x, ly = c->y, lw = c->width, lh = c->height;
    if (c->px_w > 0) { g->base.x = c->px_x; g->base.y = c->px_y; g->base.width = c->px_w; g->base.height = c->px_h; }
    if (g->kind == W_GRID)
    {
        /* La griglia TUI non ha intestazioni: se ne sintetizza una (vuota) per
         * avere la STESSA struttura della griglia GUI (banda header + separatori
         * di colonna). È una PROIEZIONE per il renderer, non uno stato parallelo.
         * Le celle sono una lista (separatore `|`), come nel contratto TUI: si
         * ricostruisce la stessa stringa che il renderer pixel interpreta
         * (righe separate da `;` DENTRO il contenuto delle celle, come prima). */
        if (g->cells_count > 0)   /* griglia TUI (le GUI usano gnc/gdata diretti) */
        {
            char data[2048]; int o = 0; data[0] = 0;
            for (int i = 0; i < g->cells_count && o < (int)sizeof(data) - 1; i++)
                o += snprintf(data + o, sizeof(data) - (size_t)o, "%s%s", i ? "|" : "", g->cells[i]);
            int cols = 1; { const char* p = data; while (*p && *p != ';') { if (*p == '|') cols++; p++; } }
            static char hb[128]; int ho = 0;
            for (int i = 0; i < cols && ho < 120; i++)
                ho += snprintf(hb + ho, sizeof(hb) - (size_t)ho, "%s ", i ? "|" : "");
            g->gnc = form_split_items(hb, g->ghead, 8);
            snprintf(g->gdata, sizeof(g->gdata), "%s", data);
            int r = 1; for (const char* p = g->gdata; *p; p++) if (*p == ';') r++;
            g->gnr = r; if (g->gnr > 64) g->gnr = 64;
            for (int k = 0; k < g->gnr; k++) g->gorder[k] = k;
            g->gsort_col = -1;
            g->first = 0;
        }
    }
    draw_one_widget(g, sc);
    g->base.x = lx; g->base.y = ly; g->base.width = lw; g->base.height = lh;
}
int gmb_form_add_grid(int x, int y, int w, int h, const char* headers, const char* data, double* var)
{
    if (!GMB_GFX_SCREEN_ON())
    {
        extern gmb_control_t* gmb_tui_add_grid(int, int, int, int, int, const char*);
        extern void gmb_tui_bind_value(int, double*);
        int cols = 0; { const char* p = headers; if (p && *p) { cols = 1; for (; *p; p++) if (*p == '|') cols++; } }
        gmb_control_t* c = gmb_tui_add_grid(x, y, w, h, cols, data);
        if (!c) return -1;
        if (var) gmb_tui_bind_value(c->handle, var);
        gmb_form_note_handle(c->handle);
        return c->handle;
    }
    int i = form_add_widget(W_GRID, x, y, w, h, NULL, var);
    if (i >= 0) {
        gmb_widget_t* wd = &g_wid[i];
        wd->gnc = form_split_items(headers, wd->ghead, 8);
        snprintf(wd->gdata, sizeof(wd->gdata), "%s", data ? data : "");
        int r = 1; for (const char* p = wd->gdata; *p; p++) if (*p == ';') r++;
        wd->gnr = r; if (wd->gnr > 64) wd->gnr = 64;
        for (int k = 0; k < wd->gnr; k++) wd->gorder[k] = k;
        wd->gsort_col = -1;
    }
    return i;
}
int gmb_form_add_filedialog(int x, int y, int w, int h, const char* dir, void* strptr)
{
    int i = form_add_widget(W_FILE, x, y, w, h, NULL, NULL);
    if (i >= 0) {
        gmb_widget_t* wd = &g_wid[i];
        wd->strptr = strptr;
        snprintf(wd->label, sizeof(wd->label), "%s", (dir && *dir) ? dir : ".");
        DIR* d = opendir(wd->label);
        if (d) { struct dirent* e; while ((e = readdir(d)) && wd->nbig < 64) { if (e->d_name[0] == '.') continue; snprintf(wd->big[wd->nbig++], 56, "%s", e->d_name); } closedir(d); }
    }
    return i;
}
int gmb_form_add_tree(int x, int y, int w, int h, const char* items, double* var)
{
    if (!GMB_GFX_SCREEN_ON())
    {
        extern gmb_control_t* gmb_tui_add_treeview(int, int, int, int, const char*);
        extern void gmb_tui_bind_value(int, double*);
        gmb_control_t* c = gmb_tui_add_treeview(x, y, w, h, items);
        if (!c) return -1;
        if (var) gmb_tui_bind_value(c->handle, var);
        gmb_form_note_handle(c->handle);
        return c->handle;
    }
    int i = form_add_widget(W_TREE, x, y, w, h, items, var);
    return i;
}

/* Campo di testo pixel con caret/editing (cursore/editing comune della base Control).
 * `strptr` e' un gmb_string_t* del programma (INTO var$): il testo vive li'. */
int gmb_form_add_textbox(int x, int y, int w, int h, void* strptr)
{
    /* TEXT mode (headless/TUI): il TEXTBOX è un controllo TUI registrato, come checkbox e
     * button. Prima finiva in g_wid (handle 0) e il registry TUI veniva sovrascritto: CONTROL
     * GET/GETS per nome non trovavano più il controllo (handle collision fra i due registry). */
    if (!GMB_GFX_SCREEN_ON())
    {
        extern gmb_control_t* gmb_tui_add_textinput(int, int, int, const char*);
        const char* init = strptr ? ((gmb_string_t*)strptr)->data : "";
        gmb_control_t* c = gmb_tui_add_textinput(x, y, w, init ? init : "");
        if (!c) return -1;
        if (strptr) gmb_tui_bind_str(c->handle, (gmb_string_t*)strptr);
        gmb_form_note_handle(c->handle);
        return c->handle;
    }
    int i = form_add_widget(W_TEXT, x, y, w, h, NULL, NULL);
    if (i >= 0) { g_wid[i].strptr = strptr; g_wid[i].tcur = strptr ? (int)strlen(((gmb_string_t*)strptr)->data ? ((gmb_string_t*)strptr)->data : "") : 0; }
    return i;
}
int gmb_form_add_datepicker(int x, int y, void* strptr, const char* fmt)
{
    int i = form_add_widget(W_DATE, x, y, 150, 24, NULL, NULL);
    if (i >= 0) {
        gmb_widget_t* wd = &g_wid[i];
        wd->strptr = strptr;
        const char* v = strptr ? ((gmb_string_t*)strptr)->data : "";
        snprintf(wd->dfmt, sizeof(wd->dfmt), "%s", (fmt && *fmt) ? fmt : "dd/mm/yyyy");
        int yy = 0, mm = 0, dd = 0;
        time_t t = time(NULL); struct tm* lt = localtime(&t);
        if (v && sscanf(v, "%d-%d-%d", &yy, &mm, &dd) == 3) {
            wd->dy = yy; wd->dm = mm; wd->sy = yy; wd->sm = mm; wd->sd = dd; wd->dday = dd;
        } else {   /* nessun valore specificato: si usa la data odierna */
            wd->dy = lt->tm_year + 1900; wd->dm = lt->tm_mon + 1; wd->dday = lt->tm_mday;
            wd->sy = wd->dy; wd->sm = wd->dm; wd->sd = wd->dday;
        }
        if (!wd->dm) { wd->dy = 2026; wd->dm = 1; }
        date_mask(wd->dfmt, wd->dmask, sizeof(wd->dmask)); wd->dcur = 0;
    }
    return i;
}
int gmb_form_add_toggle(int x, int y, const char* label, double* var)
{
    if (!GMB_GFX_SCREEN_ON())
    {
        extern gmb_control_t* gmb_tui_add_toggle(int, int, int, const char*);
        extern void gmb_tui_bind_value(int, double*);
        gmb_control_t* c = gmb_tui_add_toggle(x, y, 220, label);
        if (!c) return -1;
        if (var) gmb_tui_bind_value(c->handle, var);
        gmb_form_note_handle(c->handle);
        return c->handle;
    }
    int i = form_add_widget(W_TOGGLE, x, y, 220, 24, NULL, var);
    if (i >= 0) snprintf(g_wid[i].label, sizeof(g_wid[i].label), "%s", label ? label : "");
    return i;
}
int gmb_form_add_spinner(int x, int y, int w, double vmin, double vmax, double step, double* var)
{
    int i = form_add_widget(W_SPINNER, x, y, w, 28, NULL, var);
    if (i >= 0) {
        g_wid[i].vmin = vmin; g_wid[i].vmax = vmax; g_wid[i].vstep = step > 0 ? step : 1;
        /* Valore INIZIALE dentro il range: la variabile INTO parte da 0 e il
         * controllo mostrava "0" anche con min=1 (valore fuori scala). */
        double v = wd_num(&g_wid[i]);
        if (v < vmin) { wd_set_num(&g_wid[i], vmin); }
        else if (v > vmax) { wd_set_num(&g_wid[i], vmax); }
        g_dirty = 1;
    }
    return i;
}
int gmb_form_add_statusbar(int x, int y, int w, const char* text)
{
    if (!GMB_GFX_SCREEN_ON())
    {
        extern gmb_control_t* gmb_tui_add_statusbar(int, int, int, const char*);
        gmb_control_t* c = gmb_tui_add_statusbar(x, y, w, text);
        if (!c) return -1;
        gmb_form_note_handle(c->handle);
        return c->handle;
    }
    int i = form_add_widget(W_STATUSBAR, x, y, w, 24, NULL, NULL);
    if (i >= 0) snprintf(g_wid[i].label, sizeof(g_wid[i].label), "%s", text ? text : "");
    return i;
}
int gmb_form_add_tabs(int x, int y, const char* items, double* var)
{
    if (!GMB_GFX_SCREEN_ON())
    {
        extern gmb_control_t* gmb_tui_add_tab(int, int, int, const char*);
        extern void gmb_tui_bind_value(int, double*);
        gmb_control_t* c = gmb_tui_add_tab(x, y, 60, items);
        if (!c) return -1;
        if (var) gmb_tui_bind_value(c->handle, var);
        gmb_form_note_handle(c->handle);
        return c->handle;
    }
    return form_add_widget(W_TABS, x, y, 60, 30, items, var);
}
int gmb_form_add_menubar(int x, int y, const char* items, double* var)
{
    if (!GMB_GFX_SCREEN_ON())
    {
        extern gmb_control_t* gmb_tui_add_menu(int, int, int, const char*);
        extern void gmb_tui_bind_value(int, double*);
        gmb_control_t* c = gmb_tui_add_menu(x, y, 400, items);
        if (!c) return -1;
        if (var) gmb_tui_bind_value(c->handle, var);
        gmb_form_note_handle(c->handle);
        return c->handle;
    }
    return form_add_widget(W_MENUBAR, x, y, 400, 24, items, var);
}
int gmb_form_add_listbox(int x, int y, int w, int h, const char* items, double* var)
{
    if (!GMB_GFX_SCREEN_ON())
    {
        extern gmb_control_t* gmb_tui_add_listbox(int, int, int, int, const char*);
        extern void gmb_tui_bind_value(int, double*);
        gmb_control_t* c = gmb_tui_add_listbox(x, y, w, h, items);
        if (!c) return -1;
        if (var) gmb_tui_bind_value(c->handle, var);
        gmb_form_note_handle(c->handle);
        return c->handle;
    }
    return form_add_widget(W_LISTBOX, x, y, w, h, items, var);
}
int gmb_form_add_colorpicker(int x, int y, const char* palette, double* var)
{
    int i = form_add_widget(W_COLORPICKER, x, y, 0, 0, NULL, var);
    if (i >= 0) {
        gmb_widget_t* wd = &g_wid[i];
        char buf[256]; snprintf(buf, sizeof(buf), "%s", palette ? palette : "");
        char* sv = NULL;
        for (char* tk = strtok_r(buf, ",", &sv); tk && wd->ncolors < 16; tk = strtok_r(NULL, ",", &sv)) {
            unsigned int c = (unsigned int)strtoul(tk, NULL, 16); wd->colors[wd->ncolors++] = 0xFF000000u | (c & 0xFFFFFFu);
        }
        if (!wd->ncolors) { unsigned int def[8] = { 0xFF000000u,0xFFFFFFFFu,0xFFFF0000u,0xFF00C000u,0xFF3060FFu,0xFFFFD400u,0xFFFF00FFu,0xFF00E5FFu }; for (int k = 0; k < 8; k++) wd->colors[wd->ncolors++] = def[k]; }
        wd->base.width = 8 * 26; wd->base.height = ((wd->ncolors + 7) / 8) * 26;
    }
    return i;
}

/* Word-wrap grezzo su pixel-width (device). Ritorna il numero di righe. */
static int form_wrap(const char* text, int maxw, char out[][160], int cap)
{
    int n = 0; char cur[160]; cur[0] = 0;
    const char* p = text ? text : "";
    while (*p && n < cap) {
        while (*p == ' ') p++;
        const char* s = p; while (*p && *p != ' ') p++;
        int wl = (int)(p - s); if (wl > 150) wl = 150;
        char word[160]; memcpy(word, s, (size_t)wl); word[wl] = 0;
        char cand[160];
        if (cur[0]) snprintf(cand, sizeof(cand), "%s %s", cur, word);
        else        snprintf(cand, sizeof(cand), "%s", word);
        if (cur[0] && GMB_GFX_TEXT_W(cand) > maxw) { snprintf(out[n++], 160, "%s", cur); snprintf(cur, sizeof(cur), "%s", word); }
        else snprintf(cur, sizeof(cur), "%s", cand);
    }
    if (cur[0] && n < cap) snprintf(out[n++], 160, "%s", cur);
    return n;
}

/* Dialog grafico modale (ALERT/CONFIRM in grafica): FINESTRA (titolo+X+corpo) con
 * messaggio (word-wrap) e 1-3 bottoni stilizzati. Ritorna l'indice premuto (0..2) o -1.
 * GPM: gira come task (poll + park); modal, blocca solo il task chiamante. */
/* WindowBase-based: il dialog e' una finestra (Form) derivata dalla base comune.
 * Il loop (Load/Activate/Paint/input/Unload + park) e' in gmb_form_win_run. */
typedef struct {
    const char* title;
    const char* icon;
    const char* labels[3];
    int nbtn;
    int px, py, pw, ph, tb, bw, bh, gap, th, icon_w;
    char lines[8][160];
    int nlines;
    gmb_widget_style_t base;
    gmb_form_btn_t dlg[3];
    int hover_i, press_i;
} dlg_ctx_t;

static void dlg_draw(void* vctx)
{
    dlg_ctx_t* c = vctx;
    int px = c->px, py = c->py, pw = c->pw, ph = c->ph, tb = c->tb, th = c->th;
    gmb_widget_style_t* bp = &c->base;
    float sc = GMB_GFX_RENDER_SCALE(); if (sc <= 0.0f) sc = 1.0f;
    g_dirty = 0;   /* il form sotto non si ridisegna sopra la finestra modale */
    GMB_GFX_FILL_RRECT(px + 5, py + 5, pw, ph, 10, bp->shadow);
    GMB_GFX_FILL_RRECT(px, py, pw, ph, 10, bp->body);
    GMB_GFX_FILL_RRECT(px, py, pw, tb + 8, 10, bp->title_bg);
    GMB_GFX_LINE(px, py + tb - 2, px + pw - 1, py + tb - 2, GFX_RGB(bp->title_bg), "BF");
    GMB_GFX_DRAW_TEXT(c->title ? c->title : "", px + 14, py + (tb - 16) / 2, 0, GFX_RGB(bp->title_fg));
    GMB_GFX_FILL_RRECT(px + pw - 26, py + 8, 18, 18, 4, bp->shadow);
    GMB_GFX_DRAW_TEXT("x", px + pw - 21, py + 7, 0, GFX_RGB(bp->title_fg));
    GMB_GFX_STROKE_RRECT(px, py, pw, ph, 10, bp->border);
    int mx = px + 18;
    if (c->icon_w > 0) {
        unsigned int ic = 0xFF3B82F6u; const char* gl = "i";
        if (!strcasecmp(c->icon, "question")) { ic = 0xFF3B82F6u; gl = "?"; }
        else if (!strcasecmp(c->icon, "warn") || !strcasecmp(c->icon, "warning")) { ic = 0xFFF5A524u; gl = "!"; }
        else if (!strcasecmp(c->icon, "error")) { ic = 0xFFE5484Du; gl = "x"; }
        int icy = py + tb + 14 + (c->nlines * (th + 6)) / 2;
        GMB_GFX_FILL_CIRCLE(px + 40, icy, 40, ic);
        GMB_GFX_DRAW_TEXT(gl, px + 40, icy - th / 2, 1, GFX_RGB(0xFFFFFFu));
        mx = px + 18 + c->icon_w;
    }
    for (int li = 0; li < c->nlines; li++)
        GMB_GFX_DRAW_TEXT(c->lines[li], mx, py + tb + 14 + li * (th + 6), 0, GFX_RGB(bp->text));
    for (int i = 0; i < c->nbtn; i++) { c->dlg[i].hover = (c->hover_i == i); c->dlg[i].pressed = (c->press_i == i); draw_button_body(&c->dlg[i], sc); }
}

static int dlg_evcb(gmb_form_win_t* w, int ev, int x, int y, void* vctx)
{
    dlg_ctx_t* c = vctx;
    if (ev == GMB_EV_KEYPRESS) {
        unsigned ch = (unsigned)x;
        if (ch == '\r' || ch == '\n') { w->result = 0; return 1; }
        if (ch == 0x1b) { w->result = -1; return 1; }
        return 0;
    }
    if (ev == GMB_EV_MOUSEDOWN || ev == GMB_EV_MOUSEUP || ev == GMB_EV_MOUSEMOVE) {
        int hi = -1;
        for (int i = 0; i < c->nbtn; i++) {
            gmb_form_btn_t* b = &c->dlg[i];
            if (x >= b->base.x && x < b->base.x + b->base.width && y >= b->base.y && y < b->base.y + b->base.height) hi = i;
        }
        if (ev == GMB_EV_MOUSEDOWN && hi >= 0) c->press_i = hi;
        else if (ev == GMB_EV_MOUSEUP) { int was = c->press_i; c->press_i = -1; if (was >= 0 && was == hi) { w->result = was; return 1; } }
        c->hover_i = hi;
    }
    return 0;
}

int gmb_form_dialog(const char* title, const char* msg, const char* b0, const char* b1, const char* b2, const char* spec, const char* icon)
{
    if (!GMB_GFX_SCREEN_ON()) return 0;   /* headless/TUI: default */
    dlg_ctx_t c; memset(&c, 0, sizeof(c));
    c.title = title; c.icon = icon;
    c.labels[0] = b0; c.labels[1] = b1; c.labels[2] = b2;
    c.nbtn = (b2 && *b2) ? 3 : ((b1 && *b1) ? 2 : 1);
    c.tb = 34; c.bw = 120; c.bh = 36; c.gap = 12; c.hover_i = -1; c.press_i = -1;

    int sw = GMB_GFX_SCREEN_W(), sh = GMB_GFX_SCREEN_H();
    float sc = GMB_GFX_RENDER_SCALE(); if (sc <= 0.0f) sc = 1.0f;
    c.th = (int)(GMB_GFX_TEXT_H() / sc + 0.5f); if (c.th <= 0) c.th = 14;

    int pw = 460; if (pw > sw - 20) pw = sw - 20;
    c.icon_w = (icon && *icon && strcasecmp(icon, "none") != 0) ? 56 : 0;
    c.nlines = form_wrap(msg, (int)((pw - 36 - c.icon_w) * sc), c.lines, 8);
    if (c.nlines < 1) { snprintf(c.lines[0], 160, "%s", msg ? msg : ""); c.nlines = 1; }

    int ph = c.tb + 16 + c.nlines * (c.th + 6) + 16 + c.bh + 18;
    if (ph < 150) ph = 150;
    if (ph > sh - 20) ph = sh - 20;
    c.pw = pw; c.ph = ph; c.px = (sw - pw) / 2; c.py = (sh - ph) / 2;

    gmb_widget_style_t base = gmb_widget_style_current();
    base.body = 0xFFEAF3FFu; base.text = 0xFF10233Bu;
    base.title_bg = 0xFF1E3A8Au; base.title_fg = 0xFFFFFFFFu;
    base.border = 0xFF94A3B8u;
    c.base = base;
    int totalw = c.nbtn * c.bw + (c.nbtn - 1) * c.gap;
    int bx = c.px + c.pw - 18 - totalw, by = c.py + c.ph - 18 - c.bh;
    for (int i = 0; i < c.nbtn; i++) {
        c.dlg[i].base.x = bx + i * (c.bw + c.gap); c.dlg[i].base.y = by; c.dlg[i].base.width = c.bw; c.dlg[i].base.height = c.bh;
        c.dlg[i].base.enabled = 1; c.dlg[i].style = base;
        if (i == 0) c.dlg[i].style.fill = base.fill_hover;   /* default = enfatizzato */
        snprintf(c.dlg[i].label, sizeof(c.dlg[i].label), "%s", c.labels[i] ? c.labels[i] : "");
        if (spec && *spec) { style_apply(&c.dlg[i].style, spec); apply_base_props_btn(&c.dlg[i], spec); }
    }

    gmb_form_win_t w;
    gmb_form_win_init(&w);
    snprintf(w.caption, sizeof(w.caption), "%s", title ? title : "");
    w.result = -1;                               /* ESC/chiudi -> -1 */
    gmb_form_win_run(&w, dlg_draw, dlg_evcb, &c, 16);

    GMB_GFX_CLS(0); g_dirty = 1;   /* il form si ridisegna al prossimo present */
    return w.result;
}



/* Dialogo stampa (PRINTERDIALOG): stampante, copie (+/-), fronte/retro, Stampa/Annulla.
 * Ritorna 0 = Stampa, 1 = Annulla. Scrive i target se non NULL. */
typedef struct {
    int px, py, pw, ph, tb, th;
    int ncopies, dpx;
    const char* pshot; int pshot_at, pframe;
    gmb_widget_style_t st;
    gmb_form_btn_t bt[2];
    int hover_i, press_i;
} pdlg_ctx_t;

static void pdlg_draw(void* vctx)
{
    pdlg_ctx_t* c = vctx;
    int px = c->px, py = c->py, pw = c->pw, ph = c->ph, tb = c->tb, th = c->th;
    float sc = GMB_GFX_RENDER_SCALE(); if (sc <= 0) sc = 1;
    GMB_GFX_CLS(0); g_dirty = 0;
    GMB_GFX_FILL_RRECT(px + 5, py + 5, pw, ph, 10, c->st.shadow);
    GMB_GFX_FILL_RRECT(px, py, pw, ph, 10, c->st.body);
    GMB_GFX_FILL_RRECT(px, py, pw, tb + 8, 10, c->st.title_bg);
    GMB_GFX_DRAW_TEXT("Stampa", px + 14, py + (tb - 16) / 2, 0, GFX_RGB(c->st.title_fg));
    GMB_GFX_STROKE_RRECT(px, py, pw, ph, 10, c->st.border);
    GMB_GFX_DRAW_TEXT("Stampante:  Default Printer", px + 18, py + tb + 16, 0, GFX_RGB(c->st.text));
    char cb[64]; snprintf(cb, sizeof(cb), "Copie:  %d     [+ / -]", c->ncopies);
    GMB_GFX_DRAW_TEXT(cb, px + 18, py + tb + 44, 0, GFX_RGB(c->st.text));
    GMB_GFX_DRAW_TEXT(c->dpx ? "[x] Fronte/retro" : "[ ] Fronte/retro", px + 18, py + tb + 72, 0, GFX_RGB(c->st.text));
    for (int i = 0; i < 2; i++) { c->bt[i].hover = (c->hover_i == i); c->bt[i].pressed = (c->press_i == i); draw_button_body(&c->bt[i], sc); }
    if (c->pshot && *c->pshot && c->pshot_at && ++c->pframe == c->pshot_at) GMB_GFX_SAVE_PNG(c->pshot);
}

static int pdlg_evcb(gmb_form_win_t* w, int ev, int x, int y, void* vctx)
{
    pdlg_ctx_t* c = vctx;
    int px = c->px, py = c->py, tb = c->tb, th = c->th;
    if (ev == GMB_EV_KEYPRESS) {
        unsigned ch = (unsigned)x;
        if (ch == '\r' || ch == '\n') { w->result = 0; return 1; }
        if (ch == 0x1b) { w->result = 1; return 1; }
        return 0;
    }
    if (ev == GMB_EV_MOUSEDOWN || ev == GMB_EV_MOUSEUP || ev == GMB_EV_MOUSEMOVE) {
        if (ev == GMB_EV_MOUSEDOWN && x >= px + 18 && x < px + 200 && y >= py + tb + 44 && y < py + tb + 44 + th) { if (x >= px + 110) c->ncopies++; else if (c->ncopies > 1) c->ncopies--; return 0; }
        if (ev == GMB_EV_MOUSEDOWN && x >= px + 18 && x < px + 180 && y >= py + tb + 72 && y < py + tb + 72 + th) { c->dpx = !c->dpx; return 0; }
        int hi = -1;
        for (int i = 0; i < 2; i++) if (x >= c->bt[i].base.x && x < c->bt[i].base.x + c->bt[i].base.width && y >= c->bt[i].base.y && y < c->bt[i].base.y + c->bt[i].base.height) hi = i;
        if (ev == GMB_EV_MOUSEDOWN) { c->press_i = hi; if (hi >= 0) c->hover_i = hi; }
        else if (ev == GMB_EV_MOUSEUP) { int was = c->press_i; c->press_i = -1; if (was >= 0 && was == hi) { w->result = was; return 1; } }
        else c->hover_i = hi;
    }
    return 0;
}

int gmb_form_printerdialog(void* pstr, double* copies, double* duplex)
{
    if (!GMB_GFX_SCREEN_ON()) return 1;
    pdlg_ctx_t c; memset(&c, 0, sizeof(c));
    int sw = GMB_GFX_SCREEN_W(), sh = GMB_GFX_SCREEN_H();
    float sc = GMB_GFX_RENDER_SCALE(); if (sc <= 0) sc = 1;
    c.th = (int)(GMB_GFX_TEXT_H() / sc + 0.5f); if (c.th <= 0) c.th = 14;
    c.tb = 34; c.pw = 380; c.ph = 200; c.px = (sw - c.pw) / 2; c.py = (sh - c.ph) / 2;
    c.st = gmb_widget_style_current();
    c.ncopies = copies ? (int)(*copies + 0.5) : 1; if (c.ncopies < 1) c.ncopies = 1;
    c.dpx = duplex ? (*duplex != 0) : 0;
    const char* lab[2] = { "Stampa", "Annulla" };
    int bw = 120, bh = 34, bx = c.px + c.pw - 18 - (2 * bw + 12), by = c.py + c.ph - 18 - bh;
    for (int i = 0; i < 2; i++) { c.bt[i].base.x = bx + i * (bw + 12); c.bt[i].base.y = by; c.bt[i].base.width = bw; c.bt[i].base.height = bh; c.bt[i].base.enabled = 1; c.bt[i].style = c.st; snprintf(c.bt[i].label, sizeof(c.bt[i].label), "%s", lab[i]); }
    c.pshot = gmb_opt_env("GMB_FORM_SHOT"); { const char* psf = gmb_opt_env("GMB_FORM_SHOT_FRAME"); c.pshot_at = (psf && *psf) ? atoi(psf) : 0; }
    c.hover_i = -1; c.press_i = -1;

    gmb_form_set_exclusive(1);
    gmb_form_win_t w; gmb_form_win_init(&w);
    snprintf(w.caption, sizeof(w.caption), "Stampa");
    w.result = 1;                                 /* default: annulla/chiuso */
    gmb_form_win_run(&w, pdlg_draw, pdlg_evcb, &c, 16);
    GMB_GFX_CLS(0); gmb_form_set_exclusive(0);
    int result = w.result;
    if (result == 0) { if (pstr) *(gmb_string_t*)pstr = gmb_string_alloc("Default Printer"); if (copies) *copies = c.ncopies; if (duplex) *duplex = c.dpx; }
    return result;
}

int gmb_form_msgbox(const char* title, const char* msg, const char* buttons, const char* spec)
{
    char b[3][64]; int n = 0;
    const char* p = (buttons && *buttons) ? buttons : "OK";
    while (*p && n < 3) {
        const char* s = p; while (*p && *p != '|') p++;
        int l = (int)(p - s); if (l > 255) l = 255;
        memcpy(b[n], s, (size_t)l); b[n][l] = 0; n++;
        if (*p == '|') p++;
    }
    if (n == 0) { snprintf(b[0], sizeof(b[0]), "OK"); n = 1; }
    return gmb_form_dialog(title, msg, b[0], n > 1 ? b[1] : NULL, n > 2 ? b[2] : NULL, spec, "info");
}

typedef struct {
    const char* title; const char* prompt;
    int px, py, pw, ph, tb, bh, bw, gap, th, fx, fy, fw, fh;
    char buf[256];
    gmb_widget_style_t base;
    gmb_form_btn_t bt[2];
    int hover_i, press_i;
} inbox_ctx_t;

static void inbox_draw(void* vctx)
{
    inbox_ctx_t* c = vctx;
    int px = c->px, py = c->py, pw = c->pw, ph = c->ph, tb = c->tb, th = c->th;
    float sc = GMB_GFX_RENDER_SCALE(); if (sc <= 0.0f) sc = 1.0f;
    GMB_GFX_CLS(0); g_dirty = 0;
    GMB_GFX_FILL_RRECT(px + 5, py + 5, pw, ph, 10, c->base.shadow);
    GMB_GFX_FILL_RRECT(px, py, pw, ph, 10, c->base.body);
    GMB_GFX_FILL_RRECT(px, py, pw, tb + 8, 10, c->base.title_bg);
    GMB_GFX_LINE(px, py + tb - 2, px + pw - 1, py + tb - 2, GFX_RGB(c->base.title_bg), "BF");
    GMB_GFX_DRAW_TEXT(c->title ? c->title : "", px + 14, py + (tb - 16) / 2, 0, GFX_RGB(c->base.title_fg));
    GMB_GFX_FILL_RRECT(px + pw - 26, py + 8, 18, 18, 4, c->base.shadow);
    GMB_GFX_DRAW_TEXT("x", px + pw - 21, py + 7, 0, GFX_RGB(c->base.title_fg));
    GMB_GFX_STROKE_RRECT(px, py, pw, ph, 10, c->base.border);
    GMB_GFX_DRAW_TEXT(c->prompt ? c->prompt : "", px + 18, py + tb + 14, 0, GFX_RGB(c->base.text));
    GMB_GFX_FILL_RRECT(c->fx, c->fy, c->fw, c->fh, 6, c->base.fill);
    GMB_GFX_STROKE_RRECT(c->fx, c->fy, c->fw, c->fh, 6, c->base.border);
    GMB_GFX_DRAW_TEXT(c->buf, c->fx + 8, c->fy + (c->fh - th) / 2, 0, GFX_RGB(c->base.text));
    int cx = c->fx + 8 + (int)(GMB_GFX_TEXT_W(c->buf) / sc);
    GMB_GFX_LINE(cx, c->fy + 7, cx, c->fy + c->fh - 7, GFX_RGB(c->base.text), "");
    for (int i = 0; i < 2; i++) { c->bt[i].hover = (c->hover_i == i); c->bt[i].pressed = (c->press_i == i); draw_button_body(&c->bt[i], sc); }
}

static int inbox_evcb(gmb_form_win_t* w, int ev, int x, int y, void* vctx)
{
    inbox_ctx_t* c = vctx;
    if (ev == GMB_EV_KEYPRESS) {
        unsigned ch = (unsigned)x;
        if (ch == '\r' || ch == '\n') { w->result = 0; return 1; }
        if (ch == 0x1b) { w->result = -1; return 1; }
        if (ch == '\b' || ch == 127) { size_t L = strlen(c->buf); if (L) c->buf[L - 1] = 0; return 0; }
        if (ch >= 32) { char kk[2] = { (char)ch, 0 }; size_t L = strlen(c->buf); if (L + 1 < sizeof(c->buf)) strcat(c->buf, kk); return 0; }
        return 0;
    }
    if (ev == GMB_EV_MOUSEDOWN || ev == GMB_EV_MOUSEUP || ev == GMB_EV_MOUSEMOVE) {
        int hi = -1;
        for (int i = 0; i < 2; i++) if (x >= c->bt[i].base.x && x < c->bt[i].base.x + c->bt[i].base.width && y >= c->bt[i].base.y && y < c->bt[i].base.y + c->bt[i].base.height) hi = i;
        if (ev == GMB_EV_MOUSEDOWN && hi >= 0) c->press_i = hi;
        else if (ev == GMB_EV_MOUSEUP) { int was = c->press_i; c->press_i = -1; if (was >= 0 && was == hi) { w->result = was; return 1; } }
        c->hover_i = hi;
    }
    return 0;
}

gmb_string_t gmb_form_inputbox(const char* title, const char* prompt, const char* def, const char* spec)
{
    if (!GMB_GFX_SCREEN_ON()) return gmb_string_alloc(def ? def : "");
    inbox_ctx_t c; memset(&c, 0, sizeof(c));
    c.title = title; c.prompt = prompt;
    int sw = GMB_GFX_SCREEN_W(), sh = GMB_GFX_SCREEN_H();
    float sc = GMB_GFX_RENDER_SCALE(); if (sc <= 0.0f) sc = 1.0f;
    c.th = (int)(GMB_GFX_TEXT_H() / sc + 0.5f); if (c.th <= 0) c.th = 14;
    c.tb = 34; c.bh = 36; c.bw = 110; c.gap = 12;
    int pw = 480; if (pw > sw - 20) pw = sw - 20;
    int fh = 34, ph = c.tb + 14 + c.th + 14 + fh + 16 + c.bh + 18;
    if (ph < 170) ph = 170;
    if (ph > sh - 20) ph = sh - 20;
    c.pw = pw; c.ph = ph; c.px = (sw - pw) / 2; c.py = (sh - ph) / 2;
    c.fx = c.px + 18; c.fy = c.py + c.tb + 14 + c.th + 14; c.fw = pw - 36; c.fh = fh;
    snprintf(c.buf, sizeof(c.buf), "%s", def ? def : "");
    c.base = gmb_widget_style_current();
    const char* blab[2] = { "OK", "Annulla" };
    int totalw = 2 * c.bw + c.gap, bx = c.px + c.pw - 18 - totalw, by = c.py + c.ph - 18 - c.bh;
    for (int i = 0; i < 2; i++) {
        c.bt[i].base.x = bx + i * (c.bw + c.gap); c.bt[i].base.y = by; c.bt[i].base.width = c.bw; c.bt[i].base.height = c.bh;
        c.bt[i].base.enabled = 1; c.bt[i].style = c.base;
        if (i == 0) c.bt[i].style.fill = c.base.fill_hover;
        snprintf(c.bt[i].label, sizeof(c.bt[i].label), "%s", blab[i]);
        if (spec && *spec) { style_apply(&c.bt[i].style, spec); apply_base_props_btn(&c.bt[i], spec); }
    }
    c.hover_i = -1; c.press_i = -1;

    gmb_form_win_t w; gmb_form_win_init(&w);
    snprintf(w.caption, sizeof(w.caption), "%s", title ? title : "");
    w.result = -1;
    gmb_form_win_run(&w, inbox_draw, inbox_evcb, &c, 16);

    GMB_GFX_CLS(0); g_dirty = 1;
    return gmb_string_alloc(w.result == 0 ? c.buf : (def ? def : ""));
}

/* Indice del widget FORM con popup (dropdown) aperto sotto (x,y), oppure -1. */
static int form_popup_widget_hit(int x, int y)
{
    for (int i = 0; i < g_nwid; i++) {
        gmb_widget_t* wd = &g_wid[i];
        if (!wd->base.visible || wd->kind != W_DROPDOWN || !wd->open) continue;
        int X = wd->base.x, Y = wd->base.y, W = wd->base.width, H = wd->base.height;
        int ly = Y + H, lh = H * wd->nitems;
        if (x >= X && x < X + W && y >= ly && y < ly + lh) return i;
    }
    return -1;
}

/* Interazione mouse coi widget (chiamata per evento in gmb_form_poll). */
static void widget_mouse(int type, int x, int y, float sc)
{
    int popup_only = form_popup_widget_hit(x, y);
    for (int i = 0; i < g_nwid; i++) {
        if (popup_only >= 0 && i != popup_only) continue;
        gmb_widget_t* wd = &g_wid[i];
        if (!wd->base.visible) continue;   /* un widget nascosto non reagisce al mouse */
        int X = wd->base.x, Y = wd->base.y, W = wd->base.width, H = wd->base.height;
        /* repaint incrementale: il widget sotto il puntatore e. sporco */
        if (x >= X && x < X + W && y >= Y && y < Y + H) gmb_form_invalidate(X, Y, W, H);
        {   /* eventi comuni VB6 (MouseMove/Down/Up/Click/DblClick) */
            int inW = (x >= X && x < X + W && y >= Y && y < Y + H);
            if (inW && type == GMB_GFX_MOUSE_MOVE) {
                fire_ev(i, GMB_EV_MOUSEMOVE);
                if (g_down_wid >= 0) { g_dragging = 1; fire_ev(i, GMB_EV_DRAGOVER); }   /* trascinamento in corso */
            }
            if (inW && type == GMB_GFX_MOUSE_DOWN) { fire_ev(i, GMB_EV_MOUSEDOWN); g_down_wid = i; g_dragging = 0; }
            if (type == GMB_GFX_MOUSE_UP) {
                if (inW) {
                    fire_ev(i, GMB_EV_MOUSEUP);
                    if (g_dragging) fire_ev(i, GMB_EV_DRAGDROP);                        /* rilascio sul target */
                    if (g_down_wid == i && !g_dragging) {
                        long long now = form_now_ms();
                        if (g_click_wid == i && now - g_click_ms < 400) fire_ev(i, GMB_EV_DBLCLICK);
                        else fire_ev(i, GMB_EV_CLICK);
                        g_click_ms = (long)now; g_click_wid = i;
                    }
                }
            }
        }
        if (wd->kind == W_CHECK) {
            if (type == GMB_GFX_MOUSE_DOWN && x >= X && x < X + W && y >= Y && y < Y + H) wd->press = 1;
            else if (type == GMB_GFX_MOUSE_UP) {
                int was = wd->press; wd->press = 0;
                if (was && x >= X && x < X + W && y >= Y && y < Y + H) { wd_set_num(wd, wd_num(wd) != 0 ? 0 : 1); fire_ev(i, GMB_EV_CHANGE); g_dirty = 1; }
            }
        } else if (wd->kind == W_RADIO) {
            int rowH = 22;
            if (type == GMB_GFX_MOUSE_UP && rowH > 0 && x >= X && x < X + W && y >= Y && y < Y + H) {
                int row = (y - Y) / rowH;
                if (row >= 0 && row < wd->nitems) { wd_set_num(wd, row); fire_ev(i, GMB_EV_CHANGE); g_dirty = 1; }
            }
        } else if (wd->kind == W_TRACK) {
            if (type == GMB_GFX_MOUSE_DOWN && x >= X - 9 && x < X + W + 9 && y >= Y && y < Y + H) wd->press = 1;
            if ((type == GMB_GFX_MOUSE_MOVE || type == GMB_GFX_MOUSE_DOWN) && wd->press) {
                double t = (W > 1) ? (double)(x - X) / (W - 1) : 0; if (t < 0) t = 0; if (t > 1) t = 1;
                wd_set_num(wd, wd->vmin + t * (wd->vmax - wd->vmin)); fire_ev(i, GMB_EV_SCROLL); fire_ev(i, GMB_EV_CHANGE); g_dirty = 1;
            }
            if (type == GMB_GFX_MOUSE_UP) wd->press = 0;
        } else if (wd->kind == W_TOGGLE) {
            if (type == GMB_GFX_MOUSE_UP && x >= X && x < X + W && y >= Y && y < Y + H) { wd_set_num(wd, wd_num(wd) != 0 ? 0 : 1); fire_ev(i, GMB_EV_CHANGE); g_dirty = 1; }
        } else if (wd->kind == W_SPINNER) {
            if (type == GMB_GFX_MOUSE_UP && x >= X && x < X + W && y >= Y && y < Y + H) {
                int bwd = 26;
                if (x >= X + W - bwd) { wd_add_num(wd, wd->vstep); fire_ev(i, GMB_EV_UPCLICK); fire_ev(i, GMB_EV_CHANGE); }
                else if (x >= X + W - 2 * bwd) { wd_add_num(wd, -wd->vstep); fire_ev(i, GMB_EV_DOWNCLICK); fire_ev(i, GMB_EV_CHANGE); }
                { double vv = wd_num(wd); if (vv < wd->vmin) vv = wd->vmin; if (vv > wd->vmax) vv = wd->vmax; wd_set_num(wd, vv); }
                g_dirty = 1;
            }
        } else if (wd->kind == W_MENUBAR) {
            if (x >= X && x < X + W && y >= Y && y < Y + H) {
                int mx = X, hi = -1;
                for (int j = 0; j < wd->nitems; j++) { int iw = (int)(GMB_GFX_TEXT_END_X(wd->items[j], 0, 0) - GMB_GFX_TEXT_END_X("", 0, 0)) + 18; if (x >= mx && x < mx + iw) { hi = j; break; } mx += iw; }
                if (hi != wd->hover) { wd->hover = hi; g_dirty = 1; }
                if (type == GMB_GFX_MOUSE_UP && hi >= 0) { wd_set_num(wd, hi); fire_ev(i, GMB_EV_CHANGE); g_dirty = 1; }
            }
        } else if (wd->kind == W_TABS) {
            if (type == GMB_GFX_MOUSE_UP && y >= Y && y < Y + H) {
                int tx = X;
                for (int j = 0; j < wd->nitems; j++) {
                    int lw = (int)(GMB_GFX_TEXT_W(wd->items[j]) / sc) + 20; if (lw < 60) lw = 60;
                    int tw = lw;
                    if (x >= tx && x < tx + tw) { wd_set_num(wd, j); fire_ev(i, GMB_EV_CHANGE); g_dirty = 1; break; }
                    tx += tw + 4;
                }
            }
        } else if (wd->kind == W_LISTBOX) {
            int rowH = 22;
            if (type == GMB_GFX_MOUSE_DOWN && rowH > 0 && x >= X && x < X + W && y >= Y && y < Y + H) {
                int r = (y - Y) / rowH, j = wd->first + r;
                if (j >= 0 && j < wd->nitems) { wd_set_num(wd, j); g_last_click_wid = i; fire_ev(i, GMB_EV_CHANGE); fire_ev(i, GMB_EV_SELCHANGE); g_dirty = 1; }
            }
        } else if (wd->kind == W_COLORPICKER) {
            int cell = 26;
            if (type == GMB_GFX_MOUSE_UP && cell > 0 && x >= X && y >= Y) {
                int col = (x - X) / cell, row = (y - Y) / cell, j = row * 8 + col;
                if (col >= 0 && col < 8 && j >= 0 && j < wd->ncolors) { wd_set_num(wd, j); fire_ev(i, GMB_EV_CHANGE); g_dirty = 1; }
            }
        } else if (wd->kind == W_TREE) {
            float rsc = GMB_GFX_RENDER_SCALE(); if (rsc <= 0) rsc = 1;
            (void)rsc; int rh = wd->style.row_h > 0 ? wd->style.row_h : 22; int tl2 = 14;
            if (type == GMB_GFX_MOUSE_DOWN && rh > 0 && x >= X && x < X + W && y >= Y && y < Y + H) {
                int j = tree_row_at(wd, y - Y, rh);
                if (j >= 0) {
                    int depth = tree_depth(wd->items[j]);
                    int mx = X + 6 + depth * (tl2 / 2 + 4);
                    if (tree_has_children(wd, j) && x >= mx - 2 && x < mx + tl2) {
                        wd->tcol[j] = !wd->tcol[j];
                        fire_ev(i, wd->tcol[j] ? GMB_EV_COLLAPSE : GMB_EV_EXPAND);
                        g_dirty = 1;
                    } else { wd_set_num(wd, j); fire_ev(i, GMB_EV_CHANGE); fire_ev(i, GMB_EV_NODECLICK); g_dirty = 1; }
                }
            }
        } else if (wd->kind == W_TEXT) {
            if (type == GMB_GFX_MOUSE_DOWN && x >= X && x < X + W && y >= Y && y < Y + H) {
                set_focus_wid(i);
                const char* tv = wd_str(wd);
                int rel = x - (X + 6), pos = 0, L = (int)strlen(tv);
                while (pos < L) { char ch[2] = { tv[pos], 0 }; int cw = (int)(GMB_GFX_TEXT_W(ch) / (sc > 0 ? sc : 1)); if (rel <= cw) break; rel -= cw; pos++; }
                wd->tcur = pos; g_dirty = 1;
            }
        } else if (wd->kind == W_FILE) {
            float rsc = GMB_GFX_RENDER_SCALE(); if (rsc <= 0) rsc = 1;
            int rh = (int)(GMB_GFX_TEXT_H() / rsc) + 4;
            if (type == GMB_GFX_MOUSE_DOWN && rh > 0 && x >= X && x < X + W && y >= Y && y < Y + H) {
                int vr = (y - Y) / rh, r = wd->bfirst + vr;
                if (r >= 0 && r < wd->nbig) {
                    wd->bsel = r;
                    { char path[300]; snprintf(path, sizeof(path), "%s/%s", wd->label, wd->big[r]); wd_set_str(wd, path); }
                    fire_ev(i, GMB_EV_CHANGE); g_dirty = 1;
                }
            }
        } else if (wd->kind == W_GRID) {
            float rsc = GMB_GFX_RENDER_SCALE(); if (rsc <= 0) rsc = 1;
            int rh = wd->style.row_h > 0 ? wd->style.row_h : 22;
            (void)rsc;
            if (type == GMB_GFX_MOUSE_DOWN && rh > 0 && x >= X && x < X + W && y >= Y && y < Y + H) {
                int rel = y - Y;
                if (rel < rh) { int c2 = wd->gnc > 0 ? (x - X) / (W / wd->gnc) : 0; if (c2 >= 0 && c2 < wd->gnc) grid_sort(wd, c2); }
                else { int vr = (rel - rh) / rh, di = wd->first + vr; if (di >= 0 && di < wd->gnr) { wd_set_num(wd, wd->gorder[di]); fire_ev(i, GMB_EV_CHANGE); fire_ev(i, GMB_EV_ROWCOLCHANGE); fire_ev(i, GMB_EV_SELCHANGE); g_dirty = 1; } }
            }
        } else if (wd->kind == W_DATE) {
            int listY = Y + H;
            int cs2 = (int)(GMB_GFX_RENDER_SCALE() > 0 ? GMB_GFX_RENDER_SCALE() : 1);
            int cc = (int)((GMB_GFX_TEXT_H() / (cs2 > 0 ? cs2 : 1)) + 6);
            if (type == GMB_GFX_MOUSE_DOWN) {
                if (wd->open) {
                    int prx = X, pry = listY, pw = 7 * cc, ph = 8 * cc;
                    if (x >= prx && x < prx + pw && y >= pry && y < pry + ph) {
                        int rel = y - pry;
                        if (rel < cc) {   /* header: << <  Mese/Anno  > >> (NON chiude) */
                            if (x < prx + cc) { wd->dy--; }
                            else if (x < prx + 2 * cc) { if (--wd->dm < 1) { wd->dm = 12; wd->dy--; } }
                            else if (x >= prx + pw - cc) { wd->dy++; }
                            else if (x >= prx + pw - 2 * cc) { if (++wd->dm > 12) { wd->dm = 1; wd->dy++; } }
                            g_dirty = 1;
                        } else if (rel >= 2 * cc) {   /* giorno: seleziona + chiude */
                            int r = (rel - 2 * cc) / cc, c2 = (x - prx) / cc;
                            int fw = date_first_wday(wd->dy, wd->dm), dim = date_dim(wd->dy, wd->dm);
                            int d = r * 7 + c2 - fw + 1;
                            if (d >= 1 && d <= dim) { wd->dday = d; wd->sy = wd->dy; wd->sm = wd->dm; wd->sd = d; char b[16]; snprintf(b, sizeof(b), "%04d-%02d-%02d", wd->dy, wd->dm, d); wd_set_str(wd, b); }
                            wd->open = 0; g_dirty = 1;
                    gmb_form_invalidate_all();   /* aprire/chiudere cambia l.ingombro */
                        }
                    } else { wd->open = 0; g_dirty = 1; }
                } else if (x >= X && x < X + W && y >= Y && y < Y + H) { if (x >= X + W - px_arrow_band_w((int)GMB_GFX_TEXT_END_X("M",0,0))) { wd->open = 1; wd->hover = 0; } else { set_focus_wid(i); date_mask_fill(wd); } g_dirty = 1; }
            }
        } else if (wd->kind == W_DROPDOWN) {
            int listY = Y + H, listH = H * wd->nitems;
            if (type == GMB_GFX_MOUSE_DOWN) {
                if (wd->open) {   /* qualunque click chiude; se su una voce, la seleziona */
                    if (wd->nitems && x >= X && x < X + W && y >= listY && y < listY + listH) {
                        int row = (y - listY) / H; if (row >= 0 && row < wd->nitems) { wd_set_num(wd, row); fire_ev(i, GMB_EV_CHANGE); }
                    }
                    wd->open = 0; g_dirty = 1;
                } else if (x >= X && x < X + W && y >= Y && y < Y + H) {
                    wd->open = 1; wd->hover = -1; fire_ev(i, GMB_EV_DROPDOWN); g_dirty = 1;
                    gmb_form_invalidate_all();
                }
            } else if (type == GMB_GFX_MOUSE_MOVE && wd->open) {
                if (x >= X && x < X + W && y >= listY && y < listY + listH) {
                    int row = (y - listY) / H; if (row != wd->hover) { wd->hover = row; g_dirty = 1; }
                }
            }
        }
    }
    if (type == GMB_GFX_MOUSE_UP) { g_down_wid = -1; g_dragging = 0; }
}

int gmb_form_active(void) { return (g_nwid > 0 || g_nbtn > 0) ? 1 : 0; }
int gmb_form_last_handle(void) { return g_last_handle; }
int gmb_form_last_is_tui(void) { return g_last_is_tui; }
void gmb_form_set_last_handle(int h) { g_last_handle = h; }

/* Handle del controllo APPENA creato, qualunque registry l'abbia accolto. `g_last_handle`
 * è aggiornato da gmb_form_note_handle (widget/button pixel e gmb_tui_control_add), ed è
 * la stessa sorgente usata da CONTROL GET "nome","handle": così INTO e le clausole parlano
 * sempre dello stesso controllo. */
int gmb_control_last_handle(void) { return g_last_handle; }

/* Dispatch di UN evento mouse (stessa logica del loop di gmb_form_poll).
 * Serve quando l'host (C# IL/PCode) drena lui la coda input: deve poter
 * consegnare l'evento al layer controlli C evento per evento. */
void gmb_form_dispatch_mouse_px(int type, int x, int y, int button, int wheel)
{
    /* Touch: l'host puo' consegnare direttamente i tipi touch (drena lui la
     * coda). Si normalizza QUI, cosi' modale/pulsanti/widget/TUI reagiscono al
     * dito come al mouse. LONGPRESS (<0) e' gia' in pressione: si scarta. */
    type = gmb_gfx_input_touch_to_mouse(type);
    if (type < 0) return;
    if (type == GMB_GFX_MOUSE_DOWN || type == GMB_GFX_MOUSE_UP) button = 1;
    /* ── MODALE: il mouse va SOLO al dialogo; il resto della UI è congelato. ── */
    if (g_modal)
    {
        gmb_control_t* mc = g_modal;
        int x0 = (mc->px_w > 0) ? mc->px_x : mc->x;
        int y0 = (mc->px_h > 0) ? mc->px_y : mc->y;
        int w0 = (mc->px_w > 0) ? mc->px_w : mc->width;
        int h0 = (mc->px_h > 0) ? mc->px_h : mc->height;
        if (x >= x0 && x < x0 + w0 && y >= y0 && y < y0 + h0)
        {
            gmb_mouse_action_t ma; memset(&ma, 0, sizeof(ma));
            ma.x = x; ma.y = y;
            ma.kind = (type == GMB_GFX_MOUSE_DOWN) ? GMB_MA_CLICK
                    : (type == GMB_GFX_MOUSE_UP) ? GMB_MA_RELEASE
                    : (type == GMB_GFX_MOUSE_MOVE) ? GMB_MA_MOVE : GMB_MA_CLICK;
            mc->focused = 1;
            gmb_control_handle_mouse(mc, &ma);
            gmb_form_invalidate(x0, y0, w0, h0);
        }
        g_dirty = 1;   /* il frame modale ridisegna dal velo in su */
        (void)wheel;
        return;
    }
    /* Un popup aperto (calendario TUI o dropdown FORM) ha LA PRIORITA' sul click:
     * consuma DOWN/UP e il successivo UP non arriva al controllo sottostante. */
    static int s_popup_swallow_up = 0;
    if (s_popup_swallow_up) {
        if (type == GMB_GFX_MOUSE_UP) { s_popup_swallow_up = 0; return; }
        if (type == GMB_GFX_MOUSE_MOVE) return;
    }
    { extern int gmb_tui_popup_hit_px(int, int);
      if (gmb_tui_popup_hit_px(x, y)) {
          { extern void gmb_tui_dispatch_mouse_px(int, int, int, int, int);
            gmb_tui_dispatch_mouse_px(type, x, y, button, wheel); }
          if (type == GMB_GFX_MOUSE_DOWN) s_popup_swallow_up = 1;
          return;
      } }
    if (form_popup_widget_hit(x, y) >= 0) {
        widget_mouse(type, x, y, GMB_GFX_RENDER_SCALE() > 0 ? GMB_GFX_RENDER_SCALE() : 1.0f);
        if (type == GMB_GFX_MOUSE_DOWN) s_popup_swallow_up = 1;
        return;
    }
    float sc = GMB_GFX_RENDER_SCALE();
    if (sc <= 0.0f) sc = 1.0f;
    if (type == GMB_GFX_MOUSE_DOWN) {   /* focus generico (base Control) */
        for (int fi = g_nwid - 1; fi >= 0; fi--) {
            gmb_widget_t* fw = &g_wid[fi];
            if (!fw->base.visible || !fw->base.enabled) continue;
            if (fw->kind == W_PROGRESS || fw->kind == W_STATUSBAR) continue;
            int fx, fy, fwd, fht; form_control_px_rect(&fw->base, &fx, &fy, &fwd, &fht);
            if (x >= fx && x < fx + fwd && y >= fy && y < fy + fht) { set_focus_wid(fi); break; }
        }
    }
    if (type == GMB_GFX_MOUSE_DOWN && g_focus_wid >= 0 && g_focus_wid < g_nwid && g_wid[g_focus_wid].kind == W_DATE) {
        gmb_widget_t* fd = &g_wid[g_focus_wid];
        int inside = (x >= fd->base.x && x < fd->base.x + fd->base.width && y >= fd->base.y && y < fd->base.y + fd->base.height);
        if (!inside) { if (!date_mask_valid(fd)) { date_mask_fill(fd); } else { date_from_mask(fd); } set_focus_wid(-1); g_dirty = 1; }
    }
    for (int i = 0; i < g_nbtn; i++) {
        gmb_form_btn_t* b = &g_btns[i];
        if (!b->base.visible) continue;
        int bx, by, bw, bh; form_control_px_rect(&b->base, &bx, &by, &bw, &bh);
        int hit = b->base.enabled && (x >= bx && x < bx + bw && y >= by && y < by + bh);
        if (hit) gmb_form_invalidate(bx, by, bw, bh);
        if (type == GMB_GFX_MOUSE_MOVE) {
            if (b->hover != hit) { b->hover = hit; g_dirty = 1; }
        } else if (type == GMB_GFX_MOUSE_DOWN && hit) {
            if (!b->pressed) { b->pressed = 1; g_dirty = 1; }
        } else if (type == GMB_GFX_MOUSE_UP) {
            int was = b->pressed;
            b->pressed = 0;
            if (was) g_dirty = 1;
            /* Fire INLINE sul task GPM corrente (mai su thread esterni). */
            if (was && hit) { b->base.last_event = GMB_EV_CLICK; g_last_mouse_event = GMB_EV_CLICK; g_last_click_btn = i; gmb_form_cb _h = b->base.ev_cb[GMB_EV_CLICK] ? b->base.ev_cb[GMB_EV_CLICK] : b->cb; if (_h) _h(); }
        }
    }
    widget_mouse(type, x, y, sc);
    { extern void gmb_tui_dispatch_mouse_px(int, int, int, int, int);
      gmb_tui_dispatch_mouse_px(type, x, y, button, wheel); }
}

/* Dispatch di UN tasto al layer controlli (stessa logica del loop di gmb_form_poll).
 * L'host C# drena la coda input: consegna i tasti qui evento per evento, così il
 * controllo focalizzato (textbox/datepicker) e i registri TUI ricevono i tasti. */
void gmb_form_focus_widget(int i) { set_focus_wid(i); g_dirty = 1; }
int gmb_form_focused_widget(void) { return g_focus_wid; }

int gmb_form_widget_rect(int i, int* x, int* y, int* w, int* h)
{
    if (i < 0 || i >= g_nwid) return 0;
    if (x) *x = g_wid[i].base.x; if (y) *y = g_wid[i].base.y;
    if (w) *w = g_wid[i].base.width; if (h) *h = g_wid[i].base.height;
    return 1;
}

void gmb_form_dispatch_key(const char* key)
{
    if (!key || !key[0]) return;
    /* ── MODALE: la tastiera è del dialogo. ESC lo chiude. ── */
    if (g_modal)
    {
        unsigned char k0 = (unsigned char)key[0];
        if (k0 == 0x1b) { gmb_form_modal_close(); g_dirty = 1; return; }
        if (g_modal->handle_key_fn) g_modal->handle_key_fn(g_modal->user, g_modal, (int)k0);
        g_dirty = 1;
        return;
    }
    unsigned char c = (unsigned char)key[0];
    if (g_focus_wid >= 0 && g_focus_wid < g_nwid) {   /* eventi tastiera (VB6) sul controllo focalizzato */
        fire_ev(g_focus_wid, GMB_EV_KEYDOWN);
        fire_ev(g_focus_wid, GMB_EV_KEYPRESS);
        fire_ev(g_focus_wid, GMB_EV_KEYUP);
    }
    if (g_focus_wid >= 0 && g_focus_wid < g_nwid && g_wid[g_focus_wid].kind == W_TEXT) {
        gmb_widget_t* wd = &g_wid[g_focus_wid];
        char buf[256]; snprintf(buf, sizeof(buf), "%s", wd_str(wd));
        int L = (int)strlen(buf);
        if (c == 0x1b) { set_focus_wid(-1); }
        else if (c == '\r' || c == '\n') { set_focus_wid(-1); }
        else if (c == 0x1c) { if (wd->tcur > 0) wd->tcur--; }
        else if (c == 0x1d) { if (wd->tcur < L) wd->tcur++; }
        else if (c == 0x1e) { wd->tcur = 0; }
        else if (c == 0x1f) { wd->tcur = L; }
        else if (c == '\b' || c == 0x7f) { if (wd->tcur > 0) { memmove(&buf[wd->tcur - 1], &buf[wd->tcur], (size_t)(L - wd->tcur + 1)); wd->tcur--; wd_set_str(wd, buf); } }
        else if (c >= 32 && L < 250) { if (wd->tcur > L) wd->tcur = L; memmove(&buf[wd->tcur + 1], &buf[wd->tcur], (size_t)(L - wd->tcur + 1)); buf[wd->tcur] = (char)c; wd->tcur++; wd_set_str(wd, buf); }
        g_dirty = 1;
    }
    else if (g_focus_wid >= 0 && g_focus_wid < g_nwid) {
        /* Tastiera sui widget "a valore" (spinner/check/listbox/track): frecce e spazio. */
        gmb_widget_t* wd = &g_wid[g_focus_wid];
        if (wd->kind == W_SPINNER) {
            if (c == 0x1e || c == '+') { wd_add_num(wd, wd->vstep > 0 ? wd->vstep : 1); }
            else if (c == 0x1f || c == '-') { wd_add_num(wd, -(wd->vstep > 0 ? wd->vstep : 1)); }
            else return;
            if (wd->vmax > wd->vmin) { double vv = wd_num(wd); if (vv < wd->vmin) vv = wd->vmin; if (vv > wd->vmax) vv = wd->vmax; wd_set_num(wd, vv); }
            g_dirty = 1;
        } else if (wd->kind == W_CHECK || wd->kind == W_TOGGLE) {
            if (c == ' ') { wd_set_num(wd, wd_num(wd) != 0 ? 0 : 1); g_dirty = 1; }
        } else if (wd->kind == W_DROPDOWN) {
            /* SELECT da tastiera (prima non gestito: la freccia giu' non faceva nulla).
             * Chiuso: Giu'/Invio/Spazio aprono. Aperto: Su/Giu' spostano l'evidenziazione,
             * Invio conferma e chiude, Esc chiude senza cambiare. */
            int j;
            if (!wd->open) {
                if (!wd->nitems) return;
                if (c == 0x1f || c == '\r' || c == '\n' || c == ' ') {
                    wd->open = 1;
                    j = (int)(wd_num(wd) + 0.5);
                    if (j < 0) j = 0; if (j >= wd->nitems) j = wd->nitems - 1;
                    wd->hover = j;
                    fire_ev(g_focus_wid, GMB_EV_DROPDOWN);
                    g_dirty = 1;
                }
                return;
            }
            j = wd->hover;
            if (j < 0) j = (int)(wd_num(wd) + 0.5);
            if (c == 0x1e) { if (j > 0) j--; }
            else if (c == 0x1f) { if (j < wd->nitems - 1) j++; }
            else if (c == '\r' || c == '\n') {
                wd_set_num(wd, j);
                wd->open = 0;
                fire_ev(g_focus_wid, GMB_EV_CHANGE);
                g_dirty = 1;
                return;
            } else if (c == 0x1b) {
                wd->open = 0; g_dirty = 1;
                return;   /* Esc chiude il popup, non la finestra */
            } else return;
            wd->hover = j;
            g_dirty = 1;
            return;
        } else if (wd->kind == W_LISTBOX) {
            int j = (int)(wd_num(wd) + 0.5);
            if (c == 0x1e) j--; else if (c == 0x1f) j++; else return;
            if (j < 0) j = 0; if (j >= wd->nitems) j = wd->nitems - 1;
            wd_set_num(wd, j); g_dirty = 1;
        } else if (wd->kind == W_TRACK) {
            double st = (wd->vmax - wd->vmin) / 20.0; if (st <= 0) st = 1;
            if (c == 0x1d) wd_set_num(wd, wd_num(wd) + st);
            else if (c == 0x1c) wd_set_num(wd, wd_num(wd) - st);
            else return;
            g_dirty = 1;
        }
    }
    else if (g_focus_wid >= 0 && g_focus_wid < g_nwid && g_wid[g_focus_wid].kind == W_DATE) {
        gmb_widget_t* wd = &g_wid[g_focus_wid];
        if (c == 0x1b) { set_focus_wid(-1); g_dirty = 1; return; }
        int L = (int)strlen(wd->dmask);
        if (c == '\r' || c == '\n') { if (date_mask_valid(wd)) { date_from_mask(wd); set_focus_wid(-1); } else { wd->open = 0; } g_dirty = 1; }
        else if (c == 0x1c || c == 0x1d) {
            int p = wd->dcur + (c == 0x1d ? 1 : -1);
            if (c == 0x1c) p = wd->dcur - 1;
            while (p >= 0 && p < L && wd->dfmt[p] != 'd' && wd->dfmt[p] != 'm' && wd->dfmt[p] != 'y') p += (c == 0x1d ? 1 : -1);
            if (p >= 0 && p < L) wd->dcur = (c == 0x1d ? p + 1 : p);
            g_dirty = 1;
        }
        else if (c == '\b') {
            int p = wd->dcur - 1;
            while (p >= 0 && wd->dfmt[p] != 'd' && wd->dfmt[p] != 'm' && wd->dfmt[p] != 'y') p--;
            if (p >= 0) { wd->dmask[p] = '_'; wd->dcur = p; }
            g_dirty = 1;
        }
        else if (c >= '0' && c <= '9') {
            int p = wd->dcur;
            while (p < L && wd->dfmt[p] != 'd' && wd->dfmt[p] != 'm' && wd->dfmt[p] != 'y') p++;
            if (p < L) { wd->dmask[p] = (char)c; wd->dcur = p + 1; g_dirty = 1; if (date_mask_complete(wd->dmask)) date_from_mask(wd); }
        }
    }
    if (c == 0x1b) { gmb_form_request_close(); }
    /* Stesso tasto anche ai controlli TUI focalizzati (fkeybar/menu/liste cell-based). */
    { extern void gmb_tui_push_gfx_key(int);
      int k = 0;
      if (c == 0x1b) k = 27; else if (c == '\r' || c == '\n') k = 13; else if (c == '\b') k = 127;
      else if (c == '\t') k = 9; else if (c == 0x1c) k = 19; else if (c == 0x1d) k = 4;
      else if (c == 0x1e) k = 5; else if (c == 0x1f) k = 24; else if (c >= 32) k = c;
      if (k) gmb_tui_push_gfx_key(k);
    }
}

void gmb_form_poll(void)
{
    /* SOLO eventi: legge l'input e dispatcha le callback. NON disegna: il render
     * e' sul main thread (gmb_form_render_if_dirty), quando lo stato e' cambiato
     * (g_dirty). Cosi' il goroutine eventi non fa repaint. */
    float sc = GMB_GFX_RENDER_SCALE();
    if (sc <= 0.0f) sc = 1.0f;

    int type, x, y, button, wheel;
    while (gmb_form_poll_mouse(&type, &x, &y, &button, &wheel))
        gmb_form_dispatch_mouse_px(type, x, y, button, wheel);
    {   /* tastiera: edit inline (del controllo focalizzato) */
        char key[32];
        while (GMB_GFX_POLL_KEY(key, (int)sizeof(key)))
        {
            /* In modalita' READ i tasti di CONTROLLO (Enter/ESC/Tab) sono del loop
             * READ: qui si accodano invece di essere consumati/dispatchati. */
            if (g_read_mode) {
                char c0 = key[0];
                if (c0 == '\r' || c0 == '\n' || c0 == 0x1b || c0 == '\t') { g_read_pending_key = (unsigned char)c0; continue; }
            }
            {   /* un chunk (SDL_TEXTINPUT/AUTOKEY) puo' contenere piu' caratteri */
                for (const char* q = key; *q; q++) { char one[2] = { *q, 0 }; gmb_form_dispatch_key(one); }
            }
        }
    }

    if (!GMB_GFX_SCREEN_ON()) gmb_tui_screen_flush();
}

/* Render dei bottoni sulla pagina grafica: da chiamare SUL MAIN THREAD (dove SDL e
 * la grafica sono leciti), tipicamente dal present. Ridisegna solo se dirty. La
 * finestra/renderScale si crea al primo present, DOPO il primo disegno (a scala 1):
 * quando la scala cambia si ripulisce la pagina una volta (evita la doppia immagine). */
void gmb_form_draw_overlays(void)
{
    /* Overlay del FORM (lista aperta delle dropdown/date): va disegnato DOPO il livello
     * TUI, altrimenti finisce SOTTO i controlli TUI (la select "appariva in secondo
     * piano"). */
    float sc = GMB_GFX_RENDER_SCALE(); if (sc <= 0.0f) sc = 1.0f;
    draw_open_dropdowns(sc);
}

void gmb_form_render_if_dirty(void)
{
    if (g_form_exclusive) return;   /* READ (form Clipper) disegna da sé: non cancellare */
    /* Contatore frame di present (per lo shot di verifica), indipendente dal dirty. */
    static int sframes = 0;
    const char* sp = gmb_opt_env("GMB_FORM_SHOT");
    const char* fr = gmb_opt_env("GMB_FORM_SHOT_FRAME");
    int want = (fr && *fr) ? atoi(fr) : 20;
    sframes++;

    if (!GMB_GFX_SCREEN_ON()) return;
    int64_t tf0 = gmb_ticks_ms();   /* costo del present per l'inspector */
    static float s_last_scale = -1.0f;
    float sc = GMB_GFX_RENDER_SCALE();
    if (sc <= 0.0f) sc = 1.0f;
    if (sc != s_last_scale)
    {
        /* Ripulisce SOLO con un FORM attivo (che poi si ridisegna da sé). In grafica
         * pura il primo present NON deve azzerare la pagina: SLEEP/WAITKEY prima di
         * SAVE SCREEN cancellavano tutto il disegno (bug GraphicsCellPixel). */
        if (gmb_form_active()) {
            /* Pagina = sfondo del tema (non nero): il form e una finestra. */
            gmb_widget_style_t st = gmb_widget_style_current();
            GMB_GFX_FILL_RRECT(0, 0, GMB_GFX_SCREEN_W(), GMB_GFX_SCREEN_H(), 0, st.body);
            gmb_form_invalidate_all();
        }
        s_last_scale = sc;
    }
    /* LAYOUT (EXPAND/ANCHOR/ALIGN): il rect dei controlli dichiarati segue la
     * dimensione CORRENTE della pagina. La scala si applica qui, internamente
     * (le unità del form sono quelle di SCREEN): il reflow va calcolato DOPO
     * l'aggiornamento della scala, così il delta è quello vero. Idempotente. */
    gmb_form_layout_reflow();
    if (g_modal)
    {
        /* ── FRAME MODALE ────────────────────────────────────────────────────
         * Si riparte dalla pagina pulita (snapshot), si ridisegna il contenuto,
         * si stende il velo e si disegna il dialogo SOPRA. Nessun controllo sotto
         * riceve eventi (vedi dispatch) e il velo non si somma a se stesso. */
        if (!g_dirty && !g_dam_full && g_ndam <= 0 && sframes > 1) { /* niente da rifare */ }
        else
        {
            modal_restore();
            g_ndam = 0; g_dam_full = 0;   /* il frame modale è sempre "tutto" */
            if (gmb_form_active())
            {
                g_skip_cls = 1;           /* la pagina è già quella dello snapshot */
                form_draw();
                g_skip_cls = 0;
            }
            { extern void gmb_tui_sync_bindings(void); gmb_tui_sync_bindings(); }
            { extern void gmb_tui_draw_px_all_force(void); gmb_tui_draw_px_all_force(); }
            modal_scrim();
            modal_draw();
            g_dirty = 0;
        }
        if (sp && *sp && sframes == want) GMB_GFX_SAVE_PNG(sp);
        form_inspector();
        form_palette();
        gmb_inspector_note_frame((int)(gmb_ticks_ms() - tf0), g_nbtn + g_nwid);
        return;
    }
    if (gmb_form_active() && (g_dirty || g_dam_full || g_ndam > 0))
    {
        form_draw();      /* pulisce SOLO le zone sporche + ridisegna i widget che le toccano */
        g_dirty = 0;
        /* I controlli del registry TUI vanno ridisegnati nello stesso frame (il form ha
         * ripulito o ridisegnato la pagina). La lista di damage resta valida fino a
         * fine frame: serve anche a loro per saltare ciò che non è sporco. */
        { extern void gmb_tui_mark_dirty(void); gmb_tui_mark_dirty(); }
    }
    /* INTO dei controlli: in GRAFICA il frame TUI non gira, quindi la sincronizzazione
     * va fatta qui — senza, un clic cambiava il controllo ma NON la variabile BASIC. */
    { extern void gmb_tui_sync_bindings(void); gmb_tui_sync_bindings(); }
    { extern void gmb_tui_draw_px_all(void); gmb_tui_draw_px_all(); }
    if (gmb_form_active() && !g_modal) gmb_form_draw_overlays();   /* dropdown sopra il livello TUI */
    /* Frame consumato: le zone sporche ripartono vuote. */
    g_ndam = 0;
    g_dam_full = 0;

    /* INSPECTOR (`ui.inspector`) sopra il frame, DOPO lo shot: le immagini golden non
     * contengono il pannello (riporta un tempo, quindi non sarebbe deterministico). */
    if (sp && *sp && sframes == want) GMB_GFX_SAVE_PNG(sp);
    form_inspector();
    form_palette();
    gmb_inspector_note_frame((int)(gmb_ticks_ms() - tf0), g_nbtn + g_nwid);
}

static void form_park(int ms)
{
    if (ms <= 0) return;
    /* Park GPM: dentro un task il sleep cooperativo (gmb_yield_ticks) libera il
     * worker senza spin; fuori da un task (main thread) breve attesa reale. */
    if (gmb_cur()) gmb_yield_ticks(ms);
    else gmb_sleep_ms(ms);
}

/* Iniezione tasti per i test (headless-safe): GMB_FORM_AUTOKEY="frame,ESC;f2,testo".
 * Gira FUORI dal present SDL, cosi' i frame avanzano anche senza finestra (READ). */
void gmb_form_autokey_tick(void)
{
    static long k_frame = 0;
    const char* ak = gmb_opt_env("GMB_FORM_AUTOKEY");
    if (ak && *ak)
    {
        char buf[256]; snprintf(buf, sizeof(buf), "%s", ak);
        char* sv = NULL;
        for (char* it = strtok_r(buf, ";", &sv); it; it = strtok_r(NULL, ";", &sv))
        {
            char spec[64] = ""; int f = 0;
            char* comma = strchr(it, ',');
            if (!comma) continue;
            f = atoi(it);
            snprintf(spec, sizeof(spec), "%s", comma + 1);
            if (k_frame == (long)f)
            {
#ifdef GMB_WITH_UI
                if (!strcasecmp(spec, "ESC")) gmb_gfx_input_push_key("\x1b");
                else if (!strcasecmp(spec, "ENTER")) gmb_gfx_input_push_key("\r");
                else if (!strcasecmp(spec, "TAB")) gmb_gfx_input_push_key("\t");
                else gmb_gfx_input_push_key(spec);
#else
                gmb_ui_missing_warn();
#endif
            }
        }
    }
    k_frame++;
}

void gmb_form_frame(int frame_ms)
{
    gmb_form_autokey_tick();
    gmb_form_poll();
    /* WINDOW PUMP n: attesa esplicita, semantica invariata. */
    if (frame_ms > 0) { form_park(frame_ms); return; }
    /* DOEVENTS (= frame 0): un frame del CLOCK a passo fisso (gmb_clock.h).
     * Il clock misura il tempo reale trascorso dall'ultimo frame, lo converte in
     * passi INTERI (clamp del blocco lungo + tetto al recupero) e dice quanto
     * manca al confine del passo: si parcheggia solo quel resto, cosi' il ciclo
     * BASIC `DO WHILE ... : DOEVENTS : LOOP` non brucia la CPU e il ritmo e'
     * quello del passo, non quello del disegno. In headless non si aspetta
     * nulla: il frame avanza di un passo e l'esecuzione resta deterministica. */
    {
        gmb_clock_t* ck = gmb_clock_frame_clock();
        gmb_clock_begin_frame(ck);
        if (GMB_GFX_VIDEO_REAL())
        {
            double rest = gmb_clock_rest(ck);
            if (rest > 0.0005) form_park((int)(rest * 1000.0 + 0.5));
        }
    }
}

/* ---- WindowBase (analogo della Form di VB): base di TUTTE le finestre/dialog ---- */
void gmb_form_win_init(gmb_form_win_t* w)
{
    if (!w) return;
    memset(w, 0, sizeof(*w));
    w->visible = 1; w->enabled = 1; w->modal = 1;
}

void gmb_form_win_on(gmb_form_win_t* w, int ev, gmb_form_cb cb)
{
    if (w && ev > 0 && ev < GMB_EV_COUNT) w->ev[ev] = cb;
}

static void win_fire(gmb_form_win_t* w, int ev)
{
    if (w && ev > 0 && ev < GMB_EV_COUNT && w->ev[ev]) w->ev[ev]();
}

/* Loop comune: fira Load/Activate; per ogni frame disegna, fira Paint, drena mouse
 * (MouseDown/Up/Move -> evcb) e tastiera (KeyPress -> evcb; ESC chiude); park GPM;
 * all'uscita fira Unload. Ritorna quando evcb ritorna 1, ESC, o chiusura richiesta. */
void gmb_form_win_run(gmb_form_win_t* w, void (*draw)(void* ctx),
                      int (*evcb)(gmb_form_win_t* w, int ev, int x, int y, void* ctx),
                      void* ctx, int frame_ms)
{
    if (!w || !w->visible) return;
    win_fire(w, GMB_EV_LOAD);
    win_fire(w, GMB_EV_ACTIVATE);
    int closed = 0;
    while (!closed && !gmb_form_closed()) {
        if (draw) draw(ctx);
        win_fire(w, GMB_EV_PAINT);
        int type, x, y, button, wheel;
        while (gmb_form_poll_mouse(&type, &x, &y, &button, &wheel)) {
            int ev = 0;
            if (type == GMB_GFX_MOUSE_DOWN) ev = GMB_EV_MOUSEDOWN;
            else if (type == GMB_GFX_MOUSE_UP) ev = GMB_EV_MOUSEUP;
            else if (type == GMB_GFX_MOUSE_MOVE) ev = GMB_EV_MOUSEMOVE;
            if (ev && evcb && evcb(w, ev, x, y, ctx)) { closed = 1; break; }
        }
        char key[32];
        while (!closed && GMB_GFX_POLL_KEY(key, (int)sizeof(key))) {
            if (evcb) { for (const char* kp = key; *kp; kp++) if (evcb(w, GMB_EV_KEYPRESS, (int)(unsigned char)*kp, 0, ctx)) { closed = 1; break; } }
            else if ((unsigned char)key[0] == 0x1b) { closed = 1; break; }
        }
        if (!GMB_GFX_SCREEN_ON()) gmb_tui_screen_flush();
        form_park(frame_ms);
    }
    win_fire(w, GMB_EV_UNLOAD);
}

