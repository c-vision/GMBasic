/* gmb_3d_terrain.c — P10 del piano 3D: terreno georeferenziato nella scena.
 *
 * Perché un file a parte: `gmb_3d_cmd.c` è la facciata dei comandi (già oltre le
 * 1200 righe nel conteggio del file, §0quater lo dichiara core) e il terreno è un
 * blocco chiuso con il proprio stato. La QUOTA è geografia e la calcola `gmbgeo`
 * (`geo_terrain_sample`, ellissoide WGS84, ENU): qui non si riscrive una formula
 * geodetica. Ciò che è mesh — la griglia 33×33, i due triangoli per cella, il
 * posizionamento dell'oggetto — passa dalla facciata `gmb_scene_*`, quindi il
 * terreno non ha un secondo rasterizzatore né un secondo stato di scena (§0bis).
 *
 * Stato (uno solo, per processo):
 *  - il CAMPO di altezza in memoria (`geo_terrain_field`, n×n sull'extent
 *    geografico dichiarato da `SCENE TERRAIN GRID`) — la stessa struttura che
 *    `GEO.TERRAIN*` espone al BASIC;
 *  - l'ANCORA ENU della scena (`SCENE TERRAIN ORIGIN`): la conversione
 *    (lon, lat, quota) → (est, nord, alto) è `geo_geodetic_to_ecef` +
 *    `geo_ecef_to_enu`, quindi la curvatura terrestre sta nella geometria;
 *  - i TILE residenti (`SCENE TERRAIN TILE lod, x, y`): ognuno è UN oggetto mesh
 *    normale della scena, costruito una volta e rintracciato per indice.
 *
 * Convenzioni SCENE: x = est, y = alto, z = nord. Ogni tile porta i propri vertici
 * RELATIVI al centro del tile (l'oggetto è posizionato lì): a 100 km dall'ancora
 * un float non tiene il millimetro, e la posizione dell'oggetto la porta il
 * modello, non il vertice.
 *
 * Fuori perimetro di questo passo (dichiarato nel piano): selezione SSE e
 * residenza automatica (P10.3), morphing e skirts (P10.3/P10.4), lettori
 * MBTiles/TMS/XYZ e cache su disco (P10.5/P10.6).
 */
#include "gmb_3d_internal.h"
#include "gmbgeo_terrain.h"

#include <math.h>
#include <string.h>

/* Nodi per lato del campo di lavoro di un tile (33×33 = 32×32 celle = 2048
 * triangoli, §P10.1.4 del piano). Il campo globale può essere più fine: il tile
 * lo CAMPIONA, non lo copia. */
#define TERRAIN_GRID 33
#define TERRAIN_GRID_CELLS (TERRAIN_GRID - 1)
#define TERRAIN_TILE_TRIS (2 * TERRAIN_GRID_CELLS * TERRAIN_GRID_CELLS)

/* Tetti del passo: il tetto dei 200k triangoli di P5 regge 64 tile da 2048. */
#define TERRAIN_MAX_TILES 64
#define TERRAIN_MAX_LOD 22

typedef struct terrain_tile {
    int used;
    int lod, x, y;
    int obj;              /* indice BASE 0 dell'oggetto della scena */
} terrain_tile_t;

static struct {
    geo_terrain_field* field;      /* NULL = nessun campo dichiarato */
    int      have_origin;
    double   lon0, lat0, h0;
    geo_frame frame;
    terrain_tile_t tile[TERRAIN_MAX_TILES];
    int      ntiles;
    /* Conteggi della scena PRIMA del primo tile: un tile ricostruito riporta la
     * geometria a questi numeri, così i suoi vertici non si accumulano. */
    int      base_nv, base_nt, base_nobj;
    int      have_base;
} g_terrain;

/* ── stato ───────────────────────────────────────────────────────────────── */

/* `SCENE TERRAIN RESET`: campo, ancora e tile a zero. La geometria dei tile già
 * costruiti viene tolta dalla scena (non resta un terreno orfano disegnato). */
