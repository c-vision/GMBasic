/*
 * geo_ffi.c — shim ABI per il binding BASIC del namespace GEO.
 *
 * La struct C `geo_pt { double x, y; }` ha lo stesso layout del TYPE BASIC
 * `GeoPoint { X AS DOUBLE : Y AS DOUBLE }`: un array di GeoPoint viaggia come
 * array di geo_pt contiguo (copy-in/copy-out dell'FFI), niente piu' coppie
 * xs()/ys(). Le funzioni che restituiscono un punto lo fanno per VALORE
 * (struct a 2 double); il bounding box torna come `GeoBox` (4 double).
 *
 * Solo l'indice a griglia ha uno stato (tabella fissa, uso sequenziale).
 */
#include "gmbgeo.h"
#include "gmbgeo_ellipsoid.h"
#include "gmbgeo_tile.h"
#include "gmbgeo_terrain.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef long long i64;

/* GeoBox: struct a 4 double (layout del TYPE BASIC omonimo). */
typedef struct { double minx, miny, maxx, maxy; } geo_box4;

/* ── misure ──────────────────────────────────────────────────────────────── */
double ofx_geo_poly_area(const geo_pt *p, i64 n)
{
    return (p && n >= 3) ? geo_poly_area(p, (int)n) : 0.0;
}

double ofx_geo_perimeter(const geo_pt *p, i64 n, i64 closed)
{
    return (p && n >= 1) ? geo_perimeter(p, (int)n, (int)closed) : 0.0;
}

/* Punto per valore: il chiamante lo riceve come GeoPoint. */
geo_pt ofx_geo_centroid(const geo_pt *p, i64 n)
{
    geo_pt r;
    r.x = 0.0;
    r.y = 0.0;
    return (p && n >= 1) ? geo_centroid(p, (int)n) : r;
}

double ofx_geo_dist(geo_pt a, geo_pt b)
{
    return geo_dist(&a, &b);
}

/* ── predicati e distanze ────────────────────────────────────────────────── */
i64 ofx_geo_point_in_poly(geo_pt q, const geo_pt *p, i64 n)
{
    return (p && n >= 3) ? (i64)geo_point_in_poly(&q, p, (int)n) : 0;
}

i64 ofx_geo_on_segment(geo_pt q, geo_pt a, geo_pt b)
{
    return (i64)geo_on_segment(&q, &a, &b);
}

double ofx_geo_dist_point_seg(geo_pt q, geo_pt a, geo_pt b)
{
    return geo_dist_point_seg(&q, &a, &b);
}

double ofx_geo_dist_seg_seg(geo_pt a, geo_pt b, geo_pt c, geo_pt d)
{
    return geo_dist_seg_seg(&a, &b, &c, &d);
}

/* ── intersezione fra segmenti ───────────────────────────────────────────── */
i64 ofx_geo_seg_intersect(geo_pt a, geo_pt b, geo_pt c, geo_pt d)
{
    return (i64)geo_seg_intersect(&a, &b, &c, &d);
}

/* Punto di intersezione: out(0) del tipo GeoPoint (array di 1 elemento,
 * l'FFI fa il copy-out in place). Ritorna 1 se il punto esiste. */
i64 ofx_geo_seg_intersection(geo_pt a, geo_pt b, geo_pt c, geo_pt d, geo_pt *out)
{
    geo_pt r;
    int ok;
    if (!out) return -1;
    ok = geo_seg_intersection(&a, &b, &c, &d, &r);
    if (ok) { out[0] = r; return 1; }
    return 0;
}

/* ── forma ───────────────────────────────────────────────────────────────── */
i64 ofx_geo_convex_hull(const geo_pt *p, i64 n, geo_pt *out, i64 cap)
{
    int r;
    if (!p || !out || n < 1 || cap < 3) return -1;
    r = geo_convex_hull(p, (int)n, out, (int)cap);
    return (i64)r;
}

geo_box4 ofx_geo_bbox(const geo_pt *p, i64 n)
{
    geo_box4 b;
    geo_bbox t;
    b.minx = b.miny = b.maxx = b.maxy = 0.0;
    if (p && n >= 1 && geo_bbox_of(p, (int)n, &t) == 0) {
        b.minx = t.min.x; b.miny = t.min.y;
        b.maxx = t.max.x; b.maxy = t.max.y;
    }
    return b;
}

