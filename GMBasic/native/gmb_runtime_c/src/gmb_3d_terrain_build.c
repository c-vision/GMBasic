/* gmb_3d_terrain_build.c — P10.4, il blocco di COSTRUZIONE del terreno.
 *
 * Perché un file a parte: `gmb_3d_terrain.c` era cresciuto oltre le 1200 righe di
 * §0quater, e la parte che TOCCA LA GEOMETRIA della scena è un blocco chiuso che
 * si legge da sé: la griglia 33×33 con le sue quote e normali, l'anello delle
 * skirts, i triangoli, il tile costruito dal campo o dalla sorgente, quello
 * RICOPIATO dallo snapshot, la riscrittura in place del morph e la ricostruzione
 * della coda della scena. Il file principale resta comandi, letture, campo e
 * ancora.
 *
 * Nessun comportamento cambia: le funzioni sono le stesse, spostate. Lo stato è
 * UNO solo (`g_terrain`, definito in `gmb_3d_terrain.c`) e lo snapshot della coda
 * precedente vive qui (`terrain_snapshot_t g_snap`), dichiarato nel header interno
 * perché `gmb_3d_terrain.c` lo azzera in `RESET` e quando la sorgente cambia.
 *
 * Non è un'API: nessun file di `include/` include questo file e nessun simbolo qui
 * è visibile al BASIC. Le funzioni `gmb_scene_terrain_*` restano in
 * `include/gmb_3d.h`, come prima dello split.
 */
#include "gmb_3d_terrain_internal.h"   /* stato, chiavi, costanti, profilo */
#include "gmb_3d_terrain_mesh.h"       /* delta di morph e anello delle skirts */
#include "gmb_3d_terrain_src.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

/* ── costruzione del tile ────────────────────────────────────────────────── */

/* P10.4 — forma di un tile: 33×33 nodi più l'anello delle skirts (128 vertici e
 * 256 triangoli, uno per lato di ogni cella di bordo). */
static int terrain_skirt_on(void) { return g_terrain.skirt > 0.0; }
static int terrain_ring_count(void) { return 4 * TERRAIN_GRID_CELLS; }
static int terrain_tile_verts(void)
{
    return TERRAIN_GRID * TERRAIN_GRID + (terrain_skirt_on() ? terrain_ring_count() : 0);
}
int terrain_tile_verts_expected(void) { return terrain_tile_verts(); }

/* Passo di morph da un fattore 0..1 (8 passi, §P10.4.6). */
int terrain_morph_steps_from(double t)
{
    int q = (int)(t * (double)TERRAIN_MORPH_STEPS + 0.5);
    if (q < 0) q = 0;
    if (q > TERRAIN_MORPH_STEPS) q = TERRAIN_MORPH_STEPS;
    return q;
}

/* Passo di un tile PINNATO: la sua forma è quella propria (o il fattore forzato
 * dai test), perché non nasce da una soglia di SSE. */
int terrain_pinned_morph(void)
{
    if (!g_terrain.morph_on) return TERRAIN_MORPH_STEPS;
    if (g_terrain.morph_forced >= 0.0)
        return terrain_morph_steps_from(g_terrain.morph_forced);
    return TERRAIN_MORPH_STEPS;
}

/* Quote MORFATE dei nodi del tile (griglia 33×33, riga j verso nord): la quota
 * propria è il bilineare sul campo (la stessa `GEO.TERRAINZ`), il delta del
 * genitore lo dà il kernel di mesh. 0 = extent non valido. Usata solo qui. */
static int terrain_tile_own(int lod, int x, int y, double* own)
{
    double lon_w, lon_e, lat_n, lat_s;
    if (terrain_tile_extent(lod, x, y, &lon_w, &lon_e, &lat_n, &lat_s) != 0) return -1;
    /* P10.5: con una SORGENTE le quote arrivano dal tile della sorgente
     * (decodifica → 33×33); senza, dal campo dichiarato con GRID/NODE. 1 = tile
     * senza dati: la griglia è già a 0 e il terreno «buca», come da piano. */
    if (gmb_terrain_src_active())
    {
        const int rc = gmb_terrain_src_heights(lod, x, y, own, TERRAIN_GRID,
                                              lon_w, lon_e, lat_n, lat_s);
        if (rc < 0) return -1;
        if (rc == 0) terrain_add_geoid(lod, x, y, own);
        return 0;
    }
    if (g_terrain.field == NULL) return -1;
    for (int j = 0; j < TERRAIN_GRID; j++)
    {
        const double lat = lat_s + (lat_n - lat_s)
                         * (double)j / (double)TERRAIN_GRID_CELLS;
        for (int i = 0; i < TERRAIN_GRID; i++)
        {
            const double lon = lon_w + (lon_e - lon_w)
                             * (double)i / (double)TERRAIN_GRID_CELLS;
            own[j * TERRAIN_GRID + i] = gmb_scene_terrain_z(lon, lat);
        }
    }
    terrain_add_geoid(lod, x, y, own);
    return 0;
}

/* Quota MORFATA dei nodi, da quella propria del tile (che sia campo o
 * sorgente): `dz` è il delta verso la forma del genitore, quantizzata a 1/8. */
void terrain_morph_grid(const double* own, int q, double* zm)
{
    double dz[TERRAIN_GRID * TERRAIN_GRID];
    gmb_terrain_morph_dz(own, TERRAIN_GRID, dz);
    const double t = (double)q / (double)TERRAIN_MORPH_STEPS;
    for (int k = 0; k < TERRAIN_GRID * TERRAIN_GRID; k++)
        zm[k] = gmb_terrain_morph_z(own[k], dz[k], t);
}

/* ENU assoluto dei nodi alla quota della griglia morfata; `c` = nodo centrale
 * (indice pari, quindi quota del genitore: il passo del morph non lo sposta). */
static int terrain_grid_enu(int lod, int x, int y, const double* zm,
                            geo_vec3* enu, geo_vec3* c)
{
    double lon_w, lon_e, lat_n, lat_s;
    if (terrain_tile_extent(lod, x, y, &lon_w, &lon_e, &lat_n, &lat_s) != 0) return -1;
    for (int j = 0; j < TERRAIN_GRID; j++)
    {
        /* `j` cresce verso NORD (da lat_s a lat_n): così la seconda riga di vertici
         * va verso +z come il verso frontale delle facce. */
        const double lat = lat_s + (lat_n - lat_s)
                         * (double)j / (double)TERRAIN_GRID_CELLS;
        for (int i = 0; i < TERRAIN_GRID; i++)
        {
            const double lon = lon_w + (lon_e - lon_w)
                             * (double)i / (double)TERRAIN_GRID_CELLS;
            if (terrain_enu(&g_terrain.frame, lon, lat, zm[j * TERRAIN_GRID + i],
                            &enu[j * TERRAIN_GRID + i]) != 0)
                return -1;
        }
    }
    *c = enu[(TERRAIN_GRID / 2) * TERRAIN_GRID + (TERRAIN_GRID / 2)];
    return 0;
}

/* Normali di VERTICE della griglia, in coordinate di SCENA (x = est, y = alto,
 * z = nord), dalle differenze centrali dei vicini ENU: una pendice legge la
 * pendenza vera e il kernel la interpola per pixel (M-LIGHT-D), quindi il rilievo
 * si ombreggia senza gradini di faccia — è quello che lo rende leggibile senza
 * wireframe. Ai bordi la differenza diventa in avanti/indietro; su un gradino
 * nullo la normale resta (0, 1, 0). */