int64_t gmb_scene_terrain_reset(void)
{
    if (g_terrain.have_base)
    {
        /* `gmb_3d_scene_truncate` rifiuta un taglio che non sia la coda della
         * scena: dopo un `SCENE CLEAR` o un `SCENE RESET` i conteggi sono più
         * bassi e il taglio è già avvenuto. */
        gmb_3d_scene_truncate(g_terrain.base_nv, g_terrain.base_nt, g_terrain.base_nobj);
    }
    geo_terrain_free(g_terrain.field);
    memset(&g_terrain, 0, sizeof(g_terrain));
    gmb_3d_set_error("");
    return GMB_3D_OK;
}

/* `SCENE TERRAIN GRID n, minlon, minlat, maxlon, maxlat`: campo n×n di quote a 0
 * sull'extent dato (le quote arrivano da `SCENE TERRAIN NODE`). I tile già
 * costruiti vengono tolti: erano il campione di un altro campo. */
int64_t gmb_scene_terrain_grid(int64_t n, double min_lon, double min_lat,
                               double max_lon, double max_lat)
{
    if (n < 2 || n > GEO_TERRAIN_MAX_NODES)
    {
        gmb_3d_set_error("SCENE TERRAIN GRID: n tra 2 e 4096 nodi per lato");
        return GMB_3D_E_ARG;
    }
    if (!isfinite(min_lon) || !isfinite(min_lat) || !isfinite(max_lon) || !isfinite(max_lat)
        || max_lon <= min_lon || max_lat <= min_lat)
    {
        gmb_3d_set_error("SCENE TERRAIN GRID: extent non valido (max > min, coordinate finite)");
        return GMB_3D_E_ARG;
    }
    if (max_lon > 180.0 || min_lon < -180.0 || max_lat > 90.0 || min_lat < -90.0)
    {
        gmb_3d_set_error("SCENE TERRAIN GRID: lon in -180..180, lat in -90..90");
        return GMB_3D_E_ARG;
    }
    geo_terrain_field* f = geo_terrain_new((int)n, min_lon, min_lat, max_lon, max_lat);
    if (f == NULL)
    {
        gmb_3d_set_error("SCENE TERRAIN GRID: campo non costruito (memoria o extent)");
        return GMB_3D_E_NOMEM;
    }
    (void)gmb_scene_terrain_reset();
    g_terrain.field = f;
    /* Origine di default: il centro dell'extent a quota 0. `SCENE TERRAIN ORIGIN`
     * la sposta su un punto dichiarato; senza ancora nessuna lettura ENU ha senso. */
    g_terrain.lon0 = (min_lon + max_lon) * 0.5;
    g_terrain.lat0 = (min_lat + max_lat) * 0.5;
    g_terrain.h0 = 0.0;
    g_terrain.have_origin = geo_enu_frame(geo_ellipsoid_wgs84(), g_terrain.lon0,
                                         g_terrain.lat0, g_terrain.h0,
                                         &g_terrain.frame) == 0;
    gmb_3d_set_error("");
    return GMB_3D_OK;
}

/* `SCENE TERRAIN NODE i, j, z`: quota del nodo (i lungo la longitudine, j lungo
 * la latitudine, indice piatto j*n+i — la convenzione di `gmbgeo_terrain.h`). */
int64_t gmb_scene_terrain_node(int64_t i, int64_t j, double z)
{
    if (g_terrain.field == NULL)
    {
        gmb_3d_set_error("SCENE TERRAIN NODE: serve un campo (SCENE TERRAIN GRID prima)");
        return GMB_3D_E_ARG;
    }
    if (!isfinite(z))
    {
        gmb_3d_set_error("SCENE TERRAIN NODE: quota non finita");
        return GMB_3D_E_ARG;
    }
    const int n = geo_terrain_nodes(g_terrain.field);
    if (i < 0 || j < 0 || i >= n || j >= n)
    {
        gmb_3d_set_error("SCENE TERRAIN NODE: nodo fuori dal campo (0..n-1)");
        return GMB_3D_E_ARG;
    }
    if (geo_terrain_set_node(g_terrain.field, (int)i, (int)j, z) != 0)
    {
        gmb_3d_set_error("SCENE TERRAIN NODE: nodo non scritto");
        return GMB_3D_E_ARG;
    }
    gmb_3d_set_error("");
    return GMB_3D_OK;
}

