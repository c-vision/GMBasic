/* ============================================================================
 * gmb_form_decl.c — UI dichiarativa sopra il modello form esistente.
 *
 * Vedi include/gmb_form_decl.h per il contratto. Due passi, mai uno solo:
 *  1. `validate()` riconosce tipo, nome, items e colonne di OGNI campo;
 *  2. `build()` registra i controlli con le factory `gmb_form_add_*`.
 * Se il passo 1 fallisce non viene registrato niente: nessun form a metà.
 * ============================================================================ */
#include "gmb_form_decl.h"
#include "gmb_form.h"

#include <stdio.h>
#include <string.h>

/* Tipi normalizzati: la stringa di `type` viene ridotta a uno di questi. */
enum { K_TEXT = 0, K_INT, K_CHECK, K_TOGGLE, K_COMBO, K_LIST, K_RADIO, K_GRID, K_PROGRESS };

/* Nomi dei tipi come li legge il chiamante (gmb_form_decl_type). */
static const char* const k_type_names[] = {
    "text", "int", "checkbox", "toggle", "combo", "list", "radio", "grid", "progress"
};

static char g_error[192];   /* ultimo errore, "" = ultima chiamata riuscita */

static void set_error(const char* fmt, const char* a, const char* b)
{
    snprintf(g_error, sizeof(g_error), fmt, a ? a : "", b ? b : "");
}

static int ieq(const char* a, const char* b)
{
    if (!a || !b) return 0;
    while (*a && *b)
    {
        char ca = (*a >= 'A' && *a <= 'Z') ? (char)(*a - 'A' + 'a') : *a;
        char cb = (*b >= 'A' && *b <= 'Z') ? (char)(*b - 'A' + 'a') : *b;
        if (ca != cb) return 0;
        a++; b++;
    }
    return *a == 0 && *b == 0;
}

/* Tipo dichiarato -> tipo interno, -1 se sconosciuto. Tipo vuoto = text. */
static int kind_of(const char* type)
{
    if (!type || !type[0]) return K_TEXT;
    if (ieq(type, "text") || ieq(type, "string")) return K_TEXT;
    if (ieq(type, "int") || ieq(type, "integer") || ieq(type, "number") ||
        ieq(type, "float") || ieq(type, "numeric") || ieq(type, "decimal")) return K_INT;
    if (ieq(type, "checkbox") || ieq(type, "check")) return K_CHECK;
    if (ieq(type, "toggle") || ieq(type, "switch")) return K_TOGGLE;
    if (ieq(type, "combo") || ieq(type, "combobox") || ieq(type, "dropdown") ||
        ieq(type, "select")) return K_COMBO;
    if (ieq(type, "list") || ieq(type, "listbox")) return K_LIST;
    if (ieq(type, "radio")) return K_RADIO;
    if (ieq(type, "grid") || ieq(type, "table")) return K_GRID;
    if (ieq(type, "progress")) return K_PROGRESS;
    return -1;
}

/* Voci "a|b|c" per i widget a elenco. Ritorna 0 se non c'è spazio. */
static int join_items(const gmb_field_config_t* f, char* buf, int cap)
{
    int n = 0;
    buf[0] = 0;
    for (int k = 0; k < f->items_count; k++)
    {
        int need = (int)strlen(f->items[k]) + (k ? 1 : 0) + 1;
        if (n + need > cap) return 0;
        if (k) buf[n++] = '|';
        int l = (int)strlen(f->items[k]);
        memcpy(buf + n, f->items[k], (size_t)l);
        n += l;
        buf[n] = 0;
    }
    return 1;
}

/* Intestazioni della grid: `columns[].header` unite da '|'. */
static int join_headers(const gmb_field_config_t* f, char* buf, int cap)
{
    int n = 0;
    buf[0] = 0;
    for (int k = 0; k < f->columns_count; k++)
    {
        int need = (int)strlen(f->columns[k].header) + (k ? 1 : 0) + 1;
        if (n + need > cap) return 0;
        if (k) buf[n++] = '|';
        int l = (int)strlen(f->columns[k].header);
        memcpy(buf + n, f->columns[k].header, (size_t)l);
        n += l;
        buf[n] = 0;
    }
    return 1;
}

