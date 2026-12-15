/* gmb_3d_oracle_terrain.h — golden del terreno georeferenziato (P10.8).
 *
 * Tenuto separato da gmb_3d_oracle.c come le scene P2 (`gmb_3d_oracle_world.c`):
 * un file per fase, un solo binario e un solo gate (`tools/sh/check_3d_oracle.sh`).
 */
#ifndef GMB_3D_ORACLE_TERRAIN_H
#define GMB_3D_ORACLE_TERRAIN_H

#include "gmb_3d.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Le tre scene del terreno rendono nella SUPERFICIE (`gmb_scene_*`) e consegnano
 * il frame al target dell'oracolo (0 = ok). */
int p10_scene_terrain_tile(gmb_3d_target_t* t);     /* un tile, skirt di 2 m */
int p10_scene_terrain_skirt0(gmb_3d_target_t* t);   /* lo stesso tile, SKIRT 0 */
int p10_scene_terrain_morph(gmb_3d_target_t* t);    /* MORPHFACTOR 0: forma del genitore */

/* Banco del terreno (`--bench-terrain N`): costruisce N tile e cronometra
 * costruzione e frame. Stampa una riga `TERRAIN …`; 0 = ok. */
int p10_bench_terrain(int ntiles, int frames, int w, int h, int shadow);

#ifdef __cplusplus
}
#endif

#endif /* GMB_3D_ORACLE_TERRAIN_H */