/* `SCENE TERRAIN ORIGIN lon, lat, h`: ancora del frame ENU della scena. I tile
 * già costruiti vengono tolti (i loro vertici sono relativi a un'altra ancora). */
int64_t gmb_scene_terrain_origin(double lon, double lat, double h)
{
    if (!isfinite(lon) || !isfinite(lat) || !isfinite(h)
        || lon < -180.0 || lon > 180.0 || lat < -90.0 || lat > 90.0)
    {
        gmb_3d_set_error("SCENE TERRAIN ORIGIN: lon in -180..180, lat in -90..90, h finita");
        return GMB_3D_E_ARG;
    }
    geo_frame fr;
    if (geo_enu_frame(geo_ellipsoid_wgs84(), lon, lat, h, &fr) != 0)
    {
        gmb_3d_set_error("SCENE TERRAIN ORIGIN: frame non costruito");
        return GMB_3D_E_ARG;
    }
    if (g_terrain.have_base)
        gmb_3d_scene_truncate(g_terrain.base_nv, g_terrain.base_nt, g_terrain.base_nobj);
    memset(g_terrain.tile, 0, sizeof(g_terrain.tile));
    g_terrain.ntiles = 0;
    g_terrain.have_base = 0;
    g_terrain.frame = fr;
    g_terrain.lon0 = lon;
    g_terrain.lat0 = lat;
    g_terrain.h0 = h;
    g_terrain.have_origin = 1;
    gmb_3d_set_error("");
    return GMB_3D_OK;
}

/* ── letture geografiche ─────────────────────────────────────────────────── */

/* Quota bilineare sul campo (metri, ellissoide WGS84). 0 fuori dall'extent — la
 * stessa sentinella di `GEO.TERRAINZ`, così le due superficie non divergono. */
double gmb_scene_terrain_z(double lon, double lat)
{
    double z = 0.0;
    if (g_terrain.field == NULL) return 0.0;
    if (geo_terrain_sample(g_terrain.field, lon, lat, &z) != 1) return 0.0;
    return z;
}

/* Estensione geografica di un tile nel profilo geodetico (gradi): griglia 2^lod
 * con `y` verso SUD, la convenzione di `TileKey` (§P10.1.3). */
static int terrain_tile_extent(int lod, int x, int y,
                               double* lon_w, double* lon_e,
                               double* lat_n, double* lat_s)
{
    if (lod < 0 || lod > TERRAIN_MAX_LOD) return -1;
    const int n = 1 << lod;
    if (x < 0 || y < 0 || x >= n || y >= n) return -1;
    const double d = 360.0 / (double)n;
    *lon_w = -180.0 + d * (double)x;
    *lon_e = *lon_w + d;
    const double h = 180.0 / (double)n;
    *lat_n = 90.0 - h * (double)y;
    *lat_s = *lat_n - h;
    return 0;
}

/* 1 = il punto cade dentro un tile RESIDENTE, 0 = no. */
int gmb_scene_terrain_valid(double lon, double lat)
{
    for (int t = 0; t < GMB_3D_TERRAIN_TILE_SLOTS; t++)
    {
        if (!g_terrain.tile[t].used) continue;
        double w, e, n_, s;
        if (terrain_tile_extent(g_terrain.tile[t].lod, g_terrain.tile[t].x,
                                g_terrain.tile[t].y, &w, &e, &n_, &s) != 0) continue;
        if (lon >= w && lon <= e && lat <= n_ && lat >= s) return 1;
    }
    return 0;
}

/* Tile residenti: la lettura `SCENE.TERRAINTILES()`. */
int64_t gmb_scene_terrain_tiles(void)
{
    return (int64_t)g_terrain.ntiles;
}

/* ── costruzione del tile ────────────────────────────────────────────────── */