/* Larghezza/altezza dichiarate o default del tipo: il default è dichiarato qui,
 * non nascosto nel widget. */
static int def_width(int kind) { return kind == K_TEXT ? 200 : 160; }
static int def_height(int kind) { return kind == K_LIST ? 100 : (kind == K_GRID ? 120 : 22); }

static int validate(const gmb_form_config_t* cfg)
{
    for (int i = 0; i < cfg->field_count; i++)
    {
        const gmb_field_config_t* f = &cfg->fields[i];
        int kind = kind_of(f->type);
        if (kind < 0)
        {
            snprintf(g_error, sizeof(g_error), "campo %d: tipo \"%s\" non riconosciuto", i, f->type);
            return -1;
        }
        if (!f->name[0])
        {
            snprintf(g_error, sizeof(g_error), "campo %d: manca il nome (serve per legare il valore)", i);
            return -1;
        }
        for (int k = 0; k < i; k++)
            if (strcmp(cfg->fields[k].name, f->name) == 0)
            {
                snprintf(g_error, sizeof(g_error), "campo %d: nome \"%s\" duplicato", i, f->name);
                return -1;
            }
        if ((kind == K_COMBO || kind == K_LIST || kind == K_RADIO) && f->items_count == 0)
        {
            snprintf(g_error, sizeof(g_error), "campo %d (%s): il tipo %s richiede `items`",
                     i, f->name, k_type_names[kind]);
            return -1;
        }
        if (kind == K_GRID && f->columns_count == 0)
        {
            snprintf(g_error, sizeof(g_error), "campo %d (%s): il tipo grid richiede `columns`",
                     i, f->name);
            return -1;
        }
        if (kind == K_INT && f->max < f->min)
        {
            snprintf(g_error, sizeof(g_error), "campo %d (%s): max %.2f minore di min %.2f",
                     i, f->name, f->max, f->min);
            return -1;
        }
    }
    return 0;
}

static int build(const gmb_form_config_t* cfg, gmb_form_decl_t* out)
{
    for (int i = 0; i < cfg->field_count; i++)
    {
        const gmb_field_config_t* f = &cfg->fields[i];
        int kind = kind_of(f->type);
        int x = f->x;
        int y = f->y;
        int w = f->width > 0 ? f->width : def_width(kind);
        int h = f->height > 0 ? f->height : def_height(kind);
        int handle = -1;

        out->values[i] = 0.0;
        out->texts[i][0] = 0;
        snprintf(out->names[i], sizeof(out->names[i]), "%s", f->name);
        snprintf(out->types[i], sizeof(out->types[i]), "%s", k_type_names[kind]);

        switch (kind)
        {
        case K_TEXT:
            handle = gmb_form_add_textbox(x, y, w, h, out->texts[i]);
            break;
        case K_INT:
        {
            double mn = f->min;
            double mx = f->max;
            double step = 1.0;
            for (int d = 0; d < f->decimals; d++) step /= 10.0;
            if (mx <= mn) { mn = 0.0; mx = 100.0; }   /* default dichiarato: 0..100 */
            handle = gmb_form_add_spinner(x, y, w, mn, mx, step, &out->values[i]);
            break;
        }
        case K_CHECK:
            handle = gmb_form_add_checkbox_px(x, y, f->label, &out->values[i]);
            break;
        case K_TOGGLE:
            handle = gmb_form_add_toggle(x, y, f->label, &out->values[i]);
            break;
        case K_COMBO:
        {
            char items[1024];
            if (!join_items(f, items, (int)sizeof(items)))
            {
                snprintf(g_error, sizeof(g_error), "campo %d (%s): items troppo lunghi", i, f->name);
                return -1;
            }
            handle = gmb_form_add_dropdown(x, y, w, items, &out->values[i]);
            break;
        }
        case K_LIST:
        {
            char items[1024];
            if (!join_items(f, items, (int)sizeof(items)))
            {
                snprintf(g_error, sizeof(g_error), "campo %d (%s): items troppo lunghi", i, f->name);
                return -1;
            }
            handle = gmb_form_add_listbox(x, y, w, h, items, &out->values[i]);
            break;
        }
        case K_RADIO:
        {
            char items[1024];
            if (!join_items(f, items, (int)sizeof(items)))
            {
                snprintf(g_error, sizeof(g_error), "campo %d (%s): items troppo lunghi", i, f->name);
                return -1;
            }
            handle = gmb_form_add_radio(x, y, items, &out->values[i]);
            break;
        }
        case K_GRID:
        {
            char headers[1024];
            if (!join_headers(f, headers, (int)sizeof(headers)))
            {
                snprintf(g_error, sizeof(g_error), "campo %d (%s): intestazioni troppo lunghe", i, f->name);
                return -1;
            }
            handle = gmb_form_add_grid(x, y, w, h, headers, "", &out->values[i]);
            break;
        }
        case K_PROGRESS:
            handle = gmb_form_add_progress(x, y, w, &out->values[i]);
            break;
        default:
            snprintf(g_error, sizeof(g_error), "campo %d (%s): tipo interno sconosciuto", i, f->name);
            return -1;
        }

        if (handle < 0)
        {
            snprintf(g_error, sizeof(g_error), "campo %d (%s): registrazione rifiutata dal form",
                     i, f->name);
            return -1;
        }
        out->handles[i] = handle;
        out->count = i + 1;
    }
    return out->count;
}

