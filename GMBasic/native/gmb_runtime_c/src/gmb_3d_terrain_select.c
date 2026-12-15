/* gmb_3d_terrain_select.c — P10.3: selezione SSE, residenza e isteresi.
 *
 * Perché un file a parte: `gmb_3d_terrain.c` è cresciuto oltre le 1200 righe di
 * §0quater. La selezione è il blocco che decide QUALI tile la scena chiede alla
 * camera, e si legge da sé: radice, split per SSE, poda, merge con isteresi,
 * tetto dei residenti. Lo stato (`g_terrain`) e gli helper di chiave, extent e
 * profilo restano in `gmb_3d_terrain.c`, la geometria dei tile in
 * `gmb_3d_terrain_build.c`; tutto arriva da `gmb_3d_terrain_internal.h`: nessuna
 * copia, nessun secondo stato (§0bis).
 *
 * Il comportamento non cambia con lo split: le funzioni sono le stesse, spostate
 * con il loro commento. Il MiniTest `3d/scene_terrain.bas` e il gate 3D
 * (`tools/sh/check_3d_oracle.sh`, 23 golden) sono la prova.
 *
 *  - RADICE: i tile al lod `base` che coprono l'extent del CAMPO (il lod più
 *    grossolano in cui il campo sta in al massimo una tile per lato): il dominio
 *    della selezione è il campo, non il globo, quindi non si scende da lod 0;
 *  - SPLIT: `sse = cella · schermo_h / (2·tan(fov/2)·d)` in pixel, con `cella`
 *    = lato del tile / 32 (il passo dei suoi vertici) e `d` la distanza dalla
 *    camera al PIÙ VICINO punto del tile: `sse > target` e `lod < 18` → i
 *    quattro quadranti; altrimenti il tile è foglia;
 *  - PODA: fuori dal frustum (i sei piani del frame), oltre il far della vista,
 *    o fuori dall'extent del campo → non richiesto e non contato;
 *  - MERGE con ISTERESI: un nodo che era spezzato resta spezzato finché
 *    `sse > target/2` (la banda 2× del piano, §P10.1.5): il set precedente è
 *    l'unica memoria che serve, e senza di lei il confine padre/figli
 *    tremolerebbe a ogni pixel di camera;
 *  - RESIDENZA: il tetto `SCENE TERRAIN RESIDENT n` limita le foglie; a budget
 *    esaurito la discesa aggiunge solo i tile già raggiunti (ordine fisso:
 *    niente scelta dipendente dall'ordine di arrivo, quindi stesso set su tutte
 *    le gambe).
 */
#include "gmb_3d_terrain_internal.h"
#include "gmb_3d_terrain_mesh.h"
#include "gmb_3d_terrain_src.h"

#include <math.h>
#include <string.h>

/* L'insieme che la scena disegna: i tile PINNATI più la selezione automatica,
 * in ordine (lod, x, y) e senza duplicati (un tile pinnato che la selezione
 * chiede comunque resta pinnato). */
int terrain_union(terrain_key_t* out, int cap)
{
    int n = 0;
    const int pmorph = terrain_pinned_morph();
    for (int i = 0; i < g_terrain.npinned; i++)
        terrain_key_add(out, &n, cap, g_terrain.pinned[i].lod, g_terrain.pinned[i].x,
                        g_terrain.pinned[i].y, 1, pmorph);
    for (int i = 0; i < g_terrain.nauto; i++)
        terrain_key_add(out, &n, cap, g_terrain.auto_set[i].lod, g_terrain.auto_set[i].x,
                        g_terrain.auto_set[i].y, 0, g_terrain.auto_set[i].morph);
    return n;
}

/* 1 = l'insieme dato è già quello disegnato nella scena. Il PASSO di morph non
 * fa parte dell'insieme: cambiare morph non ricostruisce la coda. Usata solo
 * qui (`gmb_scene_terrain_update`). */
static int terrain_same_resident(const terrain_key_t* keys, int n)
{
    if (n != g_terrain.nresident) return 0;
    for (int i = 0; i < n; i++)
        if (terrain_key_cmp(&keys[i], &g_terrain.resident[i]) != 0) return 0;
    return 1;
}

/* `SCENE TERRAIN SSE pixels`: errore a schermo (default 8). Più piccolo = più
 * tile = più dettaglio. */
int64_t gmb_scene_terrain_sse(double pixels)
{
    if (!isfinite(pixels) || pixels < TERRAIN_SSE_MIN || pixels > TERRAIN_SSE_MAX)
    {
        gmb_3d_set_error("SCENE TERRAIN SSE: pixel tra 0.1 e 1024");
        return GMB_3D_E_ARG;
    }
    g_terrain.sse_target = pixels;
    g_terrain.dirty = 1;
    gmb_3d_set_error("");
    return GMB_3D_OK;
}

