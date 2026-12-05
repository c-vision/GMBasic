/* gmb_graphics_layers.c — P7: layer 2D indicizzati con palette propria, priorita' e
 * composizione (famiglia grafica; contratto in include/gmb_graphics_layers.h).
 *
 * Proprieta' della composizione (deciso il 2026-11-28): le pagine di g_gfx sono l'unico
 * target. Questo modulo non disegna lo schermo da solo, ci scrive con
 * `gmb_layers_blit_page()` — lo stesso rapporto che c'e' tra un canvas e la pagina. Per il
 * resto la composizione e' una funzione PURA su buffer, verificabile senza schermo e SDL.
 *
 * Scelte dichiarate:
 *  - la palette si applica per layer, non per frame: cambiare la palette di un layer non
 *    tocca gli altri (e' la differenza con la palette VGA16 globale di g_gfx);
 *  - ogni layer tiene la bbox dei pixel scritti (dx0..dy1, inclusa) aggiornata nelle
 *    scritture; `gmb_layers_composite_dirty`/`blit_page` compongono SOLO i rettangoli
 *    sporchi, fusi quando si sovrappongono o si toccano, invece del frame intero. Il
 *    risultato e' identico al frame pieno (verificato confrontando dirty e pieno), ma un
 *    pixel scritto costa un pixel, non un frame. I cambi che non sono scritture di pixel
 *    (palette, backdrop, priorita', clear, free, touch) marcano il layer intero: e' l'unico
 *    rect che li descrive con certezza;
 *  - nessuna allocazione nella composizione: i buffer si riservano alla creazione e il blit
 *    scrive direttamente nei pixel della pagina.
 */
#include "gmb_graphics_layers.h"
#include "gmb_graphics.h"
#include "gmb_graphics_internal.h"   /* save_png_rgb24: un solo codificatore PNG */

#include <stdlib.h>
#include <string.h>
#include <stdio.h>

typedef struct {
    int in_use;
    int kind;
    int w, h;
    int opaque;
    int priority;
    int seq;              /* ordine di creazione: spareggio stabile a parita' di priority */
    int dirty;
    int dx0, dy0, dx1, dy1;   /* bbox sporca INCLUSA nelle scritture; vuota se dx0 > dx1 */
    unsigned char* idx;   /* w*h indici, riga 0 in alto */
    uint32_t pal[GMB_LAYERS_PALETTE];
} gmb_layer_t;

static gmb_layer_t g_layers[GMB_LAYERS_MAX];
static int g_seq = 0;
static uint32_t g_backdrop = 0;
static int g_relayout = 0;   /* un layer e' stato tolto: il frame va rifatto anche se
                                non resta nessun layer sporco (puo' restare il backdrop) */

static gmb_layer_t* lay(int id)
{
    if (id < 1 || id > GMB_LAYERS_MAX) return NULL;
    gmb_layer_t* L = &g_layers[id - 1];
    return L->in_use ? L : NULL;
}

/* Rect sporco in coordinate LAYER, estremi inclusi. Vuoto quando dx0 > dx1. */
typedef struct { int x0, y0, x1, y1; } lay_rect_t;

static void lay_mark_all(gmb_layer_t* L)
{
    L->dirty = 1;
    L->dx0 = 0;
    L->dy0 = 0;
    L->dx1 = L->w - 1;
    L->dy1 = L->h - 1;
}

static void lay_mark_px(gmb_layer_t* L, int x, int y)
{
    if (!L->dirty || L->dx0 > L->dx1)
    {
        L->dirty = 1;
        L->dx0 = L->dx1 = x;
        L->dy0 = L->dy1 = y;
        return;
    }
    if (x < L->dx0) L->dx0 = x;
    if (x > L->dx1) L->dx1 = x;
    if (y < L->dy0) L->dy0 = y;
    if (y > L->dy1) L->dy1 = y;
}

static void lay_default_palette(gmb_layer_t* L)
{
    for (int i = 0; i < GMB_LAYERS_PALETTE; i++)
    {
        uint32_t v = (uint32_t)i & 0xFF;
        L->pal[i] = (v << 16) | (v << 8) | v;
    }
}

int gmb_layers_reset(void)
{
    for (int i = 0; i < GMB_LAYERS_MAX; i++)
    {
        free(g_layers[i].idx);
        memset(&g_layers[i], 0, sizeof(g_layers[i]));
    }
    g_seq = 0;
    g_backdrop = 0;
    g_relayout = 0;
    return 0;
}

