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
#include "gmb_3d_terrain_internal.h"   /* stato e helper condivisi con select/build */
#include "gmb_3d_terrain_src.h"
#include "gmbgeo_terrain.h"
#include "gmbgeo_tile.h"   /* profilo della piramide: `SCENE TERRAIN PROFILE` */

#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>   /* strcasecmp: `kind$` di SOURCE non distingue maiuscole */

/* Costanti, chiavi e stato del terreno: `gmb_3d_terrain_internal.h`, condivisi
 * con la selezione (`gmb_3d_terrain_select.c`). Qui resta la sola DEFINIZIONE
 * dello stato, con i suoi default. */
terrain_state_t g_terrain = {
    /* I default del piano valgono dal PRIMO uso, non solo dopo un TERRAIN RESET:
     * senza questo inizializzatore un `GRID` come primo comando (nessun RESET
     * prima) conservava lo zero di BSS e nasceva con morph spento e skirt 0. */
    .morph_on = 1,
    .morph_forced = -1.0,
    .skirt = TERRAIN_SKIRT_DEFAULT,
    .detail_metres = TERRAIN_DETAIL_DEFAULT,
    .maxlod = -1            /* «mai scelto» → 18 al primo uso, mai 0 */
};

/* Snapshot della coda precedente (P10.4): il TIPO è nel header interno
 * (`terrain_snapshot_t`), perché lo riempie `gmb_3d_terrain_build.c`; qui resta
 * la sola definizione, che `RESET` e i cambi di sorgente azzerano. */
terrain_snapshot_t g_snap;

/* ── chiavi dei tile ─────────────────────────────────────────────────────── */

/* -1/0/1 sull'ordine (lod, x, y): UNA sede, la usano inserimento e confronto. */
int terrain_key_cmp(const terrain_key_t* a, const terrain_key_t* b)
{
    if (a->lod != b->lod) return a->lod < b->lod ? -1 : 1;
    if (a->x != b->x) return a->x < b->x ? -1 : 1;
    if (a->y != b->y) return a->y < b->y ? -1 : 1;
    return 0;
}

/* Inserisce in ordine senza duplicati. 1 = inserito, 0 = già presente o pieno. */
int terrain_key_add(terrain_key_t* arr, int* n, int cap,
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
    /* L'immagine del terreno (P11.1b) NON esce con la geometria: è materiale del
     * campo, e il campo qui resta. La tolgono `IMAGE ""` e `SCENE TERRAIN RESET`
     * (cioè «non c'è più il terreno»), non il reset della scena. */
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
    g_terrain.shadow_on = 0;     /* P11.4: l'ombra del rilievo torna spenta */
    g_terrain.geoid_on = 0;      /* P11.8: il geoide torna spento */
    gmb_3d_terrain_water_reset();   /* P11.5: l'acqua torna spenta (slot libero) */
    /* Anche la griglia della piramide torna al default (geodetico, maxlod 18):
     * `have_prof` a 0 la fa rinascere al primo uso. */
    g_terrain.have_prof = 0;
    g_terrain.maxlod = -1;      /* «mai scelto» → 18 al primo uso (non 0!) */
}

/* `SCENE TERRAIN RESET`: campo, ancora e tile a zero. La geometria dei tile già
 * costruiti viene tolta dalla scena (non resta un terreno orfano disegnato).
 *
 * `drop_image` distingue i due chiamanti: `SCENE TERRAIN RESET` lo chiama con 1
 * (P11.1b: l'immagine è stato del terreno, lo slot del banco torna libero — il
 * resto del banco resta, regola di TEX-SHARE), `SCENE TERRAIN GRID` con 0: un
 * campo nuovo non butta l'immagine, come non butta SSE, RESIDENT, morph e
 * skirt. Lo slot si conserva, senza ricaricare il PNG. */