static void terrain_grid_normals(const geo_vec3* enu, float* out)
{
    for (int j = 0; j < TERRAIN_GRID; j++)
    {
        const int j0 = (j > 0) ? j - 1 : j;
        const int j1 = (j + 1 < TERRAIN_GRID) ? j + 1 : j;
        for (int i = 0; i < TERRAIN_GRID; i++)
        {
            const int i0 = (i > 0) ? i - 1 : i;
            const int i1 = (i + 1 < TERRAIN_GRID) ? i + 1 : i;
            const geo_vec3* e0 = &enu[j * TERRAIN_GRID + i0];
            const geo_vec3* e1 = &enu[j * TERRAIN_GRID + i1];
            const geo_vec3* n0 = &enu[j0 * TERRAIN_GRID + i];
            const geo_vec3* n1 = &enu[j1 * TERRAIN_GRID + i];
            /* Verso EST (i cresce a est) e verso NORD (j cresce a nord); in scena
             * la `y` è l'alto, quindi un punto ENU (x, y, z) è (x, z, y). */
            const double ex = e1->x - e0->x, ey = e1->z - e0->z, ez = e1->y - e0->y;
            const double fx = n1->x - n0->x, fy = n1->z - n0->z, fz = n1->y - n0->y;
            double nx = fy * ez - fz * ey;
            double ny = fz * ex - fx * ez;
            double nz = fx * ey - fy * ex;
            const double len = sqrt(nx * nx + ny * ny + nz * nz);
            const size_t k = ((size_t)j * TERRAIN_GRID + (size_t)i) * 3u;
            if (len > 1e-12)
            {
                nx /= len; ny /= len; nz /= len;
            }
            else
            {
                nx = 0.0; ny = 1.0; nz = 0.0;
            }
            out[k + 0] = (float)nx;
            out[k + 1] = (float)ny;
            out[k + 2] = (float)nz;
        }
    }
}

/* (lon, lat, quota) → ENU assoluto nel frame dell'ancora. 0 = errore. */
int terrain_enu(const geo_frame* f, double lon, double lat, double z, geo_vec3* out)
{
    geo_vec3 ecef;
    if (geo_geodetic_to_ecef(geo_ellipsoid_wgs84(), lon, lat, z, &ecef) != 0) return -1;
    return geo_ecef_to_enu(f, &ecef, out) == 0 ? 0 : -1;
}

/* Triangoli della mesh di un tile: due per cella in alto e, se l'anello c'è, due
 * per ogni segmento di bordo. Gli indici sono RELATIVI all'oggetto, quindi la
 * stessa funzione serve alla costruzione e alla ricopiatura di un tile.
 *
 * Verso FRONTALE: la faccia rivolta in ALTO (+y) si dichiara (i,j) → (i,j+1) →
 * (i+1,j+1) → (i+1,j), cioè con la `y` di scena (l'alto) come normale uscente.
 * L'ordine opposto finisce tutto in CULLED — misurato sul banco (una griglia
 * piana vista dall'alto: 0 disegnati con un verso, 5 con l'altro). Le strisce
 * portano (alto_a, alto_b, basso_b, basso_a): l'anello è antiorario visto
 * dall'alto, quindi la faccia guarda FUORI su tutti e quattro i lati. */
/* P11.1b — il triangolo porta lo SLOT della sua texture: l'immagine del terreno
 * dentro il box dichiarato, 0 (texture corrente, o nessuna) fuori. La scelta è
 * per CELLA, perché il box può tagliare un tile: una cella ha l'immagine solo se
 * tutti e quattro i suoi nodi cadono nel box. `inside` NULL = nessun box
 * dichiarato (il box è l'extent del campo), quindi l'immagine copre ogni cella;
 * `slot` 0 = nessuna immagine, e allora i byte sono quelli di prima di P11.1b. */
/* P11.3 — `vmap` traduce il nodo della griglia (0..1088) nell'indice di vertice
 * dell'oggetto; NULL = il blocco del tile è contiguo (indice = nodo). `ring_base`
 * è l'indice del primo vertice di skirt. Con i tile condivisi di un gruppo, i
 * nodi di bordo puntano al vertice emesso dal tile proprietario. */
static int terrain_emit_tris(int ntop, const int* ring, int nring,
                             const int* vmap, int ring_base,
                             const unsigned char* inside, int slot)
{
    for (int j = 0; j < TERRAIN_GRID_CELLS; j++)
    {
        for (int i = 0; i < TERRAIN_GRID_CELLS; i++)
        {
            const int a = j * TERRAIN_GRID + i;
            const int b = (j + 1) * TERRAIN_GRID + i;
            const int cc = (j + 1) * TERRAIN_GRID + i + 1;
            const int d = j * TERRAIN_GRID + i + 1;
            const int va = vmap ? vmap[a] : a;
            const int vb = vmap ? vmap[b] : b;
            const int vc = vmap ? vmap[cc] : cc;
            const int vd = vmap ? vmap[d] : d;
            const int s = (slot > 0 && (inside == NULL
                           || (inside[a] && inside[b] && inside[cc] && inside[d]))) ? slot : 0;
            if (gmb_3d_scene_push_triangle_tex(va, vb, vc, s) != GMB_3D_OK)
                return GMB_3D_E_NOMEM;
            if (gmb_3d_scene_push_triangle_tex(va, vc, vd, s) != GMB_3D_OK)
                return GMB_3D_E_NOMEM;
        }
    }
    for (int r = 0; r < nring; r++)
    {
        const int r2 = (r + 1 == nring) ? 0 : r + 1;
        const int ta = vmap ? vmap[ring[r]] : ring[r];
        const int tb = vmap ? vmap[ring[r2]] : ring[r2];
        const int s = (slot > 0 && (inside == NULL || (inside[ring[r]] && inside[ring[r2]])))
                    ? slot : 0;
        if (gmb_3d_scene_push_triangle_tex(ta, tb, ring_base + r2, s) != GMB_3D_OK)
            return GMB_3D_E_NOMEM;
        if (gmb_3d_scene_push_triangle_tex(ta, ring_base + r2, ring_base + r, s) != GMB_3D_OK)
            return GMB_3D_E_NOMEM;
    }
    (void)ntop;
    return GMB_3D_OK;
}

/* P11.1b — quali dei 33×33 nodi del tile cadono nel BOX dell'immagine. Con un
 * box l'immagine copre solo quella finestra e il resto resta senza immagine.
 * 1 = `inside` riempito, 0 = nessun box (o nessuna immagine): tutte le celle
 * portano lo slot 0. */
static int terrain_tile_inside(int lod, int x, int y, unsigned char* inside)
{
    if (g_terrain.img_slot <= 0 || !g_terrain.have_img_box) return 0;
    double lon_w, lon_e, lat_n, lat_s;
    if (terrain_tile_extent(lod, x, y, &lon_w, &lon_e, &lat_n, &lat_s) != 0) return 0;
    for (int j = 0; j < TERRAIN_GRID; j++)
    {
        const double lat = lat_s + (lat_n - lat_s)
                         * (double)j / (double)TERRAIN_GRID_CELLS;
        for (int i = 0; i < TERRAIN_GRID; i++)
        {
            const double lon = lon_w + (lon_e - lon_w)
                             * (double)i / (double)TERRAIN_GRID_CELLS;
            inside[j * TERRAIN_GRID + i] =
                (unsigned char)(lon >= g_terrain.img_box[0] && lon <= g_terrain.img_box[2]
                             && lat >= g_terrain.img_box[1] && lat <= g_terrain.img_box[3]);
        }
    }
    return 1;
}

/* Triangoli del tile con lo SLOT per cella (P11.1b): una sola sede, la chiamano
 * la costruzione e la ricopiatura, così lo slot non può divergere fra le due.
 * P11.3: `vmap`/`ring_base` sono la mappa dei vertici dell'oggetto. */