i64 ofx_geo_simplify(const geo_pt *p, i64 n, double tol, geo_pt *out, i64 cap)
{
    if (!p || !out || n < 1 || cap < 1) return -1;
    return (i64)geo_simplify(p, (int)n, tol, out, (int)cap);
}

i64 ofx_geo_translate(const geo_pt *p, i64 n, double dx, double dy, geo_pt *out)
{
    if (!p || !out || n < 1) return -1;
    return (i64)geo_translate(p, (int)n, dx, dy, out);
}

i64 ofx_geo_scale(const geo_pt *p, i64 n, double sx, double sy, geo_pt *out)
{
    if (!p || !out || n < 1) return -1;
    return (i64)geo_scale(p, (int)n, sx, sy, out);
}

i64 ofx_geo_rotate(const geo_pt *p, i64 n, double deg, geo_pt *out)
{
    if (!p || !out || n < 1) return -1;
    return (i64)geo_rotate(p, (int)n, deg, out);
}

/* Sutherland-Hodgman: soggetto ∩ clip convesso; ritorna il n. di vertici. */
i64 ofx_geo_clip(const geo_pt *subj, i64 ns, const geo_pt *clip, i64 nc,
                 geo_pt *out, i64 cap)
{
    if (!subj || !clip || !out || ns < 1 || nc < 3 || cap < 1) return -1;
    return (i64)geo_clip(subj, (int)ns, clip, (int)nc, out, (int)cap);
}

/* ── proiezioni e geodesia ───────────────────────────────────────────────── */
geo_pt ofx_geo_project(double lon, double lat)
{
    geo_pt r;
    geo_project(lon, lat, &r.x, &r.y);
    return r;
}

geo_pt ofx_geo_unproject(double x, double y)
{
    geo_pt r;
    geo_unproject(x, y, &r.x, &r.y);
    return r;
}

double ofx_geo_haversine(double lon1, double lat1, double lon2, double lat2)
{
    return geo_haversine(lon1, lat1, lon2, lat2);
}

/* ── overlay booleano (Greiner-Hormann) ──────────────────────────────────── */
i64 ofx_geo_overlay(const geo_pt *a, i64 na, const geo_pt *b, i64 nb,
                    geo_pt *out, i64 cap, i64 op)
{
    if (!a || !b || !out || na < 3 || nb < 3 || cap < 1) return -1;
    return (i64)geo_overlay(a, (int)na, b, (int)nb, (int)op, out, (int)cap);
}

/* ── spatial join: offset (na+1 / nb+1) su array di GeoPoint ─────────────── */
i64 ofx_geo_spatial_join(const geo_pt *a, const i64 *aoff, i64 na,
                         const geo_pt *b, const i64 *boff, i64 nb,
                         i64 *pairs, i64 cap)
{
    geo_pt **A = NULL, **B = NULL;
    int *nA = NULL, *nB = NULL, *pr = NULL;
    int i, r;
    if (!a || !aoff || !b || !boff || !pairs || na < 1 || nb < 1 || cap < 1) return -1;
    A = (geo_pt **)calloc((size_t)na, sizeof(geo_pt *));
    B = (geo_pt **)calloc((size_t)nb, sizeof(geo_pt *));
    nA = (int *)calloc((size_t)na, sizeof(int));
    nB = (int *)calloc((size_t)nb, sizeof(int));
    pr = (int *)calloc((size_t)cap * 2, sizeof(int));
    if (!A || !B || !nA || !nB || !pr) { free(A); free(B); free(nA); free(nB); free(pr); return -1; }
    for (i = 0; i < (int)na; i++) {
        int lo = (int)aoff[i], hi = (int)aoff[i + 1];
        nA[i] = hi - lo;
        A[i] = (geo_pt *)(a + lo);
    }
    for (i = 0; i < (int)nb; i++) {
        int lo = (int)boff[i], hi = (int)boff[i + 1];
        nB[i] = hi - lo;
        B[i] = (geo_pt *)(b + lo);
    }
    r = geo_spatial_join((const geo_pt *const *)A, nA, (int)na,
                         (const geo_pt *const *)B, nB, (int)nb, pr, (int)cap);
    if (r > 0) { int k; for (k = 0; k < 2 * r; k++) pairs[k] = (i64)pr[k]; }
    free(A); free(B); free(nA); free(nB); free(pr);
    return (i64)r;
}

