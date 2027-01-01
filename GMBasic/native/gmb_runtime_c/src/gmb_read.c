/* gmb_read.c — Contesto READ unificato (stadio 1). Loop park-based, non bloccante.
 * Vedi gmb_read.h. Il punto di attesa è gmb_key_wait_park (GPM): il worker cede e si
 * riprende a evento, come window/mouse/tastiera/controlli. */
#include "gmb_read.h"
#include <stdint.h>
#include "gmb_c99gpm.h"     /* gmb_key_wait_park (park-based) */
#include "gmb_tui_app.h"    /* gmb_tui_add_textinput */
#include "gmb_gfx_input.h"
#include "gmb_ui_gfx.h"
static int type_is(const char* t, const char* name);
static void read_edit_set(gmb_read_field_t* f, const char* text);
struct gmb_read_field;
gmb_read_field_t* gmb_read_add_textfield_typed(gmb_read_ctx_t* ctx, int row, int col, int width,
                                              const char* initial, const char* type,
                                              const char* picture, const char* items,
                                              double vmin, double vmax, double step);
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdlib.h>
#include "gmb_input_field.h"   /* P7 blocco 9: regole dei campi (maschera/valuta) alla conferma */
#include "gmb_form_read.h"     /* SAY registrati: resa nel READ TUI testuale */
extern FILE* gmb_tui_console_out(void);
extern void  gmb_terminal_size(int* w, int* h);

/* Presentazione grafica unificata (stessi renderer CONTROLS): senza questo la form
 * @SAY/@GET+READ resterebbe invisibile sulla pagina grafica. */
extern int  gmb_gfx_screen_on(void);
extern void gmb_form_render_if_dirty(void);
extern void gmb_gfx_present_tick(void);
extern void gmb_gfx_cls(int mode);
extern void gmb_form_autokey_tick(void);
extern void gmb_tui_draw_px_all(void);
extern void gmb_tui_px_invalidate(void);
extern void gmb_form_paint_says_px(void);
extern int  gmb_gfx_input_poll_key(char* out, int maxlen);

static gmb_read_ctx_t g_read;
static int g_read_used = 0;

gmb_read_ctx_t* gmb_read_active(void)
{
    if (!g_read_used) { memset(&g_read, 0, sizeof(g_read)); g_read.id = 1; g_read_used = 1; }
    return &g_read;
}

gmb_read_field_t* gmb_read_add_field(gmb_read_ctx_t* ctx)
{
    if (!ctx || ctx->n_fields >= GMB_READ_MAX_FIELDS) return NULL;
    gmb_read_field_t* f = &ctx->fields[ctx->n_fields++];
    memset(f, 0, sizeof(*f));
    return f;
}

/* @GET: crea il campo = controllo CONTROLS text-input unificato (nel registry). */
gmb_read_field_t* gmb_read_add_textfield(gmb_read_ctx_t* ctx, int row, int col, int width, const char* initial)
{ return gmb_read_add_textfield_typed(ctx, row, col, width, initial, NULL, NULL, NULL, 0, 0, 0); }

gmb_read_field_t* gmb_read_add_textfield_typed(gmb_read_ctx_t* ctx, int row, int col, int width,
                                              const char* initial, const char* type,
                                              const char* picture, const char* items,
                                              double vmin, double vmax, double step)
{
    gmb_read_ctx_t* c = ctx ? ctx : gmb_read_active();
    gmb_read_field_t* f = gmb_read_add_field(c);
    if (!f) return NULL;
    f->form_wid = -1;
    f->btn_index = -1;
    int cw = 8, ch = 16;
    { extern void gmb_form_cell_px(int*, int*); gmb_form_cell_px(&cw, &ch); }
    if (type) snprintf(f->type, sizeof(f->type), "%s", type);
    if (items) snprintf(f->items, sizeof(f->items), "%s", items);
    if (picture) snprintf(f->picture, sizeof(f->picture), "%s", picture);
    /* P7 blocco 9 — INPUT a campi: i due tipi con una REGOLA del riferimento.
     * `masked` prende la maschera da PICTURE, `currency` i decimali da PICTURE
     * ("2" o vuoto = 2). La regola si applica alla conferma del campo (vedi
     * read_field_rules), con il motore unico gmb_input_rules_* (§0bis). */
    if (type_is(type, "masked") || type_is(type, "mask")) f->kind = 6;
    else if (type_is(type, "currency") || type_is(type, "money")) f->kind = 7;
    if (gmb_gfx_screen_on()) {
        /* GRAFICA: widget form per TIPO (text/numeric/spinner/date/check/list). */
        int fx0 = col * cw, fy0 = row * ch, fw0 = width * cw, fh0 = ch - 4;
        if (!c->form_base_set) {
            extern int gmb_form_widget_count(void);
            extern int gmb_form_button_count(void);
            c->form_base_wid = gmb_form_widget_count();
            c->form_base_btn = gmb_form_button_count();
            c->form_base_set = 1;
        }
        if (type_is(type, "spinner")) {
            extern int gmb_form_add_spinner(int,int,int,double,double,double,double*);
            f->kind = 2; f->num = initial && *initial ? atof(initial) : vmin;
            f->form_wid = gmb_form_add_spinner(fx0, fy0, fw0, vmin, vmax, step > 0 ? step : 1, &f->num);
        } else if (type_is(type, "datepicker")) {
            extern int gmb_form_add_datepicker(int,int,void*,const char*);
            f->kind = 3; f->val = gmb_string_alloc(initial ? initial : "");
            f->form_wid = gmb_form_add_datepicker(fx0, fy0, &f->val, picture && *picture ? picture : "dd/mm/yyyy");
        } else if (type_is(type, "listbox")) {
            extern int gmb_form_add_listbox(int,int,int,int,const char*,double*);
            f->kind = 5; f->num = 0;   /* widget: indice 0-based */
            int lh = (fh0 > 0 ? fh0 : 20) * 4;
            if (items && *items) {
                /* ListBox grafica: abbastanza alta per tutte le voci (26px riga soft). */
                int ni = 1; for (const char* q = items; *q; q++) if (*q == '|') ni++;
                int need = ni * 28 + 10;
                if (need > lh) lh = need;
            }
            f->form_wid = gmb_form_add_listbox(fx0, fy0, fw0, lh, items ? items : "", &f->num);
        } else if (type_is(type, "combobox")) {
            extern int gmb_form_add_dropdown(int,int,int,const char*,double*);
            f->kind = 5; f->num = 0;   /* widget: indice 0-based */
            if (initial && *initial && items && *items) {
                char tmp[512]; snprintf(tmp, sizeof(tmp), "%s", items);
                char* sv = NULL; int idx = 0;
                for (char* it = strtok_r(tmp, "|", &sv); it; it = strtok_r(NULL, "|", &sv), idx++)
                    if (strcasecmp(it, initial) == 0) { f->num = idx; break; }
            }
            f->form_wid = gmb_form_add_dropdown(fx0, fy0, fw0, items ? items : "", &f->num);
        } else if (type_is(type, "checkbox")) {
            extern int gmb_form_add_checkbox(int,int,const char*,double*);
            f->kind = 4; f->num = initial && *initial ? atof(initial) : 0;
            f->form_wid = gmb_form_add_checkbox(fx0, fy0, "", &f->num);
        } else if (type_is(type, "button")) {
            /* Pulsante PIXEL (vero controllo grafico del form, non una cella). */
            extern int gmb_form_add_button(int,int,int,int,const char*,void*);
            f->kind = 12;
            f->val = gmb_string_alloc(initial ? initial : "");
            f->btn_index = gmb_form_add_button(fx0, fy0, fw0, fh0, initial ? initial : "", NULL);
            f->form_wid = -1;
        } else {
            extern int gmb_form_add_textbox(int,int,int,int,void*);
            /* I campi con REGOLA (masked/currency, kind 6/7) tengono il loro kind anche
             * in grafica: prima veniva sovrascritto a 0 e la regola NON si applicava
             * alla conferma (`@GET TYPE "masked"` senza effetto con --gfx). */
            if (f->kind != 6 && f->kind != 7) f->kind = 0;
            f->val = gmb_string_alloc(initial ? initial : "");
            f->form_wid = gmb_form_add_textbox(fx0, fy0, fw0, fh0, &f->val);
        }
        f->ctrl = NULL; f->handle = -1;
    } else {
        /* TUI testuale (terminale): niente text-input nel registry. Il loop READ
         * edita il buffer del campo (read_field_owns_text) e il renderer ANSI qui
         * sotto disegna SAY+campi; così @GET/READ funziona in un terminale vero
         * senza aprire una finestra SDL (SdlConsole). */
        if (type_is(type, "spinner")) {
            f->kind = 2;
            f->vmin = vmin; f->vmax = vmax; f->vstep = step > 0 ? step : 1;
            f->num = (initial && *initial) ? atof(initial) : vmin;
        } else if (type_is(type, "datepicker")) {
            f->kind = 3;
        } else if (type_is(type, "listbox")) {
            /* TUI testuale: ListBox = lista a più righe nel punto del campo
             * (righe selezionabili con SU/GIU', INVIO conferma). kind 8. */
            f->kind = 8; f->num = 0;
            if (initial && *initial && items && *items) {
                char tmp[512]; snprintf(tmp, sizeof(tmp), "%s", items);
                char* sv = NULL; int idx = 0;
                for (char* it = strtok_r(tmp, "|", &sv); it; it = strtok_r(NULL, "|", &sv), idx++)
                    if (strcasecmp(it, initial) == 0) { f->num = idx; break; }
            }
        } else if (type_is(type, "combobox")) {
            f->kind = 5; f->num = 0;
            /* Preseleziona l'item uguale al valore iniziale (es. "IT"). */
            if (initial && *initial && items && *items) {
                char tmp[512]; snprintf(tmp, sizeof(tmp), "%s", items);
                char* sv = NULL; int idx = 0;
                for (char* it = strtok_r(tmp, "|", &sv); it; it = strtok_r(NULL, "|", &sv), idx++)
                    if (strcasecmp(it, initial) == 0) { f->num = idx; break; }
            }
        } else if (type_is(type, "checkbox")) {
            f->kind = 4;
            f->num = (initial && *initial) ? atof(initial) : 0;
        } else if (type_is(type, "filter")) {
            /* Campo della riga filtro del TBrowse: testo normale, INVIO conferma
             * subito il READ (applica i filtri) invece di passare al campo dopo. */
            f->kind = 11;
        } else if (type_is(type, "button")) {
            /* Pulsante TUI: etichetta in initial (es. SALVA/ANNULLA); click o
             * INVIO/SPAZIO lo attiva e conferma il READ (valore "1"). */
            f->kind = 12;
        }
        f->ctrl = NULL; f->handle = -1;
    }
    f->row = row; f->col = col; f->width = width;
    if (initial) snprintf(f->initial, sizeof(f->initial), "%s", initial);
    /* Buffer del loop: parte dallo stesso valore iniziale del controllo/widget, così
     * headless, TUI e grafica mostrano lo stesso testo di partenza. */
    read_edit_set(f, initial);
    return f;
}