int gmb_form_decl_apply(const gmb_form_config_t* cfg, gmb_form_decl_t* out)
{
    g_error[0] = 0;
    if (!cfg || !out) { set_error("descrizione o descrittore nullo", NULL, NULL); return -1; }
    if (cfg->field_count < 0 || cfg->field_count > GMB_FORM_DECL_MAX)
    {
        snprintf(g_error, sizeof(g_error), "troppi campi: massimo %d", GMB_FORM_DECL_MAX);
        return -1;
    }
    memset(out, 0, sizeof(*out));
    out->cfg = *cfg;                       /* copia: le clausole restano leggibili */
    out->count = 0;
    if (validate(cfg) < 0) return -1;
    return build(cfg, out);
}

int gmb_form_decl_load(const char* yaml, gmb_form_decl_t* out)
{
    g_error[0] = 0;
    if (!yaml || !yaml[0]) { set_error("descrizione YAML vuota", NULL, NULL); return -1; }
    if (!out) { set_error("descrittore nullo", NULL, NULL); return -1; }

    static gmb_yaml_doc_t doc;             /* ~30 KB: statico, niente stack */
    memset(&doc, 0, sizeof(doc));
    if (gmb_yaml_parse(&doc, yaml) != 0)
    {
        set_error("YAML non valido", NULL, NULL);
        return -1;
    }
    int root = doc.root;
    if (root < 0) { set_error("YAML senza nodo radice", NULL, NULL); return -1; }

    /* Form in radice, oppure dentro un unico nodo (es. `form:`). */
    if (gmb_yaml_node_get(&doc, root, "fields") < 0 && gmb_yaml_node_get(&doc, root, "title") < 0)
    {
        gmb_yaml_node_t* r = &doc.nodes[root];
        if (r->kind == GMB_YAML_MAP && r->map_count == 1)
            root = r->map_vals[0];
    }

    gmb_form_config_t cfg;
    gmb_yaml_form_config_from_node(&doc, root, &cfg);
    return gmb_form_decl_apply(&cfg, out);
}

const gmb_form_config_t* gmb_form_decl_config(const gmb_form_decl_t* d)
{
    return d ? &d->cfg : NULL;
}

const char* gmb_form_decl_title(const gmb_form_decl_t* d)
{
    return d ? d->cfg.title : "";
}

int gmb_form_decl_count(const gmb_form_decl_t* d) { return d ? d->count : 0; }

const char* gmb_form_decl_name(const gmb_form_decl_t* d, int i)
{
    return (d && i >= 0 && i < d->count) ? d->names[i] : "";
}

const char* gmb_form_decl_type(const gmb_form_decl_t* d, int i)
{
    return (d && i >= 0 && i < d->count) ? d->types[i] : "";
}