int gmb_layers_create(int kind, int w, int h, int opaque)
{
    if (kind < 0 || kind >= GMB_LAYER_KINDS) return -1;
    if (w <= 0 || h <= 0) return -1;
    /* Limite di sicurezza: un layer piu' grande di 16k×16k non e' un layer 2D, e' un errore
     * di chiamata. Senza il tetto una dimensione assurda entra in overflow nel prodotto. */
    if (w > 16384 || h > 16384) return -1;

    int slot = -1;
    for (int i = 0; i < GMB_LAYERS_MAX; i++)
        if (!g_layers[i].in_use) { slot = i; break; }
    if (slot < 0) return -1;

    size_t n = (size_t)w * (size_t)h;
    unsigned char* idx = (unsigned char*)calloc(n, 1);
    if (!idx) return -1;

    gmb_layer_t* L = &g_layers[slot];
    memset(L, 0, sizeof(*L));
    L->in_use = 1;
    L->kind = kind;
    L->w = w;
    L->h = h;
    L->opaque = opaque ? 1 : 0;
    L->priority = kind;
    L->seq = ++g_seq;
    lay_mark_all(L);
    L->idx = idx;
    lay_default_palette(L);
    return slot + 1;
}

int gmb_layers_free(int id)
{
    gmb_layer_t* L = lay(id);
    if (!L) return -1;
    free(L->idx);
    memset(L, 0, sizeof(*L));
    /* Togliere un layer scopre quello sotto (o il backdrop): il frame va rifatto anche
     * se non resta nessun layer da marcare. */
    g_relayout = 1;
    for (int i = 0; i < GMB_LAYERS_MAX; i++)
        if (g_layers[i].in_use) lay_mark_all(&g_layers[i]);
    return 0;
}

int gmb_layers_count(void)
{
    int n = 0;
    for (int i = 0; i < GMB_LAYERS_MAX; i++) if (g_layers[i].in_use) n++;
    return n;
}

int gmb_layers_kind(int id)   { gmb_layer_t* L = lay(id); return L ? L->kind : -1; }
int gmb_layers_width(int id)  { gmb_layer_t* L = lay(id); return L ? L->w : -1; }
int gmb_layers_height(int id) { gmb_layer_t* L = lay(id); return L ? L->h : -1; }

int gmb_layers_set_palette(int id, const uint32_t* rgb, int n)
{
    gmb_layer_t* L = lay(id);
    if (!L) return -1;
    if (!rgb || n <= 0) return -1;
    if (n > GMB_LAYERS_PALETTE) n = GMB_LAYERS_PALETTE;
    for (int i = 0; i < n; i++) L->pal[i] = rgb[i] & 0xFFFFFFu;
    lay_mark_all(L);   /* il colore cambia ovunque, non c'e' un pixel da scegliere */
    return n;
}

int gmb_layers_set_palette_entry(int id, int index, uint32_t rgb)
{
    gmb_layer_t* L = lay(id);
    if (!L) return -1;
    if (index < 0 || index >= GMB_LAYERS_PALETTE) return -1;
    L->pal[index] = rgb & 0xFFFFFFu;
    lay_mark_all(L);
    return 0;
}

uint32_t gmb_layers_palette_entry(int id, int index)
{
    gmb_layer_t* L = lay(id);
    if (!L) return 0xFFFFFFFFu;
    if (index < 0 || index >= GMB_LAYERS_PALETTE) return 0xFFFFFFFFu;
    return L->pal[index];
}

int gmb_layers_clear(int id, int index)
{
    gmb_layer_t* L = lay(id);
    if (!L) return -1;
    if (index < 0 || index >= GMB_LAYERS_PALETTE) return -1;
    memset(L->idx, index, (size_t)L->w * (size_t)L->h);
    lay_mark_all(L);
    return 0;
}

int gmb_layers_set(int id, int x, int y, int index)
{
    gmb_layer_t* L = lay(id);
    if (!L) return -1;
    if (x < 0 || y < 0 || x >= L->w || y >= L->h) return -1;
    if (index < 0 || index >= GMB_LAYERS_PALETTE) return -1;
    unsigned char* p = &L->idx[(size_t)y * (size_t)L->w + (size_t)x];
    if (*p == (unsigned char)index) return 0;
    *p = (unsigned char)index;
    lay_mark_px(L, x, y);
    return 0;
}

int gmb_layers_get(int id, int x, int y)
{
    gmb_layer_t* L = lay(id);
    if (!L) return -1;
    if (x < 0 || y < 0 || x >= L->w || y >= L->h) return -1;
    return (int)L->idx[(size_t)y * (size_t)L->w + (size_t)x];
}

int gmb_layers_set_priority(int id, int priority)
{
    gmb_layer_t* L = lay(id);
    if (!L) return -1;
    if (priority == L->priority) return 0;
    L->priority = priority;
    /* Cambiare l'ordine cambia il frame: e' una modifica anche del layer sotto. */
    for (int i = 0; i < GMB_LAYERS_MAX; i++)
        if (g_layers[i].in_use) lay_mark_all(&g_layers[i]);
    return 0;
}