/* Indice del campo (per la C#: addressare when/valid) + setter dei predicati. */
int  gmb_read_field_count(gmb_read_ctx_t* ctx) { return ctx ? ctx->n_fields : 0; }
static int type_is(const char* t, const char* name)
{ return t && strcasecmp(t, name) == 0; }

/* Concatena due liste di items con '|' (per @GET ITEMS {..,..}). */
gmb_string_t gmb_read_items_join(const char* a, const char* b)
{
    char buf[1024];
    if (a && *a) snprintf(buf, sizeof(buf), "%s|%s", a, b ? b : "");
    else snprintf(buf, sizeof(buf), "%s", b ? b : "");
    return gmb_string_alloc(buf);
}

int  gmb_read_add_field_typed(int row, int col, int width, const char* initial,
                              const char* type, const char* picture, const char* items,
                              double vmin, double vmax, double step)
{
    gmb_read_ctx_t* ctx = gmb_read_active();
    if (!gmb_read_add_textfield_typed(ctx, row, col, width, initial, type, picture, items, vmin, vmax, step)) return -1;
    return ctx->n_fields - 1;
}

int  gmb_read_add_field_active(int row, int col, int width, const char* initial)
{
    gmb_read_ctx_t* ctx = gmb_read_active();
    if (!gmb_read_add_textfield(ctx, row, col, width, initial)) return -1;
    return ctx->n_fields - 1;
}
void gmb_read_set_when(int idx, int addr)
{
    gmb_read_ctx_t* ctx = gmb_read_active();
    if (idx >= 0 && idx < ctx->n_fields) ctx->fields[idx].when_addr = addr;
}
void gmb_read_skip_field(int idx)
{
    gmb_read_ctx_t* ctx = gmb_read_active();
    if (idx >= 0 && idx < ctx->n_fields) {
        ctx->fields[idx].skip = 1;
        if (ctx->fields[idx].form_wid >= 0) {
            extern void gmb_form_widget_set_visible(int, int);
            gmb_form_widget_set_visible(ctx->fields[idx].form_wid, 0);
        }
    }
}
int gmb_read_field_skipped(int idx)
{
    gmb_read_ctx_t* ctx = gmb_read_active();
    if (idx < 0 || idx >= ctx->n_fields) return 1;   /* inesistente: niente da assegnare */
    return ctx->fields[idx].skip ? 1 : 0;
}
/* Applica MESSAGE/ERROR al campo idx (-1 = ultimo). */
static int read_last_field_idx(gmb_read_ctx_t* ctx, int idx)
{
    if (!ctx || ctx->n_fields <= 0) return -1;
    if (idx < 0 || idx >= ctx->n_fields) return ctx->n_fields - 1;
    return idx;
}
void gmb_read_set_message(int idx, const char* text)
{
    gmb_read_ctx_t* ctx = gmb_read_active();
    int i = read_last_field_idx(ctx, idx); if (i < 0) return;
    snprintf(ctx->fields[i].message, sizeof(ctx->fields[i].message), "%s", text ? text : "");
}
void gmb_read_set_error(int idx, const char* text)
{
    gmb_read_ctx_t* ctx = gmb_read_active();
    int i = read_last_field_idx(ctx, idx); if (i < 0) return;
    snprintf(ctx->fields[i].error, sizeof(ctx->fields[i].error), "%s", text ? text : "");
}

void gmb_read_set_valid(int idx, int addr)
{
    gmb_read_ctx_t* ctx = gmb_read_active();
    if (idx >= 0 && idx < ctx->n_fields) ctx->fields[idx].valid_addr = addr;
}
void gmb_read_set_caption(int idx, const char* caption)
{
    gmb_read_ctx_t* ctx = gmb_read_active();
    if (idx < 0 || idx >= ctx->n_fields) return;
    snprintf(ctx->fields[idx].caption, sizeof(ctx->fields[idx].caption), "%s", caption ? caption : "");
    if (ctx->fields[idx].kind == 4 && ctx->fields[idx].form_wid >= 0) {
        extern void gmb_form_widget_set_caption(int, const char*);
        gmb_form_widget_set_caption(ctx->fields[idx].form_wid, caption);
    }
}

int gmb_read_wait_key(int timeout_ms)
{
    gmb_string_t s = gmb_key_wait_park(timeout_ms);   /* <-- PARK (worker non bloccato) */
    const char* p = (s.data && s.data[0]) ? s.data : "";
    size_t n = strlen(p);
    if (n == 0) return 0;
    /* Frecce/canc singoli (iniettati dalla pump SDL come 0x1C..0x1F, BS 0x08/0x7F):
     * mappati sui codici GMB_K_* del text-input unificato. */
    {
        unsigned char b = (unsigned char)p[0];
        if (b == 0x1C) return GMB_K_LEFT;
        if (b == 0x1D) return GMB_K_RIGHT;
        if (b == 0x1E) return GMB_K_UP;
        if (b == 0x1F) return GMB_K_DOWN;
        if (b == 0x12) return GMB_K_PGUP;
        if (b == 0x03) return GMB_K_PGDN;
        if (b == 0x0F) return GMB_K_BTAB;
        if (b == 0x0E) return GMB_K_F3;
        if (b == 0x0B) return GMB_K_F5;
        if (b == 0x02) return GMB_K_F10;
        if (b == 0x08 || b == 0x7F) return GMB_K_BS;
    }
    /* Tasti speciali (multi-byte, vedi GMB_KEY_*): 0x1B + lettera. */
    if (n >= 2 && (unsigned char)p[0] == 0x1B)
    {
        switch (p[1])
        {
            case 'L': return GMB_KEY_LEFT;
            case 'R': return GMB_KEY_RIGHT;
            case 'U': return GMB_KEY_UP;
            case 'D': return GMB_KEY_DOWN;
            case 'H': return GMB_KEY_HOME;
            case 'E': return GMB_KEY_END;
        }
    }
    return (unsigned char)p[0];
}

/* Un chunk di testo (es. "Mario" iniettato dagli hook di test) viene restituito
 * un carattere per volta: l'eccedenza torna in coda, così l'editing resta identico. */
/* UI OPZIONALE (vedi gmb_form.c): riferimento DEBOLE, così un eseguibile testuale non
 * trascina SDL/Vulkan. Se l'UI non c'è, l'eccedenza di tasti viene ignorata (nessun crash). */
