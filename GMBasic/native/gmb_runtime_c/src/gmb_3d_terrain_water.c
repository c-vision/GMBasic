/* gmb_3d_terrain_water.c — P11.5: acqua sul terreno (piano + onda deterministica).
 *
 * Perché un file a parte: la regola del piano (§P11) chiede che l'acqua stia in
 * un blocco suo, senza un rasterizzatore nuovo. Il piano è un oggetto mesh
 * normale della scena, accodato DOPO i tile (la coda del terreno): 33×33 nodi
 * sull'extent del campo, due triangoli per cella, texture di 128×1 colonne che
 * va dal colore chiaro (riva, poca profondità) al colore scuro (fondo). Il
 * colore per vertice è la profondità (quota acqua − quota del campo) letta
 * dalla UV. L'onda è una somma di due sinusoidi in funzione del tempo di scena
 * (`SCENE TIME`): `gmb_3d_terrain_water_tick` riscrive in place la quota dei
 * vertici e le normali a ogni RENDER, senza allocazioni. Con lo stesso tempo il
 * frame è bit-identico; cambiando tempo cambia.
 *
 * Lo stato vive in `g_terrain` (`gmb_3d_terrain_internal.h`); qui stanno il
 * comando, la costruzione del piano, l'aggiornamento dell'onda e il rilascio
 * dello slot della texture. `SCENE TERRAIN WATER z [, colore]` accende l'acqua,
 * `WATER 0` la spegne; `SCENE RESET` e `TERRAIN RESET`/`GRID` la spengono.
 */
#include "gmb_3d_terrain_internal.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define WATER_COLOR_DEFAULT 0x2E6FA8
#define WATER_TEX_W 128
#define WATER_GRID TERRAIN_GRID
#define WATER_NODES (WATER_GRID * WATER_GRID)
#define WATER_NORMALS_PI 3.14159265358979

/* Onda deterministica: due sinusoidi in metri sul piano ENU assoluto (est,
 * nord) e sul tempo di scena in secondi. Ampiezza 6 m complessivi, lunghezze
 * d'onda ~125-180 m. */
static double water_wave(double x, double z, double t)
{
    return 4.0 * sin(0.035 * x + 0.02 * z + 1.5 * t)
         + 2.0 * sin(0.05 * x - 0.04 * z - 2.3 * t);
}

/* Normale della superficie dell'onda nel punto (derivate analitiche), in
 * coordinate di scena: x est, y alto, z nord. */
static void water_wave_normal(double x, double z, double t, float out[3])
{
    const double c1 = cos(0.035 * x + 0.02 * z + 1.5 * t);
    const double c2 = cos(0.05 * x - 0.04 * z - 2.3 * t);
    const double dx = 4.0 * 0.035 * c1 + 2.0 * 0.05 * c2;
    const double dz = 4.0 * 0.02 * c1 - 2.0 * 0.04 * c2;
    double nx = -dx, ny = 1.0, nz = -dz;
    const double len = sqrt(nx * nx + ny * ny + nz * nz);
    if (len > 1e-12)
    {
        nx /= len; ny /= len; nz /= len;
    }
    else
    {
        nx = 0.0; ny = 1.0; nz = 0.0;
    }
    out[0] = (float)nx;
    out[1] = (float)ny;
    out[2] = (float)nz;
}

/* Rilascio dello slot del banco texture dell'acqua (chiamato da RESET/CLEAR,
 * TERRAIN RESET/GRID e da WATER 0). */
void terrain_water_release(void)
{
    if (g_terrain.water_slot > 0)
        gmb_3d_scene_release_texture_slot(g_terrain.water_slot);
    g_terrain.water_slot = 0;
    g_terrain.water_obj = -1;
}

void gmb_3d_terrain_water_reset(void)
{
    terrain_water_release();
    g_terrain.water_on = 0;
}

