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

/* Il campo e' valido quando ha una griglia >= 2x2 e un buffer di quote. */
static int terrain_ok(const geo_terrain_field *f)
{
    return f && f->z && f->n >= 2;
}

/* Nodo (i, j) valido: 0 = si', -1 = no. */
static int terrain_node_ok(const geo_terrain_field *f, int i, int j)
{
    return (i >= 0 && j >= 0 && i < f->n && j < f->n) ? 0 : -1;
}

/* Arrotonda il parametro di griglia a un nodo quando ci si e' a meno di 1e-12:
 * la coordinata di un nodo ricavata a ritroso (min + k*passo) puo' cadere a
 * 1e-16 da un intero, e un bordo fra due tile che dista 1e-16 da un nodo
 * prenderebbe i pesi della cella sbagliata. Sotto la soglia il nodo vale
 * ESATTAMENTE il suo valore, cosi' T-SEAM-EXACT e' vera per costruzione. Il
 * risultato e' sempre in [0, n-1]: il chiamante ha gia' verificato l'extent,
 * e con t in [0, n-1] l'arrotondamento non puo' uscirne. */
static double terrain_snap(double t)
{
    double r = floor(t + 0.5);
    return (fabs(t - r) < 1e-12) ? r : t;
}

/* Nodo (i, j) -> (lon, lat) e quota: la formula dell'header in un posto solo. */
static void terrain_node_at(const geo_terrain_field *f, int i, int j,
                            double *lon, double *lat, double *z)
{
    double k = (double)(f->n - 1);
    size_t at = (size_t)j * (size_t)f->n + (size_t)i;
    *lon = f->min_lon + (f->max_lon - f->min_lon) * (double)i / k;
    *lat = f->min_lat + (f->max_lat - f->min_lat) * (double)j / k;
    *z = f->z[at];
}

/* (lon, lat, quota) -> ENU ancorato a (lon0, lat0, alt0). L'unica catena di
 * conversione del file: nodo e punto passano di qui, quindi non possono
 * divergere. */
static int terrain_to_enu(double lon0, double lat0, double alt0,
                          double lon, double lat, double z, geo_vec3 *out)
{
    geo_frame fr;
    geo_vec3 p;
    if (geo_enu_frame(geo_ellipsoid_wgs84(), lon0, lat0, alt0, &fr) != 0) return -1;
    if (geo_geodetic_to_ecef(geo_ellipsoid_wgs84(), lon, lat, z, &p) != 0) return -1;
    return geo_ecef_to_enu(&fr, &p, out);
}

geo_terrain_field *geo_terrain_new(int n, double min_lon, double min_lat,
                                   double max_lon, double max_lat)
{
    geo_terrain_field *f;
    if (n < 2 || n > GEO_TERRAIN_MAX_NODES) return NULL;
    if (!(max_lon > min_lon) || !(max_lat > min_lat)) return NULL;
    f = (geo_terrain_field *)calloc(1, sizeof(*f));
    if (!f) return NULL;
    f->z = (double *)calloc((size_t)n * (size_t)n, sizeof(double));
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
    return terrain_ok(f) ? f->n : 0;
}

int geo_terrain_get_node(const geo_terrain_field *f, int i, int j, double *z)
{
    if (!terrain_ok(f) || !z || terrain_node_ok(f, i, j) != 0) return -1;
    *z = f->z[(size_t)j * (size_t)f->n + (size_t)i];
    return 0;
}

int geo_terrain_set_node(geo_terrain_field *f, int i, int j, double z)
{
    if (!terrain_ok(f) || terrain_node_ok(f, i, j) != 0) return -1;
    f->z[(size_t)j * (size_t)f->n + (size_t)i] = z;
    return 0;
}

int geo_terrain_load(geo_terrain_field *f, const double *z)
{
    if (!terrain_ok(f) || !z) return -1;
    memcpy(f->z, z, (size_t)f->n * (size_t)f->n * sizeof(double));
    return 0;
}

/* Bilineare sui quattro nodi della cella. Un punto sull'ultimo bordo
 * (lon == max_lon o lat == max_lat) cade nell'ultima cella con peso 1
 * sull'ultimo nodo: nessun accesso fuori dall'array, nessun caso speciale. */
int geo_terrain_sample(const geo_terrain_field *f, double lon, double lat, double *z)
{
    int n, i0, j0;
    double fx, fy, u, v;
    if (!terrain_ok(f) || !z) return 0;
    if (!(lon >= f->min_lon && lon <= f->max_lon)) return 0;
    if (!(lat >= f->min_lat && lat <= f->max_lat)) return 0;
    n = f->n;
    fx = terrain_snap((lon - f->min_lon) / (f->max_lon - f->min_lon) * (double)(n - 1));
    fy = terrain_snap((lat - f->min_lat) / (f->max_lat - f->min_lat) * (double)(n - 1));
    i0 = (int)fx;
    j0 = (int)fy;
    if (i0 > n - 2) i0 = n - 2;
    if (j0 > n - 2) j0 = n - 2;
    u = fx - (double)i0;
    v = fy - (double)j0;
    *z = (1.0 - u) * (1.0 - v) * f->z[(size_t)j0 * (size_t)n + (size_t)i0]
       + u * (1.0 - v) * f->z[(size_t)j0 * (size_t)n + (size_t)(i0 + 1)]
       + (1.0 - u) * v * f->z[(size_t)(j0 + 1) * (size_t)n + (size_t)i0]
       + u * v * f->z[(size_t)(j0 + 1) * (size_t)n + (size_t)(i0 + 1)];
    return 1;
}

int geo_terrain_node_enu(const geo_terrain_field *f,
                         double lon0, double lat0, double alt0,
                         int i, int j, geo_vec3 *out)
{
    double lon, lat, z;
    if (!terrain_ok(f) || !out || terrain_node_ok(f, i, j) != 0) return -1;
    terrain_node_at(f, i, j, &lon, &lat, &z);
    return terrain_to_enu(lon0, lat0, alt0, lon, lat, z, out);
}

int geo_terrain_point_enu(const geo_terrain_field *f,
                          double lon0, double lat0, double alt0,
                          double lon, double lat, geo_vec3 *out)
{
    double z;
    if (!terrain_ok(f) || !out) return -1;
    if (!geo_terrain_sample(f, lon, lat, &z)) return -1;
    return terrain_to_enu(lon0, lat0, alt0, lon, lat, z, out);
}