#ifdef GMB_WITH_UI
#define GMB_UI_PRESENT_READ(fn) 1
#else
#define GMB_UI_PRESENT_READ(fn) 0
#endif

/* Tasti SCRIPTATI (SENDKEY / gmb_tui_inject_keys -> typeahead globale): canale separato
 * dall'input della finestra, che gmb_form_poll drena per primo. Il loop lo legge ANCHE in
 * grafica: senza questo i tasti iniettati restano nella coda e il campo resta vuoto, cioè
 * un READ non e' pilotabile headless (misurato il 2026-12-02). */
static int read_scripted_key(void)
{
    extern int gmb_tui_global_typeahead_read(void);
    int k = gmb_tui_global_typeahead_read();
    if (k < 0) return 0;
    switch (k)
    {
        case 27:          return GMB_KEY_ESC;
        case 13: case 10: return GMB_KEY_ENTER;
        case 9:           return GMB_KEY_TAB;
        case 15:          return GMB_K_BTAB;
        case 8: case 127: return GMB_K_BS;
        case GMB_K_LEFT:  return GMB_K_LEFT;
        case GMB_K_RIGHT: return GMB_K_RIGHT;
        case GMB_K_PGUP:  return GMB_K_PGUP;
        case GMB_K_PGDN:  return GMB_K_PGDN;
        case GMB_K_F10:   return GMB_K_F10;
        case 5:           return GMB_KEY_UP;     /* SU  (codice clipper) */
        case 24:          return GMB_KEY_DOWN;   /* GIU' (codice clipper) */
        case GMB_K_HOME:  return GMB_K_HOME;
        case GMB_K_END:   return GMB_K_END;
        default:          return (k >= 32 && k < 127) ? k : 0;
    }
}

int gmb_read_wait_key_text(int timeout_ms)
{
    gmb_string_t s = gmb_key_wait_park(timeout_ms);
    const char* p = (s.data && s.data[0]) ? s.data : "";
    size_t n = strlen(p);
    if (n == 0) return 0;
    {   /* Frecce/BS dal pump SDL: 0x1C..0x1F, 0x08/0x7F -> codici GMB_K_* */
        unsigned char b = (unsigned char)p[0];
        if (n == 1) {
            if (b == 0x1C) return GMB_K_LEFT;
            if (b == 0x1D) return GMB_K_RIGHT;
            if (b == 0x1E) return GMB_K_UP;
            if (b == 0x1F) return GMB_K_DOWN;
            if (b == 0x12) return GMB_K_PGUP;
            if (b == 0x03) return GMB_K_PGDN;
            if (b == 0x0F) return GMB_K_BTAB;
            if (b == 0x0E) return GMB_K_F3;
            if (b == 0x0B) return GMB_K_F5;
            if (b == 0x02) return GMB_K_F10;
            if (b == 0x08 || b == 0x7F) return GMB_K_BS;
        }
    }
    if (n >= 2 && (unsigned char)p[0] == 0x1B) return 0;   /* sequenze speciali: già gestite */
#ifdef GMB_WITH_UI
    if (n > 1) gmb_gfx_input_push_key(p + 1);
#endif
    return (unsigned char)p[0];
}

void gmb_read_set_when_fn(int idx, int (*fn)(void*), void* user)
{ gmb_read_ctx_t* c = gmb_read_active(); if (idx >= 0 && idx < c->n_fields) { c->fields[idx].when_fn = fn; c->fields[idx].when_user = user; } }
void gmb_read_set_apply_text(int idx, void (*fn)(void*, const char*), void* user)
{ gmb_read_ctx_t* c = gmb_read_active(); if (idx >= 0 && idx < c->n_fields) { c->fields[idx].apply_text = fn; c->fields[idx].apply_text_user = user; } }

void gmb_read_set_valid_fn(int idx, int (*fn)(void*), void* user)
{ gmb_read_ctx_t* c = gmb_read_active(); if (idx >= 0 && idx < c->n_fields) { c->fields[idx].valid_fn = fn; c->fields[idx].valid_user = user; } }

int gmb_read_when_ok(gmb_read_ctx_t* ctx, gmb_read_field_t* f)
{
    if (f && f->when_fn) return f->when_fn(f->when_user) != 0;
    if (!f || f->when_addr <= 0 || !ctx || !ctx->pred) return 1;   /* assente → pervietà */
    return ctx->pred(ctx->pred_user, f->when_addr) != 0;
}

/* Decimali di un campo valuta: PICTURE porta il numero ("2"), vuoto = 2. */
static int read_money_decimals(const char* picture)
{
    if (!picture) return 2;
    while (*picture == ' ') picture++;
    if (*picture < '0' || *picture > '9') return 2;
    int d = 0;
    while (*picture >= '0' && *picture <= '9') { d = d * 10 + (*picture - '0'); picture++; }
    return d > 6 ? 6 : d;
}

/* Il LOOP CONDIVISO tiene il testo del campo quando nessun controllo lo edita:
 * runtime headless senza text-input TUI (il controllo e' uno stub NULL), oppure campo
 * non reso come widget form. E' il buffer minimo di editing che rende il READ
 * pilotabile headless: i caratteri iniettati (SENDKEY / gmb_tui_inject_keys) finiscono
 * qui e il campo confermato porta il testo digitato.
 *
 * GRAZIE a questo il comportamento e' lo stesso su tutte e quattro le gambe: in grafica
 * edita il widget form, in TUI il text-input del registry, in headless questo buffer. */
static int read_field_owns_text(gmb_read_field_t* f)
{
    if (!f) return 0;
    if (f->ctrl && f->ctrl->user) return 0;   /* text-input TUI: edita lui */
    if (f->form_wid >= 0) return 0;           /* widget form (grafica): edita lui */
    return 1;
}

/* Editing minimo del buffer: inserimento in posizione, BS/DEL, frecce, HOME/END.
 * Stessi codici e stesse regole del text-input unificato (gmb_tui_textinput.c). */
static void read_edit_key(gmb_read_field_t* f, int key)
{
    if (!f) return;
    int len = (int)strlen(f->edit);
    if (f->edit_cur < 0) f->edit_cur = 0;
    if (f->edit_cur > len) f->edit_cur = len;
    if (key >= 32 && key <= 126)
    {
        if (len + 1 < (int)sizeof(f->edit))
        {
            memmove(f->edit + f->edit_cur + 1, f->edit + f->edit_cur, (size_t)(len - f->edit_cur) + 1);
            f->edit[f->edit_cur] = (char)key;
            f->edit_cur++;
        }
        return;
    }
    switch (key)
    {
        case GMB_K_BS:
            if (f->edit_cur > 0)
            {
                memmove(f->edit + f->edit_cur - 1, f->edit + f->edit_cur, (size_t)(len - f->edit_cur) + 1);
                f->edit_cur--;
            }
            break;
        case GMB_K_DEL:
            if (f->edit_cur < len)
                memmove(f->edit + f->edit_cur, f->edit + f->edit_cur + 1, (size_t)(len - f->edit_cur));
            break;
        case GMB_K_LEFT:  if (f->edit_cur > 0) f->edit_cur--; break;
        case GMB_K_RIGHT: if (f->edit_cur < len) f->edit_cur++; break;
        case GMB_K_HOME:  f->edit_cur = 0; break;
        case GMB_K_END:   f->edit_cur = len; break;
        default: break;
    }
}

static void read_edit_set(gmb_read_field_t* f, const char* text)
{
    if (!f) return;
    snprintf(f->edit, sizeof(f->edit), "%s", text ? text : "");
    f->edit_cur = (int)strlen(f->edit);
}

/* P7 blocco 9 — la REGOLA del campo (maschera / valuta) si applica alla conferma,
 * prima di VALID: un testo fuori regola non conferma il campo, resta attivo e il
 * motivo finisce in ERROR (visibile con MESSAGE/ERROR del READ). Il testo
 * accettato viene NORMALIZZATO nel campo, così il target riceve la forma
 * canonica e non quella digitata. */
static int read_field_rules(gmb_read_field_t* f)
{
    if (!f || (f->kind != 6 && f->kind != 7)) return 1;
    if (f->skip || f->visited == 0) return 1;
    const char* txt = gmb_read_field_text(f);
    /* Campo lasciato VUOTO: non c'e' regola da applicare. Per la maschera "incompleta" non
     * e' un errore (contratto gmb_input_rules_mask: rende quel che si e' riempito), quindi
     * senza questa uscita un campo masked vuoto non si poteva MAI confermare: ENTER -> testo
     * normalizzato "" -> rifiuto -> ri-prompt, per sempre. */
    if (!txt || !txt[0]) return 1;
    const char* norm = (f->kind == 6) ? gmb_input_rules_mask(txt, f->picture)
                                      : gmb_input_rules_money(txt, read_money_decimals(f->picture));
    if (!norm || !norm[0])
    {
        snprintf(f->error, sizeof(f->error), "%s", gmb_input_rules_error());
        return 0;
    }
    if (strcmp(norm, txt ? txt : "") != 0)
    {
        if (f->ctrl && f->ctrl->user)
        {
            extern void gmb_text_input_set_text(gmb_text_input_t*, const char*);
            gmb_text_input_set_text((gmb_text_input_t*)f->ctrl->user, norm);
        }
        else if (f->form_wid >= 0) f->val = gmb_string_alloc(norm);
        else read_edit_set(f, norm);   /* headless: il testo normalizzato resta nel loop */
    }
    return 1;
}