/* `SCENE TERRAIN RESIDENT n`: tetto dei tile della selezione (default 64). */
int64_t gmb_scene_terrain_resident(int64_t n)
{
    if (n < 1 || n > TERRAIN_RESIDENT_MAX)
    {
        gmb_3d_set_error("SCENE TERRAIN RESIDENT: n tra 1 e 256");
        return GMB_3D_E_ARG;
    }
    g_terrain.resident_cap = (int)n;
    g_terrain.dirty = 1;
    gmb_3d_set_error("");
    return GMB_3D_OK;
}

/* Lod più grossolano in cui il campo sta in al massimo una tile per lato: è la
 * radice della discesa. Il dominio della selezione è il CAMPO — partire da lod 0
 * vorrebbe dire visitare il globo per disegnare due chilometri di terreno. */
static int terrain_base_lod(void)
{
    const geo_terrain_field* f = g_terrain.field;
    const geo_profile* p = terrain_profile();
    const double lon_span = f->max_lon - f->min_lon;
    const double lat_span = f->max_lat - f->min_lat;
    const double full_x = p->extent.max_x - p->extent.min_x;
    const double full_y = p->extent.max_y - p->extent.min_y;
    const int maxl = terrain_maxlod();
    int lod = 0;
    while (lod < maxl)
    {
        const double n = (double)(1 << lod);
        if (full_x / n <= lon_span && full_y / n <= lat_span) break;
        lod++;
    }
    return lod;
}

/* 1 = il tile non tocca il campo (solo un bordo in comune non è contatto: la
 * linea non porta quote) oppure è fuori dal frustum o oltre il far. */
static int terrain_node_cull(const terrain_key_t* k,
                             const float planes[6][4], const float eye[3],
                             double far_plane, double* dist_out, double* cell_out)
{
    double lon_w, lon_e, lat_n, lat_s;
    if (terrain_tile_extent(k->lod, k->x, k->y, &lon_w, &lon_e, &lat_n, &lat_s) != 0)
        return 1;
    const geo_terrain_field* f = g_terrain.field;
    if (f == NULL) return 1;
    const double eps = 1e-9;
    if (lon_e <= f->min_lon + eps || lon_w >= f->max_lon - eps
        || lat_s >= f->max_lat - eps || lat_n <= f->min_lat + eps)
        return 1;

    /* AABB nel frame della scena: i quattro angoli a quota 0, l'altezza dal
     * rilievo del campo. Il raggio di un tile da 2 km è già dentro la tolleranza
     * dell'AABB (la curvatura su quella corda è di decimetri). */
    geo_vec3 c[4];
    const double lon[4] = { lon_w, lon_e, lon_e, lon_w };
    const double lat[4] = { lat_s, lat_s, lat_n, lat_n };
    for (int i = 0; i < 4; i++)
        if (terrain_enu(&g_terrain.frame, lon[i], lat[i], 0.0, &c[i]) != 0) return 1;

    /* `geo_vec3` è (est, nord, alto); la scena è (x = est, y = alto, z = nord):
     * il nord è `c.y` e l'alto è `c.z`. Scambiarli schiaccia l'AABB sulla linea
     * dei paralleli e il culling butta via il tile (misurato: 0 residenti). */
    float mn[3], mx[3];
    mn[0] = mx[0] = (float)c[0].x;   /* est  */
    mn[2] = mx[2] = (float)c[0].y;   /* nord */
    for (int i = 1; i < 4; i++)
    {
        const float px = (float)c[i].x, pz = (float)c[i].y;
        if (px < mn[0]) mn[0] = px; else if (px > mx[0]) mx[0] = px;
        if (pz < mn[2]) mn[2] = pz; else if (pz > mx[2]) mx[2] = pz;
    }
    /* La forchetta verticale è quella del campo dichiarato (`GRID`/`NODE`): è
     * l'unica stima disponibile PRIMA di decodificare, quindi vale anche con una
     * sorgente (le quote lette stanno nell'inviluppo che il programma ha
     * dichiarato). Solo senza campo la forchetta è larga: non c'è niente da cui
     * stimare, e un tile cullato per sbaglio sarebbe un buco. */
    if (g_terrain.field == NULL)
    {
        mn[1] = -1000.0f;
        mx[1] = 9000.0f;
    }
    else
    {
        mn[1] = (float)(g_terrain.zmin - 1.0);
        mx[1] = (float)(g_terrain.zmax + 1.0);
    }

    const float cx = (mn[0] + mx[0]) * 0.5f;
    const float cy = (mn[1] + mx[1]) * 0.5f;
    const float cz = (mn[2] + mx[2]) * 0.5f;
    const float hx = (mx[0] - mn[0]) * 0.5f;
    const float hy = (mx[1] - mn[1]) * 0.5f;
    const float hz = (mx[2] - mn[2]) * 0.5f;
    for (int p = 0; p < 6; p++)
    {
        const float d = planes[p][0] * cx + planes[p][1] * cy + planes[p][2] * cz + planes[p][3];
        const float r = fabsf(planes[p][0]) * hx + fabsf(planes[p][1]) * hy
                      + fabsf(planes[p][2]) * hz;
        if (d + r < -1.0e-4f) return 1;
    }

    /* Distanza dal punto PIÙ VICINO dell'AABB: è quella che decide il dettaglio
     * di un tile che contiene la camera (la sua distanza dal centro sarebbe
     * mezzo lato e il tile non si spezzerebbe mai). */
    float dx = fabsf(eye[0] - cx) - hx;
    float dy = fabsf(eye[1] - cy) - hy;
    float dz = fabsf(eye[2] - cz) - hz;
    if (dx < 0.0f) dx = 0.0f;
    if (dy < 0.0f) dy = 0.0f;
    if (dz < 0.0f) dz = 0.0f;
    const double d = sqrt((double)dx * dx + (double)dy * dy + (double)dz * dz);
    if (d > far_plane) return 1;

    const double ew_x = (double)c[1].x - (double)c[0].x;
    const double ew_z = (double)c[1].y - (double)c[0].y;
    const double ns_x = (double)c[3].x - (double)c[0].x;
    const double ns_z = (double)c[3].y - (double)c[0].y;
    const double ew = sqrt(ew_x * ew_x + ew_z * ew_z);
    const double ns = sqrt(ns_x * ns_x + ns_z * ns_z);
    *dist_out = d;
    *cell_out = (ew > ns ? ew : ns) / (double)TERRAIN_GRID_CELLS;
    return 0;
}

