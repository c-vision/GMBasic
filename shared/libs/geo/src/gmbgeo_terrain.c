/* SPDX-License-Identifier: LicenseRef-PUL-1.1
 * Copyright (c) 2026 Gaetano Minardi. Tutti i diritti riservati.
 * Licenza: Personal Use License (PUL) v1.1.
 *
 * gmbgeo_terrain.c — gmbgeo: campo di altezza in memoria, quota bilineare e
 * ancoraggio ENU dei nodi. C99 + libm.
 *
 * Nessuno stato globale: il campo e' un oggetto che il chiamante possiede. Le
 * sole dipendenze sono l'ellissoide WGS84 e le sue conversioni (stesso pacchetto),
 * cosi' il vertice di un tile e la quota letta da `geo_terrain_sample` vengono
 * dalla STESSA geodesia: due implementazioni diverse darebbero due terreni.
 */
#include "gmbgeo_terrain.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

/* Un nodo deve valere ESATTAMENTE il suo valore. Il parametro di griglia nasce
 * da una divisione (lon - min) / passo: chiedendo un nodo con la coordinata
 * ricavata a ritroso (min + k*passo) il risultato puo' cadere a 1e-16 da un
 * intero, e con un rilievo di 1000 m l'errore sulla quota sarebbe ~1e-13 m ma
 * quello sulla POSIZIONE del bordo fra due tile non sarebbe nullo. Qui si
 * arrotonda al nodo quando la distanza e' sotto 1e-12 (cioe' ~1e-12 di cella:
 * molto sotto il pixel di qualunque sorgente), cosi' il bordo e' identico al bit
 * e l'invariante T-SEAM-EXACT del piano P10 e' vera per costruzione. */
static double terrain_snap(double t, int n)
{
    double r = floor(t + 0.5);
    if (r < 0.0) r = 0.0;
    if (r > (double)(n - 1)) r = (double)(n - 1);
    return (fabs(t - r) < 1e-12) ? r : t;
}

geo_terrain_field *geo_terrain_new(int n, double min_lon, double min_lat,
                                   double max_lon, double max_lat)
{
    geo_terrain_field *f;
    size_t cells;
    if (n < 2 || n > GEO_TERRAIN_MAX_NODES) return NULL;
    if (!(max_lon > min_lon) || !(max_lat > min_lat)) return NULL;
    cells = (size_t)n * (size_t)n;
    f = (geo_terrain_field *)calloc(1, sizeof(*f));
    if (!f) return NULL;
    f->z = (double *)calloc(cells, sizeof(double));
    if (!f->z) { free(f); return NULL; }
    f->n = n;
    f->min_lon = min_lon;
    f->min_lat = min_lat;
    f->max_lon = max_lon;
    f->max_lat = max_lat;
    return f;
}

void geo_terrain_free(geo_terrain_field *f)
{
    if (!f) return;
    free(f->z);
    free(f);
}

int geo_terrain_nodes(const geo_terrain_field *f)
{
    return (f && f->z) ? f->n : 0;
}

int geo_terrain_get_node(const geo_terrain_field *f, int i, int j, double *z)
{
    if (!f || !f->z || !z) return -1;
    if (i < 0 || j < 0 || i >= f->n || j >= f->n) return -1;
    *z = f->z[(size_t)j * (size_t)f->n + (size_t)i];
    return 0;
}

int geo_terrain_set_node(geo_terrain_field *f, int i, int j, double z)
{
    if (!f || !f->z) return -1;
    if (i < 0 || j < 0 || i >= f->n || j >= f->n) return -1;
    f->z[(size_t)j * (size_t)f->n + (size_t)i] = z;
    return 0;
}

int geo_terrain_load(geo_terrain_field *f, const double *z)
{
    if (!f || !f->z || !z) return -1;
    memcpy(f->z, z, (size_t)f->n * (size_t)f->n * sizeof(double));
    return 0;
}