int gmb_read_valid_ok(gmb_read_ctx_t* ctx, gmb_read_field_t* f)
{
    if (f && f->valid_fn) return f->valid_fn(f->valid_user) != 0;
    if (!f || f->valid_addr <= 0 || !ctx || !ctx->pred) return 1;
    return ctx->pred(ctx->pred_user, f->valid_addr) != 0;
}

static int read_items_count(const char* items)
{
    if (!items || !*items) return 0;
    int n = 1;
    for (const char* p = items; *p; p++) if (*p == '|') n++;
    return n;
}

static int read_key_is_up(int k)
{ return k == GMB_KEY_UP || k == GMB_K_UP; }
static int read_key_is_down(int k)
{ return k == GMB_KEY_DOWN || k == GMB_K_DOWN; }
static int read_key_is_left(int k)
{ return k == GMB_KEY_LEFT || k == GMB_K_LEFT; }
static int read_key_is_right(int k)
{ return k == GMB_KEY_RIGHT || k == GMB_K_RIGHT; }

static int g_tb_keep_focus_idx = -1;   /* ListBox attiva prima del cambio pagina: mantiene il fuoco al READ successivo */

void gmb_read_key(gmb_read_ctx_t* ctx, gmb_read_field_t* f, int key)
{
    if (!ctx) return;
    /* Clipper/xBase: il campo scrive-through nel target a ogni tasto, così VALID/WHEN
     * (che leggono la variabile, anche DYNAMIC) vedono il valore corrente. */
    if (f && f->apply_text) f->apply_text(f->apply_text_user, gmb_read_field_text(f));
    /* Shift+TAB: campo precedente (wrap: dal primo all'ultimo), anche sui controlli
     * a valore dove SU/GIU' cambiano il valore invece di navigare. */
    if (key == GMB_K_BTAB) {
        if (ctx->focus_only) { ctx->state = GMB_READ_NAV_PREV; return; }
        if (ctx->n_fields > 0)
            ctx->active = (ctx->active + ctx->n_fields - 1) % ctx->n_fields;
        return;
    }
    /* F10 = SALVA/CONFERMA esplicito della form (da qualsiasi campo, anche
     * controlli a valore); sulla ListBox non ha effetto (resta per la TBROWSE). */
    if (key == GMB_K_F10 && (!f || f->kind != 8)) {
        ctx->state = GMB_READ_CONFIRMED;
        return;
    }
    /* Pulsante TUI (kind 12): INVIO/SPAZIO lo attiva e conferma il READ con
     * valore "1"; TAB/SU/GIU' continuano la navigazione tra i campi. */
    if (f && f->kind == 12) {
        if (key == GMB_KEY_ESC) { ctx->state = GMB_READ_CANCELLED; return; }
        if (key == GMB_KEY_ENTER || key == GMB_K_ENTER || key == ' ') {
            snprintf(f->edit, sizeof(f->edit), "1");
            f->edit_cur = 1;
            f->visited = 1;
            ctx->state = GMB_READ_CONFIRMED;
            return;
        }
        if (key != GMB_KEY_TAB && key != GMB_KEY_UP && key != GMB_K_UP &&
            key != GMB_KEY_DOWN && key != GMB_K_DOWN)
            return;
    }
    /* TBrowse TUI (ListBox a righe, kind 8): tasti funzione di testata.
     *   F3 / S / '/'  -> mostra/nascondi la riga filtro sotto l'header
     *   SPAZIO / F5 / O -> ordina per la colonna selezionata (asc/desc)
     *   SINISTRA / PgUp -> pagina precedente
     *   DESTRA / PgDn   -> pagina successiva
     * Solo sulla ListBox (nessun editing attivo): nei campi filtro o nel form
     * SINISTRA/DESTRA restano movimento del cursore nel testo.
     * Il READ termina con un valore sentinella che il chiamante interpreta. */
    if (f && f->kind == 8) {
        if (read_key_is_left(key) || key == GMB_K_PGUP)  { g_tb_keep_focus_idx = ctx->active; f->num = -3; ctx->state = GMB_READ_CONFIRMED; return; }
        if (read_key_is_right(key) || key == GMB_K_PGDN) { g_tb_keep_focus_idx = ctx->active; f->num = -4; ctx->state = GMB_READ_CONFIRMED; return; }
        if (key == GMB_K_F3 || key == 's' || key == 'S' || key == '/') {
            f->num = -1; ctx->state = GMB_READ_CONFIRMED; return;
        }
        if (key == ' ' || key == 'o' || key == 'O' || key == GMB_K_F5) {
            f->num = -2; ctx->state = GMB_READ_CONFIRMED; return;
        }
    }
    /* Controlli a valore (spinner/checkbox/list): frecce e spazio cambiano il valore
     * senza spostare il fuoco; TAB/INVIO restano navigazione/conferma. */
    if (f && (f->kind == 2 || f->kind == 4 || f->kind == 5 || f->kind == 8) &&
        !(key == GMB_KEY_ESC || key == GMB_KEY_TAB || key == GMB_KEY_ENTER)) {
        if (f->kind == 2) {
            double step = f->vstep > 0 ? f->vstep : 1.0;
            if (read_key_is_up(key) || read_key_is_right(key) || key == '+' || key == '=') {
                f->num += step;
                if (f->vmax > f->vmin && f->num > f->vmax) f->num = f->vmax;
                return;
            }
            if (read_key_is_down(key) || read_key_is_left(key) || key == '-' || key == '_') {
                f->num -= step;
                if (f->vmax > f->vmin && f->num < f->vmin) f->num = f->vmin;
                return;
            }
            return;
        }
        if (f->kind == 4) {
            if (key == ' ' || read_key_is_left(key) || read_key_is_right(key) ||
                read_key_is_up(key) || read_key_is_down(key))
                f->num = f->num != 0 ? 0.0 : 1.0;
            return;
        }
        if (f->kind == 5 || f->kind == 8) {
            int n = read_items_count(f->items);
            if (n <= 0) return;
            int idx = (int)(f->num + 0.5);
            if (read_key_is_up(key) || read_key_is_left(key)) { idx = (idx + n - 1) % n; f->num = idx; return; }
            if (read_key_is_down(key) || read_key_is_right(key)) { idx = (idx + 1) % n; f->num = idx; return; }
            if (key >= '1' && key <= '9') { int k = key - '1'; if (k < n) { f->num = k; return; } }
            return;
        }
    }
    switch (key)
    {
        case GMB_KEY_ESC:
            ctx->state = GMB_READ_CANCELLED; return;
        case GMB_KEY_TAB:
        case GMB_KEY_DOWN:
        case GMB_K_DOWN:
        {
            /* TAB/giù cicla fra i campi (wrap): non termina la form. Nel run
             * sequenziale di un solo campo (VALID loop) lo stato dice al chiamante
             * di passare al campo successivo, o al primo dopo l'ultimo. */
            int okv = read_field_rules(f) && gmb_read_valid_ok(ctx, f);
            if (f) f->err_active = okv ? 0 : 1;
            if (okv && ctx->n_fields > 0) {
                if (ctx->focus_only && ctx->active >= ctx->n_fields - 1) {
                    ctx->state = GMB_READ_NAV_FIRST;
                    return;
                }
                ctx->active = (ctx->active + 1) % ctx->n_fields;
            }
            return;
        }
        case GMB_KEY_ENTER:
        {
            /* ListBox TUI / campo filtro: INVIO conferma subito il READ
             * (es. selezione riga TBrowse che apre il record in modifica). */
            if (f && (f->kind == 8 || f->kind == 11)) { ctx->state = GMB_READ_CONFIRMED; return; }
            int okv = read_field_rules(f) && gmb_read_valid_ok(ctx, f);
            if (f) f->err_active = okv ? 0 : 1;
            if (okv) {
                if (ctx->active + 1 >= ctx->n_fields) ctx->state = GMB_READ_CONFIRMED;
                else ctx->active++;
            }
            return;
        }
        case GMB_KEY_UP:
        case GMB_K_UP:
            if (ctx->focus_only) { ctx->state = GMB_READ_NAV_PREV; return; }
            if (ctx->n_fields > 0) ctx->active = (ctx->active + ctx->n_fields - 1) % ctx->n_fields; return;
        default:
            /* Normalizza i codici frecce "speciali" (gfx/script) in GMB_K_* per
             * l'editing del buffer testuale. */
            if (key == GMB_KEY_LEFT) key = GMB_K_LEFT;
            else if (key == GMB_KEY_RIGHT) key = GMB_K_RIGHT;
            else if (key == GMB_KEY_HOME) key = GMB_K_HOME;
            else if (key == GMB_KEY_END) key = GMB_K_END;
            /* Edit del campo: se nessun controllo lo edita (headless/TUI testuale)
             * edita il buffer del loop; altrimenti delega al controllo attivo. */
            if (read_field_owns_text(f)) { read_edit_key(f, key); return; }
            if (f && f->ctrl && f->ctrl->handle_key_fn)
                f->ctrl->handle_key_fn(f->ctrl->user, f->ctrl, key);
            return;
    }
}

