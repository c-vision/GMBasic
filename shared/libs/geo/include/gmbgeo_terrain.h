/* SPDX-License-Identifier: LicenseRef-PUL-1.1
 * Copyright (c) 2026 Gaetano Minardi. Tutti i diritti riservati.
 * Licenza: Personal Use License (PUL) v1.1.
 *
 * gmbgeo_terrain.h — estensione di gmbgeo: campo di altezza (heightfield) in
 * memoria, quota bilineare e ancoraggio ENU dei suoi nodi. Self-contained
 * (C99 + libm): usa l'ellissoide di `gmbgeo_ellipsoid.h`, nient'altro.
 *
 * Convenzioni:
 *   - il campo e' una griglia regolare n x n sull'extent geografico
 *     [min_lon, max_lon] x [min_lat, max_lat], in GRADI;
 *   - il nodo (i, j) ha `i` lungo la LONGITUDINE (verso est) e `j` lungo la
 *     LATITUDINE (verso nord):
 *       lon(i) = min_lon + (max_lon - min_lon) * i / (n - 1)
 *       lat(j) = min_lat + (max_lat - min_lat) * j / (n - 1)
 *   - le quote sono in METRI sull'ellissoide WGS84 (h = 0 e' la superficie);
 *   - l'indice piatto del nodo (i, j) e' `j * n + i` (righe = latitudine,
 *     colonne = longitudine): l'ordine in cui un'immagine sorgente si legge
 *     riga per riga;
 *   - la quota fra i nodi e' BILINEARE sui quattro nodi della cella, bordo
 *     incluso (la semantica di `ElevationQuery` in osgEarth); un parametro di
 *     griglia che dista meno di 1e-12 da un nodo E' quel nodo, cosi' un bordo
 *     condiviso da due campi cade sullo stesso vertice al bit;
 *   - un punto fuori dall'extent non ha quota: la funzione ritorna 0 e non
 *     inventa un valore.
 *
 * Perche' qui e non in `gmbgfx-surface`: il campo non e' geometria da disegnare
 * ma georeferenziazione (datum, ENU), e l'ellissoide vive in questo pacchetto.
 * La conversione a mesh resta `gm_mesh_surface` + post-passo ENU, dove serve
 * (fase P10.4 del piano), cosi' `libgmbgraphics` non deve linkare `gmbgeo`.
 */
#ifndef GMBGEO_TERRAIN_H
#define GMBGEO_TERRAIN_H

#include "gmbgeo_ellipsoid.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Limite dichiarato: 4096 nodi per lato = 16.777.216 quote (128 MB).
 * Oltre, il campo non si costruisce: un tile di lavoro e' 33x33, un terreno
 * globale in memoria non e' il caso d'uso di questa struttura. */
#define GEO_TERRAIN_MAX_NODES 4096

/* Campo di altezza. `z` e' posseduto dalla struttura (n*n double). */
typedef struct {
    int n;                                        /* nodi per lato (>= 2) */
    double min_lon, min_lat, max_lon, max_lat;    /* extent geografico, gradi */
    double *z;                                    /* n*n quote, indice j*n+i */
} geo_terrain_field;

/* Nuovo campo n x n sull'extent dato, quote a 0. NULL se n < 2, oltre il limite,
 * extent degenere (max <= min) o memoria esaurita. */
geo_terrain_field *geo_terrain_new(int n, double min_lon, double min_lat,
                                   double max_lon, double max_lat);

/* Libera il campo (NULL e' lecito). */
void geo_terrain_free(geo_terrain_field *f);

/* Nodi per lato, 0 se `f` e' NULL. */
int geo_terrain_nodes(const geo_terrain_field *f);

/* Quota del nodo (i, j). 0 = scritta, -1 = campo o nodo non valido. */
int geo_terrain_get_node(const geo_terrain_field *f, int i, int j, double *z);

/* Scrive la quota del nodo (i, j). 0 = scritto, -1 = campo o nodo non valido. */
int geo_terrain_set_node(geo_terrain_field *f, int i, int j, double z);

/* Copia n*n quote dall'array piatto (indice j*n+i). 0 = ok, -1 = argomenti. */
int geo_terrain_load(geo_terrain_field *f, const double *z);

/* Quota bilineare nel punto geodetico (lon, lat). 1 = dentro l'extent e scritta,
 * 0 = fuori (o argomenti nulli): in quel caso `*z` non viene toccato. */
int geo_terrain_sample(const geo_terrain_field *f, double lon, double lat, double *z);

/* Quota del nodo (i, j) nel frame ENU ancorato al punto geodetico
 * (lon0, lat0, alt0): il vertice nasce da (lon(i), lat(j), z) -> ECEF -> ENU,
 * quindi la curvatura terrestre sta nella geometria. 0 = ok, -1 = argomenti. */
int geo_terrain_node_enu(const geo_terrain_field *f,
                         double lon0, double lat0, double alt0,
                         int i, int j, geo_vec3 *out);

/* Come sopra, per un punto qualsiasi dell'extent: la quota e' quella bilineare.
 * 0 = ok, -1 = fuori dall'extent o argomenti nulli. */
int geo_terrain_point_enu(const geo_terrain_field *f,
                          double lon0, double lat0, double alt0,
                          double lon, double lat, geo_vec3 *out);

#ifdef __cplusplus
}
#endif
#endif /* GMBGEO_TERRAIN_H */