static int64_t terrain_reset_impl(int drop_image)
{
    const int img_keep = drop_image ? 0 : g_terrain.img_slot;
    const int box_keep = drop_image ? 0 : g_terrain.have_img_box;
    const double bx0 = g_terrain.img_box[0];
    const double bx1 = g_terrain.img_box[1];
    const double bx2 = g_terrain.img_box[2];
    const double bx3 = g_terrain.img_box[3];
    /* P11.6: il dettaglio è materiale del terreno come l'immagine. */
    const int detail_keep = drop_image ? 0 : g_terrain.detail_slot;
    const double detail_m_keep = g_terrain.detail_metres;
    if (drop_image && g_terrain.img_slot > 0)
        gmb_3d_scene_release_texture_slot(g_terrain.img_slot);
    if (drop_image && g_terrain.detail_slot > 0)
        gmb_3d_scene_release_texture_slot(g_terrain.detail_slot);
    terrain_water_release();   /* P11.5: RESET/GRID spengono l'acqua, slot libero */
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
    /* Il `memset` qui sopra ha azzerato slot e box: con `drop_image` a 0 tornano
     * quelli di prima, quindi `SCENE.TERRAINTEX()` non cambia. */
    g_terrain.img_slot = img_keep;
    g_terrain.have_img_box = box_keep;
    if (box_keep)
    {
        g_terrain.img_box[0] = bx0;
        g_terrain.img_box[1] = bx1;
        g_terrain.img_box[2] = bx2;
        g_terrain.img_box[3] = bx3;
    }
    g_terrain.detail_slot = detail_keep;
    g_terrain.detail_metres = detail_m_keep > 0.0 ? detail_m_keep : TERRAIN_DETAIL_DEFAULT;
    gmb_3d_set_error("");
    return GMB_3D_OK;
}