static int terrain_emit_tile(const terrain_key_t* k, const int* ring, int nring,
                             const int* vmap, int ring_base)
{
    unsigned char inside[TERRAIN_GRID * TERRAIN_GRID];
    const unsigned char* inb = terrain_tile_inside(k->lod, k->x, k->y, inside) ? inside : NULL;
    return terrain_emit_tris(TERRAIN_GRID * TERRAIN_GRID, ring, nring, vmap, ring_base,
                             inb, g_terrain.img_slot);
}

/* P11.1 — UV GEOREFERENZIATE del nodo. Con un CAMPO dichiarato (`SCENE TERRAIN
 * GRID`) il riquadro `box` è l'extent del campo e le UV sono (lon, lat) relative a
 * lui: una immagine caricata con `SCENE TEXTURE` veste l'INTERO rilievo, e ogni
 * tile campiona il suo quadrante invece di ripetere l'immagine su ognuno. Senza
 * campo (quote da una SORGENTE sola) l'extent del dominio non è dichiarato: le UV
 * restano quelle locali del tile, 0..1. È una scelta dichiarata, non dedotta.
 * `box` = { min_lon, min_lat, max_lon, max_lat }; NULL = UV locali. */
static void terrain_uv(double lon, double lat, int i, int j,
                       const double* box, double* u, double* v)
{
    if (box != NULL)
    {
        *u = (lon - box[0]) / (box[2] - box[0]);
        *v = (lat - box[1]) / (box[3] - box[1]);
        return;
    }
    *u = (double)i / (double)TERRAIN_GRID_CELLS;
    *v = (double)j / (double)TERRAIN_GRID_CELLS;
}

/* Registra la forma del tile nello stato: run di vertici/triangoli nella scena,
 * passo di morph e centro (OBJPOS). Una sola sede, usata dalla costruzione,
 * dalla ricopiatura e dal gruppo stitched (P11.3). */
static void terrain_record_tile(int slot, const terrain_key_t* k, int obj,
                                double cx, double cy, double cz,
                                int nv, int nt, int first_vert, int first_tri,
                                int shared, int ring_start)
{
    terrain_tile_t* tl = &g_terrain.tile[slot];
    tl->used = 1;
    tl->pinned = k->pinned;
    tl->lod = k->lod;
    tl->x = k->x;
    tl->y = k->y;
    tl->obj = obj;
    tl->morph = k->morph;
    tl->nv = nv;
    tl->nt = nt;
    tl->first_vert = first_vert;
    tl->first_tri = first_tri;
    tl->shared = shared;
    tl->ring_start = ring_start;
    tl->cx = (float)cx;
    tl->cy = (float)cy;
    tl->cz = (float)cz;
}

/* P11.4 — banda d'ombra del tile: un byte per vertice (255 = in luce, 0 = in
 * ombra). I nodi leggono la griglia calcolata dal campo, l'anello delle skirt
 * prende l'ombra del nodo da cui scende. Con SHADOW spenta non tocca niente: i
 * vertici appena spinti hanno già 255 (o la banda non esiste affatto). */
static void terrain_shade_write(const terrain_key_t* k, int slot, const double* own)
{
    if (!g_terrain.shadow_on) return;
    const gmb_3d_scene_geom_t* g = gmb_3d_scene_geom();
    const terrain_tile_t* tl = &g_terrain.tile[slot];
    if (tl->obj < 0 || tl->obj >= g->nobj) return;
    unsigned char sh[TERRAIN_GRID * TERRAIN_GRID];
    terrain_shadow_grid(k->lod, k->x, k->y, own, sh);
    unsigned char* band = gmb_3d_scene_shade_buf();
    if (band == NULL) return;
    const int base = g->obj[tl->obj].first_vert;
    const int ntop = TERRAIN_GRID * TERRAIN_GRID;
    for (int kk = 0; kk < ntop; kk++)
    {
        const int v = base + (tl->shared ? tl->vidx[kk] : kk);
        if (v >= 0 && v < g->nv) band[v] = sh[kk];
    }
    if (terrain_skirt_on())
    {
        int ring[4 * TERRAIN_GRID_CELLS];
        const int nring = gmb_terrain_skirt_ring(TERRAIN_GRID, ring,
                                                (int)(sizeof ring / sizeof ring[0]));
        for (int r = 0; r < nring; r++)
        {
            const int v = base + tl->ring_start + r;
            if (v >= 0 && v < g->nv) band[v] = sh[ring[r]];
        }
    }
}

/* P11.3 — riquadro delle UV georeferenziate (P11.1a/P11.1b): box dichiarato o
 * extent del campo; NULL = UV locali del tile. Una sola sede, usata dal tile
 * singolo e dal gruppo stitched. */
static const double* terrain_uv_box(double* uvbox)
{
    if (g_terrain.have_img_box)
    {
        uvbox[0] = g_terrain.img_box[0];
        uvbox[1] = g_terrain.img_box[1];
        uvbox[2] = g_terrain.img_box[2];
        uvbox[3] = g_terrain.img_box[3];
        return uvbox;
    }
    if (g_terrain.field != NULL
        && g_terrain.field->max_lon > g_terrain.field->min_lon
        && g_terrain.field->max_lat > g_terrain.field->min_lat)
    {
        uvbox[0] = g_terrain.field->min_lon;
        uvbox[1] = g_terrain.field->min_lat;
        uvbox[2] = g_terrain.field->max_lon;
        uvbox[3] = g_terrain.field->max_lat;
        return uvbox;
    }
    return NULL;
}

/* P11.6 — dettaglio: UV2 del nodo in METRI / periodo (ripetizione della normal
 * map), così due tile adiacenti ripetono di continuo. La banda nasce al primo
 * DETAIL; il periodo 0 (mai, difesa) usa il default di 64 m. */
static float* terrain_detail_band(void)
{ return g_terrain.detail_slot > 0 ? gmb_3d_scene_uv2_buf() : NULL; }
static void terrain_detail_set(float* band, int v, double east, double north)
{
    const double m = g_terrain.detail_metres > 0.0 ? g_terrain.detail_metres : TERRAIN_DETAIL_DEFAULT;
    band[(size_t)v * 2u] = (float)(east / m);
    band[(size_t)v * 2u + 1u] = (float)(north / m);
}
static void terrain_detail_obj(int obj)
{ if (g_terrain.detail_slot > 0) gmb_3d_scene_geom()->obj[obj].detail = 1; }

/* Valori che servono a costruire un tile: campo/ancora presenti, extent valido,
 * quote morfate ed ENU dei nodi, centro. Una sola sede per il tile singolo e per
 * il gruppo stitched (P11.3). */
static int terrain_tile_prep(const terrain_key_t* k, double* own,
                             geo_vec3* enu, geo_vec3* c)
{
    if (g_terrain.field == NULL && !gmb_terrain_src_active())
    {
        gmb_3d_set_error("SCENE TERRAIN TILE: serve un campo (SCENE TERRAIN GRID prima)");
        return GMB_3D_E_ARG;
    }
    if (!g_terrain.have_origin)
    {
        gmb_3d_set_error("SCENE TERRAIN TILE: manca l'ancora ENU (SCENE TERRAIN ORIGIN)");
        return GMB_3D_E_ARG;
    }
    double lon_w, lon_e, lat_n, lat_s;
    if (terrain_tile_extent(k->lod, k->x, k->y, &lon_w, &lon_e, &lat_n, &lat_s) != 0)
    {
        gmb_3d_set_error("SCENE TERRAIN TILE: lod 0..22 e x, y in 0..2^lod-1");
        return GMB_3D_E_ARG;
    }
    double zm[TERRAIN_GRID * TERRAIN_GRID];
    gmb_3d_set_error("");   /* il messaggio specifico della lettura non si perde */
    if (terrain_tile_own(k->lod, k->x, k->y, own) != 0)
    {
        if (gmb_3d_last_error()[0] == '\0')
            gmb_3d_set_error("SCENE TERRAIN TILE: quota non calcolata");
        return GMB_3D_E_ARG;
    }
    terrain_morph_grid(own, k->morph, zm);
    if (terrain_grid_enu(k->lod, k->x, k->y, zm, enu, c) != 0)
    {
        gmb_3d_set_error("SCENE TERRAIN TILE: quota non calcolata");
        return GMB_3D_E_ARG;
    }
    return GMB_3D_OK;
}