/* Texture 128×1 del colore per profondità: u = 0 riva (chiara), u = 1 fondo
 * (scura). Tutto in aritmetica intera, così i colori sono identici su ogni
 * gamba. Prende possesso del buffer tramite il banco texture. */
static int water_make_texture(int slot, int color)
{
    unsigned char* px = (unsigned char*)malloc((size_t)WATER_TEX_W * 4u);
    if (px == NULL)
    {
        gmb_3d_set_error("SCENE TERRAIN WATER: memoria esaurita per la texture");
        return GMB_3D_E_NOMEM;
    }
    const int r = (color >> 16) & 255;
    const int gr = (color >> 8) & 255;
    const int b = color & 255;
    /* Riva: base schiarita verso l'azzurro chiaro (205, 235, 255).
     * Fondo: base scurita verso il blu profondo (6, 32, 64). */
    const int sr = (r * 45 + 205 * 55) / 100;
    const int sg = (gr * 45 + 235 * 55) / 100;
    const int sb = (b * 45 + 255 * 55) / 100;
    const int dr = (r * 55 + 6 * 45) / 100;
    const int dg = (gr * 55 + 32 * 45) / 100;
    const int db = (b * 55 + 64 * 45) / 100;
    for (int i = 0; i < WATER_TEX_W; i++)
    {
        const int cr = sr + ((dr - sr) * i) / (WATER_TEX_W - 1);
        const int cg = sg + ((dg - sg) * i) / (WATER_TEX_W - 1);
        const int cb = sb + ((db - sb) * i) / (WATER_TEX_W - 1);
        px[(size_t)i * 4u + 0] = (unsigned char)(cr < 0 ? 0 : (cr > 255 ? 255 : cr));
        px[(size_t)i * 4u + 1] = (unsigned char)(cg < 0 ? 0 : (cg > 255 ? 255 : cg));
        px[(size_t)i * 4u + 2] = (unsigned char)(cb < 0 ? 0 : (cb > 255 ? 255 : cb));
        px[(size_t)i * 4u + 3] = 255;
    }
    if (gmb_3d_scene_set_slot_texture(slot, px, WATER_TEX_W, 1) != GMB_3D_OK)
    {
        free(px);
        gmb_3d_set_error("SCENE TERRAIN WATER: slot texture non installato");
        return GMB_3D_E_ARG;
    }
    return GMB_3D_OK;
}

/* `SCENE TERRAIN WATER z [, colore]`: quota dell'acqua e colore base (0xRRGGBB).
 * `WATER 0` la spegne; la quota deve stare dentro il rilievo del campo (zmin..
 * zmax stretti), altrimenti l'errore è BASIC catturabile. */
int64_t gmb_scene_terrain_water(double z, int64_t color)
{
    if (!isfinite(z))
    {
        gmb_3d_set_error("SCENE TERRAIN WATER: quota non finita");
        return GMB_3D_E_ARG;
    }
    if (color < 0) color = WATER_COLOR_DEFAULT;
    else if (color > 0xFFFFFF)
    {
        gmb_3d_set_error("SCENE TERRAIN WATER: colore tra 0 e 16777215");
        return GMB_3D_E_ARG;
    }
    if (z == 0.0)
    {
        if (g_terrain.water_on || g_terrain.water_slot > 0)
        {
            gmb_3d_terrain_water_reset();
            g_terrain.dirty = 1;
        }
        gmb_3d_set_error("");
        return GMB_3D_OK;
    }
    if (g_terrain.field == NULL)
    {
        gmb_3d_set_error("SCENE TERRAIN WATER: serve un campo (SCENE TERRAIN GRID prima)");
        return GMB_3D_E_ARG;
    }
    if (!(g_terrain.zmax > g_terrain.zmin && z > g_terrain.zmin && z < g_terrain.zmax))
    {
        char msg[128];
        snprintf(msg, sizeof msg,
                 "SCENE TERRAIN WATER: quota fuori dal rilievo (%.3f..%.3f)",
                 g_terrain.zmin, g_terrain.zmax);
        gmb_3d_set_error(msg);
        return GMB_3D_E_ARG;
    }
    if (g_terrain.water_on && g_terrain.water_level == z
        && g_terrain.water_color == (int)color && g_terrain.water_slot > 0)
    {
        gmb_3d_set_error("");
        return GMB_3D_OK;
    }
    int slot = g_terrain.water_slot;
    if (slot <= 0)
    {
        slot = gmb_3d_scene_alloc_texture_slot_other();
        if (slot <= 0)
        {
            gmb_3d_set_error("SCENE TERRAIN WATER: nessuno slot libero nel banco texture");
            return GMB_3D_E_ARG;
        }
    }
    const int trc = water_make_texture(slot, (int)color);
    if (trc != GMB_3D_OK)
    {
        if (g_terrain.water_slot <= 0) slot = 0;   /* niente installato */
        return trc;
    }
    g_terrain.water_slot = slot;
    g_terrain.water_on = 1;
    g_terrain.water_level = z;
    g_terrain.water_color = (int)color;
    g_terrain.dirty = 1;
    gmb_3d_set_error("");
    return GMB_3D_OK;
}