/* (lon, lat, quota) → ENU assoluto nel frame dell'ancora. 0 = errore. */
static int terrain_enu(const geo_frame* f, double lon, double lat, double z, geo_vec3* out)
{
    geo_vec3 ecef;
    if (geo_geodetic_to_ecef(geo_ellipsoid_wgs84(), lon, lat, z, &ecef) != 0) return -1;
    return geo_ecef_to_enu(f, &ecef, out) == 0 ? 0 : -1;
}

/* Costruisce (o ricostruisce) il tile: 33×33 vertici campionati dal CAMPO, quote
 * per nodo, ENU con l'ellissoide, un oggetto mesh per tile. La scena è la
 * facciata di sempre: `gmb_scene_object_flags` + i push di VERTEX/QUAD.
 * ATOMICO: la riserva di vertici/triangoli avviene prima di scrivere. */
static int64_t terrain_build_tile(int slot, int lod, int x, int y)
{
    if (g_terrain.field == NULL)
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
    if (terrain_tile_extent(lod, x, y, &lon_w, &lon_e, &lat_n, &lat_s) != 0)
    {
        gmb_3d_set_error("SCENE TERRAIN TILE: lod 0..22 e x, y in 0..2^lod-1");
        return GMB_3D_E_ARG;
    }

    /* Tile già residente: si rifà dopo averlo tolto, così la scena non accumula
     * vertici (la geometria del tile è la coda della scena).`used` scende a 0
     * PRIMA di costruire: se la costruzione fallisce il tile non è più residente,
     * invece di restare dichiarato con un indice d'oggetto che non esiste più. */
    if (g_terrain.tile[slot].used)
    {
        gmb_3d_scene_truncate(g_terrain.base_nv, g_terrain.base_nt, g_terrain.base_nobj);
        g_terrain.tile[slot].used = 0;
    }
    if (!g_terrain.have_base)
    {
        const gmb_3d_scene_geom_t* g = gmb_3d_scene_geom();
        g_terrain.base_nv = g->nv;
        g_terrain.base_nt = g->nt;
        g_terrain.base_nobj = g->nobj;
        g_terrain.have_base = 1;
    }

    /* ENU di ogni nodo e centro del tile (per portare i vertici vicini
     * all'oggetto). Fuori dall'extent del campo la quota è 0: il campo non
     * inventa un'altezza, come `GEO.TERRAINZ`. */
    geo_vec3 enu[TERRAIN_GRID * TERRAIN_GRID];
    for (int j = 0; j < TERRAIN_GRID; j++)
    {
        /* `j` cresce verso NORD (da lat_s a lat_n): così la seconda riga di vertici
         * va verso +z come il verso frontale delle facce. Con `j` verso sud la mesh
         * veniva specchiata in z e TUTTI i triangoli finivano in CULLED (misurato:
         * 0 disegnati, 120 con `TWOSIDED on`). */
        const double lat = lat_s + (lat_n - lat_s)
                         * (double)j / (double)TERRAIN_GRID_CELLS;
        for (int i = 0; i < TERRAIN_GRID; i++)
        {
            const double lon = lon_w + (lon_e - lon_w)
                             * (double)i / (double)TERRAIN_GRID_CELLS;
            const double z = gmb_scene_terrain_z(lon, lat);
            if (terrain_enu(&g_terrain.frame, lon, lat, z, &enu[j * TERRAIN_GRID + i]) != 0)
            {
                gmb_3d_set_error("SCENE TERRAIN TILE: conversione ENU fallita");
                return GMB_3D_E_ARG;
            }
        }
    }
    const int mid = (TERRAIN_GRID / 2) * TERRAIN_GRID + (TERRAIN_GRID / 2);
    const geo_vec3 c = enu[mid];

    /* Un oggetto per tile: tinta del terreno, luce piena, nessun flag di
     * materiale. `gmb_scene_object_flags` lo rende l'oggetto CORRENTE. */
    if (gmb_scene_object_flags(150, 165, 120, 0, 255) != GMB_3D_OK)
        return GMB_3D_E_NOMEM;
    const int obj = gmb_3d_scene_geom()->nobj - 1;

    for (int j = 0; j < TERRAIN_GRID; j++)
    {
        for (int i = 0; i < TERRAIN_GRID; i++)
        {
            const geo_vec3* v = &enu[j * TERRAIN_GRID + i];
            if (gmb_scene_vertex(v->x - c.x, v->z - c.z, v->y - c.y,
                                 (double)i / (double)TERRAIN_GRID_CELLS,
                                 (double)j / (double)TERRAIN_GRID_CELLS)
                != GMB_3D_OK)
                return GMB_3D_E_NOMEM;
        }
    }
    /* Due triangoli per cella, col verso FRONTALE del rasterizzatore: la faccia
     * rivolta in ALTO (+y) si dichiara (i,j) → (i,j+1) → (i+1,j+1) → (i+1,j), cioè con
     * la `y` di scena (l'alto) come normale uscente. L'ordine opposto finisce tutto in
     * CULLED — misurato sul banco (una griglia piana vista dall'alto: 0 disegnati con
     * un verso, 5 con l'altro) — e il MiniTest lo fissa con DRAWN > 0. */
    for (int j = 0; j < TERRAIN_GRID_CELLS; j++)
    {
        for (int i = 0; i < TERRAIN_GRID_CELLS; i++)
        {
            const int a = j * TERRAIN_GRID + i;
            const int b = (j + 1) * TERRAIN_GRID + i;
            const int cc = (j + 1) * TERRAIN_GRID + i + 1;
            const int d = j * TERRAIN_GRID + i + 1;
            if (gmb_scene_quad(a, b, cc, d) != GMB_3D_OK) return GMB_3D_E_NOMEM;
        }
    }
    /* Posizione dell'oggetto = centro del tile in ENU (i vertici sono relativi). */
    if (gmb_scene_objpos(c.x, c.z, c.y, 0.0) != GMB_3D_OK) return GMB_3D_E_ARG;

    g_terrain.tile[slot].used = 1;
    g_terrain.tile[slot].lod = lod;
    g_terrain.tile[slot].x = x;
    g_terrain.tile[slot].y = y;
    g_terrain.tile[slot].obj = obj;
    gmb_3d_set_error("");
    return GMB_3D_OK;
}

