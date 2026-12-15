/* gmb_3d_oracle_terrain.c — golden del terreno georeferenziato (P10.8).
 *
 * Le tre scene usano la SUPERFICIE (`gmb_scene_*`), cioè la stessa facciata che
 * chiamano le quattro gambe: un campo 33×33 dichiarato a mano, un tile `lod 14`
 * PINNATO, camera fissa e far 8000 (il tile è largo ~1,9 km). Nessun file, nessuna
 * rete, nessun orologio: gli stessi byte a ogni esecuzione.
 *
 * Perché servono tre golden e non una:
 *  - `terrain_tile`  fissa la superficie con la skirt di 2 m (la forma che disegna
 *    di default);
 *  - `terrain_skirt0` è lo STESSO frame con `SKIRT 0`: la fascia non c'è, quindi la
 *    golden cambia. È il test negativo di P10.4 (con le skirt la cucitura fra LOD
 *    sparisce, senza si vede);
 *  - `terrain_morph` è lo stesso tile con `MORPHFACTOR 0`, cioè la forma del
 *    genitore: le quote dei nodi a indice dispari spariscono, quindi il rilievo
 *    cambia. È la prova che il morphing arriva davvero ai vertici disegnati.
 *
 * La cattura passa da `gmb_scene_target_ref()` (interno, come fa `SCENE PICK`):
 * il frame si legge DAL TARGET della scena, non da un secondo render.
 */
#include <stdio.h>
#include <string.h>
#include <time.h>          /* banco: tempo mediano per frame (come gmb_3d_oracle_world.c) */

#include "gmb_3d.h"
#include "gmb_3d_internal.h"          /* gmb_scene_target_ref */
#include "gmb_3d_oracle_terrain.h"

/* L'oracolo rende a 160×120 (W/H in gmb_3d_oracle.c): il target della scena ha la
 * stessa dimensione, così la consegna è una copia 1:1 senza scalatura. */
enum { TERRAIN_W = 160, TERRAIN_H = 120 };

/* Extent del tile 14/8704/4608 del profilo geodetico (piano §P10.2). */
static const double TERRAIN_LON_W = 11.25;
static const double TERRAIN_LAT_N = 39.375;
static const double TERRAIN_DLON = 0.02197265625;    /* 360 / 2^14 */
static const double TERRAIN_DLAT = 0.010986328125;   /* 180 / 2^14 */

/* Campo 33×33 sui nodi del tile: base 100 m, una collina di 500 m al centro
 * (scende a zero sul bordo) e 30 m sulle colonne dispari. La parte dispari è
 * quella che il genitore (nodi a indice pari) non ha, quindi `MORPHFACTOR 0`
 * cambia la superficie in modo misurabile. */
static int terrain_field(void)
{
    if (gmb_scene_terrain_reset() != GMB_3D_OK) return -1;
    if (gmb_scene_terrain_grid(33, TERRAIN_LON_W, TERRAIN_LAT_N - TERRAIN_DLAT,
                               TERRAIN_LON_W + TERRAIN_DLON, TERRAIN_LAT_N) != GMB_3D_OK)
        return -1;
    for (int j = 0; j < 33; j++)
        for (int i = 0; i < 33; i++)
        {
            double di = (double)(i - 16) / 16.0, dj = (double)(j - 16) / 16.0;
            double d = di < 0.0 ? -di : di;
            if ((dj < 0.0 ? -dj : dj) > d) d = dj < 0.0 ? -dj : dj;
            double hill = d < 1.0 ? (1.0 - d) * (1.0 - d) : 0.0;
            if (gmb_scene_terrain_node(i, j, 100.0 + 500.0 * hill
                                             + 30.0 * (double)(i % 2)) != GMB_3D_OK)
                return -1;
        }
    if (gmb_scene_terrain_origin(TERRAIN_LON_W + TERRAIN_DLON * 0.5,
                                 TERRAIN_LAT_N - TERRAIN_DLAT * 0.5, 0.0) != GMB_3D_OK)
        return -1;
    return 0;
}

/* Un frame: vista, campo, tile pinnato, luce e camera fissi; morph e skirt sono i
 * due soli parametri che cambiano fra le golden. */