/* ── I/O GeoJSON / WKT ───────────────────────────────────────────────────── */
i64 ofx_geo_geojson_parse(const char *json, geo_pt *out, i64 cap, i64 *info)
{
    geo_pt *p = NULL;
    int n = 0, closed = 0, r;
    if (!json || !out || !info || cap < 1) return -1;
    r = geo_geojson_parse(json, &p, &n, &closed);
    if (r < 0 || !p) { free(p); return -1; }
    if (n > (int)cap) n = (int)cap;
    memcpy(out, p, (size_t)n * sizeof(geo_pt));
    info[0] = (i64)closed;
    free(p);
    return (i64)n;
}

i64 ofx_geo_wkt_parse(const char *wkt, geo_pt *out, i64 cap, i64 *info)
{
    geo_pt *p = NULL;
    int n = 0, closed = 0, r;
    if (!wkt || !out || !info || cap < 1) return -1;
    r = geo_wkt_parse(wkt, &p, &n, &closed);
    if (r < 0 || !p) { free(p); return -1; }
    if (n > (int)cap) n = (int)cap;
    memcpy(out, p, (size_t)n * sizeof(geo_pt));
    info[0] = (i64)closed;
    free(p);
    return (i64)n;
}

geo_pt ofx_geo_wkt_point(const char *wkt)
{
    geo_pt r;
    r.x = 0.0;
    r.y = 0.0;
    if (wkt) geo_wkt_point(wkt, &r);
    return r;
}

/* Serializzazione: buffer statico riusato (il runtime copia subito la stringa). */
static char *g_geo_buf = NULL;
static size_t g_geo_cap = 0;

static const char *geo_serialize(const geo_pt *p, i64 n, i64 closed, int is_json)
{
    size_t need;
    int r;
    if (!p || n < 1) return NULL;
    need = (size_t)n * 64 + 128;
    if (need > g_geo_cap) {
        char *nb = (char *)realloc(g_geo_buf, need);
        if (!nb) return NULL;
        g_geo_buf = nb;
        g_geo_cap = need;
    }
    if (is_json) {
        r = geo_geojson_write(p, (int)n, (int)closed, g_geo_buf, (int)g_geo_cap);
    } else {
        int i, off = 0;
        off += snprintf(g_geo_buf + off, g_geo_cap - (size_t)off,
                        closed ? "POLYGON ((" : "LINESTRING (");
        for (i = 0; i < (int)n && (size_t)off < g_geo_cap; i++) {
            off += snprintf(g_geo_buf + off, g_geo_cap - (size_t)off, "%s%g %g",
                            i ? ", " : "", p[i].x, p[i].y);
            if ((size_t)off >= g_geo_cap) break;
        }
        if ((size_t)off < g_geo_cap)
            off += snprintf(g_geo_buf + off, g_geo_cap - (size_t)off, closed ? "))" : ")");
        r = off;
    }
    return r > 0 ? g_geo_buf : NULL;
}

const char *ofx_geo_geojson_write(const geo_pt *p, i64 n, i64 closed)
{
    return geo_serialize(p, n, closed, 1);
}

const char *ofx_geo_wkt_write(const geo_pt *p, i64 n, i64 closed)
{
    return geo_serialize(p, n, closed, 0);
}

/* ── indice spaziale a griglia — handle 7301+ ────────────────────────────── */
#define NN_GEO_GRID_MAX 16
#define NN_GEO_GRID_BASE 7300

typedef struct { int used; geo_grid *g; } geo_grid_e;
static geo_grid_e g_geo_grid[NN_GEO_GRID_MAX];

static geo_grid_e *grid_get(i64 h)
{
    if (h <= NN_GEO_GRID_BASE || h > NN_GEO_GRID_BASE + NN_GEO_GRID_MAX) return NULL;
    if (!g_geo_grid[h - NN_GEO_GRID_BASE - 1].used) return NULL;
    return &g_geo_grid[h - NN_GEO_GRID_BASE - 1];
}

i64 ofx_geo_grid_new(const geo_pt *p, i64 n, double cell)
{
    int i;
    if (!p || n < 1) return -1;
    for (i = 0; i < NN_GEO_GRID_MAX; i++) {
        geo_grid *g;
        if (g_geo_grid[i].used) continue;
        g = geo_grid_new(p, (int)n, cell);
        if (!g) continue;
        g_geo_grid[i].g = g;
        g_geo_grid[i].used = 1;
        return (i64)(NN_GEO_GRID_BASE + i + 1);
    }
    return -1;
}