/* 1 = il nodo era SPEZZATO nella selezione precedente. Basta UN discendente (una
 * foglia più fine dentro il suo extent), non i quattro figli immediati: un albero
 * profondo ha per figli altri nodi spezzati, non foglie, e con la regola dei soli
 * figli la radice collasserebbe appena l'SSE scende sotto il target — cioè
 * l'isteresi non esisterebbe per il livello che conta. Il quadtree geodetico ha
 * figli (2x+q, 2y+q), quindi «t sta dentro il nodo» è uno shift di `lod − t.lod`. */
static int terrain_node_was_split(int lod, int x, int y)
{
    if (!g_terrain.have_prev) return 0;
    for (int i = 0; i < g_terrain.nprev; i++)
    {
        const terrain_key_t* t = &g_terrain.prev[i];
        if (t->lod <= lod) continue;
        const int shift = t->lod - lod;
        if ((t->x >> shift) == x && (t->y >> shift) == y) return 1;
    }
    return 0;
}

typedef struct terrain_sel {
    terrain_key_t keys[GMB_3D_TERRAIN_TILE_SLOTS];
    int n;
    int cap;
    const float (*planes)[4];
    const float* eye;
    double far_plane;
    double screen_h;
    double sse;
    double tan_half;
    int    maxlod;           /* tetto della discesa (PROFILE o default 18) */
} terrain_sel_t;