/* Costruisce il tile nello slot dato: 33×33 vertici campionati dal CAMPO, quote
 * per nodo, ENU con l'ellissoide, un oggetto mesh per tile. La scena è la
 * facciata di sempre: `gmb_scene_object_flags` + i push di VERTEX/QUAD.
 * ATOMICO: la riserva di vertici/triangoli avviene prima di scrivere. La
 * geometria precedente è già stata tolta dal chiamante (`terrain_rebuild`),
 * quindi qui non si taglia niente. */
static int64_t terrain_build_tile(int slot, const terrain_key_t* k)
{
    double own[TERRAIN_GRID * TERRAIN_GRID];
    geo_vec3 enu[TERRAIN_GRID * TERRAIN_GRID];
    geo_vec3 c;
    const int prc = terrain_tile_prep(k, own, enu, &c);
    if (prc != GMB_3D_OK) return prc;
    double lon_w, lon_e, lat_n, lat_s;
    if (terrain_tile_extent(k->lod, k->x, k->y, &lon_w, &lon_e, &lat_n, &lat_s) != 0)
        return GMB_3D_E_ARG;
    double uvbox[4];
    const double* uvb = terrain_uv_box(uvbox);

    /* Un oggetto per tile: tinta del terreno, luce piena, nessun flag di
     * materiale. `gmb_scene_object_flags` lo rende l'oggetto CORRENTE. */
    if (gmb_scene_object_flags(150, 165, 120, 0, 255) != GMB_3D_OK)
        return GMB_3D_E_NOMEM;
    const int obj = gmb_3d_scene_geom()->nobj - 1;
    terrain_detail_obj(obj);
    const int ntop = TERRAIN_GRID * TERRAIN_GRID;

    /* Normali di vertice (M-LIGHT-N): la superficie porta l'orientamento di ogni
     * nodo, così la luce direzionale si legge per pixel sul rilievo. */
    float nrm[TERRAIN_GRID * TERRAIN_GRID * 3];
    terrain_grid_normals(enu, nrm);
    for (int j = 0; j < TERRAIN_GRID; j++)
    {
        for (int i = 0; i < TERRAIN_GRID; i++)
        {
            const int kk = j * TERRAIN_GRID + i;
            const geo_vec3* v = &enu[kk];
            const double lon = lon_w + (lon_e - lon_w)
                             * (double)i / (double)TERRAIN_GRID_CELLS;
            const double lat = lat_s + (lat_n - lat_s)
                             * (double)j / (double)TERRAIN_GRID_CELLS;
            double uu, vv;
            terrain_uv(lon, lat, i, j, uvb, &uu, &vv);
            if (gmb_scene_vertex_n(v->x - c.x, v->z - c.z, v->y - c.y, uu, vv,
                                   (double)nrm[(size_t)kk * 3u + 0],
                                   (double)nrm[(size_t)kk * 3u + 1],
                                   (double)nrm[(size_t)kk * 3u + 2])
                != GMB_3D_OK)
                return GMB_3D_E_NOMEM;
        }
    }
    /* Skirts: un anello di vertici BASSI sotto il bordo (top − metri), chiuso perché
     * l'anello i−1 si chiude sull'ultimo. Vale solo per il tile di bordo: senza,
     * il gradino di LOD mostra una fessura di lato. */
    int ring[4 * TERRAIN_GRID_CELLS];
    int nring = 0;
    if (terrain_skirt_on())
    {
        nring = gmb_terrain_skirt_ring(TERRAIN_GRID, ring,
                                       (int)(sizeof ring / sizeof ring[0]));
        for (int r = 0; r < nring; r++)
        {
            const int idx = ring[r];
            const geo_vec3* v = &enu[idx];
            const int si = idx % TERRAIN_GRID;
            const int sj = idx / TERRAIN_GRID;
            const double slon = lon_w + (lon_e - lon_w)
                              * (double)si / (double)TERRAIN_GRID_CELLS;
            const double slat = lat_s + (lat_n - lat_s)
                              * (double)sj / (double)TERRAIN_GRID_CELLS;
            double su, sv;
            terrain_uv(slon, slat, si, sj, uvb, &su, &sv);
            /* La skirt scende dal bordo: porta la normale del nodo in alto. */
            if (gmb_scene_vertex_n(v->x - c.x, v->z - c.z - g_terrain.skirt, v->y - c.y,
                                   su, sv,
                                   (double)nrm[(size_t)idx * 3u + 0],
                                   (double)nrm[(size_t)idx * 3u + 1],
                                   (double)nrm[(size_t)idx * 3u + 2])
                != GMB_3D_OK)
                return GMB_3D_E_NOMEM;
        }
    }
    {
        float* dband = terrain_detail_band();
        if (dband != NULL)
        {
            const int base = gmb_3d_scene_geom()->obj[obj].first_vert;
            for (int kk = 0; kk < ntop; kk++)
                terrain_detail_set(dband, base + kk, enu[kk].x, enu[kk].y);
            for (int r = 0; r < nring; r++)
                terrain_detail_set(dband, base + ntop + r, enu[ring[r]].x, enu[ring[r]].y);
        }
    }
    if (terrain_emit_tile(k, ring, nring, NULL, ntop) != GMB_3D_OK)
        return GMB_3D_E_NOMEM;

    /* Posizione dell'oggetto = centro del tile in ENU (i vertici sono relativi). */
    if (gmb_scene_objpos(c.x, c.z, c.y, 0.0) != GMB_3D_OK) return GMB_3D_E_ARG;

    const gmb_3d_scene_geom_t* g = gmb_3d_scene_geom();
    terrain_record_tile(slot, k, obj, c.x, c.z, c.y,
                        g->obj[obj].nvert, g->obj[obj].ntri,
                        g->obj[obj].first_vert, g->obj[obj].first_tri, 0, ntop);
    memcpy(g_terrain.tile[slot].h, own, sizeof own);
    terrain_shade_write(k, slot, g_terrain.tile[slot].h);
    gmb_3d_set_error("");
    return GMB_3D_OK;
}


/* Ricopia un tile dallo snapshot della coda precedente: stessi vertici
 * (posizioni e UV), stessa topologia, stesso OBJPOS. È il tile che RESTA quando
 * l'insieme cambia: il campo non si ricampiona e la geometria non si rifà. */