static int terrain_frame(gmb_3d_target_t* t, double skirt, double morphfactor,
                         double cam_y, double cam_z, double cam_pitch)
{
    if (gmb_scene_reset() != GMB_3D_OK) return -1;
    if (gmb_scene_view_far(TERRAIN_W, TERRAIN_H, 60.0, 8000.0) != GMB_3D_OK) return -1;
    if (terrain_field() != 0) return -1;

    /* Il tile pinnato usa la quota PROPRIA, oppure il fattore forzato se c'è:
     * `MORPHFACTOR -1` (automatico) non ha senso qui, non c'è una selezione. */
    if (gmb_scene_terrain_morphfactor(morphfactor) != GMB_3D_OK) return -1;
    /* La skirt si disegna con 40 m, non con i 2 m di default: a 160×120 e a
     * ~1000 m di distanza 2 m sono sotto il pixel, e la golden non distinguerebbe
     * `SKIRT 0` da `SKIRT 2`. Il valore è dichiarato qui, non è un default. */
    if (gmb_scene_terrain_skirt(skirt) != GMB_3D_OK) return -1;
    if (gmb_scene_terrain_tile(14, 8704, 4608) != GMB_3D_OK) return -1;

    /* Sole alto: con le normali di vertice il rilievo si legge per pixel (la
     * tinta del tile è una sola, quindi senza luce ci sarebbero due colori). */
    if (gmb_scene_light(0.4, 0.9, 0.2, 235) != GMB_3D_OK) return -1;
    if (gmb_scene_camera(0.0, cam_y, cam_z, 0.0, cam_pitch) != GMB_3D_OK) return -1;
    if (gmb_scene_terrain_update() != GMB_3D_OK) return -1;

    if (gmb_scene_render() != GMB_3D_OK)
    {
        printf("FAIL terreno: %s\n", gmb_3d_last_error());
        return -1;
    }
    const gmb_3d_target_t* st = gmb_scene_target_ref();
    if (st == NULL || st->argb == NULL || st->w != TERRAIN_W || st->h != TERRAIN_H)
    {
        printf("FAIL terreno: target della scena assente o di dimensione diversa\n");
        return -1;
    }
    /* Un frame vuoto lo rifiuta già l'oracolo (`shoot`: almeno 3 colori). */
    return gmb_3d_target_blit_argb(t, st->argb, st->w, st->h) == GMB_3D_OK ? 0 : -1;
}

int p10_scene_terrain_tile(gmb_3d_target_t* t)
{
    /* Camera bassa FUORI dal bordo sud (70 m, 800 m a sud del centro, 4° in basso):
     * il bordo cade di taglio davanti alla camera e la fascia che scende si legge
     * come una parete (con 40 m di skirt la coppia differisce di 3552 px, contro i
     * 386 px della camera alta sulla collina). */
    return terrain_frame(t, 40.0, 1.0, 70.0, -800.0, -4.0);
}

int p10_scene_terrain_skirt0(gmb_3d_target_t* t)
{
    /* Stessa camera e stessa quota propria: l'unica differenza è la fascia. */
    return terrain_frame(t, 0.0, 1.0, 70.0, -800.0, -4.0);
}

int p10_scene_terrain_morph(gmb_3d_target_t* t)
{
    /* Vicino alla cima (700 m di quota, 200 m a sud, 45° in basso): i 30 m dei
     * nodi dispari si vedono, quindi `MORPHFACTOR 0` cambia il frame. */
    return terrain_frame(t, 40.0, 0.0, 700.0, -200.0, -45.0);
}

/* --- banco del terreno (P10.8) ------------------------------------------- */

static double terrain_now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec / 1.0e6;
}

/* Banco MISURATO: costruisce `ntiles` tile in fila (lod 14) e cronometra la
 * costruzione, poi disegna `frames` frame della stessa scena e riporta il tempo
 * mediano. Il numero che conta è quello stampato: nessuna stima.
 *
 * `ntiles` 1..8: il campo è `32·n+1` nodi per lato (fino a 257), dentro il tetto
 * di `geo_terrain_field`; i tile stanno tutti sulla riga 4608, uno accanto
 * all'altro verso est. La scena contiene ANCHE i tile che la selezione automatica
 * sceglie per la camera (`RENDER` la ricalcola): il tempo di costruzione misura i
 * soli `ntiles` pinnati, `pinned_tris` sono i loro triangoli e `auto_tris` quelli
 * scelti dalla selezione. */
