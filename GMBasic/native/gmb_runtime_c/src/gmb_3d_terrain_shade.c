/* gmb_3d_terrain_shade.c — P11.4: ombra del rilievo dal CAMPO.
 *
 * Perché un file a parte: la regola del piano (§P11) chiede che l'ombra del
 * terreno stia in un blocco suo, sul campo (`geo_terrain_sample`) e non in un
 * rasterizzatore nuovo. Il file possiede una sola funzione: per ogni nodo della
 * griglia 33×33 di un tile manda un raggio verso la direzione della luce
 * (`gmb_3d_scene_light_dir_get`) e campiona il campo a passi fissi; se il
 * terreno supera il raggio, il nodo è in ombra. Il risultato è un byte per nodo
 * (255 = in luce, 0 = in ombra), poi copiato nella banda per vertice della
 * scena da `gmb_3d_terrain_build.c`.
 *
 * Nessuna allocazione e nessuno stato proprio: il campo e lo stato del terreno
 * sono quelli di `g_terrain` (`gmb_3d_terrain_internal.h`). La direzione della
 * luce è quella di `SCENE LIGHT` (vettore VERSO la luce), convertita da scena
 * (x est, y alto, z nord) a ENU (est, nord, alto). Il passo e la portata sono
 * costanti dichiarate: 128 passi da 31.25 m (4 km) bastano a un crinale di
 * qualche centinaio di metri e restano deterministici su tutte le gambe.
 */
#include "gmb_3d_terrain_internal.h"

#include <math.h>

#define TERRAIN_SHADOW_MAX_M 4000.0
#define TERRAIN_SHADOW_STEPS 128
/* Epsilon in metri fra raggio e terreno: evita che un nodo faccia ombra a sé
 * stesso per l'arrotondamento del bilineare sul proprio punto di partenza. */
#define TERRAIN_SHADOW_EPS 0.5
#define TERRAIN_METERS_PER_DEG 111320.0
#define TERRAIN_SHADE_PI 3.14159265358979

/* Riempie `out[33×33]` con 255 (in luce) se l'ombra è spenta o non c'è un campo
 * da campionare; altrimenti lancia i raggi e marca 0 i nodi coperti. */
void terrain_shadow_grid(int lod, int x, int y, const double* own, unsigned char* out)
{
    const int n = TERRAIN_GRID * TERRAIN_GRID;
    if (out == NULL) return;
    for (int k = 0; k < n; k++) out[k] = 255;
    if (!g_terrain.shadow_on || g_terrain.field == NULL || own == NULL) return;

    float ld[3];
    if (!gmb_3d_scene_light_dir_get(ld)) return;
    /* Scena: x est, y alto, z nord. ENU del campo: est, nord, alto. */
    const double de = (double)ld[0];
    const double dn = (double)ld[2];
    const double du = (double)ld[1];
    const double horiz = sqrt(de * de + dn * dn);
    if (!(horiz > 1e-6) || !(du > 0.0)) return;    /* sole allo zenit o sotto */

    const double ux = de / horiz;
    const double uy = dn / horiz;
    const double tan_e = du / horiz;
    const double step = TERRAIN_SHADOW_MAX_M / (double)TERRAIN_SHADOW_STEPS;

    double lon_w, lon_e, lat_n, lat_s;
    if (terrain_tile_extent(lod, x, y, &lon_w, &lon_e, &lat_n, &lat_s) != 0) return;
    const double inv_lat = 1.0 / TERRAIN_METERS_PER_DEG;

    for (int j = 0; j < TERRAIN_GRID; j++)
    {
        const double lat = lat_s + (lat_n - lat_s) * (double)j / (double)TERRAIN_GRID_CELLS;
        const double clat = cos(lat * TERRAIN_SHADE_PI / 180.0);
        const double inv_lon = 1.0 / (TERRAIN_METERS_PER_DEG
                                      * (fabs(clat) > 1e-6 ? fabs(clat) : 1e-6));
        for (int i = 0; i < TERRAIN_GRID; i++)
        {
            const double lon = lon_w + (lon_e - lon_w) * (double)i / (double)TERRAIN_GRID_CELLS;
            const double h0 = own[j * TERRAIN_GRID + i];
            int occ = 0;
            for (int s = 1; s <= TERRAIN_SHADOW_STEPS; s++)
            {
                const double d = step * (double)s;
                const double lat2 = lat + uy * d * inv_lat;
                const double lon2 = lon + ux * d * inv_lon;
                double zs = 0.0;
                if (geo_terrain_sample(g_terrain.field, lon2, lat2, &zs) != 1) break;
                if (g_terrain.geoid_on) zs += gmb_scene_geoid_n(lon2, lat2);
                if (zs > h0 + d * tan_e + TERRAIN_SHADOW_EPS) { occ = 1; break; }
            }
            out[j * TERRAIN_GRID + i] = (unsigned char)(occ ? 0 : 255);
        }
    }
}
