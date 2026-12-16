/* gmb_analysis_extra.c — utility di analisi/portfolio condivise con i backend managed. */
#include "gmb_runtime.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

double gmb_max_drawdown(const double* r, int n)
{
    if (!r || n <= 0) return 0.0;
    double peak = r[0], max_dd = 0.0;
    for (int i = 0; i < n; i++)
    {
        if (r[i] > peak) peak = r[i];
        double dd = (peak - r[i]) / peak;
        if (dd > max_dd) max_dd = dd;
    }
    return max_dd;
}

static int gmb_cmp_double(const void* a, const void* b)
{
    double x = *(const double*)a, y = *(const double*)b;
    return x < y ? -1 : x > y ? 1 : 0;
}

double gmb_conditional_var(const double* r, int n, double confidence)
{
    if (!r || n <= 0) return 0.0;
    double* s = (double*)malloc(sizeof(double) * (size_t)n);
    if (!s) return 0.0;
    memcpy(s, r, sizeof(double) * (size_t)n);
    qsort(s, (size_t)n, sizeof(double), gmb_cmp_double);
    int cutoff = (int)((1.0 - confidence) * (double)n);
    if (cutoff <= 0) cutoff = 1;
    if (cutoff > n) cutoff = n;
    double sum = 0.0;
    for (int i = 0; i < cutoff; i++) sum += s[i];
    free(s);
    double cvar = sum / (double)cutoff;
    return cvar < 0 ? -cvar : cvar;
}
