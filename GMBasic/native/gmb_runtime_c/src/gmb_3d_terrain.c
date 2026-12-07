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
 *  - i TILE residenti (`SCENE TERRAIN TILE lod, x, y` oppure la sua scelta
 *    automatica): ognuno è UN oggetto mesh normale della scena, costruito una
 *    volta e rintracciato per indice.
 *
 * Convenzioni SCENE: x = est, y = alto, z = nord. Ogni tile porta i propri vertici
 * RELATIVI al centro del tile (l'oggetto è posizionato lì): a 100 km dall'ancora
 * un float non tiene il millimetro, e la posizione dell'oggetto la porta il
 * modello, non il vertice.
 *
 * P10.3 — SELEZIONE e RESIDENZA (questo passo). La scena chiede da sé i tile che
 * servono alla camera, invece di aspettare un `TILE` per ognuno:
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
 *    le gambe);
 *  - RICOSTRUZIONE: la geometria del terreno è la CODA della scena. Quando il
 *    set cambia si taglia alla base e si ricostruiscono i tile in ordine
 *    (lod, x, y): nessun vertice si accumula e l'insieme è deterministico. Una
 *    scena con `SCENE LINE` non si può tagliare (`gmb_3d_scene_truncate` lo
 *    rifiuta): l'errore è esplicito e il set precedente resta quello della scena.
 *
 * Un tile dichiarato con `SCENE TERRAIN TILE lod, x, y` è PINNATO: resta
 * residente anche quando la selezione non lo chiede, ed è ricostruito insieme
 * agli altri (le due liste si uniscono, senza duplicati).
 *
 * Fuori perimetro di questo passo (dichiarato nel piano): morphing e skirts
 * (P10.4), lettori MBTiles/TMS/XYZ e cache su disco (P10.5/P10.6).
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

/* Tetti del passo: il tetto dei 200k triangoli di P5 regge 64 tile da 2048, e la
 * RESIDENT può chiederne fino a 256 (524.288 triangoli, ancora sotto i 2,09 M
 * del tetto dei triangoli della scena). */
#define TERRAIN_MAX_LOD 22

/* P10.3 — parametri della selezione. `maxlod` 18 è il default del profilo
 * geodetico (§P10.2.5: `SCENE TERRAIN PROFILE` lo renderà dichiarabile); l'SSE
 * è in pixel di schermo, così il dettaglio non dipende dalla risoluzione. */
#define TERRAIN_SELECT_MAXLOD    18
#define TERRAIN_SSE_DEFAULT      8.0
#define TERRAIN_SSE_MIN          0.1
#define TERRAIN_SSE_MAX          1024.0
#define TERRAIN_RESIDENT_DEFAULT 64
#define TERRAIN_RESIDENT_MAX     256
/* Isteresi del merge: si torna foglia solo sotto metà del target (banda 2×). */
#define TERRAIN_HYSTERESIS       0.5

/* Chiave di un tile: (lod, x, y) e il flag di pin. Il confronto — e quindi
 * l'ordine, l'unicità e il test «stesso insieme» — guarda SOLO la terna: il pin
 * è un attributo, non parte dell'identità. */
typedef struct terrain_key {
    int lod, x, y;
    int pinned;
} terrain_key_t;

typedef struct terrain_tile {
    int used;
    int pinned;           /* SCENE TERRAIN TILE: resta residente a prescindere */
    int lod, x, y;
    int obj;              /* indice BASE 0 dell'oggetto della scena */
} terrain_tile_t;