static int64_t terrain_copy_tile(int slot, const terrain_key_t* k, int from)
{
    const float* verts = g_snap.verts + (size_t)from * (size_t)g_snap.chunk * 8u;
    if (gmb_scene_object_flags(150, 165, 120, 0, 255) != GMB_3D_OK)
        return GMB_3D_E_NOMEM;
    const int obj = gmb_3d_scene_geom()->nobj - 1;
    terrain_detail_obj(obj);
    const int ntop = TERRAIN_GRID * TERRAIN_GRID;
    const int nv = terrain_tile_verts();
    for (int q = 0; q < nv; q++)
    {
        const float* v = verts + (size_t)q * 8u;
        /* 8 float per vertice: posizione, UV e NORMALE (M-LIGHT-N) — una tile che
         * resta non deve perdere l'ombreggiatura del rilievo. */
        if (gmb_scene_vertex_n(v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7])
            != GMB_3D_OK)
            return GMB_3D_E_NOMEM;
    }
    {
        float* dband = terrain_detail_band();
        if (dband != NULL)
        {
            const int base = gmb_3d_scene_geom()->obj[obj].first_vert;
            for (int q = 0; q < nv; q++)
            {
                const float* v = verts + (size_t)q * 8u;
                terrain_detail_set(dband, base + q, (double)v[0] + g_snap.cx[from],
                                   (double)v[2] + g_snap.cz[from]);
            }
        }
    }
    int ring[4 * TERRAIN_GRID_CELLS];
    int nring = 0;
    if (terrain_skirt_on())
        nring = gmb_terrain_skirt_ring(TERRAIN_GRID, ring,
                                       (int)(sizeof ring / sizeof ring[0]));
    if (terrain_emit_tile(k, ring, nring, NULL, ntop) != GMB_3D_OK)
        return GMB_3D_E_NOMEM;
    if (gmb_scene_objpos(g_snap.cx[from], g_snap.cy[from], g_snap.cz[from], 0.0)
        != GMB_3D_OK)
        return GMB_3D_E_ARG;
    const gmb_3d_scene_geom_t* g = gmb_3d_scene_geom();
    terrain_record_tile(slot, k, obj, g_snap.cx[from], g_snap.cy[from], g_snap.cz[from],
                        g->obj[obj].nvert, g->obj[obj].ntri,
                        g->obj[obj].first_vert, g->obj[obj].first_tri, 0, ntop);
    memcpy(g_terrain.tile[slot].h, g_snap.h[from], sizeof g_terrain.tile[slot].h);
    terrain_shade_write(k, slot, g_terrain.tile[slot].h);
    gmb_3d_set_error("");
    return GMB_3D_OK;
}

/* Riscrive IN PLACE i vertici di un tile al nuovo passo di morph: la coda della
 * scena non si taglia, gli altri tile non si toccano, UV/indici/OBJPOS restano
 * (il nodo centrale è del genitore, quindi il centro non si sposta). Un tile con
 * una forma diversa (skirt accesa/spenta) va ricostruito: qui si rifiuta. */
int64_t terrain_update_verts(int slot, int morph)
{
    terrain_tile_t* tl = &g_terrain.tile[slot];
    gmb_3d_scene_geom_t* g = gmb_3d_scene_geom();
    if (!tl->used || tl->obj < 0 || tl->obj >= g->nobj) return GMB_3D_E_ARG;
    /* P11.3: un tile in un gruppo condiviso non ha un blocco contiguo suo (i
     * vertici di bordo appartengono al gruppo): si ricostruisce la coda. */
    if (tl->shared) return GMB_3D_E_ARG;
    if (tl->nv != terrain_tile_verts() || tl->nv <= 0) return GMB_3D_E_ARG;
    double zm[TERRAIN_GRID * TERRAIN_GRID];
    geo_vec3 enu[TERRAIN_GRID * TERRAIN_GRID];
    geo_vec3 c;
    terrain_morph_grid(tl->h, morph, zm);
    if (terrain_grid_enu(tl->lod, tl->x, tl->y, zm, enu, &c) != 0)
        return GMB_3D_E_ARG;
    const int ntop = TERRAIN_GRID * TERRAIN_GRID;
    float* p = g->pos + (size_t)tl->first_vert * 3u;
    for (int k = 0; k < ntop; k++)
    {
        const geo_vec3* v = &enu[k];
        p[(size_t)k * 3u + 0] = (float)(v->x - c.x);
        p[(size_t)k * 3u + 1] = (float)(v->z - c.z);
        p[(size_t)k * 3u + 2] = (float)(v->y - c.y);
    }
    /* Le normali seguono le quote: il morph sposta i vertici, quindi la pendenza
     * cambia e va riscritta nello stesso giro (M-LIGHT-D la legge per pixel). */
    float nrm[TERRAIN_GRID * TERRAIN_GRID * 3];
    terrain_grid_normals(enu, nrm);
    if (g->nrm != NULL)
    {
        float* q = g->nrm + (size_t)tl->first_vert * 3u;
        for (int k = 0; k < ntop; k++)
        {
            q[(size_t)k * 3u + 0] = nrm[(size_t)k * 3u + 0];
            q[(size_t)k * 3u + 1] = nrm[(size_t)k * 3u + 1];
            q[(size_t)k * 3u + 2] = nrm[(size_t)k * 3u + 2];
        }
    }
    int ring[4 * TERRAIN_GRID_CELLS];
    int nring = 0;
    if (terrain_skirt_on())
    {
        nring = gmb_terrain_skirt_ring(TERRAIN_GRID, ring,
                                       (int)(sizeof ring / sizeof ring[0]));
        for (int r = 0; r < nring; r++)
        {
            const geo_vec3* v = &enu[ring[r]];
            float* q = p + (size_t)(ntop + r) * 3u;
            q[0] = (float)(v->x - c.x);
            q[1] = (float)(v->z - c.z - g_terrain.skirt);
            q[2] = (float)(v->y - c.y);
            if (g->nrm != NULL)
            {
                float* qn = g->nrm + (size_t)(tl->first_vert + ntop + r) * 3u;
                const size_t kk = (size_t)ring[r] * 3u;
                qn[0] = nrm[kk + 0];
                qn[1] = nrm[kk + 1];
                qn[2] = nrm[kk + 2];
            }
        }
    }
    /* AABB nello spazio oggetto: riscritto sui vertici del tile (le posizioni
     * sono quelle che il culling interroga). */
    float bmin[3], bmax[3];
    for (int k = 0; k < tl->nv; k++)
    {
        const float* v = p + (size_t)k * 3u;
        if (k == 0)
        {
            bmin[0] = bmax[0] = v[0];
            bmin[1] = bmax[1] = v[1];
            bmin[2] = bmax[2] = v[2];
        }
        else
        {
            if (v[0] < bmin[0]) bmin[0] = v[0]; else if (v[0] > bmax[0]) bmax[0] = v[0];
            if (v[1] < bmin[1]) bmin[1] = v[1]; else if (v[1] > bmax[1]) bmax[1] = v[1];
            if (v[2] < bmin[2]) bmin[2] = v[2]; else if (v[2] > bmax[2]) bmax[2] = v[2];
        }
    }
    gmb_scene_obj_t* ob = &g->obj[tl->obj];
    memcpy(ob->bmin, bmin, sizeof bmin);
    memcpy(ob->bmax, bmax, sizeof bmax);
    tl->morph = morph;
    return GMB_3D_OK;
}

/* Copia un vertice della scena in una riga da 8 float dello snapshot. */
static void terrain_snap_vertex(float* d, const gmb_3d_scene_geom_t* g, int v)
{
    d[0] = g->pos[(size_t)v * 3u + 0];
    d[1] = g->pos[(size_t)v * 3u + 1];
    d[2] = g->pos[(size_t)v * 3u + 2];
    d[3] = g->uv[(size_t)v * 2u + 0];
    d[4] = g->uv[(size_t)v * 2u + 1];
    d[5] = g->nrm ? g->nrm[(size_t)v * 3u + 0] : 0.0f;
    d[6] = g->nrm ? g->nrm[(size_t)v * 3u + 1] : 1.0f;
    d[7] = g->nrm ? g->nrm[(size_t)v * 3u + 2] : 0.0f;
}