/* MESSAGE/ERROR in TUI: una label condivisa in fondo (row 24), aggiornata solo se cambia.
 * In grafica non c'e' una riga di stato: il testo resta disponibile ma non viene reso. */
extern gmb_control_t* gmb_tui_add_label(int x, int y, int w, const char* text);
static void read_show_status(gmb_read_ctx_t* ctx, const char* text)
{
    if (!ctx) return;
    if (!text) text = "";
    if (strcmp(ctx->msg_shown, text) == 0) return;
    snprintf(ctx->msg_shown, sizeof(ctx->msg_shown), "%s", text);
    if (!ctx->msg_ctrl) {
        if (!text[0]) return;
        ctx->msg_ctrl = gmb_tui_add_label(0, 24, 78, text);
    } else {
        gmb_label_set_text((gmb_label_t*)ctx->msg_ctrl, text);
    }
}

/* ============================================================================
 * TUI TESTUALE (terminale): renderer ANSI per @SAY/@GET + READ quando lo
 * schermo grafico NON è attivo. Prima il ramo non-gfx era headless: il READ
 * leggeva i tasti ma non disegnava nulla (in un terminale vero si vedeva solo
 * l'output finale). Qui i SAY e i campi sono disegnati a celle sul terminale
 * (sequenze ANSI), il campo attivo è evidenziato e i tipi Clipper (spinner,
 * checkbox, listbox/combobox, masked, currency, datepicker, memo) hanno la
 * stessa semantica del widget grafico. In headless puro (senza tty) non scrive
 * nulla: l'output scriptato/CI resta identico.
 * ========================================================================== */
static void rt_append(char* b, int* n, int cap, const char* s)
{
    if (!s) return;
    int l = (int)strlen(s);
    if (*n + l >= cap) l = cap - *n - 1;
    if (l > 0) { memcpy(b + *n, s, (size_t)l); *n += l; b[*n] = 0; }
}
static void rt_field_show(const gmb_read_field_t* f, char* out, int cap)
{
    if (cap <= 0) return;
    if (!f) { out[0] = 0; return; }
    if (f->kind == 4) snprintf(out, cap, "[%c] %s", f->num != 0.0 ? 'X' : ' ', f->caption);
    else if (f->kind == 2 || f->kind == 5) snprintf(out, cap, "< %s >", gmb_read_field_text((gmb_read_field_t*)f));
    else if (f->kind == 12) snprintf(out, cap, "[ %s ]", gmb_read_field_text((gmb_read_field_t*)f));
    else snprintf(out, cap, "%s", gmb_read_field_text((gmb_read_field_t*)f));
}
static int g_tui_text_started = 0;
static int g_tui_text_atexit = 0;
static int g_tui_text_sdl = 0;   /* sessione READ su SDLConsole: niente ANSI sul terminale */
static int g_last_read_state = 0;
static int g_tb_hdr_x = 0;   /* x del click su header TBrowse (sentinella __TB_HDR_x__) */

static int read_tui_sdl_active(void)
{
    extern int gmb_tui_sdl_active(void);
    return gmb_tui_sdl_active();
}

/* Emissione del frame TUI: sul terminale (ANSI) oppure nel modello a celle
 * della SDLConsole attiva (stessa stringa ANSI interpretata da SdlConsole). */
static void read_text_emit(const char* s)
{
    if (!s) return;
    if (read_tui_sdl_active()) {
        extern void gmb_tui_sdl_write_ansi(const char*);
        extern void gmb_tui_sdl_render(void);
        gmb_tui_sdl_write_ansi(s);
        gmb_tui_sdl_render();
        return;
    }
    FILE* co = gmb_tui_console_out();
    if (co) { fputs(s, co); fflush(co); }
}

static void read_text_atexit_restore(void)
{
    if (read_tui_sdl_active() || g_tui_text_sdl) return;
    FILE* co = gmb_tui_console_out();
    if (!co) return;
    if (g_tui_text_started) {
        g_tui_text_started = 0;
        fputs("\x1b[?1006l\x1b[?1000l\x1b[0m\x1b[2J\x1b[H\x1b[?25h", co);
    } else {
        fputs("\x1b[?1006l\x1b[?1000l\x1b[0m\x1b[?25h", co);
    }
    fflush(co);
}

/* Fine del form (gmb_read_reset): pulisce lo schermo per lasciare l'output
 * normale all'inizio e riattiva il cursore per lo stdout normale. */
static void read_text_form_end(void)
{
    if (!g_tui_text_started) return;
    g_tui_text_started = 0;
    if (!read_tui_sdl_active()) {
        FILE* co = gmb_tui_console_out();
        if (co) { fputs("\x1b[?1006l\x1b[?1000l\x1b[0m\x1b[2J\x1b[H\x1b[?25h", co); fflush(co); }
    }
    /* SDLConsole: nessun frame vuoto/intermedio qui (niente flash al cambio
     * schermata); il prossimo READ ridisegna e presenta in un colpo solo. */
    gmb_form_clear();   /* i SAY del form concluso non restano nel successivo */
    { extern void gmb_raw_input_reader_shutdown(void); gmb_raw_input_reader_shutdown(); }
}

static int rt_item_at(const char* items, int idx, char* out, int cap)
{
    if (!items || !*items || idx < 0 || cap <= 0) return 0;
    const char* p = items;
    int i = 0;
    while (p && *p) {
        const char* e = strchr(p, '|');
        size_t len = e ? (size_t)(e - p) : strlen(p);
        if (i == idx) {
            if (len > (size_t)(cap - 1)) len = (size_t)(cap - 1);
            memcpy(out, p, len); out[len] = 0;
            return 1;
        }
        if (!e) break;
        p = e + 1; i++;
    }
    return 0;
}