i64 ofx_geo_grid_query(i64 h, geo_box4 box, i64 *idx, i64 cap)
{
    geo_grid_e *e = grid_get(h);
    geo_bbox b;
    int *tmp;
    int i, r;
    if (!e || !idx || cap < 1) return -1;
    b.min.x = box.minx; b.min.y = box.miny;
    b.max.x = box.maxx; b.max.y = box.maxy;
    tmp = (int *)calloc((size_t)cap, sizeof(int));
    if (!tmp) return -1;
    r = geo_grid_query_bbox(e->g, b, tmp, (int)cap);
    /* `cap` e' la capacita' dichiarata di `idx()` (parametro scalare): oltre gli `r` indici
     * trovati la coda si azzera, altrimenti il chiamante legge il proprio valore preesistente
     * (misurato il 2026-12-10 con sentinelle 77). r < 0 = errore: non si tocca l'uscita. */
    if (r >= 0) {
        for (i = 0; i < (int)cap; i++) idx[i] = (i < r) ? (i64)tmp[i] : 0;
    }
    free(tmp);
    return (i64)r;
}

i64 ofx_geo_grid_free(i64 h)
{
    geo_grid_e *e = grid_get(h);
    if (!e) return -1;
    geo_grid_free(e->g);
    e->g = NULL;
    e->used = 0;
    return 0;
}

/* ── ellissoide WGS84, ECEF e frame locale ENU ─────────────────────────────
 * Layout dei tipi: `geo_vec3_ffi` (3 double) = TYPE BASIC `GeoPoint3`. Punti e
 * versori tornano per valore, come GeoPoint; il frame ENU e' un ARRAY di 4
 * GeoPoint3 (origine, est, nord, alto) scritto in `fr()` dal chiamante.
 * Una sola forma UDT nella superficie BASIC: il runtime gestito costruisce un
 * tipo-ombra per forma, e due forme distinte nello stesso programma non sono
 * supportate (FfiService definisce un assembly dinamico omonimo per ciascuna).
 * L'ellissoide e' sempre WGS84: la superficie BASIC non espone altri datum. */
typedef struct { double x, y, z; } geo_vec3_ffi;

static geo_vec3_ffi vec3_ffi(double x, double y, double z)
{
    geo_vec3_ffi r;
    r.x = x; r.y = y; r.z = z;
    return r;
}

double ofx_geo_wgs84_a(void) { return geo_ellipsoid_wgs84()->a; }
double ofx_geo_wgs84_b(void) { return geo_ellipsoid_wgs84()->b; }
double ofx_geo_wgs84_f(void) { return geo_ellipsoid_wgs84()->f; }
double ofx_geo_wgs84_e2(void) { return geo_ellipsoid_wgs84()->e2; }

geo_vec3_ffi ofx_geo_geodetic_to_ecef(double lon, double lat, double alt)
{
    geo_vec3_ffi r;
    geo_vec3 v;
    r.x = r.y = r.z = 0.0;
    if (geo_geodetic_to_ecef(geo_ellipsoid_wgs84(), lon, lat, alt, &v) == 0) {
        r.x = v.x; r.y = v.y; r.z = v.z;
    }
    return r;
}

/* Il punto torna in (X = lon, Y = lat, Z = quota): come UNPROJECT, nessuno stato. */
geo_vec3_ffi ofx_geo_ecef_to_geodetic(double x, double y, double z)
{
    geo_vec3_ffi r;
    geo_vec3 v;
    double lon = 0.0, lat = 0.0, alt = 0.0;
    v.x = x; v.y = y; v.z = z;
    (void)geo_ecef_to_geodetic(geo_ellipsoid_wgs84(), &v, &lon, &lat, &alt);
    r.x = lon; r.y = lat; r.z = alt;
    return r;
}

/* fr(0) = origine ECEF, fr(1) = est, fr(2) = nord, fr(3) = alto (versori).
 * Array di 4 GeoPoint3 fornito dal chiamante: 0 = ok, -1 = array nullo. */
i64 ofx_geo_enu_frame(double lon, double lat, double alt, geo_vec3_ffi *fr)
{
    geo_frame f;
    if (!fr) return -1;
    if (geo_enu_frame(geo_ellipsoid_wgs84(), lon, lat, alt, &f) != 0) return -1;
    fr[0] = vec3_ffi(f.origin.x, f.origin.y, f.origin.z);
    fr[1] = vec3_ffi(f.east.x, f.east.y, f.east.z);
    fr[2] = vec3_ffi(f.north.x, f.north.y, f.north.z);
    fr[3] = vec3_ffi(f.up.x, f.up.y, f.up.z);
    return 0;
}