/* Fotografa la coda costruita PRIMA di tagliarla. Se la memoria non basta non
 * si ricopia niente e la ricostruzione ricampiona: è un'ottimizzazione, non una
 * condizione di correttezza. P11.3: ogni tile si legge dal suo oggetto — blocco
 * contiguo per il tile singolo, mappa `vidx` + `ring_start` per un gruppo
 * condiviso — e si riscrive come blocco per tile da 1217 vertici. */
static void terrain_snapshot_take(void)
{
    g_snap.n = 0;
    g_snap.ntiles = 0;
    g_snap.chunk = 0;
    const gmb_3d_scene_geom_t* g = gmb_3d_scene_geom();
    if (!g_terrain.have_base || g_terrain.nresident <= 0 || g_terrain.built_verts <= 0)
        return;
    const int chunk = g_terrain.built_verts;
    const int ntop = TERRAIN_GRID * TERRAIN_GRID;
    if (chunk < ntop || chunk > ntop + 4 * TERRAIN_GRID_CELLS) return;
    const int need = g_terrain.nresident * chunk;
    if (g_snap.cap < need)
    {
        float* p = (float*)realloc(g_snap.verts, (size_t)need * 8u * sizeof(float));
        if (p == NULL)
        {
            g_snap.cap = 0;
            return;
        }
        g_snap.verts = p;
        g_snap.cap = need;
    }
    const int ring_n = chunk - ntop;
    for (int i = 0; i < g_terrain.nresident; i++)
    {
        const terrain_tile_t* tl = &g_terrain.tile[i];
        if (!tl->used || tl->obj < 0 || tl->obj >= g->nobj) return;
        const gmb_scene_obj_t* o = &g->obj[tl->obj];
        float* dst = g_snap.verts + (size_t)i * (size_t)chunk * 8u;
        if (!tl->shared)
        {
            if (o->nvert != chunk || o->first_vert + chunk > g->nv) return;
            for (int k = 0; k < chunk; k++)
                terrain_snap_vertex(dst + (size_t)k * 8u, g, o->first_vert + k);
        }
        else
        {
            for (int k = 0; k < ntop; k++)
            {
                const int v = o->first_vert + tl->vidx[k];
                if (v < 0 || v >= g->nv) return;
                terrain_snap_vertex(dst + (size_t)k * 8u, g, v);
            }
            for (int r = 0; r < ring_n; r++)
            {
                const int v = o->first_vert + tl->ring_start + r;
                if (v < 0 || v >= g->nv) return;
                terrain_snap_vertex(dst + (size_t)(ntop + r) * 8u, g, v);
            }
        }
        g_snap.keys[i] = g_terrain.resident[i];
        g_snap.morph[i] = tl->morph;
        g_snap.cx[i] = tl->cx;
        g_snap.cy[i] = tl->cy;
        g_snap.cz[i] = tl->cz;
        memcpy(g_snap.h[i], tl->h, sizeof g_snap.h[i]);
    }
    g_snap.n = need;
    g_snap.chunk = chunk;
    g_snap.ntiles = g_terrain.nresident;
}

/* Indice del tile uguale nello snapshot (stessa terna, stesso passo e stessa
 * forma), −1 = va costruito. */
static int terrain_snapshot_find(const terrain_key_t* k)
{
    if (g_snap.n <= 0 || g_snap.chunk != terrain_tile_verts()) return -1;
    for (int i = 0; i < g_snap.ntiles; i++)
        if (g_snap.morph[i] == k->morph && terrain_key_cmp(&g_snap.keys[i], k) == 0)
            return i;
    return -1;
}

/* ── P11.3: stitching a indici condivisi ───────────────────────────────────
 *
 * Due tile adiacenti dello stesso passo di morph hanno la STESSA linea di
 * bordo (stessa lon/lat → stesso ENU). Invece di duplicare i 33 nodi di quel
 * lato, i tile adiacenti dello stesso passo vivono in UN oggetto (`gruppo`) e
 * il nodo di bordo è UN vertice solo, referenziato da entrambi i triangoli.
 * La proprietà di ogni nodo condiviso è del tile con (x, y) più piccolo: gli
 * altri lo puntano tramite `vidx`. I vertici di skirt restano per tile (sono
 * abbassati e hanno una propria ring), i triangoli non cambiano. Il culling
 * resta per oggetto: un gruppo è un oggetto mesh normale. */

/* Indice della chiave esatta (lod, x, y) in `keys` (ordinate per terna), −1. */
static int terrain_key_find_at(const terrain_key_t* keys, int n, int lod, int x, int y)
{
    int lo = 0, hi = n;
    while (lo < hi)
    {
        const int mid = (lo + hi) / 2;
        const terrain_key_t* m = &keys[mid];
        int c;
        if (m->lod != lod) c = m->lod < lod ? -1 : 1;
        else if (m->x != x) c = m->x < x ? -1 : 1;
        else if (m->y != y) c = m->y < y ? -1 : 1;
        else c = 0;
        if (c == 0) return mid;
        if (c < 0) lo = mid + 1; else hi = mid;
    }
    return -1;
}

static int terrain_uf_find(int* p, int a)
{
    while (p[a] != a)
    {
        p[a] = p[p[a]];
        a = p[a];
    }
    return a;
}

/* 1 = due tile PINNATI si toccano lungo un lato e hanno lo stesso passo di
 * morph. Solo i pinnati entrano nei gruppi condivisi: la selezione automatica
 * ha un passo di morph PER TILE che cambia in place (P10.4), e i suoi tile
 * restano un oggetto per tile. */
static int terrain_keys_adjacent(const terrain_key_t* a, const terrain_key_t* b)
{
    if (!a->pinned || !b->pinned) return 0;
    if (a->lod != b->lod || a->morph != b->morph) return 0;
    if (a->x == b->x && (a->y + 1 == b->y || b->y + 1 == a->y)) return 1;
    if (a->y == b->y && (a->x + 1 == b->x || b->x + 1 == a->x)) return 1;
    return 0;
}

/* Tile proprietario del nodo (i, j) del tile `kidx`: il più piccolo per (x, y)
 * fra i tile del gruppo che contengono quel punto. Restituisce l'indice della
 * chiave (pari a `kidx` se il nodo è del tile stesso) e le coordinate del nodo
 * nel tile proprietario. */
static int terrain_group_owner(const terrain_key_t* keys, int n, int* root, int r,
                               const terrain_key_t* k, int kidx, int i, int j,
                               int* out_i, int* out_j)
{
    int best = -1, best_x = 0, best_y = 0;
    for (int ax = 0; ax < 2; ax++)
    {
        int tx;
        if (ax == 0) tx = k->x;
        else if (i == 0) tx = k->x - 1;
        else if (i == TERRAIN_GRID_CELLS) tx = k->x + 1;
        else continue;
        for (int ay = 0; ay < 2; ay++)
        {
            int ty;
            /* `y` del tile cresce verso SUD; la riga `j` della griglia verso NORD:
             * il bordo sud (`j = 0`) si tocca con il vicino `y + 1`, il nord
             * (`j = 32`) con il vicino `y − 1`. */
            if (ay == 0) ty = k->y;
            else if (j == 0) ty = k->y + 1;
            else if (j == TERRAIN_GRID_CELLS) ty = k->y - 1;
            else continue;
            int ki = kidx;
            if (tx != k->x || ty != k->y)
            {
                ki = terrain_key_find_at(keys, n, k->lod, tx, ty);
                if (ki < 0 || terrain_uf_find(root, ki) != r) continue;
            }
            if (best < 0 || tx < best_x || (tx == best_x && ty < best_y))
            {
                best = ki;
                best_x = tx;
                best_y = ty;
            }
        }
    }
    *out_i = (k->x * TERRAIN_GRID_CELLS + i) - keys[best].x * TERRAIN_GRID_CELLS;
    const int gs = k->y * TERRAIN_GRID_CELLS + (TERRAIN_GRID - 1 - j);
    *out_j = TERRAIN_GRID - 1 - (gs - keys[best].y * TERRAIN_GRID_CELLS);
    return best;
}

