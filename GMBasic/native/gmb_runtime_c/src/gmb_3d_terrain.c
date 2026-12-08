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
 * P10.4 — MORPHING e SKIRTS (questo passo). Il passaggio di LOD non si vede:
 *  - ogni tile ha un fattore di morph `t` (0 = forma del genitore, 1 = quota
 *    propria) derivato dalla sua SSE nella banda del target e QUANTIZZATO a 8
 *    passi: dentro la banda il tile nasce con la forma del genitore e prende la
 *    propria solo quando l'SSE arriva al target; il passo 0..8 è un campo della
 *    chiave, quindi due camere nello stesso passo danno gli stessi vertici;
 *  - la quota del genitore non è un secondo campo: i nodi del genitore cadono
 *    sugli indici PARI della griglia del figlio (32 celle, passo doppio) e il
 *    delta `dz` è il bilineare su quei nodi meno la quota propria (spazio MESH,
 *    `gmb_3d_terrain_mesh.c`: nessuna formula geodetica in più);
 *  - una SKIRT di 2 m chiude il bordo: un anello di vertici abbassati e una
 *    striscia per lato (128 vertici e 256 triangoli in più per tile), con la
 *    faccia rivolta FUORI (l'anello è antiorario visto dall'alto);
 *  - il cambio di passo si scrive IN PLACE (`terrain_update_verts`): la coda
 *    della scena non si taglia e gli altri tile non si toccano. E quando
 *    l'INSIEME cambia, i tile che restano non si ricampionano: il loro blocco
 *    (posizioni e UV) si ricopia dallo snapshot della coda precedente, si
 *    costruiscono solo i tile nuovi.
 *
 * Fuori perimetro di questo passo (dichiarato nel piano): lettori
 * MBTiles/TMS/XYZ e cache su disco (P10.5/P10.6).
 */
#include "gmb_3d_internal.h"
#include "gmb_3d_terrain_mesh.h"
#include "gmb_3d_terrain_src.h"
#include "gmbgeo_terrain.h"
#include "gmbgeo_tile.h"   /* profilo della piramide: `SCENE TERRAIN PROFILE` */

#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>   /* strcasecmp: `kind$` di SOURCE non distingue maiuscole */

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
/* P10.4 — morphing quantizzato (8 passi, §P10.4.6) e fascia di bordo. La skirt
 * di default 2 m chiude la fessura fra LOD adiacenti (il tile grosso non ha i
 * nodi dispari del bordo): 0 la spegne, ed è una scelta dichiarata. */
#define TERRAIN_MORPH_STEPS      8
#define TERRAIN_SKIRT_DEFAULT    2.0
#define TERRAIN_SKIRT_MAX        1000.0

/* Chiave di un tile: (lod, x, y), il flag di pin e il PASSO di morph (P10.4).
 * Il confronto — e quindi l'ordine, l'unicità e il test «stesso insieme» — guarda
 * SOLO la terna: pin e morph sono attributi, non parte dell'identità (l'insieme
 * resta lo stesso quando cambia il solo morph, e allora si riscrive in place). */
typedef struct terrain_key {
    int lod, x, y;
    int pinned;
    int morph;            /* 0 = forma del genitore, 8 = quota propria */
} terrain_key_t;

typedef struct terrain_tile {
    int used;
    int pinned;           /* SCENE TERRAIN TILE: resta residente a prescindere */
    int lod, x, y;
    int obj;              /* indice BASE 0 dell'oggetto della scena */
    /* P10.4: la forma del tile, per riscriverlo in place senza ricostruirlo. */
    int morph;            /* passo di morph con cui è costruito */
    int first_vert, nv;   /* run dei vertici nella scena */
    int first_tri, nt;    /* run dei triangoli */
    float cx, cy, cz;     /* OBJPOS (scene x,y,z), per ricopiare il blocco */
    /* P10.5: le quote PROPRIE del tile (33×33, riga `j` verso nord). Dal campo
     * o dalla sorgente (decodifica): da qui in poi mesh, morph e
     * `SCENE.TERRAINMORPHZ` leggono UNA sola copia, non tre campionamenti. */
    double h[TERRAIN_GRID * TERRAIN_GRID];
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
    /* P10.4 — morphing e skirts. */
    int      morph_on;             /* 1 = morphing attivo (default) */
    double   morph_forced;         /* < 0 = automatico dall'SSE, 0..1 = forzato */
    double   skirt;                /* metri sotto il bordo (default 2, 0 = spenta) */
    int      built_verts;          /* vertici per tile dell'ultima coda costruita */
    int      built_tris;           /* triangoli per tile dell'ultima coda */
    /* P10.5/P10.6: lo snapshot NON è più ricopiabile (sorgente/codifica/cache/
     * offline cambiati). Ricostruire copiando dallo snapshot rimetterebbe la
     * quota VECCHIA anche quando il tile è lo stesso. */
    int      snap_stale;
    /* Resti di P10 — la GRIGLIA della piramide (`SCENE TERRAIN PROFILE`): profilo
     * 0 geodetico / 1 Mercatore e livello massimo della discesa. `have_prof`
     * perché l'inizializzatore statico non può chiamare `geo_profile_*`: al primo
     * uso (e dopo un RESET) si parte dal geodetico con maxlod 18. */
    geo_profile prof;
    int      have_prof;
    int      maxlod;
} g_terrain = {
    /* I default del piano valgono dal PRIMO uso, non solo dopo un TERRAIN RESET:
     * senza questo inizializzatore un `GRID` come primo comando (nessun RESET
     * prima) conservava lo zero di BSS e nasceva con morph spento e skirt 0. */
    .morph_on = 1,
    .morph_forced = -1.0,
    .skirt = TERRAIN_SKIRT_DEFAULT,
    .maxlod = -1            /* «mai scelto» → 18 al primo uso, mai 0 */
};