int gmb_layers_priority(int id)
{
    gmb_layer_t* L = lay(id);
    return L ? L->priority : -1;
}

int gmb_layers_set_backdrop(uint32_t rgb)
{
    g_backdrop = rgb & 0xFFFFFFu;
    for (int i = 0; i < GMB_LAYERS_MAX; i++)
        if (g_layers[i].in_use) lay_mark_all(&g_layers[i]);
    return 0;
}

uint32_t gmb_layers_backdrop(void) { return g_backdrop; }

int gmb_layers_touch(int id)
{
    gmb_layer_t* L = lay(id);
    if (!L) return -1;
    lay_mark_all(L);   /* touch = "ricomponi": non si sa quale pixel sia cambiato */
    return 0;
}

int gmb_layers_touched(void)
{
    if (g_relayout) return 1;
    for (int i = 0; i < GMB_LAYERS_MAX; i++)
        if (g_layers[i].in_use && g_layers[i].dirty) return 1;
    return 0;
}

/* Ordine di disegno: priorita' crescente, a pari priorita' creazione (seq) crescente.
 * Insertion sort su un vettore di puntatori (max 8): nessuna allocazione, nessuna qsort. */
static int draw_order(const gmb_layer_t** out)
{
    int n = 0;
    for (int i = 0; i < GMB_LAYERS_MAX; i++)
        if (g_layers[i].in_use) out[n++] = &g_layers[i];

    for (int i = 1; i < n; i++)
    {
        const gmb_layer_t* k = out[i];
        int j = i - 1;
        while (j >= 0 && (out[j]->priority > k->priority ||
                          (out[j]->priority == k->priority && out[j]->seq > k->seq)))
        {
            out[j + 1] = out[j];
            j--;
        }
        out[j + 1] = k;
    }
    return n;
}

static int rect_empty(lay_rect_t r) { return r.x0 > r.x1 || r.y0 > r.y1; }

static long rect_area(lay_rect_t r)
{
    return rect_empty(r) ? 0 : (long)(r.x1 - r.x0 + 1) * (long)(r.y1 - r.y0 + 1);
}

static void rect_union(lay_rect_t* a, lay_rect_t b)
{
    if (rect_empty(*a)) { *a = b; return; }
    if (b.x0 < a->x0) a->x0 = b.x0;
    if (b.y0 < a->y0) a->y0 = b.y0;
    if (b.x1 > a->x1) a->x1 = b.x1;
    if (b.y1 > a->y1) a->y1 = b.y1;
}

/* Sovrapposti o adiacenti su entrambi gli assi: fonderli non aggiunge pixel da comporre,
 * quindi il rect fuso costa meno di due compose con gli stessi pixel. */
static int rect_joinable(lay_rect_t a, lay_rect_t b)
{
    return a.x0 <= b.x1 + 1 && b.x0 <= a.x1 + 1 &&
           a.y0 <= b.y1 + 1 && b.y0 <= a.y1 + 1;
}

/* Compone un rect di out (coordinate frame, gia' dentro i limiti): backdrop, poi i layer
 * in ordine di disegno, con lo stesso clipping del frame intero. */
static void compose_rect(uint32_t* out, int w, const gmb_layer_t* const* order, int n,
                         lay_rect_t r)
{
    for (int y = r.y0; y <= r.y1; y++)
    {
        uint32_t* dst = &out[(size_t)y * (size_t)w];
        for (int x = r.x0; x <= r.x1; x++) dst[x] = g_backdrop;
    }

    for (int li = 0; li < n; li++)
    {
        const gmb_layer_t* L = order[li];
        int x1 = L->w - 1 < r.x1 ? L->w - 1 : r.x1;
        int y1 = L->h - 1 < r.y1 ? L->h - 1 : r.y1;
        for (int y = r.y0; y <= y1; y++)
        {
            const unsigned char* src = &L->idx[(size_t)y * (size_t)L->w];
            uint32_t* dst = &out[(size_t)y * (size_t)w];
            for (int x = r.x0; x <= x1; x++)
            {
                unsigned char k = src[x];
                if (k == 0 && !L->opaque) continue;   /* indice 0 trasparente */
                dst[x] = L->pal[k];
            }
        }
    }
}

static void compose_all(uint32_t* out, int w, int h)
{
    const gmb_layer_t* order[GMB_LAYERS_MAX];
    int n = draw_order(order);
    lay_rect_t all = { 0, 0, w - 1, h - 1 };
    compose_rect(out, w, order, n, all);
    for (int i = 0; i < GMB_LAYERS_MAX; i++)
        if (g_layers[i].in_use) g_layers[i].dirty = 0;
    g_relayout = 0;
}