/* Bilineare sui quattro nodi della cella. Il bordo (lon == max_lon oppure
 * lat == max_lat) cade nell'ultima cella con peso 1 sull'ultimo nodo: nessun
 * accesso fuori dall'array, nessun caso speciale da ricordare. */
int geo_terrain_sample(const geo_terrain_field *f, double lon, double lat, double *z)
{
    int n, i0, j0;
    double fx, fy, u, v, z00, z10, z01, z11;
    if (!f || !f->z || !z) return 0;
    if (lon < f->min_lon || lon > f->max_lon) return 0;
    if (lat < f->min_lat || lat > f->max_lat) return 0;
    n = f->n;
    fx = terrain_snap((lon - f->min_lon) / (f->max_lon - f->min_lon) * (double)(n - 1), n);
    fy = terrain_snap((lat - f->min_lat) / (f->max_lat - f->min_lat) * (double)(n - 1), n);
    i0 = (int)fx;
    j0 = (int)fy;
    if (i0 > n - 2) i0 = n - 2;
    if (j0 > n - 2) j0 = n - 2;
    if (i0 < 0) i0 = 0;
    if (j0 < 0) j0 = 0;
    u = fx - (double)i0;
    v = fy - (double)j0;
    z00 = f->z[(size_t)j0 * (size_t)n + (size_t)i0];
    z10 = f->z[(size_t)j0 * (size_t)n + (size_t)(i0 + 1)];
    z01 = f->z[(size_t)(j0 + 1) * (size_t)n + (size_t)i0];
    z11 = f->z[(size_t)(j0 + 1) * (size_t)n + (size_t)(i0 + 1)];
    *z = (1.0 - u) * (1.0 - v) * z00 + u * (1.0 - v) * z10
       + (1.0 - u) * v * z01 + u * v * z11;
    return 1;
}

/* Coordinate geografiche del nodo (i, j): la stessa formula documentata
 * nell'header, in un posto solo. */
static void terrain_node_lonlat(const geo_terrain_field *f, int i, int j,
                                double *lon, double *lat)
{
    double k = (double)(f->n - 1);
    *lon = f->min_lon + (f->max_lon - f->min_lon) * (double)i / k;
    *lat = f->min_lat + (f->max_lat - f->min_lat) * (double)j / k;
}

int geo_terrain_node_enu(const geo_terrain_field *f,
                         double lon0, double lat0, double alt0,
                         int i, int j, geo_vec3 *out)
{
    geo_frame fr;
    geo_vec3 p;
    double lon, lat;
    if (!f || !f->z || !out) return -1;
    if (i < 0 || j < 0 || i >= f->n || j >= f->n) return -1;
    terrain_node_lonlat(f, i, j, &lon, &lat);
    if (geo_enu_frame(geo_ellipsoid_wgs84(), lon0, lat0, alt0, &fr) != 0) return -1;
    if (geo_geodetic_to_ecef(geo_ellipsoid_wgs84(), lon, lat,
                             f->z[(size_t)j * (size_t)f->n + (size_t)i], &p) != 0) return -1;
    if (geo_ecef_to_enu(&fr, &p, out) != 0) return -1;
    return 0;
}

int geo_terrain_point_enu(const geo_terrain_field *f,
                          double lon0, double lat0, double alt0,
                          double lon, double lat, geo_vec3 *out)
{
    geo_frame fr;
    geo_vec3 p;
    double z;
    if (!f || !f->z || !out) return -1;
    if (!geo_terrain_sample(f, lon, lat, &z)) return -1;
    if (geo_enu_frame(geo_ellipsoid_wgs84(), lon0, lat0, alt0, &fr) != 0) return -1;
    if (geo_geodetic_to_ecef(geo_ellipsoid_wgs84(), lon, lat, z, &p) != 0) return -1;
    if (geo_ecef_to_enu(&fr, &p, out) != 0) return -1;
    return 0;
}
