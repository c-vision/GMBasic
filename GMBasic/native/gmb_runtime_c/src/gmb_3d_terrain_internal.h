/* gmb_3d_terrain_internal.h — stato e helper condivisi del terreno (P10).
 *
 * Perché esiste: `gmb_3d_terrain.c` è cresciuto oltre le 1200 righe di §0quater e
 * due blocchi chiusi si leggono da sé: la SELEZIONE (SSE, residenza, isteresi,
 * culling) in `gmb_3d_terrain_select.c` e la COSTRUZIONE (griglia, normali,
 * skirts, tile costruito o ricopiato, ricostruzione della coda) in
 * `gmb_3d_terrain_build.c`. I tre file condividono UNO stato (`g_terrain`,
 * definito in `gmb_3d_terrain.c`) e gli helper di chiave, extent e profilo,
 * dichiarati qui.
 *
 * Non è un'API: nessun file di `include/` la include, e nessun simbolo qui è
 * visibile al BASIC. Le funzioni `gmb_scene_terrain_*` restano dichiarate in
 * `include/gmb_3d.h`, come prima dello split.
 */
#ifndef GMB_3D_TERRAIN_INTERNAL_H
#define GMB_3D_TERRAIN_INTERNAL_H

#include "gmb_3d_internal.h"
#include "gmbgeo_terrain.h"
#include "gmbgeo_tile.h"

/* Nodi per lato del campo di lavoro di un tile (33×33 = 32×32 celle = 2048
 * triangoli, §P10.1.4 del piano). Il campo globale può essere più fine: il tile
 * lo CAMPIONA, non lo copia. */
#define TERRAIN_GRID 33
#define TERRAIN_GRID_CELLS (TERRAIN_GRID - 1)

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
/* P11.2 — riancoratura dell'origine ENU: finestra in chilometri (0 = spenta,
 * default). Il tetto copre un giro del pianeta: oltre non ha senso. */
#define TERRAIN_REANCHOR_MAX_KM  20000.0
/* P11.6 — dettaglio: periodo di ripetizione in metri della normal map. */
#define TERRAIN_DETAIL_DEFAULT   64.0
#define TERRAIN_DETAIL_MAX       100000.0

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
    /* P11.3 — stitching: i tile adiacenti dello stesso passo convivono in UN
     * oggetto (`shared`), con i vertici di bordo condivisi. In quel caso il run
     * del tile non è contiguo: `vidx[k]` dà l'indice (relativo all'oggetto) del
     * nodo k della griglia e `ring_start` quello del primo vertice di skirt. */
    int shared;
    int ring_start;
    int vidx[TERRAIN_GRID * TERRAIN_GRID];
    float cx, cy, cz;     /* OBJPOS (scene x,y,z), per ricopiare il blocco */
    /* P10.5: le quote PROPRIE del tile (33×33, riga `j` verso nord). Dal campo
     * o dalla sorgente (decodifica): da qui in poi mesh, morph e
     * `SCENE.TERRAINMORPHZ` leggono UNA sola copia, non tre campionamenti. */
    double h[TERRAIN_GRID * TERRAIN_GRID];
} terrain_tile_t;

/* Lo stato del terreno: uno solo, per processo. Definito in `gmb_3d_terrain.c`
 * (con i suoi default), letto e scritto da tutti e tre i file. */
typedef struct terrain_state {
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
    /* P11.4 — ombra del rilievo (SCENE TERRAIN SHADOW, default spenta). */
    int      shadow_on;
    /* P11.8 — ondulazione del geoide (SCENE TERRAIN GEOID, default spenta):
     * le quote del campo/sorgente sono ortometriche e i vertici sommano N. */
    int      geoid_on;
    /* P11.5 — acqua: quota (0 = spenta), colore base, slot della texture di
     * profondità e oggetto del piano nella coda. Le posizioni orizzontali e le
     * quote base dei 33×33 nodi vivono qui per l'onda in place (nessuna
     * allocazione per frame). */
    int      water_on;
    double   water_level;
    int      water_color;
    int      water_slot;
    int      water_obj;
    int      water_nv;
    float    water_ox, water_oy, water_oz;
    double   water_e[TERRAIN_GRID * TERRAIN_GRID];
    double   water_n[TERRAIN_GRID * TERRAIN_GRID];
    double   water_alt[TERRAIN_GRID * TERRAIN_GRID];
    float    water_lx[TERRAIN_GRID * TERRAIN_GRID];
    float    water_lz[TERRAIN_GRID * TERRAIN_GRID];
    /* P11.6 — normal map / dettaglio: slot del banco (0 = spenta) e periodo in
     * metri (default 64). Materiale del terreno come l'immagine: `SCENE RESET`
     * e `GRID` lo conservano, `TERRAIN RESET` e `DETAIL ""` lo spengono. */
    int      detail_slot;
    double   detail_metres;
    /* P11.1b — l'immagine del terreno: lo slot del banco (`SCENE TERRAIN
     * IMAGE`, 0 = nessuna) e il BOX geografico che copre. `have_img_box` a 0
     * vuol dire «extent del campo», il default di P11.1a. */
    int      img_slot;
    int      have_img_box;
    double   img_box[4];           /* min_lon, min_lat, max_lon, max_lat */
    /* P11.2 — riancoratura: finestra in metri (0 = spenta) e contatore dei
     * spostamenti dell'origine dall'ultimo campo (`SCENE.TERRAINANCHORS`). */
    double   reanchor_m;
    int      nanchors;
    int      built_verts;          /* vertici per tile dell'ultima coda costruita */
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
} terrain_state_t;