/* Snapshot della coda precedente (P10.4): quando l'insieme cambia, i tile che
 * restano si ricopiano da qui invece di ricampionare il campo. Si alloca solo
 * quando un tile c'è stato davvero (`realloc` alla prima ricostruzione) e vive
 * finché la scena non si azzera: nessuna allocazione per frame. */
static struct {
    float*       verts;   /* x, y, z, u, v per vertice, dalla base in poi */
    int          cap;     /* vertici riservati */
    int          n;       /* vertici validi (0 = niente da riusare) */
    int          chunk;   /* vertici per tile della coda salvata */
    int          ntiles;
    terrain_key_t keys[GMB_3D_TERRAIN_TILE_SLOTS];
    int          morph[GMB_3D_TERRAIN_TILE_SLOTS];
    float        cx[GMB_3D_TERRAIN_TILE_SLOTS];
    float        cy[GMB_3D_TERRAIN_TILE_SLOTS];
    float        cz[GMB_3D_TERRAIN_TILE_SLOTS];
    /* La forma propria viaggia con il blocco: ricopiare un tile senza le quote
     * obbligherebbe a ricampionare (o a rileggere la sorgente) per niente. */
    double       h[GMB_3D_TERRAIN_TILE_SLOTS][TERRAIN_GRID * TERRAIN_GRID];
} g_snap;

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
                           int lod, int x, int y, int pinned, int morph)
{
    terrain_key_t k;
    k.lod = lod; k.x = x; k.y = y; k.pinned = pinned; k.morph = morph;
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
    /* `SCENE RESET` riporta la scena allo stato iniziale: anche le OPZIONI del
     * terreno tornano ai default (morphing attivo, fattore automatico, skirt di
     * 2 m). Senza, un programma che finisce con `MORPH off` lasciava il morph
     * spento al programma successivo nello stesso processo (le gambe gestite
     * girano una dopo l'altra): divergenza IL/PCode/VM-C al primo UPDATE. */
    g_terrain.morph_on = 1;
    g_terrain.morph_forced = -1.0;
    g_terrain.skirt = TERRAIN_SKIRT_DEFAULT;
    /* Anche la griglia della piramide torna al default (geodetico, maxlod 18):
     * `have_prof` a 0 la fa rinascere al primo uso. */
    g_terrain.have_prof = 0;
    g_terrain.maxlod = -1;      /* «mai scelto» → 18 al primo uso (non 0!) */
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
    /* P10.4: morphing attivo e skirt di 2 m sono i default del piano; il fattore
     * -1 significa «automatico dall'SSE». Lo snapshot della coda non serve più. */
    g_terrain.morph_on = 1;
    g_terrain.morph_forced = -1.0;
    g_terrain.skirt = TERRAIN_SKIRT_DEFAULT;
    /* P10.5/P10.6: sorgente, cache, contatori e handle SQLite tornano a zero
     * (RESET riporta la scena allo stato iniziale, opzioni comprese). */
    gmb_terrain_src_cleared();
    free(g_snap.verts);
    memset(&g_snap, 0, sizeof(g_snap));
    /* `memset(&g_terrain, 0, …)` azzera anche il tetto: -1 = «mai scelto»,
     * così il default resta 18 e non 0 (0 = un solo tile per il mondo intero). */
    g_terrain.maxlod = -1;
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
    const int morph_keep = g_terrain.morph_on;
    const double forced_keep = g_terrain.morph_forced;
    const double skirt_keep = g_terrain.skirt;
    (void)gmb_scene_terrain_reset();
    g_terrain.field = f;
    g_terrain.sse_target = sse_keep > 0.0 ? sse_keep : TERRAIN_SSE_DEFAULT;
    g_terrain.resident_cap = cap_keep > 0 ? cap_keep : TERRAIN_RESIDENT_DEFAULT;
    g_terrain.morph_on = morph_keep;
    g_terrain.morph_forced = forced_keep;
    g_terrain.skirt = skirt_keep;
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

/* Profilo della piramide: al primo uso (e dopo un RESET) nasce geodetico con
 * `maxlod` 18, i default del piano. Una sola sede: extent dei tile, radice della
 * discesa e tetto del livello leggono tutti da qui. */
static geo_profile* terrain_profile(void)
{
    if (!g_terrain.have_prof)
    {
        geo_profile_wgs84_geodetic(&g_terrain.prof);
        g_terrain.have_prof = 1;
    }
    /* `maxlod` < 0 = «mai scelto»: è il default da cui parte `PROFILE` omesso.
     * Il valore 0 è un tetto VALIDO (tutto il mondo in un tile), quindi la
     * sentinella non può essere 0: dopo `SCENE RESET` si riparte da 18. */
    if (g_terrain.maxlod < 0 || g_terrain.maxlod > TERRAIN_MAX_LOD)
        g_terrain.maxlod = TERRAIN_SELECT_MAXLOD;
    return &g_terrain.prof;
}

/* Livello massimo della discesa: il più stretto fra quello chiesto e il tetto del
 * profilo (una griglia geodetica globale arriva a 22, non oltre). */
static int terrain_maxlod(void)
{
    const geo_profile* p = terrain_profile();
    const int cap = p->max_level;
    return g_terrain.maxlod < cap ? g_terrain.maxlod : cap;
}

/* Estensione geografica di un tile (gradi): griglia 2^lod del PROFILO corrente
 * con `y` verso SUD, la convenzione di `TileKey` (§P10.1.3). Il calcolo è di
 * `gmbgeo` (`geo_tile_get_extent`): qui non c'è una seconda formula. */
static int terrain_tile_extent(int lod, int x, int y,
                               double* lon_w, double* lon_e,
                               double* lat_n, double* lat_s)
{
    geo_tile_key k;
    geo_tile_extent e;
    k.lod = lod; k.x = x; k.y = y;
    if (!geo_tile_get_extent(terrain_profile(), &k, &e)) return -1;
    *lon_w = e.min_x;
    *lon_e = e.max_x;
    *lat_n = e.max_y;
    *lat_s = e.min_y;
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

/* Triangoli del terreno nella scena: la somma dei triangoli dei tile residenti
 * (2048 per tile, più 256 per l'anello delle skirts quando è accesa), quindi la
 * lettura non è un secondo conteggio da tenere allineato a quello del
 * rasterizzatore: legge il run che i tile hanno davvero. */
int64_t gmb_scene_terrain_tris(void)
{
    int64_t n = 0;
    for (int t = 0; t < GMB_3D_TERRAIN_TILE_SLOTS; t++)
        if (g_terrain.tile[t].used) n += (int64_t)g_terrain.tile[t].nt;
    return n;
}

/* ── costruzione del tile ────────────────────────────────────────────────── */

/* P10.4 — forma di un tile: 33×33 nodi più l'anello delle skirts (128 vertici e
 * 256 triangoli, uno per lato di ogni cella di bordo). */
static int terrain_skirt_on(void) { return g_terrain.skirt > 0.0; }
static int terrain_ring_count(void) { return 4 * TERRAIN_GRID_CELLS; }
static int terrain_tile_verts(void)
{
    return TERRAIN_GRID * TERRAIN_GRID + (terrain_skirt_on() ? terrain_ring_count() : 0);
}
static int terrain_tile_tris(void)
{
    return TERRAIN_TILE_TRIS + (terrain_skirt_on() ? 2 * terrain_ring_count() : 0);
}

/* Passo di morph da un fattore 0..1 (8 passi, §P10.4.6). */
static int terrain_morph_steps_from(double t)
{
    int q = (int)(t * (double)TERRAIN_MORPH_STEPS + 0.5);
    if (q < 0) q = 0;
    if (q > TERRAIN_MORPH_STEPS) q = TERRAIN_MORPH_STEPS;
    return q;
}

/* Passo di un tile PINNATO: la sua forma è quella propria (o il fattore forzato
 * dai test), perché non nasce da una soglia di SSE. */
static int terrain_pinned_morph(void)
{
    if (!g_terrain.morph_on) return TERRAIN_MORPH_STEPS;
    if (g_terrain.morph_forced >= 0.0)
        return terrain_morph_steps_from(g_terrain.morph_forced);
    return TERRAIN_MORPH_STEPS;
}

/* (lon, lat, quota) → ENU assoluto nel frame dell'ancora. 0 = errore. */
static int terrain_enu(const geo_frame* f, double lon, double lat, double z, geo_vec3* out);

/* Quote MORFATE dei nodi del tile (griglia 33×33, riga j verso nord): la quota
 * propria è il bilineare sul campo (la stessa `GEO.TERRAINZ`), il delta del
 * genitore lo dà il kernel di mesh. 0 = extent non valido. */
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
        return rc < 0 ? -1 : 0;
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
    return 0;
}

/* Quota MORFATA dei nodi, da quella propria del tile (che sia campo o
 * sorgente): `dz` è il delta verso la forma del genitore, quantizzata a 1/8. */
static void terrain_morph_grid(const double* own, int q, double* zm)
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
static int terrain_enu(const geo_frame* f, double lon, double lat, double z, geo_vec3* out)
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
static int terrain_emit_tris(int ntop, const int* ring, int nring)
{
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
    for (int r = 0; r < nring; r++)
    {
        const int r2 = (r + 1 == nring) ? 0 : r + 1;
        if (gmb_scene_quad(ring[r], ring[r2], ntop + r2, ntop + r) != GMB_3D_OK)
            return GMB_3D_E_NOMEM;
    }
    return GMB_3D_OK;
}

/* Registra la forma del tile nello stato: run di vertici/triangoli nella scena,
 * passo di morph e centro (OBJPOS). Una sola sede, usata dalla costruzione e
 * dalla ricopiatura. */
static void terrain_record_tile(int slot, const terrain_key_t* k, int obj,
                                double cx, double cy, double cz)
{
    terrain_tile_t* tl = &g_terrain.tile[slot];
    const gmb_3d_scene_geom_t* g = gmb_3d_scene_geom();
    tl->used = 1;
    tl->pinned = k->pinned;
    tl->lod = k->lod;
    tl->x = k->x;
    tl->y = k->y;
    tl->obj = obj;
    tl->morph = k->morph;
    tl->nv = g->obj[obj].nvert;
    tl->nt = g->obj[obj].ntri;
    tl->first_vert = g->obj[obj].first_vert;
    tl->first_tri = g->obj[obj].first_tri;
    tl->cx = (float)cx;
    tl->cy = (float)cy;
    tl->cz = (float)cz;
}

/* Costruisce il tile nello slot dato: 33×33 vertici campionati dal CAMPO, quote
 * per nodo, ENU con l'ellissoide, un oggetto mesh per tile. La scena è la
 * facciata di sempre: `gmb_scene_object_flags` + i push di VERTEX/QUAD.
 * ATOMICO: la riserva di vertici/triangoli avviene prima di scrivere. La
 * geometria precedente è già stata tolta dal chiamante (`terrain_rebuild`),
 * quindi qui non si taglia niente. */
static int64_t terrain_build_tile(int slot, const terrain_key_t* k)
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

    /* Quote MORFATE dei nodi e ENU con l'ellissoide: il passo 0..8 viene dalla
     * chiave (0 = forma del genitore, 8 = quota propria), il delta `dz` dal
     * kernel di mesh. Fuori dall'extent del campo la quota è 0: il campo non
     * inventa un'altezza, come `GEO.TERRAINZ`. */
    double own[TERRAIN_GRID * TERRAIN_GRID];
    double zm[TERRAIN_GRID * TERRAIN_GRID];
    geo_vec3 enu[TERRAIN_GRID * TERRAIN_GRID];
    geo_vec3 c;
    if (terrain_tile_own(k->lod, k->x, k->y, own) != 0)
    {
        gmb_3d_set_error("SCENE TERRAIN TILE: quota non calcolata");
        return GMB_3D_E_ARG;
    }
    terrain_morph_grid(own, k->morph, zm);
    if (terrain_grid_enu(k->lod, k->x, k->y, zm, enu, &c) != 0)
    {
        gmb_3d_set_error("SCENE TERRAIN TILE: quota non calcolata");
        return GMB_3D_E_ARG;
    }

    /* Un oggetto per tile: tinta del terreno, luce piena, nessun flag di
     * materiale. `gmb_scene_object_flags` lo rende l'oggetto CORRENTE. */
    if (gmb_scene_object_flags(150, 165, 120, 0, 255) != GMB_3D_OK)
        return GMB_3D_E_NOMEM;
    const int obj = gmb_3d_scene_geom()->nobj - 1;
    const int ntop = TERRAIN_GRID * TERRAIN_GRID;

    /* Normali di vertice (M-LIGHT-N): la superficie porta l'orientamento di ogni
     * nodo, così la luce direzionale si legge per pixel sul rilievo. */
    float nrm[TERRAIN_GRID * TERRAIN_GRID * 3];
    terrain_grid_normals(enu, nrm);
    for (int j = 0; j < TERRAIN_GRID; j++)
    {
        for (int i = 0; i < TERRAIN_GRID; i++)
        {
            const int k = j * TERRAIN_GRID + i;
            const geo_vec3* v = &enu[k];
            if (gmb_scene_vertex_n(v->x - c.x, v->z - c.z, v->y - c.y,
                                   (double)i / (double)TERRAIN_GRID_CELLS,
                                   (double)j / (double)TERRAIN_GRID_CELLS,
                                   (double)nrm[(size_t)k * 3u + 0],
                                   (double)nrm[(size_t)k * 3u + 1],
                                   (double)nrm[(size_t)k * 3u + 2])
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
            /* La skirt scende dal bordo: porta la normale del nodo in alto. */
            if (gmb_scene_vertex_n(v->x - c.x, v->z - c.z - g_terrain.skirt, v->y - c.y,
                                   (double)(idx % TERRAIN_GRID) / (double)TERRAIN_GRID_CELLS,
                                   (double)(idx / TERRAIN_GRID) / (double)TERRAIN_GRID_CELLS,
                                   (double)nrm[(size_t)idx * 3u + 0],
                                   (double)nrm[(size_t)idx * 3u + 1],
                                   (double)nrm[(size_t)idx * 3u + 2])
                != GMB_3D_OK)
                return GMB_3D_E_NOMEM;
        }
    }
    if (terrain_emit_tris(ntop, ring, nring) != GMB_3D_OK) return GMB_3D_E_NOMEM;

    /* Posizione dell'oggetto = centro del tile in ENU (i vertici sono relativi). */
    if (gmb_scene_objpos(c.x, c.z, c.y, 0.0) != GMB_3D_OK) return GMB_3D_E_ARG;

    terrain_record_tile(slot, k, obj, c.x, c.z, c.y);
    memcpy(g_terrain.tile[slot].h, own, sizeof own);
    gmb_3d_set_error("");
    return GMB_3D_OK;
}

/* L'insieme che la scena disegna: i tile PINNATI più la selezione automatica,
 * in ordine (lod, x, y) e senza duplicati (un tile pinnato che la selezione
 * chiede comunque resta pinnato). */
static int terrain_union(terrain_key_t* out, int cap)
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
 * fa parte dell'insieme: cambiare morph non ricostruisce la coda. */
static int terrain_same_resident(const terrain_key_t* keys, int n)
{
    if (n != g_terrain.nresident) return 0;
    for (int i = 0; i < n; i++)
        if (terrain_key_cmp(&keys[i], &g_terrain.resident[i]) != 0) return 0;
    return 1;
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
    int ring[4 * TERRAIN_GRID_CELLS];
    int nring = 0;
    if (terrain_skirt_on())
        nring = gmb_terrain_skirt_ring(TERRAIN_GRID, ring,
                                       (int)(sizeof ring / sizeof ring[0]));
    if (terrain_emit_tris(ntop, ring, nring) != GMB_3D_OK) return GMB_3D_E_NOMEM;
    if (gmb_scene_objpos(g_snap.cx[from], g_snap.cy[from], g_snap.cz[from], 0.0)
        != GMB_3D_OK)
        return GMB_3D_E_ARG;
    terrain_record_tile(slot, k, obj, g_snap.cx[from], g_snap.cy[from], g_snap.cz[from]);
    memcpy(g_terrain.tile[slot].h, g_snap.h[from], sizeof g_terrain.tile[slot].h);
    gmb_3d_set_error("");
    return GMB_3D_OK;
}

/* Riscrive IN PLACE i vertici di un tile al nuovo passo di morph: la coda della
 * scena non si taglia, gli altri tile non si toccano, UV/indici/OBJPOS restano
 * (il nodo centrale è del genitore, quindi il centro non si sposta). Un tile con
 * una forma diversa (skirt accesa/spenta) va ricostruito: qui si rifiuta. */
static int64_t terrain_update_verts(int slot, int morph)
{
    terrain_tile_t* tl = &g_terrain.tile[slot];
    gmb_3d_scene_geom_t* g = gmb_3d_scene_geom();
    if (!tl->used || tl->obj < 0 || tl->obj >= g->nobj) return GMB_3D_E_ARG;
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

/* Fotografa la coda costruita PRIMA di tagliarla. Se la memoria non basta non
 * si ricopia niente e la ricostruzione ricampiona: è un'ottimizzazione, non una
 * condizione di correttezza. */
static void terrain_snapshot_take(void)
{
    g_snap.n = 0;
    g_snap.ntiles = 0;
    g_snap.chunk = 0;
    const gmb_3d_scene_geom_t* g = gmb_3d_scene_geom();
    if (!g_terrain.have_base || g_terrain.nresident <= 0 || g_terrain.built_verts <= 0)
        return;
    const int tail = g->nv - g_terrain.base_nv;
    if (tail <= 0) return;
    if (g_snap.cap < tail)
    {
        float* p = (float*)realloc(g_snap.verts, (size_t)tail * 8u * sizeof(float));
        if (p == NULL)
        {
            g_snap.cap = 0;
            return;
        }
        g_snap.verts = p;
        g_snap.cap = tail;
    }
    for (int k = 0; k < tail; k++)
    {
        const int v = g_terrain.base_nv + k;
        float* d = g_snap.verts + (size_t)k * 8u;
        d[0] = g->pos[(size_t)v * 3u + 0];
        d[1] = g->pos[(size_t)v * 3u + 1];
        d[2] = g->pos[(size_t)v * 3u + 2];
        d[3] = g->uv[(size_t)v * 2u + 0];
        d[4] = g->uv[(size_t)v * 2u + 1];
        d[5] = g->nrm ? g->nrm[(size_t)v * 3u + 0] : 0.0f;
        d[6] = g->nrm ? g->nrm[(size_t)v * 3u + 1] : 1.0f;
        d[7] = g->nrm ? g->nrm[(size_t)v * 3u + 2] : 0.0f;
    }
    g_snap.n = tail;
    g_snap.chunk = g_terrain.built_verts;
    g_snap.ntiles = g_terrain.nresident;
    for (int i = 0; i < g_terrain.nresident; i++)
    {
        g_snap.keys[i] = g_terrain.resident[i];
        g_snap.morph[i] = g_terrain.tile[i].morph;
        g_snap.cx[i] = g_terrain.tile[i].cx;
        g_snap.cy[i] = g_terrain.tile[i].cy;
        g_snap.cz[i] = g_terrain.tile[i].cz;
        memcpy(g_snap.h[i], g_terrain.tile[i].h, sizeof g_snap.h[i]);
    }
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

/* Ricostruisce la coda geometrica della scena: taglia alla base e accoda i tile
 * nell'ordine dato. Su errore la scena torna alla base (nessun tile a metà).
 * P10.4: i tile che restano si RICOPIANO dallo snapshot (nessun ricampionamento,
 * nessuna ricostruzione di una geometria che è già giusta). */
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
    for (int i = 0; i < n; i++)
    {
        const int from = terrain_snapshot_find(&keys[i]);
        const int64_t rc = from >= 0 ? terrain_copy_tile(i, &keys[i], from)
                                     : terrain_build_tile(i, &keys[i]);
        if (rc != GMB_3D_OK)
        {
            gmb_3d_scene_truncate(g_terrain.base_nv, g_terrain.base_nt, g_terrain.base_nobj);
            memset(g_terrain.tile, 0, sizeof(g_terrain.tile));
            g_terrain.ntiles = 0;
            g_snap.n = 0;
            return rc;
        }
        g_terrain.resident[i] = keys[i];
    }
    g_terrain.nresident = n;
    g_terrain.ntiles = n;
    g_terrain.built_verts = terrain_tile_verts();
    g_terrain.built_tris = terrain_tile_tris();
    g_terrain.dirty = 0;
    g_terrain.snap_stale = 0;
    g_snap.n = 0;
    g_snap.ntiles = 0;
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
                        (int)lod, (int)x, (int)y, 1, terrain_pinned_morph());

    terrain_key_t keys[GMB_3D_TERRAIN_TILE_SLOTS];
    const int n = terrain_union(keys, GMB_3D_TERRAIN_TILE_SLOTS);
    const int64_t rc = terrain_rebuild(keys, n);
    if (rc != GMB_3D_OK)
    {
        g_terrain.npinned = nsaved;
        if (nsaved > 0) memcpy(g_terrain.pinned, saved, sizeof(terrain_key_t) * (size_t)nsaved);
        return rc;
    }
    /* P10.7: un tile HTTP fallito per rete/server è un errore ESPLICITO (il 404
     * no: quello è un tile assente e lascia il buco dichiarato). */
    if (gmb_terrain_src_take_net_error()) return GMB_3D_E_NET;
    return GMB_3D_OK;
}

/* ── P10.3: selezione SSE e residenza automatica ─────────────────────────── */

/* P10.4: la griglia delle quote MORFATE la costruisce il blocco di costruzione
 * (sotto), ma la lettura `SCENE.TERRAINMORPHZ` la interroga da qui. Una sola
 * implementazione, una dichiarazione: nessuna copia della formula. */
static int terrain_tile_own(int lod, int x, int y, double* own);
static void terrain_morph_grid(const double* own, int q, double* zm);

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

/* `SCENE TERRAIN MORPH on|off`: morphing attivo o spento (default attivo). Spento,
 * ogni tile disegna la propria quota: nessun passo intermedio. */
int64_t gmb_scene_terrain_morph(int64_t on)
{
    g_terrain.morph_on = (on != 0);
    gmb_3d_set_error("");
    return GMB_3D_OK;
}

/* `SCENE TERRAIN MORPHFACTOR t`: forza il fattore (0 = forma del genitore,
 * 1 = quota propria) per i test deterministici; −1 torna all'automatico. */
int64_t gmb_scene_terrain_morphfactor(double t)
{
    if (!isfinite(t) || t < -1.0 || t > 1.0)
    {
        gmb_3d_set_error("SCENE TERRAIN MORPHFACTOR: t tra 0 e 1 (-1 = automatico)");
        return GMB_3D_E_ARG;
    }
    g_terrain.morph_forced = t;
    gmb_3d_set_error("");
    return GMB_3D_OK;
}

/* `SCENE TERRAIN SKIRT metri`: fascia di bordo sotto ogni tile (default 2, 0 la
 * spegne). Cambia la forma del tile (128 vertici e 256 triangoli), quindi la
 * coda si ricostruisce: non è una riscrittura in place. */
int64_t gmb_scene_terrain_skirt(double meters)
{
    if (!isfinite(meters) || meters < 0.0 || meters > TERRAIN_SKIRT_MAX)
    {
        gmb_3d_set_error("SCENE TERRAIN SKIRT: metri tra 0 e 1000");
        return GMB_3D_E_ARG;
    }
    if (meters != g_terrain.skirt)
    {
        g_terrain.skirt = meters;
        g_terrain.dirty = 1;
    }
    gmb_3d_set_error("");
    return GMB_3D_OK;
}

/* `SCENE.TERRAINMORPHZ(lon, lat)`: quota della superficie che la scena disegna nel
 * punto — il bilineare sui nodi MORFATI del tile residente più fine che lo copre
 * (t=0 → quota del genitore, t=1 → quota propria). 0 se nessun tile copre il
 * punto, come `TERRAINZ` fuori dall'extent. */
double gmb_scene_terrain_morphz(double lon, double lat)
{
    int best = -1;
    for (int t = 0; t < GMB_3D_TERRAIN_TILE_SLOTS; t++)
    {
        if (!g_terrain.tile[t].used) continue;
        double w, e, n_, s;
        if (terrain_tile_extent(g_terrain.tile[t].lod, g_terrain.tile[t].x,
                                g_terrain.tile[t].y, &w, &e, &n_, &s) != 0) continue;
        if (lon >= w && lon <= e && lat <= n_ && lat >= s
            && (best < 0 || g_terrain.tile[t].lod > g_terrain.tile[best].lod))
            best = t;
    }
    if (best < 0) return 0.0;
    double w, e, n_, s;
    if (terrain_tile_extent(g_terrain.tile[best].lod, g_terrain.tile[best].x,
                            g_terrain.tile[best].y, &w, &e, &n_, &s) != 0) return 0.0;
    double zm[TERRAIN_GRID * TERRAIN_GRID];
    terrain_morph_grid(g_terrain.tile[best].h, g_terrain.tile[best].morph, zm);
    /* Bilineare sulla griglia del tile: la stessa superficie che i suoi triangoli
     * approssimano su ogni cella. */
    double fx = (lon - w) / (e - w) * (double)TERRAIN_GRID_CELLS;
    double fy = (lat - s) / (n_ - s) * (double)TERRAIN_GRID_CELLS;
    if (fx < 0.0) fx = 0.0;
    if (fy < 0.0) fy = 0.0;
    if (fx > (double)TERRAIN_GRID_CELLS) fx = (double)TERRAIN_GRID_CELLS;
    if (fy > (double)TERRAIN_GRID_CELLS) fy = (double)TERRAIN_GRID_CELLS;
    int i0 = (int)fx, j0 = (int)fy;
    if (i0 > TERRAIN_GRID_CELLS - 1) i0 = TERRAIN_GRID_CELLS - 1;
    if (j0 > TERRAIN_GRID_CELLS - 1) j0 = TERRAIN_GRID_CELLS - 1;
    const double u = fx - (double)i0, v = fy - (double)j0;
    const int i1 = i0 + 1, j1 = j0 + 1;
    const double z00 = zm[j0 * TERRAIN_GRID + i0];
    const double z10 = zm[j0 * TERRAIN_GRID + i1];
    const double z01 = zm[j1 * TERRAIN_GRID + i0];
    const double z11 = zm[j1 * TERRAIN_GRID + i1];
    return (z00 * (1.0 - u) + z10 * u) * (1.0 - v)
         + (z01 * (1.0 - u) + z11 * u) * v;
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
         * altri tile non si toccano. */
        for (int i = 0; i < n; i++)
        {
            if (!g_terrain.tile[i].used
                || g_terrain.tile[i].morph == keys[i].morph) continue;
            rc = terrain_update_verts(i, keys[i].morph);
            if (rc != GMB_3D_OK)
            {
                /* Forma diversa (skirt accesa/spenta): la coda si rifà. */
                rc = terrain_rebuild(keys, n);
                break;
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

/* ── P10.5/P10.6: sorgente, codifica, cache e offline ────────────────────── */

/* Un cambio di sorgente/codifica/cache invalida la coda ricopiabile: i vertici
 * nello snapshot sono quelli di PRIMA e ricopiarli mostrerebbe il terreno
 * vecchio. `dirty` obbliga il prossimo UPDATE/RENDER a ricostruire. */
static void terrain_invalidate_snapshot(void)
{
    g_snap.n = 0;
    g_snap.ntiles = 0;
    g_terrain.dirty = 1;
    g_terrain.snap_stale = 1;
}

/* `SCENE TERRAIN SOURCE kind$, path$`: `mbtiles` (file), `tms`/`xyz` (cartella o
 * template con `{z}`, `{x}`, `{y}`, `{flipY}`, `{ext}`). */
int64_t gmb_scene_terrain_source(const char* kind, const char* path)
{
    int k = GMB_TERRAIN_SRC_NONE;
    if (kind != NULL)
    {
        if (strcasecmp(kind, "mbtiles") == 0) k = GMB_TERRAIN_SRC_MBTILES;
        else if (strcasecmp(kind, "tms") == 0) k = GMB_TERRAIN_SRC_TMS;
        else if (strcasecmp(kind, "xyz") == 0) k = GMB_TERRAIN_SRC_XYZ;
    }
    if (k == GMB_TERRAIN_SRC_NONE)
    {
        gmb_3d_set_error("SCENE TERRAIN SOURCE: kind mbtiles|tms|xyz");
        return GMB_3D_E_ARG;
    }
    const int64_t rc = gmb_terrain_src_set(k, path);
    if (rc == GMB_3D_OK) terrain_invalidate_snapshot();
    return rc;
}

/* `SCENE TERRAIN ENCODING k [, scale]`: 0 grigio×scale, 1 terrarium,
 * 2 terrain-rgb (default). La scala vale per il solo grigio. */
int64_t gmb_scene_terrain_encoding(int64_t k, double scale)
{
    const int64_t rc = gmb_terrain_src_encoding(k, scale);
    if (rc == GMB_3D_OK) terrain_invalidate_snapshot();
    return rc;
}

/* `SCENE TERRAIN CACHE dir$ [, MB]`: cartella e budget LRU (0 = spenta, e
 * svuota: è il modo deterministico con cui un test riparte da zero). */
int64_t gmb_scene_terrain_cache(const char* dir, double megabytes)
{
    const int64_t rc = gmb_terrain_src_cache(dir, megabytes);
    if (rc == GMB_3D_OK) terrain_invalidate_snapshot();
    return rc;
}

/* `SCENE TERRAIN OFFLINE on|off`: la sorgente non si interroga (solo cache). */
int64_t gmb_scene_terrain_offline(int64_t on)
{
    const int64_t rc = gmb_terrain_src_offline(on);
    if (rc == GMB_3D_OK) terrain_invalidate_snapshot();
    return rc;
}

/* ── resti di P10: griglia della piramide, campo in blocco, quota da ENU ──── */

/* `SCENE TERRAIN PROFILE mode [, maxlod]`: la GRIGLIA della piramide di tile.
 * `mode` 0 = geodetico globale WGS84 (Plate Carrée, il default), 1 = Web
 * Mercator (extent ±85,0511… di latitudine, risoluzione metrica). `maxlod` è il
 * livello massimo della discesa (0..22, default 18). Cambiare la griglia cambia
 * gli EXTENT dei tile: i residenti e i pinnati non valgono più e si azzerano,
 * mentre il campo (la geografia) resta. */
int64_t gmb_scene_terrain_profile(int64_t mode, int64_t maxlod)
{
    if (mode != 0 && mode != 1)
    {
        gmb_3d_set_error("SCENE TERRAIN PROFILE: mode 0 geodetico | 1 Mercatore");
        return GMB_3D_E_ARG;
    }
    if (maxlod < 0 || maxlod > TERRAIN_MAX_LOD)
    {
        gmb_3d_set_error("SCENE TERRAIN PROFILE: maxlod tra 0 e 22");
        return GMB_3D_E_ARG;
    }
    geo_profile* p = terrain_profile();
    if (mode == 1) geo_profile_web_mercator(p);
    else geo_profile_wgs84_geodetic(p);
    g_terrain.maxlod = (int)maxlod;
    if (g_terrain.have_base)
        gmb_3d_scene_truncate(g_terrain.base_nv, g_terrain.base_nt, g_terrain.base_nobj);
    memset(g_terrain.tile, 0, sizeof(g_terrain.tile));
    g_terrain.ntiles = 0;
    g_terrain.have_base = 0;
    g_terrain.npinned = g_terrain.nauto = g_terrain.nprev = g_terrain.nresident = 0;
    g_terrain.have_prev = 0;
    terrain_invalidate_snapshot();
    gmb_3d_set_error("");
    return GMB_3D_OK;
}

/* `SCENE TERRAIN HEIGHTFIELD n, z()`: il campo n×n in UN colpo, dalle quote di un
 * vettore (riga `j` dal SUD, colonna `i` da OVEST, indice piatto `j*n+i`),
 * sull'extent già dichiarato da `GRID`. È la via per i terreni piccoli e per i
 * test: `NODE` resta la via puntuale. */
int64_t gmb_scene_terrain_heightfield(int64_t n, const double* z, int64_t zn)
{
    if (g_terrain.field == NULL)
    {
        gmb_3d_set_error("SCENE TERRAIN HEIGHTFIELD: serve un campo (SCENE TERRAIN GRID "
                         "dichiara l'extent prima)");
        return GMB_3D_E_ARG;
    }
    if (n < 2 || n > GEO_TERRAIN_MAX_NODES)
    {
        gmb_3d_set_error("SCENE TERRAIN HEIGHTFIELD: n tra 2 e 4096 nodi per lato");
        return GMB_3D_E_ARG;
    }
    if (z == NULL || zn < n * n)
    {
        gmb_3d_set_error("SCENE TERRAIN HEIGHTFIELD: il vettore deve avere almeno n*n quote");
        return GMB_3D_E_ARG;
    }
    const int64_t cells = n * n;
    for (int64_t k = 0; k < cells; k++)
    {
        if (!isfinite(z[k]))
        {
            gmb_3d_set_error("SCENE TERRAIN HEIGHTFIELD: quota non finita");
            return GMB_3D_E_ARG;
        }
    }
    const geo_terrain_field* old = g_terrain.field;
    geo_terrain_field* f = geo_terrain_new((int)n, old->min_lon, old->min_lat,
                                          old->max_lon, old->max_lat);
    if (f == NULL)
    {
        gmb_3d_set_error("SCENE TERRAIN HEIGHTFIELD: campo non costruito (memoria o extent)");
        return GMB_3D_E_NOMEM;
    }
    double zmin = z[0], zmax = z[0];
    for (int64_t j = 0; j < n; j++)
    {
        for (int64_t i = 0; i < n; i++)
        {
            const double zz = z[j * n + i];
            if (geo_terrain_set_node(f, (int)i, (int)j, zz) != 0)
            {
                geo_terrain_free(f);
                gmb_3d_set_error("SCENE TERRAIN HEIGHTFIELD: nodo non scritto");
                return GMB_3D_E_ARG;
            }
            if (zz < zmin) zmin = zz;
            if (zz > zmax) zmax = zz;
        }
    }
    g_terrain.field = f;
    g_terrain.zmin = zmin;
    g_terrain.zmax = zmax;
    geo_terrain_free((geo_terrain_field*)old);
    /* Le quote sono altre: la coda ricopiabile non vale (porterebbe la forma
     * vecchia) e i tile si ricostruiscono al prossimo UPDATE. L'extent, l'ancora
     * e i pinnati restano: il dominio non è cambiato. */
    terrain_invalidate_snapshot();
    gmb_3d_set_error("");
    return GMB_3D_OK;
}

/* `SCENE.TERRAINZENU(est, nord)`: la quota del campo nel punto ENU della scena —
 * l'INVERSA della proiezione che posiziona i vertici (ENU → ECEF → geodetico →
 * bilineare sul campo). Poiché il punto è sulla quota 0 del piano tangente, la
 * latitudine/longitudine sono quelle della proiezione sul terreno; 0 senza
 * ancora, senza campo o fuori dall'extent (la stessa sentinella di TERRAINZ). */
double gmb_scene_terrain_zenu(double east, double north)
{
    if (!g_terrain.have_origin || g_terrain.field == NULL) return 0.0;
    if (!isfinite(east) || !isfinite(north)) return 0.0;
    geo_vec3 enu;
    enu.x = east; enu.y = north; enu.z = 0.0;
    geo_vec3 ecef;
    if (geo_enu_to_ecef(&g_terrain.frame, &enu, &ecef) != 0) return 0.0;
    double lon = 0.0, lat = 0.0, alt = 0.0;
    if (geo_ecef_to_geodetic(geo_ellipsoid_wgs84(), &ecef, &lon, &lat, &alt) != 0) return 0.0;
    return gmb_scene_terrain_z(lon, lat);
}