static struct {
    geo_terrain_field* field;      /* NULL = nessun campo dichiarato */
    int      have_origin;
    double   lon0, lat0, h0;
    geo_frame frame;
    terrain_tile_t tile[GMB_3D_TERRAIN_TILE_SLOTS];
    int      ntiles;
    /* Conteggi della scena PRIMA del primo tile: la geometria dei tile è la
     * CODA della scena, quindi ricostruirla riporta prima a questi numeri. */
    int      base_nv, base_nt, base_nobj;
    int      have_base;
    /* P10.3 — selezione e residenza. */
    double   sse_target;           /* pixel (default 8) */
    int      resident_cap;         /* tetto delle foglie (default 64) */
    double   zmin, zmax;           /* quote min/max del campo (AABB dei tile) */
    int      dirty;                /* 1 = quote/parametri cambiati: ricostruire */
    terrain_key_t pinned[GMB_3D_TERRAIN_TILE_SLOTS];
    int      npinned;
    terrain_key_t auto_set[GMB_3D_TERRAIN_TILE_SLOTS];
    int      nauto;
    terrain_key_t prev[GMB_3D_TERRAIN_TILE_SLOTS];   /* isteresi: set della volta prima */
    int      nprev;
    int      have_prev;
    terrain_key_t resident[GMB_3D_TERRAIN_TILE_SLOTS];
    int      nresident;
} g_terrain;

/* ── chiavi dei tile ─────────────────────────────────────────────────────── */

/* -1/0/1 sull'ordine (lod, x, y): UNA sede, la usano inserimento e confronto. */
static int terrain_key_cmp(const terrain_key_t* a, const terrain_key_t* b)
{
    if (a->lod != b->lod) return a->lod < b->lod ? -1 : 1;
    if (a->x != b->x) return a->x < b->x ? -1 : 1;
    if (a->y != b->y) return a->y < b->y ? -1 : 1;
    return 0;
}

/* Inserisce in ordine senza duplicati. 1 = inserito, 0 = già presente o pieno. */
static int terrain_key_add(terrain_key_t* arr, int* n, int cap,
                           int lod, int x, int y, int pinned)
{
    terrain_key_t k;
    k.lod = lod; k.x = x; k.y = y; k.pinned = pinned;
    int lo = 0, hi = *n;
    while (lo < hi)                       /* ricerca binaria del punto d'ordine */
    {
        const int mid = (lo + hi) / 2;
        const int c = terrain_key_cmp(&arr[mid], &k);
        if (c == 0) return 0;
        if (c < 0) lo = mid + 1; else hi = mid;
    }
    if (*n >= cap) return 0;
    for (int i = *n; i > lo; i--) arr[i] = arr[i - 1];
    arr[lo] = k;
    (*n)++;
    return 1;
}

/* ── stato ───────────────────────────────────────────────────────────────── */

/* SCENE RESET / SCENE CLEAR hanno tolto la geometria: i tile non sono più nella
 * scena e la base della coda non vale più. Il CAMPO e l'ANCORA restano — sono
 * geografia, come la texture è materiale — quindi la selezione riparte al
 * prossimo frame invece di disegnare sopra conteggi morti. */
void gmb_3d_terrain_scene_cleared(void)
{
    memset(g_terrain.tile, 0, sizeof(g_terrain.tile));
    g_terrain.ntiles = 0;
    g_terrain.have_base = 0;
    g_terrain.npinned = 0;
    g_terrain.nauto = 0;
    g_terrain.nprev = 0;
    g_terrain.have_prev = 0;
    g_terrain.nresident = 0;
    g_terrain.dirty = 1;
}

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
    /* I parametri della selezione (SSE, RESIDENT) sono impostazioni della scena
     * come la VIEW: RESET li azzera, e GRID li riporta ai default. */
    const double sse_keep = g_terrain.sse_target;
    const int cap_keep = g_terrain.resident_cap;
    (void)gmb_scene_terrain_reset();
    g_terrain.field = f;
    g_terrain.sse_target = sse_keep > 0.0 ? sse_keep : TERRAIN_SSE_DEFAULT;
    g_terrain.resident_cap = cap_keep > 0 ? cap_keep : TERRAIN_RESIDENT_DEFAULT;
    g_terrain.zmin = g_terrain.zmax = 0.0;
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
    /* Il rilievo del campo serve all'AABB dei tile (culling) e le quote sono
     * cambiate: i tile residenti vanno ricostruiti al prossimo giro. */
    if (z < g_terrain.zmin) g_terrain.zmin = z;
    if (z > g_terrain.zmax) g_terrain.zmax = z;
    g_terrain.dirty = 1;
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
    g_terrain.npinned = g_terrain.nauto = g_terrain.nprev = g_terrain.nresident = 0;
    g_terrain.have_prev = 0;
    g_terrain.dirty = 1;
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

