/* gmb_matrix_extra.c — operazioni elementwise e proprietà con tolleranza per SimdMatrix.
 *
 * Usa solo l'API pubblica di gmb_matrix.h (get/set/create/free): nessuno stato interno
 * duplicato. Norme, riduzioni, decomposizioni e broadcasting stanno in gmb_matrix.c.
 */
#include "gmb_matrix.h"
#include <math.h>
#include <stdlib.h>

int64_t gmb_matrix_add_new(int64_t a, int64_t b)
{
    int r = gmb_matrix_rows(a), c = gmb_matrix_cols(a);
    if (r <= 0 || c <= 0 || gmb_matrix_rows(b) != r || gmb_matrix_cols(b) != c) return -1;
    int64_t out = gmb_matrix_create(r, c);
    if (out <= 0) return -1;
    for (int i = 0; i < r; i++)
        for (int j = 0; j < c; j++)
            gmb_matrix_set(out, i, j, gmb_matrix_get(a, i, j) + gmb_matrix_get(b, i, j));
    return out;
}

int64_t gmb_matrix_sub_new(int64_t a, int64_t b)
{
    int r = gmb_matrix_rows(a), c = gmb_matrix_cols(a);
    if (r <= 0 || c <= 0 || gmb_matrix_rows(b) != r || gmb_matrix_cols(b) != c) return -1;
    int64_t out = gmb_matrix_create(r, c);
    if (out <= 0) return -1;
    for (int i = 0; i < r; i++)
        for (int j = 0; j < c; j++)
            gmb_matrix_set(out, i, j, gmb_matrix_get(a, i, j) - gmb_matrix_get(b, i, j));
    return out;
}

int64_t gmb_matrix_scale_new(int64_t a, double s)
{
    int r = gmb_matrix_rows(a), c = gmb_matrix_cols(a);
    if (r <= 0 || c <= 0) return -1;
    int64_t out = gmb_matrix_create(r, c);
    if (out <= 0) return -1;
    for (int i = 0; i < r; i++)
        for (int j = 0; j < c; j++)
            gmb_matrix_set(out, i, j, gmb_matrix_get(a, i, j) * s);
    return out;
}

int gmb_matrix_is_symmetric_tol(int64_t a, double tol)
{
    int r = gmb_matrix_rows(a), c = gmb_matrix_cols(a);
    if (r <= 0 || r != c) return 0;
    for (int i = 0; i < r; i++)
        for (int j = i + 1; j < c; j++)
            if (fabs(gmb_matrix_get(a, i, j) - gmb_matrix_get(a, j, i)) > tol) return 0;
    return 1;
}

int gmb_matrix_is_orthogonal_tol(int64_t a, double tol)
{
    int r = gmb_matrix_rows(a), c = gmb_matrix_cols(a);
    if (r <= 0 || r != c) return 0;
    for (int i = 0; i < r; i++)
        for (int j = 0; j < c; j++)
        {
            double dot = 0.0;
            for (int k = 0; k < r; k++)
                dot += gmb_matrix_get(a, i, k) * gmb_matrix_get(a, j, k);
            double expected = i == j ? 1.0 : 0.0;
            if (fabs(dot - expected) > tol) return 0;
        }
    return 1;
}

int gmb_matrix_is_upper_triangular_tol(int64_t a, double tol)
{
    int r = gmb_matrix_rows(a), c = gmb_matrix_cols(a);
    if (r <= 0 || r != c) return 0;
    for (int i = 1; i < r; i++)
        for (int j = 0; j < i; j++)
            if (fabs(gmb_matrix_get(a, i, j)) > tol) return 0;
    return 1;
}

int gmb_matrix_is_lower_triangular_tol(int64_t a, double tol)
{
    int r = gmb_matrix_rows(a), c = gmb_matrix_cols(a);
    if (r <= 0 || r != c) return 0;
    for (int i = 0; i < r; i++)
        for (int j = i + 1; j < c; j++)
            if (fabs(gmb_matrix_get(a, i, j)) > tol) return 0;
    return 1;
}