/* Costruisce (o ricopia dallo snapshot) un GRUPPO di tile adiacenti in un solo
 * oggetto, con i vertici di bordo condivisi (m > 1). `grp` elenca gli indici
 * delle chiavi in ordine — i proprietari vengono prima dei vicini che li
 * puntano. L'origine dell'oggetto è il centro geografico del primo tile a quota
 * 0: per un tile solo vale il percorso di sempre (bit-identico). */
static int64_t terrain_emit_group(const terrain_key_t* keys, int n, int* root, int r,
                                  const int* grp, int m)
{
    const terrain_key_t* k0 = &keys[grp[0]];
    double lon_w, lon_e, lat_n, lat_s;
    if (terrain_tile_extent(k0->lod, k0->x, k0->y, &lon_w, &lon_e, &lat_n, &lat_s) != 0)
    {
        gmb_3d_set_error("SCENE TERRAIN TILE: lod 0..22 e x, y in 0..2^lod-1");
        return GMB_3D_E_ARG;
    }
    geo_vec3 org;
    if (terrain_enu(&g_terrain.frame, (lon_w + lon_e) * 0.5,
                    (lat_n + lat_s) * 0.5, 0.0, &org) != 0)
    {
        gmb_3d_set_error("SCENE TERRAIN TILE: quota non calcolata");
        return GMB_3D_E_ARG;
    }
    if (gmb_scene_object_flags(150, 165, 120, 0, 255) != GMB_3D_OK)
        return GMB_3D_E_NOMEM;
    const int obj = gmb_3d_scene_geom()->nobj - 1;
    terrain_detail_obj(obj);
    if (gmb_scene_objpos(org.x, org.z, org.y, 0.0) != GMB_3D_OK)
        return GMB_3D_E_ARG;
    const int ntop = TERRAIN_GRID * TERRAIN_GRID;
    int vcount = 0;
    int tcount = 0;
    for (int t = 0; t < m; t++)
    {
        const int slot = grp[t];
        const terrain_key_t* k = &keys[slot];
        terrain_tile_t* tl = &g_terrain.tile[slot];
        const int from = terrain_snapshot_find(k);
        const int tile_vstart = vcount;
        const int tile_tstart = tcount;
        int ring[4 * TERRAIN_GRID_CELLS];
        int nring = 0;
        if (terrain_skirt_on())
            nring = gmb_terrain_skirt_ring(TERRAIN_GRID, ring,
                                           (int)(sizeof ring / sizeof ring[0]));
        const int tile_nt = TERRAIN_GRID_CELLS * TERRAIN_GRID_CELLS * 2 + nring * 2;
        if (from >= 0)
        {
            const float* block = g_snap.verts
                               + (size_t)from * (size_t)g_snap.chunk * 8u;
            const double cx = g_snap.cx[from];
            const double cy = g_snap.cy[from];
            const double cz = g_snap.cz[from];
            for (int j = 0; j < TERRAIN_GRID; j++)
                for (int i = 0; i < TERRAIN_GRID; i++)
                {
                    const int kk = j * TERRAIN_GRID + i;
                    int oi = 0, oj = 0;
                    const int owner = terrain_group_owner(keys, n, root, r, k, slot,
                                                          i, j, &oi, &oj);
                    if (owner == slot)
                    {
                        const float* v = block + (size_t)kk * 8u;
                        tl->vidx[kk] = vcount;
                        if (gmb_scene_vertex_n((double)v[0] + cx - (double)org.x,
                                               (double)v[1] + cy - (double)org.z,
                                               (double)v[2] + cz - (double)org.y,
                                               v[3], v[4], v[5], v[6], v[7])
                            != GMB_3D_OK)
                            return GMB_3D_E_NOMEM;
                        vcount++;
                    }
                    else
                    {
                        tl->vidx[kk] = g_terrain.tile[owner].vidx[oj * TERRAIN_GRID + oi];
                    }
                }
            tl->ring_start = vcount;
            for (int rr = 0; rr < nring; rr++)
            {
                const float* v = block + (size_t)(ntop + rr) * 8u;
                if (gmb_scene_vertex_n((double)v[0] + cx - (double)org.x,
                                       (double)v[1] + cy - (double)org.z,
                                       (double)v[2] + cz - (double)org.y,
                                       v[3], v[4], v[5], v[6], v[7]) != GMB_3D_OK)
                    return GMB_3D_E_NOMEM;
                vcount++;
            }
            {
                float* dband = terrain_detail_band();
                if (dband != NULL)
                {
                    const int base = gmb_3d_scene_geom()->obj[obj].first_vert + tile_vstart;
                    int q = 0;
                    for (int j = 0; j < TERRAIN_GRID; j++)
                        for (int i = 0; i < TERRAIN_GRID; i++)
                        {
                            int oi = 0, oj = 0;
                            if (terrain_group_owner(keys, n, root, r, k, slot, i, j, &oi, &oj) != slot)
                                continue;
                            const float* v = block + (size_t)(j * TERRAIN_GRID + i) * 8u;
                            terrain_detail_set(dband, base + q, (double)v[0] + cx, (double)v[2] + cz);
                            q++;
                        }
                    for (int rr = 0; rr < nring; rr++)
                    {
                        const float* v = block + (size_t)(ntop + rr) * 8u;
                        terrain_detail_set(dband, base + q, (double)v[0] + cx, (double)v[2] + cz);
                        q++;
                    }
                }
            }
            if (terrain_emit_tile(k, ring, nring, tl->vidx, tl->ring_start) != GMB_3D_OK)
                return GMB_3D_E_NOMEM;
            tcount += tile_nt;
            const gmb_3d_scene_geom_t* g = gmb_3d_scene_geom();
            terrain_record_tile(slot, k, obj, org.x, org.z, org.y, terrain_tile_verts(), tile_nt,
                                g->obj[obj].first_vert + tile_vstart,
                                g->obj[obj].first_tri + tile_tstart, 1, tl->ring_start);
            memcpy(tl->h, g_snap.h[from], sizeof tl->h);
            terrain_shade_write(k, slot, tl->h);
        }
        else
        {
            double own[TERRAIN_GRID * TERRAIN_GRID];
            geo_vec3 enu[TERRAIN_GRID * TERRAIN_GRID];
            geo_vec3 c;
            const int prc = terrain_tile_prep(k, own, enu, &c);
            if (prc != GMB_3D_OK) return prc;
            double lw, le, ln, ls;
            if (terrain_tile_extent(k->lod, k->x, k->y, &lw, &le, &ln, &ls) != 0)
                return GMB_3D_E_ARG;
            double uvbox[4];
            const double* uvb = terrain_uv_box(uvbox);
            float nrm[TERRAIN_GRID * TERRAIN_GRID * 3];
            terrain_grid_normals(enu, nrm);
            for (int j = 0; j < TERRAIN_GRID; j++)
                for (int i = 0; i < TERRAIN_GRID; i++)
                {
                    const int kk = j * TERRAIN_GRID + i;
                    int oi = 0, oj = 0;
                    const int owner = terrain_group_owner(keys, n, root, r, k, slot,
                                                          i, j, &oi, &oj);
                    if (owner != slot)
                    {
                        tl->vidx[kk] = g_terrain.tile[owner].vidx[oj * TERRAIN_GRID + oi];
                        continue;
                    }
                    const geo_vec3* v = &enu[kk];
                    const double lon = lw + (le - lw)
                                     * (double)i / (double)TERRAIN_GRID_CELLS;
                    const double lat = ls + (ln - ls)
                                     * (double)j / (double)TERRAIN_GRID_CELLS;
                    double uu, vv;
                    terrain_uv(lon, lat, i, j, uvb, &uu, &vv);
                    tl->vidx[kk] = vcount;
                    if (gmb_scene_vertex_n(v->x - org.x, v->z - org.z, v->y - org.y,
                                           uu, vv,
                                           (double)nrm[(size_t)kk * 3u + 0],
                                           (double)nrm[(size_t)kk * 3u + 1],
                                           (double)nrm[(size_t)kk * 3u + 2])
                        != GMB_3D_OK)
                        return GMB_3D_E_NOMEM;
                    vcount++;
                }
            tl->ring_start = vcount;
            for (int rr = 0; rr < nring; rr++)
            {
                const int idx = ring[rr];
                const geo_vec3* v = &enu[idx];
                const int si = idx % TERRAIN_GRID;
                const int sj = idx / TERRAIN_GRID;
                const double slon = lw + (le - lw)
                                  * (double)si / (double)TERRAIN_GRID_CELLS;
                const double slat = ls + (ln - ls)
                                  * (double)sj / (double)TERRAIN_GRID_CELLS;
                double su, sv;
                terrain_uv(slon, slat, si, sj, uvb, &su, &sv);
                if (gmb_scene_vertex_n(v->x - org.x, v->z - org.z - g_terrain.skirt,
                                       v->y - org.y, su, sv,
                                       (double)nrm[(size_t)idx * 3u + 0],
                                       (double)nrm[(size_t)idx * 3u + 1],
                                       (double)nrm[(size_t)idx * 3u + 2])
                    != GMB_3D_OK)
                    return GMB_3D_E_NOMEM;
                vcount++;
            }
            {
                float* dband = terrain_detail_band();
                if (dband != NULL)
                {
                    const int base = gmb_3d_scene_geom()->obj[obj].first_vert + tile_vstart;
                    int q = 0;
                    for (int j = 0; j < TERRAIN_GRID; j++)
                        for (int i = 0; i < TERRAIN_GRID; i++)
                        {
                            int oi = 0, oj = 0;
                            if (terrain_group_owner(keys, n, root, r, k, slot, i, j, &oi, &oj) != slot)
                                continue;
                            const int kk = j * TERRAIN_GRID + i;
                            terrain_detail_set(dband, base + q, enu[kk].x, enu[kk].y);
                            q++;
                        }
                    for (int rr = 0; rr < nring; rr++)
                    {
                        const int idx = ring[rr];
                        terrain_detail_set(dband, base + q, enu[idx].x, enu[idx].y);
                        q++;
                    }
                }
            }
            if (terrain_emit_tile(k, ring, nring, tl->vidx, tl->ring_start) != GMB_3D_OK)
                return GMB_3D_E_NOMEM;
            tcount += tile_nt;
            const gmb_3d_scene_geom_t* g = gmb_3d_scene_geom();
            terrain_record_tile(slot, k, obj, org.x, org.z, org.y, terrain_tile_verts(), tile_nt,
                                g->obj[obj].first_vert + tile_vstart,
                                g->obj[obj].first_tri + tile_tstart, 1, tl->ring_start);
            memcpy(tl->h, own, sizeof own);
            terrain_shade_write(k, slot, tl->h);
        }
    }
    return GMB_3D_OK;
}

