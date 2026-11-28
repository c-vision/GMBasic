/*
 * gs_dict_abi.c — shim FFI per le funzioni STATS con risultato composto.
 *
 * I kernel sono quelli di `gmbstats` (gs_test.h / gs_nonparam.h). Ogni funzione
 * restituisce una struct per valore, mappata su un TYPE BASIC in `stats.inc`
 * (stesso ordine dei campi). Nessuna logica duplicata.
 */
#include "gs_test.h"
#include "gs_dist.h"
#include "gs_nonparam.h"

#include <math.h>
#include <stdint.h>
#include <stdlib.h>

typedef long long i64;

typedef struct { double statistic, pvalue, df, fvalue, slope, intercept, r, r2, stderr, standarderror, nobs, vmin, vmax, mean, variance, skewness, kurtosis; } ofx_test_t;

static ofx_test_t test_of(gs_test_result r)
{
    ofx_test_t t = { 0 };
    t.statistic = r.statistic; t.pvalue = r.pvalue; t.df = r.df; t.fvalue = r.statistic;
    return t;
}

static int *sizes32(const i64 *sizes, i64 k)
{
    int *s = (int *)malloc((size_t)k * sizeof(int));
    if (!s) return NULL;
    for (i64 i = 0; i < k; i++) s[i] = (int)sizes[i];
    return s;
}

/* ── t/z/chi/F/KS/Shapiro/normalità ─────────────────────────────────────── */

ofx_test_t ofx_stats_ttest(const double *x, i64 nx, const double *y, i64 ny)
{
    return test_of(gs_test_ttest_ind(x, (int)nx, y, (int)ny));
}
ofx_test_t ofx_stats_ttest_paired(const double *x, i64 nx, const double *y, i64 ny)
{
    return test_of(gs_test_ttest_rel(x, y, (int)nx));
}
ofx_test_t ofx_stats_ttest_1samp(const double *x, i64 nx, double mu)
{
    return test_of(gs_test_ttest_1samp(x, (int)nx, mu));
}
ofx_test_t ofx_stats_ztest(const double *x, i64 nx, double mu, double sigma)
{
    return test_of(gs_test_ztest_1samp(x, (int)nx, mu, sigma));
}
ofx_test_t ofx_stats_chi2(const double *obs, i64 no, const double *exp, i64 ne)
{
    i64 k = no < ne ? no : ne;
    return test_of(gs_test_chi2_gof(obs, exp, (int)k));
}
ofx_test_t ofx_stats_chi2con(const double *table, i64 tn, i64 rows, i64 cols)
{
    return test_of(gs_test_chi2_contingency(table, (int)rows, (int)cols));
}
ofx_test_t ofx_stats_fisher(i64 a, i64 b, i64 c, i64 d)
{
    return test_of(gs_test_fisher_exact((int)a, (int)b, (int)c, (int)d));
}
ofx_test_t ofx_stats_ks(const double *x, i64 nx, const double *y, i64 ny)
{
    return test_of(gs_test_ks_2samp(x, (int)nx, y, (int)ny));
}
ofx_test_t ofx_stats_shapiro(const double *x, i64 nx)
{
    return test_of(gs_test_shapiro(x, (int)nx));
}
ofx_test_t ofx_stats_normaltest(const double *x, i64 nx)
{
    return test_of(gs_test_normaltest(x, (int)nx));
}
ofx_test_t ofx_stats_ftest(const double *x, i64 nx, const double *y, i64 ny)
{
    return test_of(gs_test_ftest(x, (int)nx, y, (int)ny));
}

/* ── gruppi (Anova/Kruskal) ─────────────────────────────────────────────── */

ofx_test_t ofx_stats_anova(const double *g, i64 gn, const i64 *sizes, i64 sn, i64 k)
{
    gs_test_result r = { 0, 0, 0 };
    int *s = sizes32(sizes, k);
    if (s) { r = gs_test_anova(g, s, (int)k); free(s); }
    /* df del test ANOVA = gradi di libertà entro i gruppi (n_tot - k), come il builtin */
    double dfw = (gn > k) ? (double)(gn - k) : r.df;
    ofx_test_t a = { 0 };
    a.statistic = r.statistic; a.pvalue = r.pvalue; a.df = dfw; a.fvalue = r.statistic;
    return a;
}
ofx_test_t ofx_stats_kruskal(const double *g, i64 gn, const i64 *sizes, i64 sn, i64 k)
{
    gs_test_result r = { 0, 0, 0 };
    int *s = sizes32(sizes, k);
    if (s) { r = gs_kruskal(g, s, (int)k); free(s); }
    return test_of(r);
}