static void read_text_draw(gmb_read_ctx_t* ctx, int first)
{
    int sdl = read_tui_sdl_active();
    if (sdl) g_tui_text_sdl = 1;
    if (!sdl) {
        FILE* co = gmb_tui_console_out();
        if (!co) return;
    }
    int cols = 80, rows = 24;
    if (sdl) { extern void gmb_tui_sdl_grid_size(int*, int*); gmb_tui_sdl_grid_size(&cols, &rows); }
    else gmb_terminal_size(&cols, &rows);
    if (cols < 40) cols = 80;
    if (rows < 10) rows = 24;
    char b[32768]; int n = 0; b[0] = 0;
    rt_append(b, &n, (int)sizeof(b), first ? "\x1b[0m\x1b[2J\x1b[?25l\x1b[?1000h\x1b[?1006h" : "\x1b[0m\x1b[?25l");
    if (first) {
        int ns = gmb_form_say_count();
        for (int i = 0; i < ns; i++) {
            int r = 0, c = 0; const char* t = NULL;
            if (!gmb_form_say_get(i, &r, &c, &t) || !t) continue;
            if (r < 0) r = 0;
            if (c < 0) c = 0;
            if (r >= rows || c >= cols) continue;
            char seq[48];
            snprintf(seq, sizeof(seq), "\x1b[%d;%dH\x1b[1;36m", r + 1, c + 1);
            rt_append(b, &n, (int)sizeof(b), seq);
            rt_append(b, &n, (int)sizeof(b), t);
            rt_append(b, &n, (int)sizeof(b), "\x1b[0m");
        }
    }
    for (int i = 0; i < ctx->n_fields; i++) {
        gmb_read_field_t* f = &ctx->fields[i];
        if (f->skip) continue;
        int r = f->row, c = f->col;
        if (r < 0 || r >= rows || c < 0 || c >= cols) continue;
        if (f->kind == 8) {
            /* ListBox TUI testuale: tutte le voci in colonna, selezione evidenziata. */
            int nIt = read_items_count(f->items);
            int sel = (int)(f->num + 0.5);
            int w = f->width > 0 ? f->width : 76;
            int avail = cols - c - 1;
            if (avail < 1) avail = 1;
            if (w > avail) w = avail;
            if (w < 1) w = 1;
            for (int it = 0; it < nIt; it++) {
                int rr = r + it;
                if (rr < 0 || rr >= rows) continue;
                char item[512];
                if (!rt_item_at(f->items, it, item, (int)sizeof(item))) item[0] = 0;
                char line[600]; int dl = (int)strlen(item), o = 0;
                for (int k = 0; k < w && o < (int)sizeof(line) - 1; k++)
                    line[o++] = (k < dl) ? item[k] : ' ';
                line[o] = 0;
                int active = (i == ctx->active && it == sel);
                int err = active && f->err_active && f->error[0];
                char seq[64];
                snprintf(seq, sizeof(seq), "\x1b[%d;%dH%s", rr + 1, c + 1,
                         err ? "\x1b[1;37;41m" : active ? "\x1b[1;30;46m" : "\x1b[0;37;40m");
                rt_append(b, &n, (int)sizeof(b), seq);
                rt_append(b, &n, (int)sizeof(b), line);
                rt_append(b, &n, (int)sizeof(b), "\x1b[0m");
            }
            continue;
        }
        char disp[512]; rt_field_show(f, disp, (int)sizeof(disp));
        int w = f->width > 0 ? f->width : 20;
        int avail = cols - c - 1;
        if (avail < 1) avail = 1;
        if (w > avail) w = avail;
        if (w < 1) w = 1;
        char line[600]; int dl = (int)strlen(disp), o = 0;
        for (int k = 0; k < w && o < (int)sizeof(line) - 1; k++) line[o++] = (k < dl) ? disp[k] : ' ';
        line[o] = 0;
        int active = (i == ctx->active);
        int err = active && f->err_active && f->error[0];
        char seq[64];
        snprintf(seq, sizeof(seq), "\x1b[%d;%dH%s", r + 1, c + 1,
                 err ? "\x1b[1;37;41m" : active ? "\x1b[1;30;46m" : "\x1b[0;37;40m");
        rt_append(b, &n, (int)sizeof(b), seq);
        rt_append(b, &n, (int)sizeof(b), line);
        rt_append(b, &n, (int)sizeof(b), "\x1b[0m");
    }
    /* Riga di stato in fondo: messaggio/errore del campo corrente. */
    {
        char line[600]; int o = 0; const char* st = ctx->msg_shown;
        for (int k = 0; st[k] && o < cols - 1 && o < (int)sizeof(line) - 1; k++)
            if ((unsigned char)st[k] >= 32) line[o++] = st[k];
        char seq[48]; snprintf(seq, sizeof(seq), "\x1b[%d;1H\x1b[0;33;40m", rows);
        rt_append(b, &n, (int)sizeof(b), seq);
        while (o < cols - 1 && n < (int)sizeof(b) - 8) line[o++] = ' ';
        line[o] = 0;
        rt_append(b, &n, (int)sizeof(b), line);
        rt_append(b, &n, (int)sizeof(b), "\x1b[0m");
    }
    /* Cursore VISIBILE nel campo attivo, alla posizione di editing. */
    if (ctx->active >= 0 && ctx->active < ctx->n_fields) {
        gmb_read_field_t* cf = &ctx->fields[ctx->active];
        int cr = cf->row, cc = cf->col;
        int w = cf->width > 0 ? cf->width : 20;
        int avail = cols - cc - 1;
        if (avail < 1) avail = 1;
        if (w > avail) w = avail;
        if (w < 1) w = 1;
        int off = 0;
        if (cf->kind == 8) {
            int sel = (int)(cf->num + 0.5);
            int ni = read_items_count(cf->items);
            if (sel < 0) sel = 0;
            if (sel >= ni) sel = ni > 0 ? ni - 1 : 0;
            cr = cf->row + sel;
            off = 0;
        } else if (cf->kind == 4) off = 1;                 /* dentro [X] */
        else if (cf->kind == 2 || cf->kind == 5) off = 2;   /* dopo "< " */
        else {
            off = cf->edit_cur;
            if (off < 0) off = 0;
            if (off > w - 1) off = w - 1;
        }
        if (off < 0) off = 0;
        if (off >= w) off = w - 1;
        if (cf->kind == 12) {
            /* Pulsante: cursore di editing nascosto (non e' un campo testo). */
            rt_append(b, &n, (int)sizeof(b), "\x1b[?25l");
        } else if (cr >= 0 && cr < rows && cc >= 0 && cc < cols) {
            char cseq[48];
            snprintf(cseq, sizeof(cseq), "\x1b[%d;%dH\x1b[?25h", cr + 1, cc + 1 + off);
            rt_append(b, &n, (int)sizeof(b), cseq);
        }
    }
    read_text_emit(b);
}
/* Mouse nel terminale (SGR): click su campo = fuoco; click su riga TBrowse =
 * selezione + conferma (apre la voce); click su header TBrowse = sentinella
 * __TB_HDR_x__ (il chiamante decide la colonna); rotella = riga su/giu'. */
static int read_text_mouse(gmb_read_ctx_t* ctx, int type, int x, int y, int button, int wheel)
{
    (void)button;
    if (!ctx) return 0;
    if (type == GMB_GFX_MOUSE_WHEEL) {
        if (ctx->active >= 0 && ctx->active < ctx->n_fields) {
            gmb_read_field_t* f = &ctx->fields[ctx->active];
            if (f->kind == 8) {
                int n = read_items_count(f->items);
                if (n > 0) {
                    int idx = (int)(f->num + 0.5);
                    idx += (wheel > 0) ? -1 : 1;
                    idx %= n; if (idx < 0) idx += n;
                    f->num = idx;
                    return 1;
                }
            }
        }
        return 0;
    }
    if (type != GMB_GFX_MOUSE_DOWN) return 0;
    for (int i = 0; i < ctx->n_fields; i++) {
        gmb_read_field_t* f = &ctx->fields[i];
        if (!f || f->skip || f->kind == 8) continue;
        int w = f->width > 0 ? f->width : 20;
        if (y == f->row && x >= f->col && x < f->col + w) {
            ctx->active = i;
            if (f->kind == 12) {
                /* Pulsante TUI: il click lo attiva e conferma il READ. */
                snprintf(f->edit, sizeof(f->edit), "1");
                f->edit_cur = 1;
                f->visited = 1;
                ctx->state = GMB_READ_CONFIRMED;
                return 1;
            }
            if (f->kind == 0 || f->kind == 3 || f->kind == 6 || f->kind == 7 || f->kind == 11) {
                int cur = x - f->col;
                int len = (int)strlen(f->edit);
                if (cur < 0) cur = 0;
                if (cur > len) cur = len;
                f->edit_cur = cur;
            }
            return 1;
        }
    }
    for (int i = 0; i < ctx->n_fields; i++) {
        gmb_read_field_t* f = &ctx->fields[i];
        if (!f || f->kind != 8) continue;
        int w = f->width > 0 ? f->width : 76;
        if (x < f->col || x >= f->col + w) continue;
        int n = read_items_count(f->items);
        if (y >= f->row && y < f->row + n) {
            /* Click valido solo sul testo della voce: il resto della riga (sfondo
             * vuoto a destra di [ESCI]/[NUOVO]) NON deve attivare la voce. */
            char item[512];
            int rowIdx = y - f->row;
            if (!rt_item_at(f->items, rowIdx, item, (int)sizeof(item))) continue;
            int ilen = (int)strlen(item);
            if (x < f->col || x >= f->col + ilen) continue;
            f->num = rowIdx;
            f->visited = 1;
            ctx->active = i;
            ctx->state = GMB_READ_CONFIRMED;
            return 1;
        }
        int has_filter = 0;
        for (int j = 0; j < ctx->n_fields; j++)
            if (ctx->fields[j].kind == 11 && !ctx->fields[j].skip) { has_filter = 1; break; }
        int hdr_y = f->row - (has_filter ? 3 : 2);
        if (y == hdr_y) {
            g_tb_hdr_x = x;
            f->num = -5;
            f->visited = 1;
            ctx->active = i;
            ctx->state = GMB_READ_CONFIRMED;
            return 1;
        }
    }
    return 0;
}