static void terrain_select_node(terrain_sel_t* s, int lod, int x, int y)
{
    terrain_key_t k;
    k.lod = lod; k.x = x; k.y = y; k.pinned = 0;
    double d = 0.0, cell = 0.0;
    if (terrain_node_cull(&k, s->planes, s->eye, s->far_plane, &d, &cell)) return;

    const double dd = d > 0.5 ? d : 0.5;      /* dentro il tile: dettaglio massimo */
    const double sse = cell * s->screen_h / (2.0 * s->tan_half * dd);
    /* P10.4: passo di morph. Nella banda (target/2, target] il tile è appena
     * comparso e porta la forma del genitore, quantizzata a 8 passi; sopra il
     * target è la quota propria. Il fattore forzato dai test vince su tutto. */
    if (!g_terrain.morph_on)
        k.morph = TERRAIN_MORPH_STEPS;      /* spento: sempre la quota propria */
    else if (g_terrain.morph_forced >= 0.0)
        k.morph = terrain_morph_steps_from(g_terrain.morph_forced);
    else
        k.morph = terrain_morph_steps_from(
            gmb_terrain_morph_frac(sse, s->sse, TERRAIN_MORPH_STEPS));
    int split = (sse > s->sse) && lod < s->maxlod;
    if (!split && lod < s->maxlod
        && sse > s->sse * TERRAIN_HYSTERESIS && terrain_node_was_split(lod, x, y))
        split = 1;                            /* isteresi: era spezzato, resta spezzato */
    if (split && s->n < s->cap)
    {
        const int before = s->n;
        for (int q = 0; q < 4; q++)
            terrain_select_node(s, lod + 1, 2 * x + (q & 1), 2 * y + (q >> 1));
        if (s->n > before) return;            /* i figli coprono il nodo */
    }
    /* Foglia. Se il budget è esaurito il tile non entra: l'ordine della discesa è
     * fisso, quindi quali tile si perdono è deterministico. */
    terrain_key_add(s->keys, &s->n, s->cap, lod, x, y, 0, k.morph);
}

/* Radici: i tile al lod base che toccano il campo. `eps` sulla coordinata
 * MAGGIORE, così un extent che finisce esattamente su un bordo non porta dentro
 * il tile successivo (che condividerebbe solo la linea di confine). */
static void terrain_select_roots(terrain_sel_t* s)
{
    const geo_terrain_field* f = g_terrain.field;
    const geo_profile* p = terrain_profile();
    const int base = terrain_base_lod();
    const int n = 1 << base;
    /* Lati del tile dal PROFILO, non da 360/180: col Mercatore l'extent
     * verticale è ±85,0511… e la griglia è quadrata su quell'intervallo. */
    const double tw = (p->extent.max_x - p->extent.min_x) / (double)n;
    const double th = (p->extent.max_y - p->extent.min_y) / (double)n;
    const double eps = 1e-9;

    int x0 = (int)floor((f->min_lon - p->extent.min_x) / tw);
    int x1 = (int)floor((f->max_lon - p->extent.min_x - eps) / tw);
    int y0 = (int)floor((p->extent.max_y - f->max_lat) / th);
    int y1 = (int)floor((p->extent.max_y - f->min_lat - eps) / th);
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > n - 1) x1 = n - 1;
    if (y1 > n - 1) y1 = n - 1;
    if (x1 < x0 || y1 < y0) return;
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++)
            terrain_select_node(s, base, x, y);
}

/* `SCENE TERRAIN UPDATE` e l'aggancio di RENDER: la selezione si ricalcola sulla
 * camera e sulla vista CORRENTI (una sola copia: gmb_3d_cmd.c), poi la scena
 * riceve l'insieme. Senza campo/ancora è un no-op: non c'è niente da scegliere. */
