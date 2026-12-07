/* SPDX-License-Identifier: LicenseRef-PUL-1.1
 * Copyright (c) 2026 Gaetano Minardi. Tutti i diritti riservati.
 * Licenza: Personal Use License (PUL) v1.1.
 *
 * gmbgeo_tile.c — gmbgeo: quadtree dei tile (TileKey/Profile). C99 + libm.
 *
 * Griglia quadrata 2^lod x 2^lod sull'extent del profilo; y cresce verso sud
 * (origine in alto a sinistra), come osgEarth e i tile XYZ. Nessuno stato:
 * ogni funzione riceve il profilo che le serve.
 */
#include "gmbgeo_tile.h"

#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define GEO_TILE_DEG (M_PI / 180.0)
#define GEO_TILE_PX  256            /* lato del tile in pixel (Web Mercator standard) */
#define GEO_TILE_MAX 22             /* 2^22 tile per lato: ~19 m/px geodetici */
#define GEO_TILE_R   6378137.0      /* raggio equatoriale WGS84 (risoluzione Mercatore) */

/* Latitudine di taglio del Web Mercator: atan(sinh(pi)) in gradi. */
#define GEO_TILE_MERC_LAT 85.05112877980659

void geo_profile_wgs84_geodetic(geo_profile* p)
{
    if (!p) return;
    p->extent.min_x = -180.0;
    p->extent.min_y = -90.0;
    p->extent.max_x = 180.0;
    p->extent.max_y = 90.0;
    p->tile_size = GEO_TILE_PX;
    p->max_level = GEO_TILE_MAX;
    p->is_geodetic = 1;
}

void geo_profile_web_mercator(geo_profile* p)
{
    if (!p) return;
    p->extent.min_x = -180.0;
    p->extent.min_y = -GEO_TILE_MERC_LAT;
    p->extent.max_x = 180.0;
    p->extent.max_y = GEO_TILE_MERC_LAT;
    p->tile_size = GEO_TILE_PX;
    p->max_level = GEO_TILE_MAX;
    p->is_geodetic = 0;
}

int geo_tile_num_tiles(const geo_profile* p, int lod)
{
    if (!p || lod < 0 || lod > p->max_level) return 0;
    return 1 << lod;
}

int geo_tile_key_valid(const geo_profile* p, const geo_tile_key* k)
{
    int n;
    if (!p || !k || k->lod < 0 || k->lod > p->max_level) return 0;
    n = 1 << k->lod;
    return k->x >= 0 && k->x < n && k->y >= 0 && k->y < n;
}

int geo_tile_child(const geo_tile_key* k, int quadrant, geo_tile_key* out)
{
    if (!k || !out || quadrant < 0 || quadrant > 3 || k->lod < 0) return 0;
    if (k->lod >= 30) return 0;
    out->lod = k->lod + 1;
    out->x = k->x * 2 + (quadrant & 1);
    out->y = k->y * 2 + ((quadrant >> 1) & 1);
    return 1;
}

int geo_tile_parent(const geo_tile_key* k, geo_tile_key* out)
{
    if (!k || !out || k->lod <= 0) return 0;
    out->lod = k->lod - 1;
    out->x = k->x / 2;
    out->y = k->y / 2;
    return 1;
}

int geo_tile_neighbor(const geo_profile* p, const geo_tile_key* k, int dx, int dy,
                      geo_tile_key* out)
{
    geo_tile_key n;
    if (!p || !k || !out || !geo_tile_key_valid(p, k)) return 0;
    n.lod = k->lod;
    n.x = k->x + dx;
    n.y = k->y + dy;
    if (!geo_tile_key_valid(p, &n)) return 0;
    *out = n;
    return 1;
}

int geo_tile_get_extent(const geo_profile* p, const geo_tile_key* k, geo_tile_extent* out)
{
    int n;
    double tw, th;
    if (!p || !k || !out || !geo_tile_key_valid(p, k)) return 0;
    n = 1 << k->lod;
    tw = (p->extent.max_x - p->extent.min_x) / (double)n;
    th = (p->extent.max_y - p->extent.min_y) / (double)n;

    out->min_x = p->extent.min_x + (double)k->x * tw;
    out->max_x = out->min_x + tw;
    out->max_y = p->extent.max_y - (double)k->y * th;
    out->min_y = out->max_y - th;

    /* Bordo est/sud: si chiude esattamente sull'extent del profilo (nessun residuo
     * di arrotondamento fra l'ultimo tile e il bordo). */
    if (k->x == n - 1) out->max_x = p->extent.max_x;
    if (k->y == n - 1) out->min_y = p->extent.min_y;
    return 1;
}

double geo_tile_get_map_resolution(const geo_profile* p, const geo_tile_key* k)
{
    geo_tile_extent e;
    double w;
    if (!p || !k || !geo_tile_get_extent(p, k, &e)) return 0.0;
    w = e.max_x - e.min_x;                       /* gradi di longitudine del tile */
    if (!p->is_geodetic) w = GEO_TILE_R * (w * GEO_TILE_DEG);  /* metri all'equatore */
    return w / (double)p->tile_size;
}