/* Lod del tile residente PIÙ FINE che copre il punto, −1 se nessuno: la lettura
 * `SCENE.TERRAINLOD(lon, lat)` (la stessa domanda di TERRAINVALID, con la
 * risposta in più). */
double gmb_scene_terrain_lod(double lon, double lat)
{
    int best = -1;
    for (int t = 0; t < GMB_3D_TERRAIN_TILE_SLOTS; t++)
    {
        if (!g_terrain.tile[t].used) continue;
        double w, e, n_, s;
        if (terrain_tile_extent(g_terrain.tile[t].lod, g_terrain.tile[t].x,
                                g_terrain.tile[t].y, &w, &e, &n_, &s) != 0) continue;
        if (lon >= w && lon <= e && lat <= n_ && lat >= s
            && g_terrain.tile[t].lod > best)
            best = g_terrain.tile[t].lod;
    }
    return (double)best;
}

/* Triangoli del terreno nella scena: un tile porta sempre 2048 triangoli (32×32
 * celle, due per cella), quindi la lettura è la somma dei tile residenti e non
 * un secondo conteggio da tenere allineato a quello del rasterizzatore. */
int64_t gmb_scene_terrain_tris(void)
{
    return (int64_t)g_terrain.ntiles * (int64_t)TERRAIN_TILE_TRIS;
}

/* ── costruzione del tile ────────────────────────────────────────────────── */

/* (lon, lat, quota) → ENU assoluto nel frame dell'ancora. 0 = errore. */
static int terrain_enu(const geo_frame* f, double lon, double lat, double z, geo_vec3* out)
{
    geo_vec3 ecef;
    if (geo_geodetic_to_ecef(geo_ellipsoid_wgs84(), lon, lat, z, &ecef) != 0) return -1;
    return geo_ecef_to_enu(f, &ecef, out) == 0 ? 0 : -1;
}

/* Costruisce il tile nello slot dato: 33×33 vertici campionati dal CAMPO, quote
 * per nodo, ENU con l'ellissoide, un oggetto mesh per tile. La scena è la
 * facciata di sempre: `gmb_scene_object_flags` + i push di VERTEX/QUAD.
 * ATOMICO: la riserva di vertici/triangoli avviene prima di scrivere. La
 * geometria precedente è già stata tolta dal chiamante (`terrain_rebuild`),
 * quindi qui non si taglia niente. */
static int64_t terrain_build_tile(int slot, const terrain_key_t* k)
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
    if (terrain_tile_extent(k->lod, k->x, k->y, &lon_w, &lon_e, &lat_n, &lat_s) != 0)
    {
        gmb_3d_set_error("SCENE TERRAIN TILE: lod 0..22 e x, y in 0..2^lod-1");
        return GMB_3D_E_ARG;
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
    g_terrain.tile[slot].pinned = k->pinned;
    g_terrain.tile[slot].lod = k->lod;
    g_terrain.tile[slot].x = k->x;
    g_terrain.tile[slot].y = k->y;
    g_terrain.tile[slot].obj = obj;
    gmb_3d_set_error("");
    return GMB_3D_OK;
}

/* L'insieme che la scena disegna: i tile PINNATI più la selezione automatica,
 * in ordine (lod, x, y) e senza duplicati (un tile pinnato che la selezione
 * chiede comunque resta pinnato). */
static int terrain_union(terrain_key_t* out, int cap)
{
    int n = 0;
    for (int i = 0; i < g_terrain.npinned; i++)
        terrain_key_add(out, &n, cap, g_terrain.pinned[i].lod, g_terrain.pinned[i].x,
                        g_terrain.pinned[i].y, 1);
    for (int i = 0; i < g_terrain.nauto; i++)
        terrain_key_add(out, &n, cap, g_terrain.auto_set[i].lod, g_terrain.auto_set[i].x,
                        g_terrain.auto_set[i].y, 0);
    return n;
}

/* 1 = l'insieme dato è già quello disegnato nella scena. */
static int terrain_same_resident(const terrain_key_t* keys, int n)
{
    if (n != g_terrain.nresident) return 0;
    for (int i = 0; i < n; i++)
        if (terrain_key_cmp(&keys[i], &g_terrain.resident[i]) != 0) return 0;
    return 1;
}