/* Loop READ (park-based): mostra i campi, attende un tasto per volta, applica i valori. */
int gmb_read_run(gmb_read_ctx_t* ctx)
{
    if (!ctx) return GMB_READ_CANCELLED;
    ctx->state = GMB_READ_RUNNING;
    ctx->active = 0;
    /* Dopo un cambio pagina dalla ListBox il fuoco resta dov'era (nessun editing
     * attivo). Altrimenti, se la riga filtro TBrowse è visibile, il fuoco parte
     * dal primo campo filtro (kind 11 non saltato), non dalla ListBox. */
    if (g_tb_keep_focus_idx >= 0) {
        int keep = g_tb_keep_focus_idx;
        g_tb_keep_focus_idx = -1;
        if (keep < ctx->n_fields && !ctx->fields[keep].skip) ctx->active = keep;
    } else {
        for (int i = 0; i < ctx->n_fields; i++)
            if (ctx->fields[i].kind == 11 && !ctx->fields[i].skip) { ctx->active = i; break; }
    }

    int gfx = gmb_gfx_screen_on();
    int tui_text = 0;
    if (!gfx) {
        if (read_tui_sdl_active()) tui_text = 1;
        else { FILE* co = gmb_tui_console_out(); if (co) tui_text = 1; }
    }
    /* Sessione TUI testuale: il form con VALID viene eseguito un campo per volta
     * (gmb_read_run ripetuto). Il primo run pulisce e disegna i SAY; i successivi
     * ridisegnano solo i campi (senza cancellare: il cursore resta nel campo attivo). */
    int tui_first = 0;
    if (tui_text && !g_tui_text_started) {
        tui_first = 1;
        g_tui_text_started = 1;
        if (!g_tui_text_atexit) { g_tui_text_atexit = 1; atexit(read_text_atexit_restore); }
    }
    int tui_dirty = tui_text, tui_last_active = -1;
    char tui_last_msg[160]; tui_last_msg[0] = 0;
    if (gfx) { extern void gmb_form_set_read_mode(int); gmb_form_set_read_mode(1); }
    /* int64_t, NON `long long`: su Linux aarch64 int64_t è `long`, e la dichiarazione
     * locale `long long` andava in conflitto con quella del header (gmb_c99gpm.h). */
    extern int64_t gmb_c99_now_ms(void);
    int64_t t0 = gmb_c99_now_ms();
    if (gfx) {
        /* Scarta i tasti rimasti in coda PRIMA della form (es. ESC sintetico del
         * bootstrap video): sono eventi passati, non input di READ. */
        char stale[64];
        while (gmb_gfx_input_poll_key(stale, (int)sizeof(stale))) { }
        gmb_gfx_cls(-1); gmb_form_render_if_dirty(); gmb_form_paint_says_px(); gmb_gfx_present_tick();
    }

    while (ctx->state == GMB_READ_RUNNING)
    {
        if (!gfx && tui_text && read_tui_sdl_active()) {
            extern int gmb_tui_sdl_pump(void);
            if (gmb_tui_sdl_pump()) {
                /* Chiusura finestra SDLConsole: termina il programma (interrompibile). */
                extern void gmb_tui_sdl_stop(void);
                gmb_tui_sdl_stop();
                exit(0);
            }
        }
        if (gfx) { extern int gmb_form_closed(void);
          if (gmb_form_closed()) { ctx->state = GMB_READ_CANCELLED; break; } }
        if (ctx->active < 0 || ctx->active >= ctx->n_fields)
        {
            ctx->state = (ctx->n_fields > 0) ? GMB_READ_CONFIRMED : GMB_READ_CANCELLED;
            break;
        }
        gmb_read_field_t* f = &ctx->fields[ctx->active];
        /* Focus visibile: il campo attivo e' l'unico con c->focused. */
        for (int i = 0; i < ctx->n_fields; i++)
            if (ctx->fields[i].ctrl) ctx->fields[i].ctrl->focused = (i == ctx->active);
        if (f->handle >= 0) { extern void gmb_tui_control_focus(int); gmb_tui_control_focus((int)f->handle); }
        if (gfx) {
            /* Il click sul widget (dispatch del form) ha gia' spostato il focus: adottalo. */
            extern int gmb_form_focused_widget(void);
            int fw = gmb_form_focused_widget();
            static int last_fw = -1; static int last_active = -1;
            int user_click = (fw >= 0 && fw != last_fw);
            if (user_click) {
                for (int i = 0; i < ctx->n_fields; i++)
                    if (ctx->fields[i].form_wid == fw) { ctx->active = i; f = &ctx->fields[i]; break; }
            }
            if (ctx->active != last_active && ctx->active >= 0 && ctx->active < ctx->n_fields &&
                ctx->fields[ctx->active].form_wid >= 0) {
                extern void gmb_form_focus_widget(int);
                gmb_form_focus_widget(ctx->fields[ctx->active].form_wid);   /* TAB/ENTER: focus al campo attivo */
                fw = ctx->fields[ctx->active].form_wid;
            }
            last_fw = fw; last_active = ctx->active;
            if (fw < 0 && f->form_wid >= 0) {
                extern void gmb_form_focus_widget(int); gmb_form_focus_widget(f->form_wid);
            }
        } else if (f->form_wid >= 0) { extern void gmb_form_focus_widget(int); gmb_form_focus_widget(f->form_wid); }
        if (f->skip || !gmb_read_when_ok(ctx, f)) { ctx->active++; continue; }   /* WHEN: skip, nessun park */
        f->visited = 1;   /* mostrato: solo i campi mostrati tornano nel target (apply_all) */

        if (!gfx) read_show_status(ctx, (f->err_active && f->error[0]) ? f->error : f->message);
        if (tui_text &&
            (tui_dirty || tui_first || tui_last_active != ctx->active ||
             strcmp(tui_last_msg, ctx->msg_shown) != 0)) {
            read_text_draw(ctx, tui_first);
            tui_first = 0; tui_dirty = 0; tui_last_active = ctx->active;
            snprintf(tui_last_msg, sizeof(tui_last_msg), "%s", ctx->msg_shown);
        }
        if (ctx->render_hook) ctx->render_hook(ctx);

        if (gfx) {
            gmb_form_render_if_dirty(); gmb_form_paint_says_px(); gmb_gfx_present_tick();
        }
        if (!gfx) {
            extern int gmb_gfx_input_poll_mouse(int*, int*, int*, int*, int*);
            int mt, mx, my, mb, mw;
            int mchanged = 0;
            while (gmb_gfx_input_poll_mouse(&mt, &mx, &my, &mb, &mw)) {
                if (read_text_mouse(ctx, mt, mx, my, mb, mw)) mchanged = 1;
            }
            if (mchanged) {
                tui_dirty = 1;
                if (ctx->state != GMB_READ_RUNNING) break;
                continue;
            }
        }
        gmb_form_autokey_tick();

        int key = 0;
        if (gfx) {
            extern void gmb_form_poll(void);
            gmb_form_poll();      /* drena input: edit del widget + pending Enter/ESC/Tab */
            { extern int gmb_form_take_clicked_button(void);
              int clicked = gmb_form_take_clicked_button();
              if (clicked >= 0) {
                  for (int i = 0; i < ctx->n_fields; i++) {
                      gmb_read_field_t* bf = &ctx->fields[i];
                      if (bf->kind == 12 && bf->btn_index == clicked) {
                          snprintf(bf->edit, sizeof(bf->edit), "1");
                          bf->edit_cur = 1; bf->visited = 1;
                          ctx->active = i; ctx->state = GMB_READ_CONFIRMED;
                          break;
                      }
                  }
                  if (ctx->state != GMB_READ_RUNNING) continue;
              } }
            { extern int gmb_form_take_clicked_widget(void);
              int wid = gmb_form_take_clicked_widget();
              if (wid >= 0) {
                  for (int i = 0; i < ctx->n_fields; i++) {
                      gmb_read_field_t* fld = &ctx->fields[i];
                      if (fld->form_wid == wid && type_is(fld->type, "listbox")) {
                          /* Click su una riga della ListBox: apre subito la voce. */
                          fld->visited = 1; ctx->active = i; ctx->state = GMB_READ_CONFIRMED;
                          break;
                      }
                  }
                  if (ctx->state != GMB_READ_RUNNING) continue;
              } }
            extern int gmb_form_take_read_key(void);
            int rk = gmb_form_take_read_key();
            if (rk == '\r' || rk == '\n') key = GMB_KEY_ENTER;
            else if (rk == '\t') key = GMB_KEY_TAB;
            else if (rk == 0x1b) key = GMB_KEY_ESC;
            /* Canale scriptato DOPO form_poll (che ha gia' drenato l'input vero della
             * finestra): rende il READ pilotabile headless anche con --gfx. */
            if (!key) key = read_scripted_key();
        } else if (read_tui_sdl_active()) {
            /* SDLConsole: i tasti funzione (F1-F12) arrivano dalla coda host;
             * gli altri da gmb_tui_sdl_pump -> typeahead globale. */
            int hk = 0; extern int gmb_tui_host_key_pop(void);
            hk = gmb_tui_host_key_pop();
            if (hk) key = hk;
            else key = gmb_read_wait_key_text(16);
        } else key = gmb_read_wait_key_text(50);
        /* PARK; 0 = timeout → ridisegna */
        if (key == 0) continue;
        tui_dirty = 1;
        ctx->last_key = key;
        if (f->form_wid >= 0 && key != GMB_KEY_ESC && key != GMB_KEY_ENTER &&
            key != GMB_KEY_TAB && key != GMB_KEY_UP && key != GMB_KEY_DOWN && key != GMB_KEY_LEFT && key != GMB_KEY_RIGHT) {
            char kb[2] = { (char)key, 0 };
            extern void gmb_form_dispatch_key(const char*);
            gmb_form_dispatch_key(kb);   /* editing del widget form (testo/BS) */
        } else if (f->form_wid >= 0 && (key == GMB_KEY_LEFT || key == GMB_KEY_RIGHT)) {
            char kb[2] = { (char)(key == GMB_KEY_LEFT ? 0x1c : 0x1d), 0 };
            extern void gmb_form_dispatch_key(const char*);
            gmb_form_dispatch_key(kb);
        } else {
            gmb_read_key(ctx, f, key);   /* navigazione/confirm + fallback registry */
        }
    }

    if (ctx->state == GMB_READ_CONFIRMED || ctx->state == GMB_READ_NAV_PREV ||
        ctx->state == GMB_READ_NAV_FIRST)
        gmb_read_apply_all(ctx);
    else {
        /* ESC/annullato: i campi tornano al valore iniziale (l'emissione legge
         * gmb_read_value_at() comunque, quindi va ripristinato qui). */
        extern void gmb_text_input_set_text(gmb_text_input_t*, const char*);
        for (int i = 0; i < ctx->n_fields; i++) {
            gmb_read_field_t* ff = &ctx->fields[i];
            if (ff->ctrl && ff->ctrl->user) gmb_text_input_set_text((gmb_text_input_t*)ff->ctrl->user, ff->initial);
            else if (ff->form_wid >= 0) { ff->val = gmb_string_alloc(ff->initial); extern void gmb_form_focus_widget(int); (void)ff; }
            else read_edit_set(ff, ff->initial);   /* headless: annulla = valore iniziale */
        }
    }
    if (gfx) { extern void gmb_form_set_read_mode(int); gmb_form_set_read_mode(0); }
    int st = ctx->state;
    g_last_read_state = st;
    /* NON si azzera qui: l emissione legge i valori con gmb_read_value_at() e poi
     * chiama gmb_read_reset() esplicitamente. */
    return st;
}