extern terrain_state_t g_terrain;

/* P11.2 — sposta l'origine sul punto della vista quando la camera esce dalla
 * finestra di `SCENE TERRAIN REANCHOR` (1 = spostata). Vive in gmb_3d_terrain.c
 * e la chiama la selezione (`gmb_scene_terrain_update`), cioè UPDATE e RENDER. */
int terrain_reanchor_if_far(float eye[3], float* yaw, float* pitch);

/* Snapshot della coda precedente (P10.4): quando l'insieme cambia, i tile che
 * restano si ricopiano da qui invece di ricampionare il campo. Si alloca solo
 * quando un tile c'è stato davvero (`realloc` alla prima ricostruzione) e vive
 * finché la scena non si azzera: nessuna allocazione per frame. Il TIPO è qui
 * perché lo definisce `gmb_3d_terrain_build.c` e lo azzera `gmb_3d_terrain.c`
 * (`TERRAIN RESET` e cambio di sorgente). */
typedef struct terrain_snapshot {
    float*       verts;   /* x, y, z, u, v, normale per vertice, dalla base in poi */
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
} terrain_snapshot_t;

extern terrain_snapshot_t g_snap;

/* ── chiavi, profilo ed extent (definiti in gmb_3d_terrain.c) ────────────── */

/* -1/0/1 sull'ordine (lod, x, y). */
int terrain_key_cmp(const terrain_key_t* a, const terrain_key_t* b);

/* Inserisce in ordine senza duplicati. 1 = inserito, 0 = già presente o pieno. */
int terrain_key_add(terrain_key_t* arr, int* n, int cap,
                    int lod, int x, int y, int pinned, int morph);

/* Profilo della piramide (geodetico con maxlod 18 al primo uso). */
geo_profile* terrain_profile(void);

/* Livello massimo della discesa: il più stretto fra quello chiesto e il tetto. */
int terrain_maxlod(void);

/* Estensione geografica di un tile (gradi, `y` verso sud). 0 = ok, -1 = errore. */
int terrain_tile_extent(int lod, int x, int y,
                        double* lon_w, double* lon_e,
                        double* lat_n, double* lat_s);

/* P11.8 — ondulazione del geoide N(lon, lat) in metri dal modello EGM96 a
 * griglia 15° dichiarato in `gmb_3d_terrain.c` (bilineare, wrap sul meridiano). */
double gmb_scene_geoid_n(double lon, double lat);

/* P11.8 — somma N(lon, lat) ai nodi di un tile quando GEOID è acceso. */
void terrain_add_geoid(int lod, int x, int y, double* own);

/* ── geometria e morph (definiti in gmb_3d_terrain_build.c) ─────────────── */

/* (lon, lat, quota) → ENU assoluto nel frame dell'ancora. 0 = errore. */
int terrain_enu(const geo_frame* f, double lon, double lat, double z, geo_vec3* out);

/* Passo di morph quantizzato di un fattore 0..1. */
int terrain_morph_steps_from(double t);

/* Passo di un tile PINNATO (forma propria, o il fattore forzato dai test). */
int terrain_pinned_morph(void);

/* Quote MORFATE dei nodi dal passo 0..8 (`SCENE.TERRAINMORPHZ` le usa). */
void terrain_morph_grid(const double* own, int q, double* zm);

/* Ricostruisce la coda dei tile sull'insieme dato. */
int64_t terrain_rebuild(const terrain_key_t* keys, int n);

/* Riscrive in place i vertici di un tile al passo di morph dato. */
int64_t terrain_update_verts(int slot, int morph);
/* Vertici per tile nella forma corrente (1089 + 128 se la skirt è accesa). */
int terrain_tile_verts_expected(void);

/* ── ombra del rilievo (definita in gmb_3d_terrain_shade.c) ───────────────
 * Riempie `out[33×33]` con 255 (in luce) o 0 (in ombra) per i nodi del tile,
 * lanciando raggi sul campo dalla direzione della luce corrente. `own` sono le
 * quote proprie dei nodi. Ombra spenta o senza campo: tutto 255. */
void terrain_shadow_grid(int lod, int x, int y, const double* own, unsigned char* out);

/* ── acqua (definita in gmb_3d_terrain_water.c) ───────────────────────────
 * `terrain_water_append` accoda il piano alla coda della scena (dopo i tile),
 * `terrain_water_release`/`gmb_3d_terrain_water_reset` spengono l'acqua e
 * liberano lo slot della texture. */
int terrain_water_append(void);
void terrain_water_release(void);
void gmb_3d_terrain_water_reset(void);

/* ── helper della selezione (definiti in gmb_3d_terrain_select.c) ────────── */

/* I tile PINNATI più la selezione automatica, in ordine e senza duplicati. */
int terrain_union(terrain_key_t* out, int cap);

#endif /* GMB_3D_TERRAIN_INTERNAL_H */