int64_t gmb_scene_terrain_reset(void)
{
    return terrain_reset_impl(1);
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
    const int shadow_keep = g_terrain.shadow_on;
    const int geoid_keep = g_terrain.geoid_on;
    const double reanchor_keep = g_terrain.reanchor_m;
    (void)terrain_reset_impl(0);   /* il campo nuovo non butta l'immagine */
    /* P11.2: il campo nuovo conserva anche la finestra di riancoratura (è
     * un'impostazione della scena); il contatore riparte da zero col campo. */
    g_terrain.reanchor_m = reanchor_keep;
    g_terrain.field = f;
    g_terrain.sse_target = sse_keep > 0.0 ? sse_keep : TERRAIN_SSE_DEFAULT;
    g_terrain.resident_cap = cap_keep > 0 ? cap_keep : TERRAIN_RESIDENT_DEFAULT;
    g_terrain.morph_on = morph_keep;
    g_terrain.morph_forced = forced_keep;
    g_terrain.skirt = skirt_keep;
    g_terrain.shadow_on = shadow_keep;   /* P11.4: GRID conserva l'ombra come morph/skirt */
    g_terrain.geoid_on = geoid_keep;     /* P11.8: GRID conserva il geoide */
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

/* `SCENE TERRAIN REANCHOR km`: finestra della riancoratura (P11.2). 0 = spenta
 * (default): l'origine non si muove mai. Con `km` > 0, quando la camera si
 * allontana più di `km` dall'ancora l'origine si sposta sul punto della vista. */
int64_t gmb_scene_terrain_reanchor(double km)
{
    if (!isfinite(km) || km < 0.0 || km > TERRAIN_REANCHOR_MAX_KM)
    {
        gmb_3d_set_error("SCENE TERRAIN REANCHOR: chilometri tra 0 e 20000");
        return GMB_3D_E_ARG;
    }
    g_terrain.reanchor_m = km * 1000.0;
    gmb_3d_set_error("");
    return GMB_3D_OK;
}

/* `SCENE.TERRAINANCHORS()`: riancoraggi dall'ultimo campo (`TERRAIN RESET` o
 * `TERRAIN GRID`). Un `TERRAIN ORIGIN` esplicito non è un riancoraggio: quello
 * lo decide il programma, non la camera. */
int64_t gmb_scene_terrain_anchors(void)
{
    return (int64_t)g_terrain.nanchors;
}

/* `SCENE TERRAIN SHADOW on|off`: ombra del rilievo (P11.4, default spenta).
 * Accenderla o spegnerla cambia la banda per vertice: i tile si ricostruiscono
 * al prossimo UPDATE/RENDER (`dirty`), e con la luce cambiata vale lo stesso. */
int64_t gmb_scene_terrain_shadow(int64_t on)
{
    const int v = (on != 0);
    if (v != g_terrain.shadow_on)
    {
        g_terrain.shadow_on = v;
        g_terrain.dirty = 1;
    }
    gmb_3d_set_error("");
    return GMB_3D_OK;
}

void gmb_3d_terrain_shadow_light_changed(void)
{
    if (g_terrain.shadow_on) g_terrain.dirty = 1;
}

/* P11.2 — la camera è uscita dalla finestra? Allora l'origine si sposta sul
 * punto della vista e i tile si ricostruiscono UNA volta, con la STESSA via di
 * `TERRAIN ORIGIN` (§P11: una sola ricostruzione, non una copia). La camera
 * resta sopra lo stesso punto: le sue coordinate si ricalcolano nel frame nuovo
 * (ENU → ECEF → ENU), non si trasla di un vettore.
 * 1 = ancora spostata (il chiamante rilegge la vista), 0 = niente da fare.
 * Limite dichiarato: il RESTO della scena (oggetti, righe, cose) tiene le sue
 * coordinate, quindi dopo un riancoraggio si trova su un altro punto del
 * terreno; solo il terreno segue la nuova ancora. */
int terrain_reanchor_if_far(float eye[3], float* yaw, float* pitch)
{
    if (g_terrain.reanchor_m <= 0.0 || !g_terrain.have_origin) return 0;
    const double e = (double)eye[0], u = (double)eye[1], n = (double)eye[2];
    if (e * e + n * n <= g_terrain.reanchor_m * g_terrain.reanchor_m) return 0;
    /* Con `SCENE LINE` la coda della scena non si taglia, quindi la
     * ricostruzione dei tile fallirebbe: meglio non spostare niente che cambiare
     * frame a una scena che non si puo' ricostruire. Il contatore resta fermo. */
    const gmb_3d_scene_geom_t* geom = gmb_3d_scene_geom();
    if (geom != NULL && geom->nl > 0) return 0;

    /* Il punto geografico della camera, nel frame VECCHIO. */
    geo_vec3 enu;
    enu.x = e; enu.y = n; enu.z = u;      /* geo: x est, y nord, z alto */
    geo_vec3 ecef;
    if (geo_enu_to_ecef(&g_terrain.frame, &enu, &ecef) != 0) return 0;
    double lon = 0.0, lat = 0.0, alt = 0.0;
    if (geo_ecef_to_geodetic(geo_ellipsoid_wgs84(), &ecef, &lon, &lat, &alt) != 0) return 0;

    if (gmb_scene_terrain_origin(lon, lat, 0.0) != GMB_3D_OK) return 0;

    geo_vec3 enu_new;
    if (geo_ecef_to_enu(&g_terrain.frame, &ecef, &enu_new) == 0)
        gmb_3d_scene_camera_set((float)enu_new.x, (float)enu_new.z, (float)enu_new.y,
                                *yaw, *pitch);
    g_terrain.nanchors++;
    return 1;
}

/* ── letture geografiche ─────────────────────────────────────────────────── */

/* P11.8 — ondulazione del geoide: modello EGM96 a basso ordine, dichiarato.
 * La griglia è di 15° (13 righe da −90° a +90°, 24 colonne da −180° a +165°),
 * valori in metri del geoide EGM96 pubblico (NGA); l'interpolazione è bilineare
 * con wrap sul meridiano. Errore dichiarato del modello: ±15 m (contro EGM96
 * a 15′); al centro del tile lod 14 (8704, 4608) N = 40.404 m contro 43.417 m
 * di EGM96. Nessun file esterno, nessuna rete. */
#define TERRAIN_GEOID_ROWS 13
#define TERRAIN_GEOID_COLS 24
static const double TERRAIN_GEOID_15[TERRAIN_GEOID_ROWS][TERRAIN_GEOID_COLS] = {
    { -29.5350, -29.5350, -29.5350, -29.5350, -29.5350, -29.5350, -29.5350, -29.5350, -29.5350, -29.5350, -29.5350, -29.5350, -29.5350, -29.5350, -29.5350, -29.5350, -29.5350, -29.5350, -29.5350, -29.5350, -29.5350, -29.5350, -29.5350, -29.5350 },
    { -61.5305, -63.3183, -62.0393, -43.5601, -36.1053, -26.7631, -19.2062, -11.6677, -9.7978, -6.5613, -1.7703, 4.4254, 9.2581, 14.9038, 16.4667, 15.7197, 12.8792, 7.8696, 2.2619, -16.9115, -35.8737, -48.3744, -57.7321, -57.6212 },
    { -46.3051, -40.4040, -32.4029, -29.0195, -23.6461, -19.8933, -11.1211, 2.2526, 20.1987, 16.0860, 23.5439, 19.1641, 15.1321, 23.6398, 28.9088, 34.4364, 32.5501, 27.4314, 8.8769, -7.9269, -24.6238, -32.8737, -29.6548, -40.1279 },
    { 3.2404, -8.5528, -11.5382, -15.1926, -10.9323, -8.5289, -1.0193, 13.3887, 8.7243, -3.4802, 6.8002, 26.3276, 21.2428, 28.4552, 34.2900, 45.6429, 35.6041, 26.7954, 7.5872, -16.9566, -27.3504, -20.4129, -11.7966, -2.8349 },
    { 47.5293, 13.5236, -1.4398, -12.0631, -10.4544, -6.3388, 0.8549, 14.6641, 17.7898, -7.3141, 3.4888, 14.1813, 21.4079, 31.7133, 30.2137, 19.1519, 14.9214, 0.1497, -25.1972, -39.2218, -22.5960, 0.4300, 31.6914, 35.9851 },
    { 49.1282, 13.7484, 1.2483, -10.1165, -6.5670, -5.0697, -5.6284, 30.3697, 16.4004, -12.7553, -7.0558, 7.2664, 13.4218, 22.4524, -7.9800, -26.0881, -23.7876, -52.0140, -57.7708, -28.3679, 15.4354, 48.4410, 63.4286, 59.0226 },
    { 21.1534, 15.1446, 12.7259, -6.8639, -23.1453, -17.5552, -4.2873, 19.5900, -12.6263, -23.1535, 2.1563, 18.7621, 17.1630, -1.1547, -9.8167, -43.3717, -62.7483, -100.3168, -63.2371, 14.4178, 58.3479, 71.9846, 63.3246, 40.6228 },
    { 8.8076, 9.5603, -4.2963, -26.1030, -44.8434, -21.0063, 2.1272, -17.9589, -55.3797, -25.7702, 7.8453, 30.9207, 22.2450, 13.6856, 3.6511, -8.3461, -53.5793, -83.4781, -64.1372, -21.1978, 40.6138, 50.3282, 43.8622, 22.6358 },
    { -7.5037, -5.9728, -15.8402, -34.3117, -42.4047, -24.0086, -27.2556, -45.8217, -40.7939, 1.2803, 30.1948, 39.5014, 35.3882, 29.8079, 16.2149, -4.1824, -15.0547, -46.4818, -34.0798, -42.3423, 7.0229, 36.0178, 19.3314, -3.6873 },
    { -6.4326, -2.7987, -13.2723, -27.4348, -19.1646, -14.6215, -33.7890, -32.0751, -15.3980, 27.8543, 61.2694, 57.2251, 47.1396, 45.5370, 30.9748, 0.5701, -28.9470, -47.2761, -59.3005, -43.6414, 0.3717, 28.6802, 13.5901, -3.4319 },
    { 0.4438, 11.8863, 13.4633, 6.6664, -15.9030, -35.8655, -47.0398, -29.9310, 4.8177, 41.2137, 63.7979, 59.9279, 48.2280, 29.3309, 15.9871, 10.0024, -3.8664, -26.3579, -33.9117, -31.1228, -16.6141, 5.2953, 16.2061, 12.5429 },
    { 1.8447, 0.1139, -4.1008, -9.1282, -11.6940, -13.8267, -3.9868, 13.8723, 18.9426, 34.9651, 44.7484, 46.1249, 43.7224, 40.4073, 20.6068, 8.0098, 0.6874, -6.0542, -7.3108, -9.1382, -3.5094, -1.3013, 0.8640, 2.0309 },
    { 13.6050, 13.6050, 13.6050, 13.6050, 13.6050, 13.6050, 13.6050, 13.6050, 13.6050, 13.6050, 13.6050, 13.6050, 13.6050, 13.6050, 13.6050, 13.6050, 13.6050, 13.6050, 13.6050, 13.6050, 13.6050, 13.6050, 13.6050, 13.6050 }
};

double gmb_scene_geoid_n(double lon, double lat)
{
    if (!isfinite(lon) || !isfinite(lat)) return 0.0;
    while (lon < -180.0) lon += 360.0;
    while (lon >= 180.0) lon -= 360.0;
    if (lat < -90.0) lat = -90.0;
    if (lat > 90.0) lat = 90.0;
    const double fy = (lat + 90.0) / 15.0;
    int i0 = (int)fy;
    if (i0 < 0) i0 = 0;
    if (i0 > TERRAIN_GEOID_ROWS - 2) i0 = TERRAIN_GEOID_ROWS - 2;
    const double ty = fy - (double)i0;
    const double fx = (lon + 180.0) / 15.0;
    int j0 = (int)fx;
    if (j0 < 0) j0 = 0;
    if (j0 > TERRAIN_GEOID_COLS - 1) j0 = TERRAIN_GEOID_COLS - 1;
    const double tx = fx - (double)j0;
    const int j1 = (j0 + 1) % TERRAIN_GEOID_COLS;
    const double a = TERRAIN_GEOID_15[i0][j0] * (1.0 - tx) + TERRAIN_GEOID_15[i0][j1] * tx;
    const double b = TERRAIN_GEOID_15[i0 + 1][j0] * (1.0 - tx)
                   + TERRAIN_GEOID_15[i0 + 1][j1] * tx;
    return a * (1.0 - ty) + b * ty;
}

/* P11.8 — con GEOID acceso le quote proprie (campo o sorgente) sono ortometriche:
 * ogni nodo del tile somma N(lon, lat) per la geometria ellissoidale. */
void terrain_add_geoid(int lod, int x, int y, double* own)
{
    if (!g_terrain.geoid_on) return;
    double lon_w, lon_e, lat_n, lat_s;
    if (terrain_tile_extent(lod, x, y, &lon_w, &lon_e, &lat_n, &lat_s) != 0) return;
    for (int j = 0; j < TERRAIN_GRID; j++)
    {
        const double lat = lat_s + (lat_n - lat_s)
                         * (double)j / (double)TERRAIN_GRID_CELLS;
        for (int i = 0; i < TERRAIN_GRID; i++)
        {
            const double lon = lon_w + (lon_e - lon_w)
                             * (double)i / (double)TERRAIN_GRID_CELLS;
            own[j * TERRAIN_GRID + i] += gmb_scene_geoid_n(lon, lat);
        }
    }
}

/* Quota bilineare sul campo (metri: ellissoide WGS84; con GEOID on il campo è
 * ortometrico e l'ondulazione N si somma alla quota dei tile). 0 fuori
 * dall'extent — la stessa sentinella di `GEO.TERRAINZ`. */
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
geo_profile* terrain_profile(void)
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
int terrain_maxlod(void)
{
    const geo_profile* p = terrain_profile();
    const int cap = p->max_level;
    return g_terrain.maxlod < cap ? g_terrain.maxlod : cap;
}

/* Estensione geografica di un tile (gradi): griglia 2^lod del PROFILO corrente
 * con `y` verso SUD, la convenzione di `TileKey` (§P10.1.3). Il calcolo è di
 * `gmbgeo` (`geo_tile_get_extent`): qui non c'è una seconda formula. */
int terrain_tile_extent(int lod, int x, int y,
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

/* ── P10.5/P10.6: sorgente, codifica, cache e offline ────────────────────── */

/* Il blocco di COSTRUZIONE (griglia, normali, skirts, tile costruito o
 * ricopiato, `terrain_update_verts`, `terrain_rebuild`) vive in
 * `gmb_3d_terrain_build.c`: qui restano comandi, letture, campo e ancora. */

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

/* P11.8 — `SCENE TERRAIN GEOID on|off` (default spento): le quote del campo e
 * della sorgente sono ortometriche e la geometria dei tile somma N(lon, lat)
 * del modello dichiarato. Cambiare il flag invalida lo snapshot (le quote
 * proprie cambiano) e ricostruisce i tile al prossimo UPDATE/RENDER. */
int64_t gmb_scene_terrain_geoid(int64_t on)
{
    if (on != 0 && on != 1)
    {
        gmb_3d_set_error("SCENE TERRAIN GEOID: on|off");
        return GMB_3D_E_ARG;
    }
    const int v = (int)on;
    if (v != g_terrain.geoid_on)
    {
        g_terrain.geoid_on = v;
        terrain_invalidate_snapshot();
    }
    gmb_3d_set_error("");
    return GMB_3D_OK;
}

/* `SCENE TERRAIN IMAGE "file.png" [, west, south, east, north]`: l'immagine del
 * terreno in uno SLOT del banco, con il box geografico che copre. Lo slot si
 * sceglie FUORI da quello corrente (`SCENE TEXTURE` non la sostituisce) e il
 * comando non cambia la texture corrente della scena. Box omesso = extent del
 * campo, il default di P11.1a; `IMAGE ""` toglie l'immagine e libera lo slot.
 * ATOMICO: un PNG illeggibile lascia lo stato e lo slot di prima. */
int64_t gmb_scene_terrain_image(const char* path, int64_t have_box,
                                double west, double south, double east, double north)
{
    if (path == NULL || *path == '\0')
    {
        if (g_terrain.img_slot > 0)
            gmb_3d_scene_release_texture_slot(g_terrain.img_slot);
        g_terrain.img_slot = 0;
        g_terrain.have_img_box = 0;
        terrain_invalidate_snapshot();
        gmb_3d_set_error("");
        return GMB_3D_OK;
    }
    if (have_box)
    {
        if (!isfinite(west) || !isfinite(south) || !isfinite(east) || !isfinite(north)
            || east <= west || north <= south
            || west < -180.0 || east > 180.0 || south < -90.0 || north > 90.0)
        {
            gmb_3d_set_error("SCENE TERRAIN IMAGE: box non valido (max > min, "
                             "lon in -180..180, lat in -90..90)");
            return GMB_3D_E_ARG;
        }
    }
    int slot = g_terrain.img_slot;
    if (slot <= 0)
    {
        slot = gmb_3d_scene_alloc_texture_slot_other();
        if (slot <= 0)
        {
            gmb_3d_set_error("SCENE TERRAIN IMAGE: nessuno slot libero nel banco texture");
            return GMB_3D_E_ARG;
        }
    }
    const int64_t rc = gmb_3d_scene_load_texture_slot(slot, path, "SCENE TERRAIN IMAGE");
    if (rc != GMB_3D_OK) return rc;          /* atomico: stato e slot di prima */
    g_terrain.img_slot = slot;
    g_terrain.have_img_box = have_box ? 1 : 0;
    if (have_box)
    {
        g_terrain.img_box[0] = west;
        g_terrain.img_box[1] = south;
        g_terrain.img_box[2] = east;
        g_terrain.img_box[3] = north;
    }
    /* Senza box il riquadro è l'extent del campo: si legge dal campo al momento
     * della costruzione, quindi `img_box` non si tocca (`have_img_box` a 0). */
    /* UV e box sono cambiati: la coda si ricostruisce (i vertici dello snapshot
     * portano le UV di PRIMA). */
    terrain_invalidate_snapshot();
    gmb_3d_set_error("");
    return GMB_3D_OK;
}

/* `SCENE.TERRAINTEX()`: lo slot dell'immagine del terreno, 0 = nessuna. */
int64_t gmb_scene_terrain_tex(void)
{
    return (int64_t)g_terrain.img_slot;
}

/* P11.6 — `SCENE TERRAIN DETAIL "file.png" [, metri]`: normal map ripetuta con
 * periodo `metri` (default 64) che sposta la normale per pixel. Lo slot si
 * sceglie FUORI da quello corrente, come l'immagine; `DETAIL ""` toglie e
 * libera lo slot. ATOMICO: un PNG illeggibile o metri non validi lasciano lo
 * stato di prima. */
int64_t gmb_scene_terrain_detail(const char* path, double metres)
{
    if (path == NULL || *path == '\0')
    {
        if (g_terrain.detail_slot > 0)
            gmb_3d_scene_release_texture_slot(g_terrain.detail_slot);
        g_terrain.detail_slot = 0;
        terrain_invalidate_snapshot();
        gmb_3d_set_error("");
        return GMB_3D_OK;
    }
    if (metres < 0.0) metres = TERRAIN_DETAIL_DEFAULT;   /* omesso (-1) */
    if (!isfinite(metres) || metres <= 0.0 || metres > TERRAIN_DETAIL_MAX)
    {
        gmb_3d_set_error("SCENE TERRAIN DETAIL: metri tra 0 e 100000");
        return GMB_3D_E_ARG;
    }
    int slot = g_terrain.detail_slot;
    if (slot <= 0)
    {
        slot = gmb_3d_scene_alloc_texture_slot_other();
        if (slot <= 0)
        {
            gmb_3d_set_error("SCENE TERRAIN DETAIL: nessuno slot libero nel banco texture");
            return GMB_3D_E_ARG;
        }
    }
    if (gmb_3d_scene_uv2_touch() != GMB_3D_OK)
    {
        gmb_3d_set_error("SCENE TERRAIN DETAIL: banda UV2 non allocata");
        return GMB_3D_E_NOMEM;
    }
    const int64_t rc = gmb_3d_scene_load_texture_slot(slot, path, "SCENE TERRAIN DETAIL");
    if (rc != GMB_3D_OK) return rc;          /* atomico: stato e slot di prima */
    g_terrain.detail_slot = slot;
    g_terrain.detail_metres = metres;
    terrain_invalidate_snapshot();
    gmb_3d_set_error("");
    return GMB_3D_OK;
}

/* P11.7 — `SCENE TERRAIN BAKETILE lod, x, y [, path$]`: salva il rilievo
 * modificato del CAMPO (NODE/HEIGHTFIELD) in un tile XYZ/TMS con l'encoding
 * corrente. La scrittura atomica (`tmp`+`rename`), il PNG e l'aggiornamento
 * della cache stanno in `gmb_3d_terrain_src.c`; qui si campiona il campo sui
 * 33×33 nodi del tile e si rivalida la coda al prossimo UPDATE. */
int64_t gmb_scene_terrain_baketile(int64_t lod, int64_t x, int64_t y,
                                   const char* path)
{
    const int64_t v[3] = { lod, x, y };
    for (int k = 0; k < 3; k++)
    {
        if (v[k] < 0 || v[k] > (int64_t)1 << TERRAIN_MAX_LOD)
        {
            gmb_3d_set_error("SCENE TERRAIN BAKETILE: lod 0..22 e x, y in 0..2^lod-1");
            return GMB_3D_E_ARG;
        }
    }
    double lon_w, lon_e, lat_n, lat_s;
    if (terrain_tile_extent((int)lod, (int)x, (int)y, &lon_w, &lon_e, &lat_n, &lat_s) != 0)
    {
        gmb_3d_set_error("SCENE TERRAIN BAKETILE: lod 0..22 e x, y in 0..2^lod-1");
        return GMB_3D_E_ARG;
    }
    if (g_terrain.field == NULL)
    {
        gmb_3d_set_error("SCENE TERRAIN BAKETILE: serve un campo (SCENE TERRAIN GRID prima)");
        return GMB_3D_E_ARG;
    }
    double own[TERRAIN_GRID * TERRAIN_GRID];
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
    const int64_t rc = gmb_terrain_src_baketile((int)lod, (int)x, (int)y, path,
                                                own, TERRAIN_GRID);
    if (rc == GMB_3D_OK) terrain_invalidate_snapshot();
    return rc;
}

/* P11.6 — pixel e dimensioni della normal map corrente per il raster. */
int gmb_3d_terrain_detail_tex(const unsigned char** px, int* w, int* h)
{
    if (g_terrain.detail_slot <= 0) return 0;
    const unsigned char* p = gmb_3d_scene_tex_slot_px(g_terrain.detail_slot, w, h);
    if (p == NULL) return 0;
    if (px) *px = p;
    return 1;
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