/* Ricostruisce la coda geometrica della scena: taglia alla base e accoda i tile
 * nell'ordine dato. Su errore la scena torna alla base (nessun tile a metà).
 * P10.4: i tile che restano si RICOPIANO dallo snapshot (nessun ricampionamento,
 * nessuna ricostruzione di una geometria che è già giusta). P11.3: i tile
 * adiacenti dello stesso passo formano un gruppo condiviso (un oggetto). */
int64_t terrain_rebuild(const terrain_key_t* keys, int n)
{
    if (n > GMB_3D_TERRAIN_TILE_SLOTS)
    {
        gmb_3d_set_error("SCENE TERRAIN: troppi tile residenti");
        return GMB_3D_E_ARG;
    }
    if (!g_terrain.have_base)
    {
        const gmb_3d_scene_geom_t* g = gmb_3d_scene_geom();
        g_terrain.base_nv = g->nv;
        g_terrain.base_nt = g->nt;
        g_terrain.base_nobj = g->nobj;
        g_terrain.have_base = 1;
    }
    if (!g_terrain.snap_stale) terrain_snapshot_take();
    gmb_3d_scene_truncate(g_terrain.base_nv, g_terrain.base_nt, g_terrain.base_nobj);
    const gmb_3d_scene_geom_t* g = gmb_3d_scene_geom();
    if (g->nv != g_terrain.base_nv || g->nt != g_terrain.base_nt
        || g->nobj != g_terrain.base_nobj)
    {
        /* `gmb_3d_scene_truncate` non taglia una scena con segmenti: ricostruire
         * accoderebbe una seconda copia dei tile. Errore esplicito, scena com'era. */
        gmb_3d_set_error("SCENE TERRAIN: la coda della scena non si puo' tagliare (SCENE LINE)");
        g_snap.n = 0;
        return GMB_3D_E_ARG;
    }
    memset(g_terrain.tile, 0, sizeof(g_terrain.tile));
    g_terrain.ntiles = 0;
    g_terrain.nresident = 0;
    int parent[GMB_3D_TERRAIN_TILE_SLOTS];
    for (int i = 0; i < n; i++) parent[i] = i;
    for (int i = 0; i < n; i++)
        for (int j = i + 1; j < n; j++)
            if (terrain_keys_adjacent(&keys[i], &keys[j]))
            {
                const int ri = terrain_uf_find(parent, i);
                const int rj = terrain_uf_find(parent, j);
                if (ri != rj) parent[rj] = ri;
            }
    unsigned char done[GMB_3D_TERRAIN_TILE_SLOTS];
    memset(done, 0, sizeof done);
    int grp[GMB_3D_TERRAIN_TILE_SLOTS];
    int64_t rc = GMB_3D_OK;
    for (int i = 0; i < n && rc == GMB_3D_OK; i++)
    {
        if (done[i]) continue;
        const int r = terrain_uf_find(parent, i);
        int m = 0;
        for (int j = i; j < n; j++)
            if (!done[j] && terrain_uf_find(parent, j) == r)
            {
                done[j] = 1;
                grp[m++] = j;
            }
        if (m == 1)
        {
            const int from = terrain_snapshot_find(&keys[i]);
            rc = from >= 0 ? terrain_copy_tile(i, &keys[i], from)
                           : terrain_build_tile(i, &keys[i]);
        }
        else
        {
            rc = terrain_emit_group(keys, n, parent, r, grp, m);
        }
        for (int t = 0; t < m; t++) g_terrain.resident[grp[t]] = keys[grp[t]];
    }
    if (rc == GMB_3D_OK) rc = terrain_water_append();   /* P11.5: piano d'acqua in coda */
    if (rc != GMB_3D_OK)
    {
        gmb_3d_scene_truncate(g_terrain.base_nv, g_terrain.base_nt, g_terrain.base_nobj);
        memset(g_terrain.tile, 0, sizeof(g_terrain.tile));
        g_terrain.ntiles = 0;
        g_terrain.nresident = 0;
        g_snap.n = 0;
        return rc;
    }
    g_terrain.nresident = n;
    g_terrain.ntiles = n;
    g_terrain.built_verts = terrain_tile_verts();
    g_terrain.dirty = 0;
    g_terrain.snap_stale = 0;
    g_snap.n = 0;
    g_snap.ntiles = 0;
    gmb_3d_set_error("");
    return GMB_3D_OK;
}