geo_vec3_ffi ofx_geo_ecef_to_enu(double lon, double lat, double alt, geo_vec3_ffi p)
{
    geo_frame f;
    geo_vec3 v, o;
    if (geo_enu_frame(geo_ellipsoid_wgs84(), lon, lat, alt, &f) != 0) return vec3_ffi(0.0, 0.0, 0.0);
    v.x = p.x; v.y = p.y; v.z = p.z;
    if (geo_ecef_to_enu(&f, &v, &o) != 0) return vec3_ffi(0.0, 0.0, 0.0);
    return vec3_ffi(o.x, o.y, o.z);
}

geo_vec3_ffi ofx_geo_enu_to_ecef(double lon, double lat, double alt, geo_vec3_ffi p)
{
    geo_frame f;
    geo_vec3 v, o;
    if (geo_enu_frame(geo_ellipsoid_wgs84(), lon, lat, alt, &f) != 0) return vec3_ffi(0.0, 0.0, 0.0);
    v.x = p.x; v.y = p.y; v.z = p.z;
    if (geo_enu_to_ecef(&f, &v, &o) != 0) return vec3_ffi(0.0, 0.0, 0.0);
    return vec3_ffi(o.x, o.y, o.z);
}

/* ── quadtree dei tile (TileKey/Profile) ───────────────────────────────────
 * `mode` sceglie il profilo: 0 = geodetico globale WGS84, 1 = Web Mercator.
 * Superficie tutta scalare, nessun TYPE BASIC: la chiave viaggia come lod/x/y,
 * l'extent in un array di 4 double (min_x, min_y, max_x, max_y) e
 * child/parent/neighbor in un array di 3 LONG (lod, x, y). La dylib resta
 * stateless: i due profili sono costanti di sola lettura costruite al primo uso. */
static const geo_profile* ffi_tile_profile(i64 mode)
{
    static geo_profile geodetic, mercator;
    static int ready = 0;
    if (!ready) {
        geo_profile_wgs84_geodetic(&geodetic);
        geo_profile_web_mercator(&mercator);
        ready = 1;
    }
    if (mode == 0) return &geodetic;
    if (mode == 1) return &mercator;
    return NULL;
}

i64 ofx_geo_tile_valid(i64 mode, i64 lod, i64 x, i64 y)
{
    const geo_profile *p = ffi_tile_profile(mode);
    geo_tile_key k;
    if (!p) return 0;
    k.lod = (int)lod; k.x = (int)x; k.y = (int)y;
    return (i64)geo_tile_key_valid(p, &k);
}

i64 ofx_geo_tile_num_tiles(i64 mode, i64 lod)
{
    const geo_profile *p = ffi_tile_profile(mode);
    if (!p || lod < 0 || lod > 30) return 0;
    return (i64)geo_tile_num_tiles(p, (int)lod);
}

/* e(0..3) = min_x, min_y, max_x, max_y (gradi). 1 = scritto, 0 = chiave non valida. */
i64 ofx_geo_tile_extent(i64 mode, i64 lod, i64 x, i64 y, double *e)
{
    const geo_profile *p = ffi_tile_profile(mode);
    geo_tile_key k;
    geo_tile_extent t;
    if (!p || !e) return 0;
    k.lod = (int)lod; k.x = (int)x; k.y = (int)y;
    if (!geo_tile_get_extent(p, &k, &t)) return 0;
    e[0] = t.min_x; e[1] = t.min_y; e[2] = t.max_x; e[3] = t.max_y;
    return 1;
}

/* out(0..2) = lod, x, y del figlio `quadrant` (bit 0 = x/est, bit 1 = y/sud). */
i64 ofx_geo_tile_child(i64 mode, i64 lod, i64 x, i64 y, i64 quadrant, i64 *out)
{
    const geo_profile *p = ffi_tile_profile(mode);
    geo_tile_key k, c;
    if (!p || !out) return 0;
    k.lod = (int)lod; k.x = (int)x; k.y = (int)y;
    if (!geo_tile_key_valid(p, &k)) return 0;
    if (!geo_tile_child(&k, (int)quadrant, &c)) return 0;
    /* Il figlio deve stare nel profilo: al livello massimo non c'e' figlio. */
    if (!geo_tile_key_valid(p, &c)) return 0;
    out[0] = (i64)c.lod; out[1] = (i64)c.x; out[2] = (i64)c.y;
    return 1;
}