int gmb_form_decl_handle(const gmb_form_decl_t* d, int i)
{
    return (d && i >= 0 && i < d->count) ? d->handles[i] : -1;
}

int gmb_form_decl_find(const gmb_form_decl_t* d, const char* name)
{
    if (!d || !name) return -1;
    for (int i = 0; i < d->count; i++)
        if (strcmp(d->names[i], name) == 0) return i;
    return -1;
}

int gmb_form_decl_handle_by_name(const gmb_form_decl_t* d, const char* name)
{
    int i = gmb_form_decl_find(d, name);
    return i < 0 ? -1 : d->handles[i];
}

double gmb_form_decl_value(const gmb_form_decl_t* d, const char* name)
{
    int i = gmb_form_decl_find(d, name);
    return i < 0 ? 0.0 : d->values[i];
}

int gmb_form_decl_set_value(gmb_form_decl_t* d, const char* name, double v)
{
    int i = gmb_form_decl_find(d, name);
    if (i < 0) return -1;
    d->values[i] = v;            /* stesso double a cui è legato il widget */
    return i;
}

const char* gmb_form_decl_text(const gmb_form_decl_t* d, const char* name)
{
    int i = gmb_form_decl_find(d, name);
    return i < 0 ? "" : d->texts[i];
}

int gmb_form_decl_set_text(gmb_form_decl_t* d, const char* name, const char* s)
{
    int i = gmb_form_decl_find(d, name);
    if (i < 0) return -1;
    snprintf(d->texts[i], sizeof(d->texts[i]), "%s", s ? s : "");
    return i;
}

const char* gmb_form_decl_error(void)
{
    return g_error;
}

/* ============================================================================
 * Istanza "live" (superficie BASIC FORMDECL): vedi include/gmb_form_decl.h.
 * Una sola descrizione viva per processo, perché i widget sono legati ai suoi
 * buffer; `clear` (che azzera il form) è l'unico modo per ricominciare.
 * ============================================================================ */
static gmb_form_decl_t g_live;
static int g_live_ok = 0;

int gmb_form_decl_live_load(const char* yaml)
{
    if (g_live_ok)
    {
        set_error("descrizione gia' caricata: FORMDECL CLEAR prima di ricaricare", NULL, NULL);
        return -1;
    }
    int n = gmb_form_decl_load(yaml, &g_live);
    if (n < 0)
    {
        memset(&g_live, 0, sizeof(g_live));
        return -1;                       /* il motivo è già in gmb_form_decl_error() */
    }
    g_live_ok = 1;
    return n;
}

void gmb_form_decl_live_clear(void)
{
    gmb_form_reset();                    /* i widget della descrizione vanno con il form */
    memset(&g_live, 0, sizeof(g_live));
    g_live_ok = 0;
    g_error[0] = 0;
}

int gmb_form_decl_live_count(void)
{
    return g_live_ok ? g_live.count : 0;
}

const char* gmb_form_decl_live_name(int i)
{
    return g_live_ok ? gmb_form_decl_name(&g_live, i) : "";
}

const char* gmb_form_decl_live_type(int i)
{
    return g_live_ok ? gmb_form_decl_type(&g_live, i) : "";
}

int gmb_form_decl_live_handle(const char* name)
{
    return g_live_ok ? gmb_form_decl_handle_by_name(&g_live, name) : -1;
}

int gmb_form_decl_live_find(const char* name)
{
    return g_live_ok ? gmb_form_decl_find(&g_live, name) : -1;
}

double gmb_form_decl_live_value(const char* name)
{
    if (!g_live_ok || gmb_form_decl_find(&g_live, name) < 0) return -1.0;
    return gmb_form_decl_value(&g_live, name);
}

const char* gmb_form_decl_live_text(const char* name)
{
    return g_live_ok ? gmb_form_decl_text(&g_live, name) : "";
}

int gmb_form_decl_live_set_value(const char* name, double v)
{
    return g_live_ok ? gmb_form_decl_set_value(&g_live, name, v) : -1;
}

int gmb_form_decl_live_set_text(const char* name, const char* s)
{
    return g_live_ok ? gmb_form_decl_set_text(&g_live, name, s) : -1;
}
