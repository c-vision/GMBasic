/* gmb_3d_terrain_mesh.c — P10.4: morphing quantizzato e anello delle skirts.
 *
 * Tutto qui è puro: nessuno stato, nessuna scena, nessuna geografia. Le quote
 * arrivano già lette (`own[]`, `dz[]`), gli indici sono quelli della griglia del
 * tile. Così la stessa formuletta la usano il costruttore del tile, la
 * riscrittura in place e la lettura di verifica, senza una seconda copia.
 */
#include "gmb_3d_terrain_mesh.h"

#include <stddef.h>

void gmb_terrain_morph_dz(const double* own, int n, double* dz)
{
    if (own == NULL || dz == NULL || n < 3) return;
    for (int j = 0; j < n; j++)
    {
        for (int i = 0; i < n; i++)
        {
            const double z = own[j * n + i];
            double parent;
            const int i_odd = i & 1;
            const int j_odd = j & 1;
            if (!i_odd && !j_odd) parent = z;                 /* nodo del genitore */
            else if (j_odd && !i_odd)                         /* bordo verticale della cella */
                parent = (own[(j - 1) * n + i] + own[(j + 1) * n + i]) * 0.5;
            else if (i_odd && !j_odd)                         /* bordo orizzontale */
                parent = (own[j * n + i - 1] + own[j * n + i + 1]) * 0.5;
            else                                              /* centro della cella */
                parent = (own[(j - 1) * n + i - 1] + own[(j - 1) * n + i + 1]
                        + own[(j + 1) * n + i - 1] + own[(j + 1) * n + i + 1]) * 0.25;
            dz[j * n + i] = parent - z;
        }
    }
}

double gmb_terrain_morph_z(double own, double dz, double t)
{
    return own + (1.0 - t) * dz;
}

double gmb_terrain_morph_frac(double sse, double target, int steps)
{
    if (steps < 1) steps = 1;
    const double half = target * 0.5;
    if (!(half > 0.0) || sse <= half) return 0.0;
    if (sse >= target) return 1.0;
    const double t = (sse - half) / half;                 /* 0..1 nella banda 2× */
    double q = (double)(int)(t * (double)steps + 0.5) / (double)steps;
    if (q < 0.0) q = 0.0;
    if (q > 1.0) q = 1.0;
    return q;
}

int gmb_terrain_skirt_ring(int n, int* ring, int cap)
{
    if (ring == NULL || n < 2) return 0;
    const int need = 4 * (n - 1);
    if (cap < need) return 0;
    int k = 0;
    for (int i = 0; i < n - 1; i++) ring[k++] = i;                        /* sud:  j=0  */
    for (int j = 0; j < n - 1; j++) ring[k++] = j * n + (n - 1);          /* est:  i=n-1 */
    for (int i = n - 1; i >= 1; i--) ring[k++] = (n - 1) * n + i;         /* nord: j=n-1 */
    for (int j = n - 1; j >= 1; j--) ring[k++] = j * n;                   /* ovest: i=0 */
    return k;
}