/* Esito dell'ultimo READ (GMB_READ_CONFIRMED/CANCELLED) per l'host BASIC. */
int gmb_read_last_state(void) { return g_last_read_state; }

void gmb_read_apply_all(gmb_read_ctx_t* ctx)
{
    if (!ctx) return;
    for (int i = 0; i < ctx->n_fields; i++)
    {
        gmb_read_field_t* f = &ctx->fields[i];
        if (!f->visited) continue;   /* saltato da WHEN: il campo non è mai stato mostrato, la
                                      * variabile NON va riscritta (eviterebbe un valore spurio,
                                      * es. 0 per un numerico dal testo iniziale vuoto) */
        if (ctx->apply) ctx->apply(ctx->apply_user, f, gmb_read_field_text(f));
    }
}

const char* gmb_read_field_text(gmb_read_field_t* f)
{
    if (f && (f->kind == 2 || f->kind == 4)) {         /* spinner / checkbox */
        snprintf(f->valbuf, sizeof(f->valbuf), "%.15g", f->num);
        return f->valbuf;
    }
    if (f && (f->kind == 5 || f->kind == 8)) {       /* list/combobox: indice 1-based -> label */
        if (f->kind == 8 && f->num < 0) {
            int c = (int)(-f->num + 0.5);
            if (c == 1) return "__TB_FILTER__";
            if (c == 2) return "__TB_SORT__";
            if (c == 3) return "__TB_LEFT__";
            if (c == 4) return "__TB_RIGHT__";
            if (c == 5) {
                snprintf(f->valbuf, sizeof(f->valbuf), "__TB_HDR_%d__", g_tb_hdr_x);
                return f->valbuf;
            }
        }
        int idx = (int)(f->num + 0.5) + 1;   /* 0-based widget -> 1-based Clipper */
        if (idx > 0 && idx <= 64 && f->items[0]) {
            int i = 1; const char* p = f->items;
            while (p && *p && i < idx) { const char* b = strchr(p, '|'); if (!b) break; p = b + 1; i++; }
            if (i == idx) {
                const char* e = strchr(p, '|'); size_t n = e ? (size_t)(e - p) : strlen(p);
                if (n > sizeof(f->valbuf) - 1) n = sizeof(f->valbuf) - 1;
                memcpy(f->valbuf, p, n); f->valbuf[n] = 0; return f->valbuf;
            }
        }
        snprintf(f->valbuf, sizeof(f->valbuf), "%d", idx);
        return f->valbuf;
    }
    if (f && f->form_wid >= 0) return f->val.data ? f->val.data : "";
    if (read_field_owns_text(f)) return f->edit;   /* headless: buffer del loop */
    if (!f || !f->ctrl || !f->ctrl->user) return "";
    /* Il testo digitato vive in `itext` (campo di gmb_widget_t). Prima si leggeva
     * `text`, che e' la union del CAPTION: il campo sembrava sempre vuoto anche se
     * l'editing del text-input accumulava i caratteri. */
    return ((gmb_text_input_t*)f->ctrl->user)->itext;
}

const char* gmb_read_value_at(int idx)
{
    gmb_read_ctx_t* ctx = gmb_read_active();
    if (idx < 0 || idx >= ctx->n_fields) return "";
    gmb_read_field_t* f = &ctx->fields[idx];
    /* Campo SALTATO da WHEN (mai mostrato in questo READ): vale il valore INIZIALE, non il
     * testo del buffer — per un numerico il buffer è vuoto e il chiamante lo convertirebbe
     * in 0 (valore spurio). `gmb_read_apply_all` già non riscrive questi campi; qui si
     * allinea anche la LETTURA usata dai backend gestiti (PCode/IL via ReadValue). */
    if (!f->visited) return f->initial;
    return gmb_read_field_text(f);
}

int         gmb_read_native_run(void)   { return gmb_read_run(gmb_read_active()); }
/* Ri-prompt VALID dei backend gestiti: il prossimo run mostra SOLO il campo idx
 * (gli altri restano con il testo confermato e non vengono riproposti). */
void        gmb_read_native_focus_only(int idx)
{
    gmb_read_ctx_t* c = gmb_read_active();
    c->focus_only = 1;
    for (int i = 0; i < c->n_fields; i++) c->fields[i].skip = (i != idx);
}
const char* gmb_read_native_value(int i){ return gmb_read_value_at(i); }
void        gmb_read_native_reset(void) { gmb_read_reset(gmb_read_active()); }
void        gmb_read_native_clear(void) { gmb_read_ctx_t* c = gmb_read_active(); c->n_fields = 0; c->active = 0; c->state = GMB_READ_RUNNING; c->focus_only = 0; }

gmb_string_t gmb_read_items_join_arr(const gmb_string_t* items, int n)
{
    char buf[1024];
    size_t used = 0;
    buf[0] = 0;
    for (int i = 0; i < n; i++) {
        const char* s = (items && items[i].data) ? items[i].data : "";
        size_t len = strlen(s);
        if (used && used + 1 < sizeof(buf)) buf[used++] = '|';
        if (used + len >= sizeof(buf)) len = sizeof(buf) - 1 - used;
        memcpy(buf + used, s, len);
        used += len;
        buf[used] = 0;
    }
    return gmb_string_alloc(buf);
}

void gmb_read_resume(gmb_read_ctx_t* ctx, int active)
{
    if (!ctx) return;
    if (active < 0) active = 0;
    if (active >= ctx->n_fields) active = ctx->n_fields - 1;
    ctx->active = active;
    ctx->state = GMB_READ_RUNNING;
}

void gmb_read_reset(gmb_read_ctx_t* ctx)
{
    if (!ctx) return;
    read_text_form_end();
    if (ctx->form_base_set) {
        extern void gmb_form_truncate(int, int);
        gmb_form_truncate(ctx->form_base_wid, ctx->form_base_btn);
        ctx->form_base_set = 0;
    }
    gmb_form_clear();   /* anche in grafica: i SAY del READ concluso non si accumulano */
    ctx->n_fields = 0;
    ctx->active = 0;
    ctx->state = GMB_READ_RUNNING;
    ctx->focus_only = 0;
}