/* Costruisce il piano d'acqua e lo accoda alla scena (dopo i tile). Chiamata
 * da `terrain_rebuild`. 33×33 nodi sull'extent del campo alla quota dell'acqua,
 * più l'onda al tempo di scena corrente. */
int terrain_water_append(void)
{
    if (!g_terrain.water_on) return GMB_3D_OK;
    if (g_terrain.field == NULL || g_terrain.water_slot <= 0) return GMB_3D_OK;
    const geo_terrain_field* f = g_terrain.field;
    const double lon_w = f->min_lon, lon_e = f->max_lon;
    const double lat_s = f->min_lat, lat_n = f->max_lat;
    if (!(lon_e > lon_w) || !(lat_n > lat_s)) return GMB_3D_E_ARG;

    geo_vec3 org;
    if (terrain_enu(&g_terrain.frame, (lon_w + lon_e) * 0.5,
                    (lat_s + lat_n) * 0.5, 0.0, &org) != 0)
    {
        gmb_3d_set_error("SCENE TERRAIN WATER: quota non calcolata");
        return GMB_3D_E_ARG;
    }
    if (gmb_scene_object_flags(255, 255, 255, 0, 255) != GMB_3D_OK)
        return GMB_3D_E_NOMEM;
    const int obj = gmb_3d_scene_geom()->nobj - 1;
    const double maxd_depth = g_terrain.water_level - g_terrain.zmin;
    const double t = gmb_scene_time_now();

    for (int j = 0; j < WATER_GRID; j++)
    {
        const double lat = lat_s + (lat_n - lat_s)
                         * (double)j / (double)TERRAIN_GRID_CELLS;
        for (int i = 0; i < WATER_GRID; i++)
        {
            const int kk = j * WATER_GRID + i;
            const double lon = lon_w + (lon_e - lon_w)
                             * (double)i / (double)TERRAIN_GRID_CELLS;
            geo_vec3 v;
            if (terrain_enu(&g_terrain.frame, lon, lat, g_terrain.water_level, &v) != 0)
            {
                gmb_3d_set_error("SCENE TERRAIN WATER: quota non calcolata");
                return GMB_3D_E_ARG;
            }
            g_terrain.water_e[kk] = v.x;
            g_terrain.water_n[kk] = v.y;
            g_terrain.water_alt[kk] = v.z - org.z;
            g_terrain.water_lx[kk] = (float)(v.x - org.x);
            g_terrain.water_lz[kk] = (float)(v.y - org.y);
            const double tz = gmb_scene_terrain_z(lon, lat);
            double depth = g_terrain.water_level - tz;
            if (depth < 0.0) depth = 0.0;
            double u = maxd_depth > 1e-9 ? depth / maxd_depth : 0.0;
            if (u < 0.0) u = 0.0;
            if (u > 1.0) u = 1.0;
            /* Il campionatore ripete la texture con wrap: mappare 0..1 dentro
             * i centri del primo e dell'ultimo texel evita che u = 1 torni a 0. */
            u *= (double)(WATER_TEX_W - 1) / (double)WATER_TEX_W;
            float nrm[3];
            water_wave_normal(v.x, v.y, t, nrm);
            const double wave = water_wave(v.x, v.y, t);
            if (gmb_scene_vertex_n((double)g_terrain.water_lx[kk],
                                   (double)g_terrain.water_alt[kk] + wave,
                                   (double)g_terrain.water_lz[kk],
                                   u, 0.0,
                                   (double)nrm[0], (double)nrm[1], (double)nrm[2])
                != GMB_3D_OK)
                return GMB_3D_E_NOMEM;
        }
    }
    for (int j = 0; j < TERRAIN_GRID_CELLS; j++)
        for (int i = 0; i < TERRAIN_GRID_CELLS; i++)
        {
            const int a = j * WATER_GRID + i;
            const int b = (j + 1) * WATER_GRID + i;
            const int cc = (j + 1) * WATER_GRID + i + 1;
            const int d = j * WATER_GRID + i + 1;
            if (gmb_3d_scene_push_triangle(a, b, cc) != GMB_3D_OK
                || gmb_3d_scene_push_triangle(a, cc, d) != GMB_3D_OK)
                return GMB_3D_E_NOMEM;
        }
    if (gmb_scene_objpos(org.x, org.z, org.y, 0.0) != GMB_3D_OK)
        return GMB_3D_E_ARG;
    if (gmb_3d_scene_obj_texture(obj, g_terrain.water_slot) != GMB_3D_OK)
    {
        gmb_3d_set_error("SCENE TERRAIN WATER: texture non assegnata");
        return GMB_3D_E_ARG;
    }
    g_terrain.water_obj = obj;
    g_terrain.water_nv = WATER_NODES;
    g_terrain.water_ox = (float)org.x;
    g_terrain.water_oy = (float)org.z;
    g_terrain.water_oz = (float)org.y;
    return GMB_3D_OK;
}

