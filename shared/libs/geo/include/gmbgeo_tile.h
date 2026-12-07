/* SPDX-License-Identifier: LicenseRef-PUL-1.1
 * Copyright (c) 2026 Gaetano Minardi. Tutti i diritti riservati.
 * Licenza: Personal Use License (PUL) v1.1.
 *
 * gmbgeo_tile.h — estensione di gmbgeo: quadtree dei tile sul modello
 * `TileKey`/`Profile` di osgEarth. Self-contained (C99 + libm).
 *
 * Modello (la semantica di osgEarth, l'espressione e' nostra):
 *   - un PROFILE descrive una griglia: extent geografico (gradi), lato del tile in
 *     pixel, livello massimo e se la mappa e' geodetica (Plate Carree) o Mercatore;
 *   - una TILE KEY e' (lod, x, y): livello e colonna/riga nella griglia 2^lod x 2^lod;
 *   - `x` cresce verso EST, `y` cresce verso SUD (origine in alto a sinistra, come
 *     osgEarth e come i tile XYZ/TMS "flipped");
 *   - il tile (x, y) di livello `lod` copre una cella dell'extent del profilo diviso
 *     in 2^lod parti uguali per lato.
 *
 * Unita': extent e quote in GRADI; `geo_tile_get_map_resolution` ritorna le unita'
 * del profilo per pixel — GRADI/pixel per un profilo geodetico, METRI/pixel
 * (all'equatore) per un profilo Mercatore, come osgEarth fa con l'SRS del profilo.
 *
 * Le chiavi non valide non producono risultati: `geo_tile_key_valid` e i ritorni
 * 0 delle altre funzioni lo dicono esplicitamente.
 */
#ifndef GMBGEO_TILE_H
#define GMBGEO_TILE_H

#ifdef __cplusplus
extern "C" {
#endif

/* Extent geografico di un tile o di un livello (gradi, lon/lat). */
typedef struct {
    double min_x, min_y, max_x, max_y;
} geo_tile_extent;

/* Profilo della piramide di tile. */
typedef struct {
    geo_tile_extent extent;   /* estensione geografica del livello 0 */
    int tile_size;            /* lato del tile in pixel (256) */
    int max_level;            /* livello massimo ammesso */
    int is_geodetic;          /* 1 = Plate Carree (gradi/pixel), 0 = Mercatore (m/pixel) */
} geo_profile;

/* Chiave di un tile: livello + colonna + riga. */
typedef struct {
    int lod, x, y;
} geo_tile_key;

/* Profilo geodetico globale WGS84: extent [-180,-90,180,90], tile 256, livelli 0..22. */
void geo_profile_wgs84_geodetic(geo_profile* p);

/* Profilo Web Mercator globale: extent [-180,-85.0511...,180,85.0511...], tile 256,
 * livelli 0..22 (la griglia e' quadrata anche in proiezione: il lato in metri di un
 * tile e' identico sui due assi). */
void geo_profile_web_mercator(geo_profile* p);

/* Numero di tile per lato al livello `lod` (2^lod), 0 se il livello non e' ammesso. */
int geo_tile_num_tiles(const geo_profile* p, int lod);

/* 1 se (lod,x,y) sta nella griglia del profilo (livello ammesso e indici in range). */
int geo_tile_key_valid(const geo_profile* p, const geo_tile_key* k);

/* Figlio `quadrant` (0 = bit 0 di x, 1 = bit 1 di y): x' = 2x + q&1, y' = 2y + q>>1.
 * 1 = scritto, 0 = quadrante fuori da 0..3 o puntatori nulli. */
int geo_tile_child(const geo_tile_key* k, int quadrant, geo_tile_key* out);

/* Genitore: lod-1, x/2, y/2. 1 = scritto, 0 = livello 0 (non ha genitore). */
int geo_tile_parent(const geo_tile_key* k, geo_tile_key* out);

/* Vicino di (dx, dy) passi. 1 = scritto, 0 = uscirebbe dalla griglia del profilo
 * (i vicini non si attraversano fra livelli diversi: niente merge, come osgEarth). */
int geo_tile_neighbor(const geo_profile* p, const geo_tile_key* k, int dx, int dy,
                      geo_tile_key* out);

/* Extent geografico del tile. 1 = scritto, 0 = chiave non valida. */
int geo_tile_get_extent(const geo_profile* p, const geo_tile_key* k, geo_tile_extent* out);

/* Unita' del profilo per pixel del tile: gradi/pixel (geodetico) o metri/pixel
 * all'equatore (Mercatore). 0.0 se la chiave non e' valida. */
double geo_tile_get_map_resolution(const geo_profile* p, const geo_tile_key* k);

#ifdef __cplusplus
}
#endif
#endif /* GMBGEO_TILE_H */