/* out(0..2) = lod, x, y del genitore; 0 se il tile e' gia' al livello 0. */
i64 ofx_geo_tile_parent(i64 mode, i64 lod, i64 x, i64 y, i64 *out)
{
    const geo_profile *p = ffi_tile_profile(mode);
    geo_tile_key k, q;
    if (!p || !out) return 0;
    k.lod = (int)lod; k.x = (int)x; k.y = (int)y;
    if (!geo_tile_key_valid(p, &k)) return 0;
    if (!geo_tile_parent(&k, &q)) return 0;
    out[0] = (i64)q.lod; out[1] = (i64)q.x; out[2] = (i64)q.y;
    return 1;
}

/* out(0..2) = lod, x, y del vicino (dx, dy); 0 se uscirebbe dalla griglia. */
i64 ofx_geo_tile_neighbor(i64 mode, i64 lod, i64 x, i64 y, i64 dx, i64 dy, i64 *out)
{
    const geo_profile *p = ffi_tile_profile(mode);
    geo_tile_key k, n;
    if (!p || !out) return 0;
    k.lod = (int)lod; k.x = (int)x; k.y = (int)y;
    if (!geo_tile_neighbor(p, &k, (int)dx, (int)dy, &n)) return 0;
    out[0] = (i64)n.lod; out[1] = (i64)n.x; out[2] = (i64)n.y;
    return 1;
}

double ofx_geo_tile_map_res(i64 mode, i64 lod, i64 x, i64 y)
{
    const geo_profile *p = ffi_tile_profile(mode);
    geo_tile_key k;
    if (!p) return 0.0;
    k.lod = (int)lod; k.x = (int)x; k.y = (int)y;
    return geo_tile_get_map_resolution(p, &k);
}

/* ── campo di altezza (heightfield) e ancoraggio ENU ───────────────────────
 * Handle 7501+: la tabella e' fissa e sequenziale, come quella dell'indice a
 * griglia. L'origine del frame ENU sta PER HANDLE (non e' un parametro di ogni
 * chiamata): e' la stessa scelta della scena, dove `SCENE TERRAIN ORIGIN` si
 * dichiara una volta e `SCENE.TERRAINZ`/`TERRAINZENU` la usano. Tenere
 * l'origine fuori dalle firme evita di superare gli 8 slot nativi dell'FFI
 * (una funzione con sette scalari piu' un array arriva esattamente a otto).
 *
 * L'origine va dichiarata PRIMA di `TERRAINENU`/`TERRAINPOINTENU`: senza, quelle
 * due letture tornano -1. Un frame al (0,0,0) del Golfo di Guinea non e' un
 * default, e' un numero sbagliato che sembra giusto. */
#define NN_GEO_TERRAIN_MAX 8
#define NN_GEO_TERRAIN_BASE 7500

typedef struct {
    int used;
    int has_origin;
    geo_terrain_field *f;
    double lon0, lat0, alt0;
} geo_terrain_e;

static geo_terrain_e g_geo_terrain[NN_GEO_TERRAIN_MAX];

static geo_terrain_e *terrain_get(i64 h)
{
    if (h <= NN_GEO_TERRAIN_BASE || h > NN_GEO_TERRAIN_BASE + NN_GEO_TERRAIN_MAX) return NULL;
    if (!g_geo_terrain[h - NN_GEO_TERRAIN_BASE - 1].used) return NULL;
    return &g_geo_terrain[h - NN_GEO_TERRAIN_BASE - 1];
}

i64 ofx_geo_terrain_new(i64 n, double min_lon, double min_lat, double max_lon, double max_lat)
{
    int i;
    for (i = 0; i < NN_GEO_TERRAIN_MAX; i++) {
        geo_terrain_field *f;
        if (g_geo_terrain[i].used) continue;
        f = geo_terrain_new((int)n, min_lon, min_lat, max_lon, max_lat);
        if (!f) return 0;
        g_geo_terrain[i].f = f;
        g_geo_terrain[i].used = 1;
        g_geo_terrain[i].has_origin = 0;
        g_geo_terrain[i].lon0 = g_geo_terrain[i].lat0 = g_geo_terrain[i].alt0 = 0.0;
        return (i64)(NN_GEO_TERRAIN_BASE + i + 1);
    }
    return 0;
}