/* Onda e normali al tempo di scena corrente: riscrive IN PLACE i vertici del
 * piano e il suo AABB. Nessuna allocazione; chiamata da RENDER dopo la
 * selezione del terreno e il campionamento delle piste. */
void gmb_3d_terrain_water_tick(void)
{
    if (!g_terrain.water_on || g_terrain.water_obj < 0) return;
    gmb_3d_scene_geom_t* g = gmb_3d_scene_geom();
    if (g_terrain.water_obj >= g->nobj) return;
    gmb_scene_obj_t* ob = &g->obj[g_terrain.water_obj];
    if (ob->nvert != g_terrain.water_nv || g->nrm == NULL) return;
    if (ob->first_vert < 0 || ob->first_vert + ob->nvert > g->nv) return;
    const double t = gmb_scene_time_now();
    float* p = g->pos + (size_t)ob->first_vert * 3u;
    float* q = g->nrm + (size_t)ob->first_vert * 3u;
    for (int k = 0; k < WATER_NODES; k++)
    {
        const double wave = water_wave(g_terrain.water_e[k], g_terrain.water_n[k], t);
        p[(size_t)k * 3u + 1] = (float)(g_terrain.water_alt[k] + wave);
        float nrm[3];
        water_wave_normal(g_terrain.water_e[k], g_terrain.water_n[k], t, nrm);
        q[(size_t)k * 3u + 0] = nrm[0];
        q[(size_t)k * 3u + 1] = nrm[1];
        q[(size_t)k * 3u + 2] = nrm[2];
    }
    float bmin[3], bmax[3];
    for (int k = 0; k < ob->nvert; k++)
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
    memcpy(ob->bmin, bmin, sizeof bmin);
    memcpy(ob->bmax, bmax, sizeof bmax);
}