/* ── correlazioni / regressione ─────────────────────────────────────────── */

ofx_test_t ofx_stats_pearsonr(const double *x, i64 nx, const double *y, i64 ny)
{
    return test_of(gs_pearsonr(x, y, (int)nx));
}
ofx_test_t ofx_stats_spearmanr(const double *x, i64 nx, const double *y, i64 ny)
{
    return test_of(gs_spearmanr(x, y, (int)nx));
}
ofx_test_t ofx_stats_kendalltau(const double *x, i64 nx, const double *y, i64 ny)
{
    return test_of(gs_kendalltau(x, y, (int)nx));
}
ofx_test_t ofx_stats_linregress(const double *x, i64 nx, const double *y, i64 ny)
{
    gs_linreg_result r = gs_linregress(x, y, (int)nx);
    ofx_test_t t = { 0 };
    t.slope = r.slope; t.intercept = r.intercept; t.r = r.r; t.pvalue = r.pvalue; t.stderr = r.stderr;
    return t;
}
ofx_test_t ofx_stats_regress(const double *x, i64 nx, const double *y, i64 ny)
{
    double sx = 0, sy = 0, sxx = 0, sxy = 0, syy = 0;
    i64 n = nx;
    ofx_test_t out = { 0 };
    if (n < 2) return out;
    for (i64 i = 0; i < n; i++) { sx += x[i]; sy += y[i]; sxx += x[i] * x[i]; sxy += x[i] * y[i]; syy += y[i] * y[i]; }
    double den = (double)n * sxx - sx * sx;
    if (den == 0.0) return out;
    out.slope = ((double)n * sxy - sx * sy) / den;
    out.intercept = (sy - out.slope * sx) / (double)n;
    double d2 = ((double)n * sxx - sx * sx) * ((double)n * syy - sy * sy);
    double rr = d2 > 0.0 ? ((double)n * sxy - sx * sy) / sqrt(d2) : 0.0;
    out.r2 = rr * rr;
    out.standarderror = 0.0;
    return out;
}

/* ── non parametrici / descrittive ─────────────────────────────────────── */

ofx_test_t ofx_stats_mannwhitney(const double *x, i64 nx, const double *y, i64 ny)
{
    return test_of(gs_mannwhitneyu(x, (int)nx, y, (int)ny));
}
ofx_test_t ofx_stats_wilcoxon(const double *x, i64 nx, const double *y, i64 ny)
{
    return test_of(gs_wilcoxon(x, y, (int)nx));
}
ofx_test_t ofx_stats_jarque_bera(const double *x, i64 nx)
{
    return test_of(gs_jarque_bera(x, (int)nx));
}
ofx_test_t ofx_stats_skewtest(const double *x, i64 nx)
{
    return test_of(gs_skewtest(x, (int)nx));
}
ofx_test_t ofx_stats_kurtosistest(const double *x, i64 nx)
{
    return test_of(gs_kurtosistest(x, (int)nx));
}
ofx_test_t ofx_stats_describe(const double *x, i64 nx)
{
    gs_describe_result d = gs_describe(x, (int)nx);
    ofx_test_t t = { 0 };
    t.nobs = d.nobs; t.vmin = d.min; t.vmax = d.max; t.mean = d.mean; t.variance = d.variance; t.skewness = d.skewness; t.kurtosis = d.kurtosis;
    return t;
}