/* Ricostruisce la coda geometrica della scena: taglia alla base e accoda i tile
 * nell'ordine dato. Su errore la scena torna alla base (nessun tile a metà). */
static int64_t terrain_rebuild(const terrain_key_t* keys, int n)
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
    gmb_3d_scene_truncate(g_terrain.base_nv, g_terrain.base_nt, g_terrain.base_nobj);
    const gmb_3d_scene_geom_t* g = gmb_3d_scene_geom();
    if (g->nv != g_terrain.base_nv || g->nt != g_terrain.base_nt
        || g->nobj != g_terrain.base_nobj)
    {
        /* `gmb_3d_scene_truncate` non taglia una scena con segmenti: ricostruire
         * accoderebbe una seconda copia dei tile. Errore esplicito, scena com'era. */
        gmb_3d_set_error("SCENE TERRAIN: la coda della scena non si puo' tagliare (SCENE LINE)");
        return GMB_3D_E_ARG;
    }
    memset(g_terrain.tile, 0, sizeof(g_terrain.tile));
    g_terrain.ntiles = 0;
    g_terrain.nresident = 0;
    for (int i = 0; i < n; i++)
    {
        const int64_t rc = terrain_build_tile(i, &keys[i]);
        if (rc != GMB_3D_OK)
        {
            gmb_3d_scene_truncate(g_terrain.base_nv, g_terrain.base_nt, g_terrain.base_nobj);
            memset(g_terrain.tile, 0, sizeof(g_terrain.tile));
            g_terrain.ntiles = 0;
            return rc;
        }
        g_terrain.resident[i] = keys[i];
    }
    g_terrain.nresident = n;
    g_terrain.ntiles = n;
    g_terrain.dirty = 0;
    gmb_3d_set_error("");
    return GMB_3D_OK;
}

/* `SCENE TERRAIN TILE lod, x, y`: rende residente (e PINNATO) il tile,
 * campionando il campo. Lo stesso tile richiesto due volte è una ricostruzione,
 * non una seconda copia; il resto dell'insieme resta quello della selezione. */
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

    /* Il pin si aggiunge PRIMA di costruire; se la ricostruzione fallisce la
     * lista torna quella di prima (un errore non lascia un pin fantasma). */
    terrain_key_t saved[GMB_3D_TERRAIN_TILE_SLOTS];
    const int nsaved = g_terrain.npinned;
    if (nsaved > 0)
        memcpy(saved, g_terrain.pinned, sizeof(terrain_key_t) * (size_t)nsaved);
    int added = 0;
    for (int i = 0; i < g_terrain.npinned; i++)
        if (g_terrain.pinned[i].lod == (int)lod && g_terrain.pinned[i].x == (int)x
            && g_terrain.pinned[i].y == (int)y) { added = 1; break; }
    if (!added && g_terrain.npinned >= GMB_3D_TERRAIN_TILE_SLOTS)
    {
        gmb_3d_set_error("SCENE TERRAIN TILE: 256 tile residenti (RESET per liberare)");
        return GMB_3D_E_ARG;
    }
    if (!added)
        terrain_key_add(g_terrain.pinned, &g_terrain.npinned, GMB_3D_TERRAIN_TILE_SLOTS,
                        (int)lod, (int)x, (int)y, 1);

    terrain_key_t keys[GMB_3D_TERRAIN_TILE_SLOTS];
    const int n = terrain_union(keys, GMB_3D_TERRAIN_TILE_SLOTS);
    const int64_t rc = terrain_rebuild(keys, n);
    if (rc != GMB_3D_OK)
    {
        g_terrain.npinned = nsaved;
        if (nsaved > 0) memcpy(g_terrain.pinned, saved, sizeof(terrain_key_t) * (size_t)nsaved);
        return rc;
    }
    return GMB_3D_OK;
}

