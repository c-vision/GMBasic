/* gmb_vector_metrics.c — varianti FLAT delle metriche di distanza tra vettori.
 *
 * Sono le stesse formule delle versioni a handle in gmb_matrix.c (`gmb_vector_*`), ma su
 * array di lunghezza arbitraria: le usano i backend managed (CommonLib.Numerics.VectorMetrics)
 * via `gmb_analysis_flat` (`gmb_anf_vector_*`). Tenute in un file di dominio a parte per non
 * far crescere `gmb_matrix.c` (già oltre soglia) e mantenere una sola fonte numerica.
 */
#include "gmb_matrix.h"
#include <math.h>

double gmb_vector_manhattan_flat(const double* a, const double* b, int n)
{
    if (!a || !b || n < 0) return NAN;
    double s = 0;
    for (int i = 0; i < n; i++) s += fabs(a[i] - b[i]);
    return s;
}

double gmb_vector_chebyshev_flat(const double* a, const double* b, int n)
{
    if (!a || !b || n < 0) return NAN;
    double m = 0;
    for (int i = 0; i < n; i++) { double d = fabs(a[i] - b[i]); if (d > m) m = d; }
    return m;
}

double gmb_vector_cosine_flat(const double* a, const double* b, int n)
{
    if (!a || !b || n < 0) return NAN;
    double dot = 0, na = 0, nb = 0;
    for (int i = 0; i < n; i++) { dot += a[i] * b[i]; na += a[i] * a[i]; nb += b[i] * b[i]; }
    double den = sqrt(na) * sqrt(nb);
    return den == 0 ? NAN : 1.0 - dot / den;
}

double gmb_vector_minkowski_flat(const double* a, const double* b, int n, double p)
{
    if (!a || !b || n < 0 || p <= 0 || isnan(p)) return NAN;
    double s = 0;
    for (int i = 0; i < n; i++) s += pow(fabs(a[i] - b[i]), p);
    return pow(s, 1.0 / p);
}