int64_t gmb_scene_terrain_update(void)
{
    if (!g_terrain.have_origin) return GMB_3D_OK;

    float eye[3], yaw = 0.0f, pitch = 0.0f;
    double fov_deg = 60.0, far_plane = 300.0;
    int w = 0, h = 0;
    gmb_3d_scene_view_params(eye, &yaw, &pitch, &fov_deg, &w, &h, &far_plane);
    if (w <= 0 || h <= 0)
    {
        gmb_3d_set_error("SCENE TERRAIN UPDATE: serve una vista (SCENE VIEW)");
        return GMB_3D_E_ARG;
    }
    /* P11.2: fuori dalla finestra l'origine si sposta sul punto della vista e la
     * camera si rilegge nel frame nuovo — senza, la selezione userebbe le
     * coordinate vecchie su un frame appena cambiato. */
    if (terrain_reanchor_if_far(eye, &yaw, &pitch))
        gmb_3d_scene_view_params(eye, &yaw, &pitch, &fov_deg, &w, &h, &far_plane);

    /* Stesse matrici di RENDER, dalla stessa camera: la selezione e il frame non
     * possono vedere due tronchi diversi. */
    const double k = 3.14159265358979 / 180.0;
    const float yr = (float)((double)yaw * k);
    const float pr = (float)((double)pitch * k);
    const float cp = cosf(pr);
    const float fwd[3] = { sinf(yr) * cp, sinf(pr), cosf(yr) * cp };
    const float up[3] = { 0.0f, 1.0f, 0.0f };
    const float at[3] = { eye[0] + fwd[0], eye[1] + fwd[1], eye[2] + fwd[2] };
    float view[16], proj[16], vp[16];
    gmb_3d_m4_look_at(view, eye, at, up);
    gmb_3d_m4_perspective(proj, (float)(fov_deg * k), (float)w / (float)h,
                          0.1f, (float)far_plane);
    gmb_3d_m4_mul(vp, proj, view);

    terrain_sel_t sel;
    memset(&sel, 0, sizeof(sel));
    sel.cap = g_terrain.resident_cap > 0 ? g_terrain.resident_cap : TERRAIN_RESIDENT_DEFAULT;
    /* I tile pinnati occupano slot veri: la selezione automatica usa quel che
     * resta del tetto statico, così l'unione non supera mai la tabella. */
    {
        const int room = GMB_3D_TERRAIN_TILE_SLOTS - g_terrain.npinned;
        if (room < 1) sel.cap = 1;              /* il pinnato resta, l'auto si ferma */
        else if (sel.cap > room) sel.cap = room;
    }
    sel.eye = eye;
    sel.far_plane = far_plane;
    sel.screen_h = (double)h;
    sel.sse = g_terrain.sse_target > 0.0 ? g_terrain.sse_target : TERRAIN_SSE_DEFAULT;
    sel.maxlod = terrain_maxlod();
    sel.tan_half = tan(fov_deg * k * 0.5);
    if (!(sel.tan_half > 1e-9)) sel.tan_half = 1e-9;
    float planes[6][4];
    gmb_3d_frustum_planes(vp, planes);
    sel.planes = planes;

    if (g_terrain.dirty) { g_terrain.nauto = 0; g_terrain.have_prev = 0; }
    /* Senza campo (solo SORGENTE + tile pinnati) non c'è dominio su cui
     * discendere: la selezione automatica resta vuota, i pinnati restano. */
    if (g_terrain.field != NULL) terrain_select_roots(&sel);
    g_terrain.nauto = sel.n;
    if (sel.n > 0) memcpy(g_terrain.auto_set, sel.keys, sizeof(terrain_key_t) * (size_t)sel.n);

    terrain_key_t keys[GMB_3D_TERRAIN_TILE_SLOTS];
    const int n = terrain_union(keys, GMB_3D_TERRAIN_TILE_SLOTS);
    int64_t rc = GMB_3D_OK;
    /* Il set precedente resta la memoria dell'isteresi anche quando la
     * ricostruzione non serve (stessa camera = stesso insieme). */
    const int changed = !terrain_same_resident(keys, n);
    if (changed || g_terrain.dirty || g_terrain.nresident != n)
        rc = terrain_rebuild(keys, n);
    else
    {
        /* Stesso insieme: può essere cambiato il solo PASSO di morph (la camera
         * si avvicina o si allontana dentro la banda). Si riscrivono IN PLACE i
         * vertici dei tile il cui passo è diverso: la coda non si taglia e gli
         * altri tile non si toccano. P11.3: un tile in un gruppo condiviso non
         * ha un blocco suo (i vertici di bordo sono del gruppo), quindi se anche
         * uno solo dei tile cambiati è condiviso — o ha una forma diversa — si
         * rifà la coda UNA volta, senza aggiornamenti a metà. */
        int need_rebuild = 0;
        for (int i = 0; i < n; i++)
        {
            if (!g_terrain.tile[i].used) { need_rebuild = 1; break; }
            if (g_terrain.tile[i].morph == keys[i].morph) continue;
            if (g_terrain.tile[i].shared
                || g_terrain.tile[i].nv != terrain_tile_verts_expected())
            {
                need_rebuild = 1;
                break;
            }
        }
        if (need_rebuild)
            rc = terrain_rebuild(keys, n);
        else
        {
            for (int i = 0; i < n; i++)
            {
                if (g_terrain.tile[i].morph == keys[i].morph) continue;
                rc = terrain_update_verts(i, keys[i].morph);
                if (rc != GMB_3D_OK)
                {
                    /* Forma diversa (skirt accesa/spenta): la coda si rifà. */
                    rc = terrain_rebuild(keys, n);
                    break;
                }
            }
        }
    }
    if (rc == GMB_3D_OK)
    {
        g_terrain.nprev = sel.n;
        if (sel.n > 0) memcpy(g_terrain.prev, sel.keys, sizeof(terrain_key_t) * (size_t)sel.n);
        g_terrain.have_prev = sel.n > 0;
        g_terrain.dirty = 0;
    }
    /* P10.7: una lettura HTTP fallita per rete/server fa fallire l'UPDATE con il
     * messaggio del trasporto (TRY lo cattura); un 404 resta un tile assente. */
    if (rc == GMB_3D_OK && gmb_terrain_src_take_net_error()) rc = GMB_3D_E_NET;
    return rc;
}