/* ── P10.3: selezione SSE e residenza automatica ─────────────────────────── */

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
    const double lon_span = f->max_lon - f->min_lon;
    const double lat_span = f->max_lat - f->min_lat;
    int lod = 0;
    while (lod < TERRAIN_SELECT_MAXLOD)
    {
        const double n = (double)(1 << lod);
        if (360.0 / n <= lon_span && 180.0 / n <= lat_span) break;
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
    mn[1] = (float)(g_terrain.zmin - 1.0);
    mx[1] = (float)(g_terrain.zmax + 1.0);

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
} terrain_sel_t;

static void terrain_select_node(terrain_sel_t* s, int lod, int x, int y)
{
    terrain_key_t k;
    k.lod = lod; k.x = x; k.y = y; k.pinned = 0;
    double d = 0.0, cell = 0.0;
    if (terrain_node_cull(&k, s->planes, s->eye, s->far_plane, &d, &cell)) return;

    const double dd = d > 0.5 ? d : 0.5;      /* dentro il tile: dettaglio massimo */
    const double sse = cell * s->screen_h / (2.0 * s->tan_half * dd);
    int split = (sse > s->sse) && lod < TERRAIN_SELECT_MAXLOD;
    if (!split && lod < TERRAIN_SELECT_MAXLOD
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
    terrain_key_add(s->keys, &s->n, s->cap, lod, x, y, 0);
}

/* Radici: i tile al lod base che toccano il campo. `eps` sulla coordinata
 * MAGGIORE, così un extent che finisce esattamente su un bordo non porta dentro
 * il tile successivo (che condividerebbe solo la linea di confine). */
static void terrain_select_roots(terrain_sel_t* s)
{
    const geo_terrain_field* f = g_terrain.field;
    const int base = terrain_base_lod();
    const int n = 1 << base;
    const double tw = 360.0 / (double)n;
    const double th = 180.0 / (double)n;
    const double eps = 1e-9;

    int x0 = (int)floor((f->min_lon + 180.0) / tw);
    int x1 = (int)floor((f->max_lon + 180.0 - eps) / tw);
    int y0 = (int)floor((90.0 - f->max_lat) / th);
    int y1 = (int)floor((90.0 - f->min_lat - eps) / th);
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
    if (g_terrain.field == NULL || !g_terrain.have_origin) return GMB_3D_OK;

    float eye[3], yaw = 0.0f, pitch = 0.0f;
    double fov_deg = 60.0, far_plane = 300.0;
    int w = 0, h = 0;
    gmb_3d_scene_view_params(eye, &yaw, &pitch, &fov_deg, &w, &h, &far_plane);
    if (w <= 0 || h <= 0)
    {
        gmb_3d_set_error("SCENE TERRAIN UPDATE: serve una vista (SCENE VIEW)");
        return GMB_3D_E_ARG;
    }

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
    sel.tan_half = tan(fov_deg * k * 0.5);
    if (!(sel.tan_half > 1e-9)) sel.tan_half = 1e-9;
    float planes[6][4];
    gmb_3d_frustum_planes(vp, planes);
    sel.planes = planes;

    if (g_terrain.dirty) { g_terrain.nauto = 0; g_terrain.have_prev = 0; }
    terrain_select_roots(&sel);
    g_terrain.nauto = sel.n;
    if (sel.n > 0) memcpy(g_terrain.auto_set, sel.keys, sizeof(terrain_key_t) * (size_t)sel.n);

    terrain_key_t keys[GMB_3D_TERRAIN_TILE_SLOTS];
    const int n = terrain_union(keys, GMB_3D_TERRAIN_TILE_SLOTS);
    int64_t rc = GMB_3D_OK;
    /* Il set precedente resta la memoria dell'isteresi anche quando la
     * ricostruzione non serve (stessa camera = stesso insieme). */
    const int changed = !terrain_same_resident(keys, n);
    if (changed || g_terrain.dirty || g_terrain.nresident != n) rc = terrain_rebuild(keys, n);
    if (rc == GMB_3D_OK)
    {
        g_terrain.nprev = sel.n;
        if (sel.n > 0) memcpy(g_terrain.prev, sel.keys, sizeof(terrain_key_t) * (size_t)sel.n);
        g_terrain.have_prev = sel.n > 0;
        g_terrain.dirty = 0;
    }
    return rc;
}