/* ── formule esatte del runtime storico (parità scipy/C#) ────────────────── */
static double d_mean(const double *a, int n)
{
    double s = 0;
    for (int i = 0; i < n; i++) s += a[i];
    return n > 0 ? s / n : 0.0;
}
static double d_skewness(const double *a, int n)
{
    if (n < 3) return 0.0;
    double avg = d_mean(a, n), m2 = 0, m3 = 0;
    for (int i = 0; i < n; i++) { double d = a[i] - avg; m2 += d * d; m3 += d * d * d; }
    m2 /= n; m3 /= n;
    double s3 = pow(m2, 1.5);
    if (s3 == 0.0) return 0.0;
    return (m3 / s3) * sqrt((double)n * (double)(n - 1)) / (double)(n - 2);
}
static double d_kurtosis(const double *a, int n)
{
    if (n < 4) return 0.0;
    double avg = d_mean(a, n), m2 = 0, m4 = 0;
    for (int i = 0; i < n; i++) { double d = a[i] - avg; m2 += d * d; m4 += d * d * d * d; }
    m2 /= n; m4 /= n;
    if (m2 == 0.0) return 0.0;
    double g2 = m4 / (m2 * m2);
    return ((double)n - 1.0) / (((double)n - 2.0) * ((double)n - 3.0))
           * (((double)n + 1.0) * g2 - 3.0 * ((double)n - 1.0));
}
static double d_skewtest_z(const double *a, int n)
{
    double cn = (double)n, sum = 0;
    for (int i = 0; i < n; i++) sum += a[i];
    double mean = sum / cn, m2 = 0, m3 = 0;
    for (int i = 0; i < n; i++) { double d = a[i] - mean; m2 += d * d; m3 += d * d * d; }
    m2 /= cn; m3 /= cn;
    if (m2 == 0.0) m2 = 1.0;
    double skew = m3 / pow(m2, 1.5);
    double skewY = skew * sqrt((cn + 1.0) * (cn + 3.0) / (6.0 * (cn - 2.0)));
    if (skewY == 0.0) skewY = 1.0;
    double beta2 = 3.0 * (cn * cn + 27.0 * cn - 70.0) * (cn + 1.0) * (cn + 3.0) /
                   ((cn - 2.0) * (cn + 5.0) * (cn + 7.0) * (cn + 9.0));
    double w2 = -1.0 + sqrt(2.0 * (beta2 - 1.0));
    double delta = 1.0 / sqrt(0.5 * log(w2));
    double alpha = sqrt(2.0 / (w2 - 1.0));
    return delta * asinh(skewY / alpha);
}
static double d_kurtosistest_z(const double *a, int n)
{
    double cn = (double)n, sum = 0;
    for (int i = 0; i < n; i++) sum += a[i];
    double mean = sum / cn, m2 = 0, m4 = 0;
    for (int i = 0; i < n; i++) { double d = a[i] - mean; m2 += d * d; m4 += d * d * d * d; }
    m2 /= cn; m4 /= cn;
    if (m2 == 0.0) return NAN;
    double kurtosis = m4 / (m2 * m2);
    double expected = 3.0 * (cn - 1.0) / (cn + 1.0);
    double variance = 24.0 * cn * (cn - 2.0) * (cn - 3.0) /
                      (pow(cn + 1.0, 2.0) * (cn + 3.0) * (cn + 5.0));
    double standardized = (kurtosis - expected) / sqrt(variance);
    double rootBeta = 6.0 * (cn * cn - 5.0 * cn + 2.0) / ((cn + 7.0) * (cn + 9.0)) *
                      sqrt(6.0 * (cn + 3.0) * (cn + 5.0) / (cn * (cn - 2.0) * (cn - 3.0)));
    double ab = 6.0 + 8.0 / rootBeta * (2.0 / rootBeta + sqrt(1.0 + 4.0 / (rootBeta * rootBeta)));
    double denominator = 1.0 + standardized * sqrt(2.0 / (ab - 4.0));
    double cubeRoot = copysign(pow(fabs((1.0 - 2.0 / ab) / denominator), 1.0 / 3.0), denominator);
    return (1.0 - 2.0 / (9.0 * ab) - cubeRoot) / sqrt(2.0 / (9.0 * ab));
}

ofx_test_t ofx_stats_skewtest2(const double *x, i64 nx)
{
    double z = d_skewtest_z(x, (int)nx);
    double p = 2.0 * gs_dist_normal_cdf(0.0, 1.0, -fabs(z));
    ofx_test_t t = { z, p, NAN };
    return t;
}
ofx_test_t ofx_stats_kurtosistest2(const double *x, i64 nx)
{
    double z = d_kurtosistest_z(x, (int)nx);
    double p = 2.0 * gs_dist_normal_cdf(0.0, 1.0, -fabs(z));
    ofx_test_t t = { z, p, NAN };
    return t;
}
ofx_test_t ofx_stats_normaltest2(const double *x, i64 nx)
{
    double zs = d_skewtest_z(x, (int)nx);
    double zk = d_kurtosistest_z(x, (int)nx);
    double stat = zs * zs + zk * zk;
    double p = gs_dist_chi2_sf(2.0, stat);
    ofx_test_t t = { stat, p, 2.0 };
    return t;
}
ofx_test_t ofx_stats_describe2(const double *x, i64 nx)
{
    int n = (int)nx;
    double mean = d_mean(x, n), var = 0, mn = x[0], mx = x[0];
    for (int i = 0; i < n; i++) { double d = x[i] - mean; var += d * d; if (x[i] < mn) mn = x[i]; if (x[i] > mx) mx = x[i]; }
    var /= (n > 1 ? n - 1 : 1);
    ofx_test_t t = { 0 };
    t.nobs = (double)n; t.vmin = mn; t.vmax = mx; t.mean = mean; t.variance = var; t.skewness = d_skewness(x, n); t.kurtosis = d_kurtosis(x, n);
    return t;
}