/* Compone solo i rect sporchi. Ogni bbox di layer viene portata nel frame (clip), le bbox
 * che si toccano si fondono in una lista piccola (max GMB_LAYERS_MAX); se l'area sporca
 * copre il frame o la lista trabocca, il frame intero e' la scelta piu' semplice. */
static int compose_dirty(uint32_t* out, int w, int h)
{
    const gmb_layer_t* order[GMB_LAYERS_MAX];
    int n = draw_order(order);
    lay_rect_t r[GMB_LAYERS_MAX];
    int nr = 0;
    int any = 0;

    for (int i = 0; i < GMB_LAYERS_MAX; i++)
    {
        const gmb_layer_t* L = &g_layers[i];
        if (!L->in_use || !L->dirty) continue;
        any = 1;
        lay_rect_t q = { L->dx0, L->dy0, L->dx1, L->dy1 };
        if (q.x0 < 0) q.x0 = 0;
        if (q.y0 < 0) q.y0 = 0;
        if (q.x1 > w - 1) q.x1 = w - 1;
        if (q.y1 > h - 1) q.y1 = h - 1;
        if (rect_empty(q)) continue;   /* sporco fuori dal frame: nessun pixel da rifare */
        int merged = 0;
        for (int k = 0; k < nr; k++)
            if (rect_joinable(r[k], q)) { rect_union(&r[k], q); merged = 1; break; }
        if (!merged)
        {
            if (nr < (int)(sizeof(r) / sizeof(r[0]))) r[nr++] = q;
            else { rect_union(&r[0], q); nr = 1; }   /* trabocco: si compone tutto */
        }
    }

    /* Un'unione puo' rendere joinabili rect gia' presenti: si ripete finche' stabile. */
    int again = 1;
    while (again && nr > 1)
    {
        again = 0;
        for (int a = 0; a < nr && !again; a++)
            for (int b = a + 1; b < nr && !again; b++)
                if (rect_joinable(r[a], r[b]))
                {
                    rect_union(&r[a], r[b]);
                    r[b] = r[nr - 1];
                    nr--;
                    again = 1;
                }
    }

    if (!any)
    {
        compose_all(out, w, h);   /* difensivo: relayout o stato inconsistente */
        return 1;
    }
    if (nr == 0)
    {
        /* Tutte le scritture cadevano fuori dal frame: nessun pixel da rifare. */
        for (int i = 0; i < GMB_LAYERS_MAX; i++)
            if (g_layers[i].in_use) g_layers[i].dirty = 0;
        g_relayout = 0;
        return 1;
    }

    long area = 0;
    for (int k = 0; k < nr; k++) area += rect_area(r[k]);
    if (area >= (long)w * (long)h)
    {
        compose_all(out, w, h);
        return 1;
    }

    for (int k = 0; k < nr; k++) compose_rect(out, w, order, n, r[k]);
    for (int i = 0; i < GMB_LAYERS_MAX; i++)
        if (g_layers[i].in_use) g_layers[i].dirty = 0;
    g_relayout = 0;
    return 1;
}

int gmb_layers_composite(uint32_t* out, int w, int h)
{
    if (!out || w <= 0 || h <= 0) return -1;
    compose_all(out, w, h);
    return 1;
}

int gmb_layers_composite_dirty(uint32_t* out, int w, int h)
{
    if (!out || w <= 0 || h <= 0) return -1;
    if (!gmb_layers_touched()) return 0;
    compose_dirty(out, w, h);
    return 1;
}

/* Unico ponte: compone nella pagina ATTIVA (canvas se c'e', altrimenti schermo) e usa il
 * dirty, cosi' un frame senza modifiche non tocca la pagina. Nessuna allocazione: compone
 * direttamente nei pixel della pagina. -1 se non c'e' una pagina con pixel (SCREEN mai
 * aperto), 0 se non c'e' niente da comporre, 1 se ha composto. */
int gmb_layers_blit_page(void)
{
    gmb_gfx_page_t* p = active_page();
    if (!p || !p->pixels || p->w <= 0 || p->h <= 0) return -1;
    if (!gmb_layers_touched()) return 0;
    compose_dirty(p->pixels, p->w, p->h);
    return 1;
}

int gmb_layers_screenshot(const char* path, int w, int h)
{
    if (!path || w <= 0 || h <= 0) return -1;
    uint32_t* buf = (uint32_t*)calloc((size_t)w * (size_t)h, sizeof(uint32_t));
    if (!buf) return -1;
    compose_all(buf, w, h);
    int rc = save_png_rgb24(path, buf, w, h);
    free(buf);
    return rc == 0 ? 0 : -1;
}