i64 ofx_geo_terrain_free(i64 h)
{
    geo_terrain_e *e = terrain_get(h);
    if (!e) return -1;
    geo_terrain_free(e->f);
    e->f = NULL;
    e->used = 0;
    return 0;
}

i64 ofx_geo_terrain_nodes(i64 h)
{
    geo_terrain_e *e = terrain_get(h);
    return e ? (i64)geo_terrain_nodes(e->f) : 0;
}

i64 ofx_geo_terrain_load(i64 h, const double *z)
{
    geo_terrain_e *e = terrain_get(h);
    if (!e || !z) return -1;
    return (i64)geo_terrain_load(e->f, z);
}

i64 ofx_geo_terrain_set_node(i64 h, i64 i, i64 j, double z)
{
    geo_terrain_e *e = terrain_get(h);
    if (!e) return -1;
    return (i64)geo_terrain_set_node(e->f, (int)i, (int)j, z);
}

/* Quota del nodo (i, j); 0 se l'handle o il nodo non sono validi (e' una
 * LETTURA: nessun errore di superficie, nessun valore inventato). */
double ofx_geo_terrain_node(i64 h, i64 i, i64 j)
{
    geo_terrain_e *e = terrain_get(h);
    double z = 0.0;
    if (!e) return 0.0;
    (void)geo_terrain_get_node(e->f, (int)i, (int)j, &z);
    return z;
}

/* 1 se il punto geodetico cade nell'extent del campo, 0 altrimenti. */
i64 ofx_geo_terrain_valid(i64 h, double lon, double lat)
{
    geo_terrain_e *e = terrain_get(h);
    double z = 0.0;
    if (!e) return 0;
    return (i64)geo_terrain_sample(e->f, lon, lat, &z);
}

/* Quota bilineare in metri; 0 fuori dall'extent (vedi TERRAINVALID). */
double ofx_geo_terrain_z(i64 h, double lon, double lat)
{
    geo_terrain_e *e = terrain_get(h);
    double z = 0.0;
    if (!e) return 0.0;
    (void)geo_terrain_sample(e->f, lon, lat, &z);
    return z;
}

/* Ancora del frame ENU per questo campo (lon, lat, quota in metri). */
i64 ofx_geo_terrain_origin(i64 h, double lon0, double lat0, double alt0)
{
    geo_terrain_e *e = terrain_get(h);
    if (!e) return -1;
    e->lon0 = lon0;
    e->lat0 = lat0;
    e->alt0 = alt0;
    e->has_origin = 1;
    return 0;
}

/* out(0..2) = est, nord, alto (metri) del nodo (i, j) nel frame ancorato.
 * -1 se l'handle non e' valido, `out` e' nullo o l'origine non e' dichiarata. */
i64 ofx_geo_terrain_enu(i64 h, i64 i, i64 j, double *out)
{
    geo_terrain_e *e = terrain_get(h);
    geo_vec3 v;
    if (!e || !e->has_origin || !out) return -1;
    if (geo_terrain_node_enu(e->f, e->lon0, e->lat0, e->alt0, (int)i, (int)j, &v) != 0) return -1;
    out[0] = v.x; out[1] = v.y; out[2] = v.z;
    return 0;
}

/* out(0..2) = est, nord, alto del punto geodetico (quota bilineare).
 * -1 se l'handle non e' valido, `out` e' nullo o l'origine non e' dichiarata. */
i64 ofx_geo_terrain_point_enu(i64 h, double lon, double lat, double *out)
{
    geo_terrain_e *e = terrain_get(h);
    geo_vec3 v;
    if (!e || !e->has_origin || !out) return -1;
    if (geo_terrain_point_enu(e->f, e->lon0, e->lat0, e->alt0, lon, lat, &v) != 0) return -1;
    out[0] = v.x; out[1] = v.y; out[2] = v.z;
    return 0;
}

#include <stdint.h>
/* Shim FFI (estensioni automatiche degli array, ffi_ext_shim.pl): firma con int64_t dopo ogni array. */
i64 ofx_geo_seg_intersection__ffi(geo_pt a, geo_pt b, geo_pt c, geo_pt d, geo_pt *out, int64_t out_ext) { return ofx_geo_seg_intersection(a, b, c, d, out); }