int p10_bench_terrain(int ntiles, int frames, int w, int h, int shadow)
{
    enum { MAX_FRAMES = 600 };
    double ms[MAX_FRAMES], sorted[MAX_FRAMES];
    if (ntiles < 1) ntiles = 1;
    if (ntiles > 8) ntiles = 8;
    if (frames < 1) frames = 1;
    if (frames > MAX_FRAMES) frames = MAX_FRAMES;

    const int n = 32 * ntiles + 1;
    const double lon0 = TERRAIN_LON_W;
    const double lon1 = TERRAIN_LON_W + TERRAIN_DLON * (double)ntiles;

    if (gmb_scene_reset() != GMB_3D_OK) return 2;
    if (gmb_scene_view_far(w, h, 60.0, 3000.0 + 2000.0 * (double)ntiles) != GMB_3D_OK) return 2;
    if (gmb_scene_terrain_reset() != GMB_3D_OK) return 2;
    if (gmb_scene_terrain_grid(n, lon0, TERRAIN_LAT_N - TERRAIN_DLAT, lon1, TERRAIN_LAT_N)
        != GMB_3D_OK)
    {
        printf("FAIL banco terreno: %s\n", gmb_3d_last_error());
        return 2;
    }
    for (int j = 0; j < n; j++)
        for (int i = 0; i < n; i++)
            if (gmb_scene_terrain_node(i, j, 100.0 + 30.0 * (double)((i * 7 + j * 3) % 32))
                != GMB_3D_OK)
                return 2;
    if (gmb_scene_terrain_origin(lon0 + TERRAIN_DLON * 0.5,
                                 TERRAIN_LAT_N - TERRAIN_DLAT * 0.5, 0.0) != GMB_3D_OK)
        return 2;
    if (gmb_scene_terrain_morph(0) != GMB_3D_OK) return 2;   /* quota propria: nessun morph */
    if (gmb_scene_terrain_shadow(shadow ? 1 : 0) != GMB_3D_OK) return 2;   /* P11.4: ombra del rilievo */
    if (gmb_scene_light(0.4, 0.9, 0.2, 235) != GMB_3D_OK) return 2;
    if (gmb_scene_camera(0.0, 1500.0, -1600.0, 0.0, -30.0) != GMB_3D_OK) return 2;

    /* Costruzione: una chiamata per tile, tutta la geometria (33×33 nodi + skirt). */
    const double b0 = terrain_now_ms();
    for (int i = 0; i < ntiles; i++)
        if (gmb_scene_terrain_tile(14, 8704 + i, 4608) != GMB_3D_OK)
        {
            printf("FAIL banco terreno: %s\n", gmb_3d_last_error());
            return 2;
        }
    const double build = terrain_now_ms() - b0;
    /* I triangoli dei SOLI tile pinnati si contano QUI, prima di `UPDATE`: dopo,
     * la selezione automatica aggiunge i suoi e i due numeri non si separano più. */
    const long pinned = (long)gmb_scene_terrain_tris();
    if (gmb_scene_terrain_update() != GMB_3D_OK) return 2;
    const long total = (long)gmb_scene_terrain_tris();
    const long auto_tris = total > pinned ? total - pinned : 0;

    for (int i = 0; i < 2; i++)   /* warm-up: buffer e cache già toccati */
        if (gmb_scene_render() != GMB_3D_OK) return 2;
    for (int i = 0; i < frames; i++)
    {
        const double t0 = terrain_now_ms();
        if (gmb_scene_render() != GMB_3D_OK)
        {
            printf("FAIL banco terreno: %s\n", gmb_3d_last_error());
            return 2;
        }
        ms[i] = terrain_now_ms() - t0;
    }
    memcpy(sorted, ms, sizeof(double) * (size_t)frames);
    for (int i = 1; i < frames; i++)   /* insertion sort: N piccolo */
    {
        const double v = sorted[i];
        int j = i - 1;
        while (j >= 0 && sorted[j] > v) { sorted[j + 1] = sorted[j]; j--; }
        sorted[j + 1] = v;
    }
    printf("TERRAIN tiles=%d pinned_tris=%ld auto_tris=%ld shadow=%d "
           "build_ms=%.2f tile_s=%.1f frame_min=%.2f frame_med=%.2f drawn=%ld\n",
           ntiles, pinned, auto_tris, shadow ? 1 : 0, build / (double)ntiles,
           build > 0.0 ? 1000.0 * (double)ntiles / build : 0.0,
           sorted[0], sorted[frames / 2], (long)gmb_scene_drawn());
    return gmb_scene_drawn() > 0 ? 0 : 1;   /* un banco che non disegna non è un banco */
}
