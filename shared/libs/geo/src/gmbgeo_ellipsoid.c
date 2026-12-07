/* SPDX-License-Identifier: LicenseRef-PUL-1.1
 * Copyright (c) 2026 Gaetano Minardi. Tutti i diritti riservati.
 * Licenza: Personal Use License (PUL) v1.1.
 *
 * gmbgeo_ellipsoid.c — gmbgeo: ellissoide di riferimento, geodetiche ↔ ECEF,
 * frame locale ENU. Self-contained (C99 + libm).
 *
 * Semantica (non l'espressione) dei concetti omonimi di osgEarth
 * (`Ellipsoid`, `GeoPoint::createFromECEF`, `GeoMath::ecefToEnu`): qui non c'e'
 * OpenSceneGraph, solo le formule chiuse. Riferimento: NIMA TR8350.2, WGS84.
 */
#include "gmbgeo_ellipsoid.h"

#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define GEO_DEG   (M_PI / 180.0)
#define GEO_RAD   (180.0 / M_PI)
#define GEO_EPS_P 1e-9      /* raggio cilindrico sotto il quale siamo su un polo */

/* WGS84: semiasse maggiore e schiacciamento inverso (NIMA TR8350.2, §3.2). */
#define GEO_WGS84_A     6378137.0
#define GEO_WGS84_INVF  298.257223563

void geo_ellipsoid_init(geo_ellipsoid* e, double a, double inv_flattening)
{
    if (!e) return;
    e->a = a;
    e->f = 1.0 / inv_flattening;
    e->b = a * (1.0 - e->f);
    e->e2 = e->f * (2.0 - e->f);
}

const geo_ellipsoid* geo_ellipsoid_wgs84(void)
{
    /* Costruito una volta, sola lettura: nessuno stato modificabile nel processo. */
    static geo_ellipsoid wgs84;
    static int ready = 0;
    if (!ready) {
        geo_ellipsoid_init(&wgs84, GEO_WGS84_A, GEO_WGS84_INVF);
        ready = 1;
    }
    return &wgs84;
}

int geo_geodetic_to_ecef(const geo_ellipsoid* e, double lon_deg, double lat_deg,
                         double alt, geo_vec3* out)
{
    double lon, lat, sl, cl, n;
    if (!e || !out) return -1;
    lon = lon_deg * GEO_DEG;
    lat = lat_deg * GEO_DEG;
    sl = sin(lat);
    cl = cos(lat);
    /* Raggio di curvatura nel primo verticale. */
    n = e->a / sqrt(1.0 - e->e2 * sl * sl);
    out->x = (n + alt) * cl * cos(lon);
    out->y = (n + alt) * cl * sin(lon);
    out->z = (n * (1.0 - e->e2) + alt) * sl;
    return 0;
}

int geo_ecef_to_geodetic(const geo_ellipsoid* e, const geo_vec3* p,
                         double* lon_deg, double* lat_deg, double* alt)
{
    double x, y, z, r, lon, lat, sl, cl, n, h;
    int i;
    if (!e || !p || !lon_deg || !lat_deg || !alt) return -1;

    x = p->x;
    y = p->y;
    z = p->z;
    lon = atan2(y, x);
    r = sqrt(x * x + y * y);

    if (r < GEO_EPS_P) {
        /* Sull'asse polare: la latitudine e' esatta, la longitudine non e' definita
         * (0 per convenzione, come l'atan2 di (0,0)). */
        lat = (z >= 0.0) ? (M_PI / 2.0) : (-M_PI / 2.0);
        h = fabs(z) - e->b;
        *lon_deg = lon * GEO_RAD;
        *lat_deg = lat * GEO_RAD;
        *alt = h;
        return 0;
    }

    /* Punto fisso: lat = atan2(z + e2*N*sin(lat), p). Converge in poche iterazioni
     * per qualunque punto vicino alla superficie (Bowring, forma classica). */
    lat = atan2(z, r * (1.0 - e->e2));
    for (i = 0; i < 12; i++) {
        double next;
        sl = sin(lat);
        n = e->a / sqrt(1.0 - e->e2 * sl * sl);
        next = atan2(z + e->e2 * n * sl, r);
        if (fabs(next - lat) < 1e-14) { lat = next; break; }
        lat = next;
    }

    /* Quota dalla latitudine finale: forma stabile a ogni latitudine. */
    sl = sin(lat);
    cl = cos(lat);
    n = e->a / sqrt(1.0 - e->e2 * sl * sl);
    if (fabs(lat) < (M_PI / 4.0)) h = r / cl - n;
    else                          h = z / sl - n * (1.0 - e->e2);

    *lon_deg = lon * GEO_RAD;
    *lat_deg = lat * GEO_RAD;
    *alt = h;
    return 0;
}

int geo_enu_frame(const geo_ellipsoid* e, double lon_deg, double lat_deg,
                  double alt, geo_frame* out)
{
    double lon, lat, sl, cl, so, co;
    if (!e || !out) return -1;

    if (geo_geodetic_to_ecef(e, lon_deg, lat_deg, alt, &out->origin) != 0) return -1;

    lon = lon_deg * GEO_DEG;
    lat = lat_deg * GEO_DEG;
    sl = sin(lat);
    cl = cos(lat);
    so = sin(lon);
    co = cos(lon);

    /* Versori della terna locale (NIMA TR8350.2, ENU):
     *   est   = (-sin lon,          cos lon,        0     )
     *   nord  = (-sin lat cos lon, -sin lat sin lon, cos lat)
     *   alto  = ( cos lat cos lon,  cos lat sin lon, sin lat) */
    out->east.x = -so;
    out->east.y = co;
    out->east.z = 0.0;

    out->north.x = -sl * co;
    out->north.y = -sl * so;
    out->north.z = cl;

    out->up.x = cl * co;
    out->up.y = cl * so;
    out->up.z = sl;
    return 0;
}

int geo_ecef_to_enu(const geo_frame* f, const geo_vec3* p, geo_vec3* out)
{
    double dx, dy, dz;
    if (!f || !p || !out) return -1;
    dx = p->x - f->origin.x;
    dy = p->y - f->origin.y;
    dz = p->z - f->origin.z;
    out->x = dx * f->east.x + dy * f->east.y + dz * f->east.z;
    out->y = dx * f->north.x + dy * f->north.y + dz * f->north.z;
    out->z = dx * f->up.x + dy * f->up.y + dz * f->up.z;
    return 0;
}

int geo_enu_to_ecef(const geo_frame* f, const geo_vec3* p, geo_vec3* out)
{
    if (!f || !p || !out) return -1;
    out->x = f->origin.x + p->x * f->east.x + p->y * f->north.x + p->z * f->up.x;
    out->y = f->origin.y + p->x * f->east.y + p->y * f->north.y + p->z * f->up.y;
    out->z = f->origin.z + p->x * f->east.z + p->y * f->north.z + p->z * f->up.z;
    return 0;
}