/* `SCENE TERRAIN TILE lod, x, y`: rende residente il tile, campionando il campo.
 * Lo stesso tile richiesto due volte si ricostruisce (un campo aggiornato si
 * vede senza `RESET`); un tile nuovo prende uno slot libero. Errore esplicito se
 * i 64 slot sono pieni: nessuna espulsione silenziosa. */
int64_t gmb_scene_terrain_tile(int64_t lod, int64_t x, int64_t y)
{
    const int64_t v[3] = { lod, x, y };
    for (int k = 0; k < 3; k++)
    {
        if (v[k] < 0 || v[k] > (int64_t)1 << TERRAIN_MAX_LOD)
        {
            gmb_3d_set_error("SCENE TERRAIN TILE: lod 0..22 e x, y in 0..2^lod-1");
            return GMB_3D_E_ARG;
        }
    }
    double w, e, n_, s;
    if (terrain_tile_extent((int)lod, (int)x, (int)y, &w, &e, &n_, &s) != 0)
    {
        gmb_3d_set_error("SCENE TERRAIN TILE: lod 0..22 e x, y in 0..2^lod-1");
        return GMB_3D_E_ARG;
    }
    for (int t = 0; t < GMB_3D_TERRAIN_TILE_SLOTS; t++)
    {
        if (g_terrain.tile[t].used && g_terrain.tile[t].lod == (int)lod
            && g_terrain.tile[t].x == (int)x && g_terrain.tile[t].y == (int)y)
            return terrain_build_tile(t, (int)lod, (int)x, (int)y);
    }
    for (int t = 0; t < GMB_3D_TERRAIN_TILE_SLOTS; t++)
    {
        if (!g_terrain.tile[t].used)
        {
            const int64_t rc = terrain_build_tile(t, (int)lod, (int)x, (int)y);
            if (rc == GMB_3D_OK) g_terrain.ntiles++;
            return rc;
        }
    }
    gmb_3d_set_error("SCENE TERRAIN TILE: 64 tile residenti (RESET per liberare)");
    return GMB_3D_E_ARG;
}
