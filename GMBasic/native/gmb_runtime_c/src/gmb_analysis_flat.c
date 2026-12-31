/* gmb_analysis_flat.c — PONTE SHARED di analisi/regressione del runtime condiviso.
 *
 * Nessuna formula qui: solo inoltro (una sola implementazione: gmb_math.c). */
#include "gmb_analysis_flat.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

double gmb_anf_euclidean_distance_squared(const double* a, const double* b, int n) {
    return gmb_euclidean_distance_squared(a, b, n);
}

void gmb_anf_linear_regression(const double* x, const double* y, int n,
                               double* slope, double* intercept, double* r2) {
    gmb_analysis_linear_regression(x, y, n, slope, intercept, r2);
}

void gmb_anf_linear_regression_min(const double* x, int nx, const double* y, int ny,
                                   double* slope, double* intercept, double* r2) {
    int n = nx < ny ? nx : ny;
    gmb_analysis_linear_regression(x, y, n, slope, intercept, r2);
}

double* gmb_anf_yule_walker(const double* acf, int n, int p, gmb_int_t* out_len) {
    return gmb_yule_walker(acf, n, p, out_len);
}

double* gmb_anf_ma_coefficients(const double* residuals, int n, int q, gmb_int_t* out_len) {
    return gmb_ma_coefficients(residuals, n, q, out_len);
}

double gmb_anf_min_semivariance(const double* returns, int n, double threshold) {
    return gmb_tm_min_semivariance(returns, n, threshold);
}

/* ── Descrittive ──────────────────────────────────────────────────────────────────────────── */

double gmb_anf_mean(const double* a, int n) { return gmb_mean(a, n); }
double gmb_anf_median(const double* a, int n) { return gmb_median(a, n); }
double gmb_anf_variance(const double* a, int n) { return gmb_variance(a, n); }
double gmb_anf_stddev(const double* a, int n) { return gmb_stddev(a, n); }
double gmb_anf_skewness(const double* a, int n) { return gmb_skewness(a, n); }
double gmb_anf_kurtosis(const double* a, int n) { return gmb_kurtosis(a, n); }
double gmb_anf_correlation(const double* x, const double* y, int n) { return gmb_correlation(x, y, n); }
double gmb_anf_min(const double* a, int n) { return gmb_min_arr(a, n); }
double gmb_anf_max(const double* a, int n) { return gmb_max_arr(a, n); }
double gmb_anf_percentile(const double* a, int n, double percent) { return gmb_percentile(a, n, percent); }
/* Arrotondamento non negativo ties-to-even (Math.Round): evita il round-half-away del
 * C su fraction*100 (es. 0.125*100=12.5 -> 12 come il vecchio (int)Math.Round). */
static int gmb_anf_round_even_nonneg(double v)
{
    if (!(v >= 0.0)) return 0;
    double fl = floor(v);
    double frac = v - fl;
    int i = (int)fl;
    if (frac > 0.5) return i + 1;
    if (frac < 0.5) return i;
    return (i % 2 == 0) ? i : i + 1;
}
double gmb_anf_percentile_fraction(const double* a, int n, double fraction)
{
    double v = fraction * 100.0;
    int perc = gmb_anf_round_even_nonneg(v);
    return gmb_percentile(a, n, (double)perc);
}
double gmb_anf_mad(const double* a, int n) { return gmb_mad(a, n); }

/* ── RMT e SVM ────────────────────────────────────────────────────────────────────────────── */

double gmb_anf_rmt_lambda_plus(int n, int T, double sigma2) { return gmb_mv_rmt_lambda_plus(n, T, sigma2); }
double gmb_anf_rmt_lambda_minus(int n, int T, double sigma2) { return gmb_mv_rmt_lambda_minus(n, T, sigma2); }
double gmb_anf_rmt_coherence(const double* v, int n) { return gmb_mv_rmt_coherence(v, n); }
double gmb_anf_rmt_spectral_norm(const double* a, int n) { return gmb_mv_rmt_spectral_norm(a, n); }
double gmb_anf_rmt_davis_kahan(double e_norm, double gap) { return gmb_mv_rmt_davis_kahan(e_norm, gap); }
double gmb_anf_rmt_principal_angle(const double* u, const double* v, int n) { return gmb_mv_rmt_principal_angle(u, v, n); }
double gmb_anf_rmt_principal_angle_min(const double* u, int nu, const double* v, int nv) {
    int n = nu < nv ? nu : nv;
    return gmb_mv_rmt_principal_angle(u, v, n);
}
double gmb_anf_rmt_tightness(double observed, double bound) { return gmb_mv_rmt_tightness(observed, bound); }
void gmb_anf_svm_fit(const double* x, const double* y, int n, int d, int k, double c, int max_iter, double* w) {
    gmb_mv_svm_fit(x, y, n, d, k, c, max_iter, w);
}
int gmb_anf_svm_predict(const double* w, const double* x, int d, int k) { return gmb_mv_svm_predict(w, x, d, k); }

/* ── Fitting (gmb_fit_*) ───────────────────────────────────────────────────────────────────── */

double gmb_anf_cheb_eval(double x, const double* coef, int m) { return gmb_fit_cheb_eval(x, coef, m); }
double gmb_anf_pade_eval(double x, const double* a, int na, const double* b, int nb) { return gmb_fit_pade_eval(x, a, na, b, nb); }
double gmb_anf_poly_eval(double x, const double* coef, int m) { return gmb_fit_poly_eval(x, coef, m); }
double gmb_anf_poly_ls(const double* x, const double* y, int n, int m, double* coef) { return gmb_fit_poly_ls(x, y, n, m, coef); }
double gmb_anf_poly_ls_min(const double* x, int nx, const double* y, int ny, int m, double* coef) {
    int n = nx < ny ? nx : ny;
    return gmb_fit_poly_ls(x, y, n, m, coef);
}
void gmb_anf_rsquared(const double* data, int n, double* r2, double* angle) { gmb_fit_rsquared(data, n, r2, angle); }
double gmb_anf_rsquared_test(const double* data, int n) { return gmb_fit_rsquared_test(data, n); }

/* ── signal/fft ───────────────────────────────────────────────────────────────────────────── */

double* gmb_anf_welch(const double* x, int n, int nperseg, double fs, int* out_rows) { return gmb_welch(x, n, nperseg, fs, out_rows); }
double* gmb_anf_rfft(const double* x, int n, gmb_int_t* outn) { return gmb_rfft(x, n, outn); }
double* gmb_anf_irfft(const double* re, const double* im, int m, gmb_int_t* outn) { return gmb_irfft(re, im, m, outn); }

/* ── FFT discreta (gmb_fft_matrix / gmb_fft_complex_matrix): buffer piatti ────────────────── */

static int gmb_anf_fft_copy(gmb_double_t** m, int n, double* out)
{
    if (!m) return 0;
    for (int i = 0; i < n; i++)
    {
        out[2 * i] = m[i] ? m[i][0] : 0.0;
        out[2 * i + 1] = m[i] ? m[i][1] : 0.0;
        free(m[i]);
    }
    free(m);
    return 1;
}

int gmb_anf_fft(const double* x, int n, int inverse, double* out, int out_cap)
{
    if (!x || !out || n <= 0 || out_cap < 2 * n) return 0;
    return gmb_anf_fft_copy(gmb_fft_matrix(x, n, inverse), n, out);
}

int gmb_anf_fft_complex(const double* re, const double* im, int n, int inverse, double* out, int out_cap)
{
    if (!re || !out || n <= 0 || out_cap < 2 * n) return 0;
    return gmb_anf_fft_copy(gmb_fft_complex_matrix(re, im, n, inverse), n, out);
}

int gmb_anf_fftfreq(int n, double d, double* out, int out_cap)
{
    if (!out || n <= 0 || out_cap < n) return 0;
    gmb_int_t k = 0;
    double* r = gmb_fftfreq(n, d, &k);
    if (!r) return 0;
    int ok = ((int)k == n);
    if (ok) for (int i = 0; i < n; i++) out[i] = r[i];
    free(r);
    return ok ? n : 0;
}

int gmb_anf_fftshift(const double* arr, int n, double* out, int out_cap)
{
    if (!arr || !out || n <= 0 || out_cap < n) return 0;
    if (n == 1) { out[0] = arr[0]; return 1; }
    gmb_int_t k = 0;
    double* r = gmb_fftshift(arr, n, &k);
    if (!r) return 0;
    int ok = ((int)k == n);
    if (ok) for (int i = 0; i < n; i++) out[i] = r[i];
    free(r);
    return ok ? n : 0;
}

int gmb_anf_ifftshift(const double* arr, int n, double* out, int out_cap)
{
    if (!arr || !out || n <= 0 || out_cap < n) return 0;
    if (n == 1) { out[0] = arr[0]; return 1; }
    gmb_int_t k = 0;
    double* r = gmb_ifftshift(arr, n, &k);
    if (!r) return 0;
    int ok = ((int)k == n);
    if (ok) for (int i = 0; i < n; i++) out[i] = r[i];
    free(r);
    return ok ? n : 0;
}

/* ── Metriche vettoriali ──────────────────────────────────────────────────────────────────── */

double gmb_anf_vector_manhattan(const double* a, const double* b, int n) { return gmb_vector_manhattan_flat(a, b, n); }
double gmb_anf_vector_chebyshev(const double* a, const double* b, int n) { return gmb_vector_chebyshev_flat(a, b, n); }
double gmb_anf_vector_cosine(const double* a, const double* b, int n) { return gmb_vector_cosine_flat(a, b, n); }
double gmb_anf_vector_minkowski(const double* a, const double* b, int n, double p) { return gmb_vector_minkowski_flat(a, b, n, p); }

double gmb_anf_vector_manhattan_checked(const double* a, int alen, const double* b, int blen)
{
    if (!a || !b || alen != blen) return NAN;
    return gmb_vector_manhattan_flat(a, b, alen);
}

double gmb_anf_vector_chebyshev_checked(const double* a, int alen, const double* b, int blen)
{
    if (!a || !b || alen != blen) return NAN;
    return gmb_vector_chebyshev_flat(a, b, alen);
}

double gmb_anf_vector_cosine_checked(const double* a, int alen, const double* b, int blen)
{
    if (!a || !b || alen != blen) return NAN;
    return gmb_vector_cosine_flat(a, b, alen);
}

double gmb_anf_vector_minkowski_checked(const double* a, int alen, const double* b, int blen, double p)
{
    if (!a || !b || alen != blen || !(p > 0.0) || isnan(p)) return NAN;
    return gmb_vector_minkowski_flat(a, b, alen, p);
}

/* ── Math scalare ─────────────────────────────────────────────────────────────────────────── */

double gmb_anf_sqr(double v) { return gmb_sqr(v); }
int gmb_anf_check_nonneg(double v) { return gmb_math_check_nonneg(v); }
int gmb_anf_check_unit_range(double v) { return gmb_math_check_unit_range(v); }
int gmb_anf_check_factorial(int n) { return gmb_math_check_factorial(n); }
int gmb_anf_check_perm_comb(int n, int k) { return gmb_math_check_perm_comb(n, k); }
int gmb_anf_check_finite_index(const double* a, const double* b, int n) { return gmb_math_check_finite_index(a, b, n); }
int gmb_anf_check_zero(double v) { return gmb_math_check_zero(v); }
int gmb_anf_check_interval(double a, double b) { return gmb_math_check_interval(a, b); }
int gmb_anf_is_numeric(const char* s) { return gmb_is_numeric(s) ? 1 : 0; }
int gmb_anf_check_pair_shape(const double* a, int na, const double* b, int nb, int min_len) { return gmb_stats_check_pair_shape(a, na, b, nb, min_len); }
double gmb_anf_fix(double v) { return gmb_fix(v); }
double gmb_anf_fact(double v) { return gmb_fact(v); }
double gmb_anf_perm(double n, double k)
{
    if (n > 170.0) return INFINITY;
    return gmb_perm(n, k);
}
double gmb_anf_comb(double n, double k) { return gmb_comb(n, k); }
double gmb_anf_hypot(double x, double y) { return gmb_hypot(x, y); }
double gmb_anf_dist2d(double x1, double y1, double x2, double y2) { return gmb_dist2d(x1, y1, x2, y2); }
double gmb_anf_dist3d(double x1, double y1, double z1, double x2, double y2, double z2) { return gmb_dist3d(x1, y1, z1, x2, y2, z2); }
double gmb_anf_polarx(double radius, double angle_deg) { return gmb_polarx(radius, angle_deg); }
double gmb_anf_polary(double radius, double angle_deg) { return gmb_polary(radius, angle_deg); }
double gmb_anf_angle2d(double x1, double y1, double x2, double y2) { return gmb_angle2d(x1, y1, x2, y2); }

/* ── Bayesian optimization / gambler / causal inference ──────────────────────────────────── */

double gmb_anf_bo_ei(double mu, double sd, double best, double xi) { return gmb_mv_bo_ei(mu, sd, best, xi); }
double gmb_anf_bo_pi(double mu, double sd, double best, double xi) { return gmb_mv_bo_pi(mu, sd, best, xi); }
double gmb_anf_bo_ucb(double mu, double sd, double kappa) { return gmb_mv_bo_ucb(mu, sd, kappa); }
double gmb_anf_gambler_prob(double i, double n, double p) { return gmb_mv_gambler_prob(i, n, p); }
double gmb_anf_gambler_duration(double i, double n, double p) { return gmb_mv_gambler_duration(i, n, p); }
double gmb_anf_ate_ipw(const double* t, const double* y, const double* ps, int n) { return gmb_mv_ate_ipw(t, y, ps, n); }
double gmb_anf_ate_matching(const double* t, const double* y, const double* ps, int n) { return gmb_mv_ate_matching(t, y, ps, n); }
double gmb_anf_ate_ipw_min(const double* t, int nt, const double* y, int ny,
                           const double* ps, int np) {
    int n = nt < ny ? nt : ny;
    if (np < n) n = np;
    return gmb_mv_ate_ipw(t, y, ps, n);
}
double gmb_anf_ate_matching_min(const double* t, int nt, const double* y, int ny,
                                const double* ps, int np) {
    int n = nt < ny ? nt : ny;
    if (np < n) n = np;
    return gmb_mv_ate_matching(t, y, ps, n);
}

/* ── Gradient boosting ───────────────────────────────────────────────────────────────────── */

double* gmb_anf_boost_fit(const double* X, int n, int p, const double* y,
                          int engine, int n_est, double lr, int max_depth, gmb_int_t* outn) {
    int k = 0;
    double* r = gmb_mv_boost_fit_alloc(X, n, p, y, engine, n_est, lr, max_depth, &k);
    if (outn) *outn = (gmb_int_t)k;
    return r;
}
double gmb_anf_boost_predict(const double* model, int mlen, const double* x) { return gmb_mv_boost_predict(model, mlen, x); }
double gmb_anf_boost_predict_n(const double* model, int mlen, const double* x, int xlen) { return gmb_mv_boost_predict_n(model, mlen, x, xlen); }
double gmb_anf_boost_score(const double* model, int mlen, const double* X, int n, int p, const double* y) {
    return gmb_mv_boost_score(model, mlen, X, n, p, y);
}

/* ── RNG deterministico ──────────────────────────────────────────────────────────────────── */

void gmb_anf_sim_seed(gmb_uint64_t seed) { gmb_sim_seed((uint64_t)seed); }
double gmb_anf_sim_uniform(void) { return gmb_sim_uniform(); }
double gmb_anf_sim_normal(void) { return gmb_sim_normal(); }
double gmb_anf_sim_exponential(double rate) { return gmb_sim_exponential(rate); }
double gmb_anf_sim_bernoulli(double p) { return gmb_sim_bernoulli(p); }
double gmb_anf_sim_binomial(double n, double p) { return gmb_sim_binomial(n, p); }

/* ── TPE / ParticleFilter / BoNext ───────────────────────────────────────────────────────── */

int gmb_anf_sim_tpe_ready(int has_f, int d, int hi_len, int n_iter, int n_init) {
    return (has_f && d >= 1 && hi_len >= d && n_iter >= 1 && n_init >= 2) ? 1 : 0;
}

int gmb_anf_sim_particle_filter_ready(int t, int n_particles) {
    return (t >= 1 && n_particles >= 2) ? 1 : 0;
}

int gmb_anf_sim_tpe(gmb_anf_tpe_fn_t f, void* ctx, const double* lo, const double* hi, int d,
                    int n_iter, int n_init, double seed, double* out, int out_cap) {
    if (!f || !lo || !hi || !out || d < 1 || n_init < 2 || n_iter < 1 || out_cap < d + 1) return 0;
    gmb_int_t k = 0;
    double* r = gmb_sim_tpe_ctx(f, ctx, lo, hi, d, n_iter, n_init, seed, &k);
    if (!r) return 0;
    int ok = ((int)k == d + 1);
    if (ok) for (int i = 0; i < d + 1; i++) out[i] = r[i];
    free(r);
    return ok ? d + 1 : 0;
}

static int gmb_anf_copy_dlist(gmb_dict_t d, const char* key, double* out, int cap) {
    gmb_list_t l = gmb_val_as_list(gmb_dict_get(d, key));
    int n = (int)gmb_list_count(l);
    if (n > cap) n = cap;
    for (int i = 0; i < n; i++) out[i] = gmb_val_to_double(gmb_list_get(l, i));
    return n;
}

int gmb_anf_sim_particle_filter(const double* obs, int T, double a, double q, double r,
                                int N, double seed, double* mean_out, double* var_out, int cap) {
    if (!obs || !mean_out || !var_out || T < 1 || N < 2 || cap < T) return 0;
    gmb_val_t v = gmb_sim_particle_filter(obs, T, a, q, r, N, seed);
    gmb_dict_t d = gmb_val_as_dict(v);
    int ok = gmb_dict_count(d) > 0;
    int n = 0;
    if (ok) {
        int nm = gmb_anf_copy_dlist(d, "Mean", mean_out, cap);
        int nv = gmb_anf_copy_dlist(d, "Variance", var_out, cap);
        ok = (nm == T && nv == T);
        n = nm;
    }
    gmb_val_free_temp_dict(v);
    return ok ? n : 0;
}

int gmb_anf_bo_next(const double* x, const double* y, int n, const double* cand, int m,
                    double l2, double noise, double kappa, double* out_index, double* out_value) {
    if (!x || !y || !cand || !out_index || !out_value || n < 2 || m < 1) return 0;
    gmb_val_t v = gmb_mv_bo_next(x, y, n, cand, m, l2, noise, kappa);
    gmb_dict_t d = gmb_val_as_dict(v);
    int ok = gmb_dict_count(d) > 0;
    if (ok) {
        *out_index = gmb_dict_get_or_nan(d, "Index");
        *out_value = gmb_dict_get_or_nan(d, "Value");
    }
    gmb_val_free_temp_dict(v);
    return ok;
}

/* ── AdfTest / ArimaFit / Anova ──────────────────────────────────────────────────────────── */

int gmb_anf_adf_test(const double* y, int n, double* statistic, double* pvalue) {
    if (!y || !statistic || !pvalue || n < 5) return 0;
    gmb_adf_test(y, n, statistic, pvalue);
    return 1;
}

int gmb_anf_arima_nd(int n, int d) { return gmb_math_arima_nd(n, d); }

int gmb_anf_arima_fit(const double* y, int n, int p, int d, int q,
                      double* ar_c, double* ma_c, double* aic, double* fitted, int fitted_cap) {
    if (!y || n <= 0 || p < 0 || d < 0 || q < 0 || !ar_c || !ma_c || !aic) return -1;
    int nd = n - d;
    if (nd < 2) return -1;
    if (!fitted || fitted_cap < nd) return -1;
    return gmb_arima_fit(y, n, p, d, q, ar_c, ma_c, aic, fitted);
}

int gmb_anf_anova(const double* groups, const int* sizes, int k,
                  double* f, double* p, double* ssb, double* ssw) {
    if (!groups || !sizes || !f || !p || !ssb || !ssw || k < 2) return 0;
    int* sz = (int*)malloc((size_t)k * sizeof(int));
    if (!sz) return 0;
    for (int i = 0; i < k; i++) sz[i] = sizes[i];
    gmb_analysis_anova(groups, sz, k, f, p, ssb, ssw);
    free(sz);
    return 1;
}

/* ── HoltWinters / PCA / CholeskySolve ───────────────────────────────────────────────────── */

int gmb_anf_holt_winters(const double* y, int n, double alpha, double beta, double gamma, int period,
                         double* fitted_out, int fitted_n, double* mse_out,
                         double* forecast_out, int horizon) {
    if (n < 0 || !mse_out || (horizon > 0 && !forecast_out)) return 0;
    if (n == 0) { *mse_out = 0; return 1; }
    if (!y || !fitted_out) return 0;
    gmb_holt_winters_forecast(y, n, alpha, beta, gamma, period, fitted_out, fitted_n, mse_out,
                              forecast_out, horizon);
    return 1;
}

int gmb_anf_pca(const double* data, int m, int n, double* eigenvals, double* eigenvecs) {
    if (!data || m <= 0 || n <= 0 || !eigenvals || !eigenvecs) return 0;
    gmb_analysis_pca(data, m, n, eigenvals, eigenvecs);
    return 1;
}

int gmb_anf_cholesky_solve(const double* a, const double* b, int n, double* x) {
    if (!a || !b || !x || n <= 0) return 0;
    return gmb_cholesky_solve(a, b, n, x);
}

/* ── Utility Analysis/Advanced ───────────────────────────────────────────────────────────── */

int gmb_anf_rolling_regression(const double* x, const double* y, int n, int window,
                               double* out_slopes, int out_cap) {
    if (!x || !y || !out_slopes || n <= 0 || window < 1 || window > n || out_cap < n) return 0;
    gmb_int_t k = 0;
    double* r = gmb_ts_rolling_regression((double*)x, (double*)y, n, window, &k);
    if (!r) return 0;
    int pairs = (int)(k / 2);
    int ok = (pairs == n - window + 1);
    if (ok) for (int j = 0; j < pairs; j++) out_slopes[window - 1 + j] = r[2 * j];
    free(r);
    return ok ? pairs : 0;
}

double* gmb_anf_rolling_regression_alloc(const double* x, int nx, const double* y, int ny,
                                         int window, int* out_len) {
    if (out_len) *out_len = 0;
    if (!x || !y) { if (out_len) *out_len = -1; return NULL; }
    int n = nx < ny ? nx : ny;
    if (n <= 0) return NULL;
    double* out = (double*)calloc((size_t)n, sizeof(double));
    if (!out) { if (out_len) *out_len = -1; return NULL; }
    if (window < 1 || window > n) { if (out_len) *out_len = n; return out; }
    int got = gmb_anf_rolling_regression(x, y, n, window, out, n);
    if (got != n - window + 1) { free(out); if (out_len) *out_len = -1; return NULL; }
    if (out_len) *out_len = n;
    return out;
}

int gmb_anf_outliers(const double* data, int n, double threshold, double* out_idx, int out_cap) {
    if (!data || !out_idx || n < 3 || out_cap < n) return 0;
    gmb_int_t k = 0;
    double* r = gmb_ts_outliers((double*)data, n, threshold, &k);
    if (!r) return 0;
    int cnt = (int)k;
    if (cnt > out_cap) cnt = out_cap;
    for (int i = 0; i < cnt; i++) out_idx[i] = r[i];
    free(r);
    return cnt;
}

double gmb_anf_max_drawdown(const double* r, int n) { return gmb_max_drawdown(r, n); }
double gmb_anf_conditional_var(const double* r, int n, double confidence) { return gmb_conditional_var(r, n, confidence); }

static int gmb_anf_cmp_double(const void* a, const void* b) {
    double x = *(const double*)a, y = *(const double*)b;
    return x < y ? -1 : x > y ? 1 : 0;
}
int gmb_anf_check_kmeans(int n, int k) { return gmb_math_check_kmeans(n, k); }
int gmb_anf_kmeans(const double* data, int n, int k, int max_iter, double* centroids, int cap) {
    if (!data || !centroids || n <= 0 || k <= 0 || k > n || cap < k) return 0;
    gmb_kmeans_max(data, n, k, max_iter, centroids);
    qsort(centroids, (size_t)k, sizeof(double), gmb_anf_cmp_double);
    return 1;
}

/* ── Integrazione / ODE ──────────────────────────────────────────────────────────────────── */

double gmb_anf_quad(gmb_anf_fn_dd_t f, void* ctx, double a, double b, double tol) {
    int chk = gmb_anf_check_interval(a, b);
    if (chk == 1) return NAN;
    if (chk == 2) return 0.0;
    return gmb_quad_gk_tol(f, ctx, a, b, tol);
}
double gmb_anf_quad_error(gmb_anf_fn_dd_t f, void* ctx, double a, double b, double tol) {
    if (gmb_anf_check_interval(a, b) == 2) return 0.0;
    return gmb_quad_gk_error(f, ctx, a, b, tol);
}
double gmb_anf_simpson(gmb_anf_fn_dd_t f, void* ctx, double a, double b, int n) {
    int chk = gmb_anf_check_interval(a, b);
    if (chk == 1) return NAN;
    if (chk == 2) return 0.0;
    return gmb_simpson_ctx(f, ctx, a, b, n);
}
double gmb_anf_trapezoid(const double* y, const double* x, int n) { return gmb_trapezoid(y, x, n); }

int gmb_anf_cumtrapezoid(const double* y, const double* x, int n, double* out, int out_cap) {
    if (!out || n < 2 || out_cap < n - 1) return 0;
    gmb_int_t k = 0;
    double* r = gmb_cumtrapezoid(y, x, n, &k);
    if (!r) return 0;
    int ok = ((int)k == n - 1);
    if (ok) for (int i = 0; i < (int)k; i++) out[i] = r[i];
    free(r);
    return ok ? (int)k : 0;
}

int gmb_anf_solve_ode(gmb_anf_fn_ode1_t f, void* ctx, double y0, double t0, double t1,
                      int steps, double* out, int out_cap) {
    if (!f || !out || steps < 1 || out_cap < steps + 1) return 0;
    gmb_int_t k = 0;
    double* r = gmb_solve_ode_ctx(f, ctx, y0, t0, t1, steps, &k);
    if (!r) return 0;
    int ok = ((int)k == steps + 1);
    if (ok) for (int i = 0; i < (int)k; i++) out[i] = r[i];
    free(r);
    return ok ? (int)k : 0;
}

/* Variante allocante con policy CommonLib: steps < 1 → 1; t0 == t1 → [y0] senza callback.
 * Ritorna buffer malloc (free dal chiamante) e lunghezza in *out_len. */
double* gmb_anf_solve_ode_alloc(gmb_anf_fn_ode1_t f, void* ctx, double y0, double t0, double t1,
                                int steps, int* out_len) {
    if (out_len) *out_len = 0;
    if (!f) return NULL;
    if (steps < 1) steps = 1;
    if (t0 == t1) {
        double* one = (double*)malloc(sizeof(double));
        if (!one) return NULL;
        one[0] = y0;
        if (out_len) *out_len = 1;
        return one;
    }
    gmb_int_t k = 0;
    double* r = gmb_solve_ode_ctx(f, ctx, y0, t0, t1, steps, &k);
    if (!r) return NULL;
    if ((int)k != steps + 1) { free(r); return NULL; }
    if (out_len) *out_len = (int)k;
    return r;
}

double* gmb_anf_solve_ivp(gmb_anf_fn_ode_t f, void* ctx, const double* y0, int yd,
                          double t0, double t1, double rtol, double atol, int* out_rows) {
    if (!f || !y0 || yd <= 0 || !out_rows) { if (out_rows) *out_rows = 0; return NULL; }
    return gmb_solve_ivp_rk45(f, ctx, y0, yd, t0, t1, rtol, atol, out_rows);
}

/* ── Prodotto/norma vettoriale flat ──────────────────────────────────────────────────────── */

double gmb_anf_vector_dot(const double* a, int alen, const double* b, int blen) { return gmb_vector_dot_flat(a, alen, b, blen); }
double gmb_anf_vector_norm(const double* a, int alen) { return gmb_vector_norm_flat(a, alen); }

/* ── Distribuzioni multivariate e copule ────────────────────────────────────────────────── */

double gmb_anf_mv_gauss_logpdf(int d, const double* x, const double* loc, const double* cov) {
    return gmb_mv_gauss_logpdf(d, x, loc, cov);
}
int gmb_anf_check_array(const double* a, int n, int min_len) { return gmb_stats_check_array(a, n, min_len); }
int gmb_anf_check_correlation(const double* a, int na, const double* b, int nb) { return gmb_stats_check_correlation(a, na, b, nb); }
int gmb_anf_check_fraction(double fraction) { return gmb_stats_check_fraction(fraction); }
int gmb_anf_check_same_len(int a, int b) { return gmb_stats_check_same_len(a, b); }
int gmb_anf_check_anova(int k, const int* sizes) { return gmb_stats_check_anova(k, sizes); }
int gmb_anf_check_svm(int n, int d, int k, double C, int max_iter) { return gmb_mv_check_svm(n, d, k, C, max_iter); }
int gmb_anf_check_rmt_spectral(int n, int len) { return gmb_mv_check_rmt_spectral(n, len); }
int gmb_anf_check_mv_dim(int d, int loc_len, int cov_len) { return gmb_mv_check_dim(d, loc_len, cov_len); }
int gmb_anf_check_mv_student(double nu, int d, int loc_len, int cov_len) { return gmb_mv_check_student(nu, d, loc_len, cov_len); }
double gmb_anf_mv_gauss_pdf(int d, const double* x, const double* loc, const double* cov) {
    return gmb_mv_gauss_pdf(d, x, loc, cov);
}
double gmb_anf_mv_student_pdf(int d, const double* x, const double* loc, const double* cov, double nu) {
    return gmb_mv_student_pdf(d, x, loc, cov, nu);
}
double gmb_anf_copula_clayton_cdf(double u, double v, double theta) { return gmb_copula_clayton_cdf(u, v, theta); }
double gmb_anf_copula_gumbel_cdf(double u, double v, double theta) { return gmb_copula_gumbel_cdf(u, v, theta); }
double gmb_anf_copula_frank_cdf(double u, double v, double theta) { return gmb_copula_frank_cdf(u, v, theta); }

/* ── Advanced: ACF 0..maxLag e centratura per vettore riga ─────────────────────────────── */
double* gmb_anf_autocorrelation(const double* x, int n, int max_lag, int* out_len) {
    if (out_len) *out_len = 0;
    if (!x || n <= 1 || max_lag < 0) return NULL;
    if (max_lag > n - 1) max_lag = n - 1;
    double* out = (double*)calloc((size_t)max_lag + 1, sizeof(double));
    if (!out) return NULL;
    out[0] = 1.0;
    double mean = 0.0;
    for (int i = 0; i < n; i++) mean += x[i];
    mean /= (double)n;
    double den = 0.0;
    for (int i = 0; i < n; i++) { double d = x[i] - mean; den += d * d; }
    if (den != 0.0) {
        for (int lag = 1; lag <= max_lag; lag++) {
            double num = 0.0;
            for (int i = lag; i < n; i++) num += (x[i] - mean) * (x[i - lag] - mean);
            out[lag] = num / den;
        }
    }
    if (out_len) *out_len = max_lag + 1;
    return out;
}

int gmb_anf_subtract_row_vector(const double* matrix, int rows, int cols,
                                const double* vec, double* out) {
    if (!matrix || !vec || !out || rows < 0 || cols < 0) return 0;
    for (int r = 0; r < rows; r++)
        for (int c = 0; c < cols; c++)
            out[r * cols + c] = matrix[r * cols + c] - vec[c];
    return 1;
}

/* ── Scalari (CommonLib.Numerics.cs / Math.cs) ──────────────────────────────────────────── */
double gmb_anf_add(double a, double b) { return a + b; }
double gmb_anf_sub(double a, double b) { return a - b; }
double gmb_anf_mul(double a, double b) { return a * b; }
double gmb_anf_div(double a, double b) { return b != 0.0 ? a / b : 0.0; }
double gmb_anf_mod(double a, double b) { return b != 0.0 ? fmod(a, b) : 0.0; }
double gmb_anf_pow(double a, double b) { return pow(a, b); }
double gmb_anf_neg(double a) { return -a; }
int gmb_anf_cmp(double a, double b) { return a < b ? -1 : a > b ? 1 : 0; }
int gmb_anf_is_zero(double v) { return fabs(v) < 1e-15 ? 1 : 0; }
double gmb_anf_clamp_scalar(double v, double lo, double hi) { return v < lo ? lo : v > hi ? hi : v; }
long long gmb_anf_floor_i(double v) { return (long long)floor(v); }
long long gmb_anf_ceiling_i(double v) { return (long long)ceil(v); }
long long gmb_anf_round_i(double v) { return (long long)nearbyint(v); }
long long gmb_anf_truncate_i(double v) { return (long long)trunc(v); }
double gmb_anf_abs(double v) { return fabs(v); }
double gmb_anf_sqrt(double v) { return sqrt(v); }
double gmb_anf_sin(double v) { return sin(v); }
double gmb_anf_cos(double v) { return cos(v); }
double gmb_anf_tan(double v) { return tan(v); }
double gmb_anf_atan2(double y, double x) { return atan2(y, x); }
double gmb_anf_asin(double v) { return asin(v); }
double gmb_anf_acos(double v) { return acos(v); }
double gmb_anf_log(double v) { return log(v); }
double gmb_anf_log10(double v) { return log10(v); }
double gmb_anf_exp(double v) { return exp(v); }
double gmb_anf_min_scalar(double a, double b) { return a < b ? a : b; }
double gmb_anf_max_scalar(double a, double b) { return a > b ? a : b; }
double gmb_anf_deg2rad(double deg) { return deg * 3.14159265358979323846 / 180.0; }
double gmb_anf_rad2deg(double rad) { return rad * 180.0 / 3.14159265358979323846; }
long long gmb_anf_gcd_ll(long long a, long long b) {
    if (a < 0) a = -a;
    if (b < 0) b = -b;
    while (b != 0) { long long t = b; b = a % b; a = t; }
    return a;
}
long long gmb_anf_lcm_ll(long long a, long long b) {
    if (a == 0 || b == 0) return 0;
    long long aa = a < 0 ? -a : a, bb = b < 0 ? -b : b;
    return aa / gmb_anf_gcd_ll(a, b) * bb;
}
long long gmb_anf_mod_mul_inverse(long long a, long long n, int* ok) {
    if (ok) *ok = 0;
    long long s = 0, bez_a = 1, r = n, gcd = a;
    while (r != 0) {
        long long q = gcd / r;
        long long t = gcd; gcd = r; r = t - q * r;
        t = bez_a; bez_a = s; s = t - q * s;
    }
    if (gcd != 1) return 0;
    long long inv = bez_a;
    if (inv < 0) inv += n;
    if (ok) *ok = 1;
    return inv;
}
double gmb_anf_sum_d(const double* a, int n) { return (a && n > 0) ? gmb_sum_arr(a, n) : 0.0; }
double gmb_anf_average_d(const double* a, int n) {
    return (a && n > 0) ? gmb_sum_arr(a, n) / (double)n : 0.0;
}
double gmb_anf_factorial_ld(long long n) {
    if (n < 0) return 0.0;
    double r = 1.0;
    for (long long i = 2; i <= n; i++) r *= (double)i;
    return r;
}

char* gmb_anf_error_text(int kind, long long a, long long b)
{
    const char* s = NULL;
    switch (kind) {
        case 1: s = "L'argomento di SQR non può essere negativo."; break;
        case 2: s = "L'argomento di ASIN deve essere tra -1 e 1."; break;
        case 3: s = "L'argomento di ACOS deve essere tra -1 e 1."; break;
        case 4: s = "I decimali non possono essere negativi."; break;
        case 5: s = "La lista non può essere vuota."; break;
        case 6: s = "Tutti gli elementi devono essere comparabili."; break;
        case 7: s = "Tutti gli argomenti devono essere comparabili."; break;
        case 8: s = "Il minimo non può essere maggiore del massimo."; break;
        case 9: s = "L'argomento non può essere negativo."; break;
        case 10: s = "Overflow: l'argomento massimo è 20."; break;
        case 11: s = "Argomenti non validi: n, k devono essere non negativi e k <= n."; break;
        case 12: {
            char* out = (char*)malloc(96);
            if (out) snprintf(out, 96, "%lld is not invertible in Z/%lldZ.", a, b);
            return out;
        }
        case 13: s = "I punti devono avere la stessa dimensionalità."; break;
        case 14: s = "ACF troppo corto per l'ordine AR specificato."; break;
        case 15: s = "Il numero di colonne della matrice deve corrispondere alla lunghezza del vettore da sottrarre."; break;
        case 16: s = "ANOVA richiede almeno due gruppi non vuoti."; break;
        case 17: s = "ANOVA richiede almeno un grado di libertà interno ai gruppi."; break;
        case 18: s = "Serie troppo corta per il test ADF (minimo 5 punti)."; break;
        case 19: s = "Serie troppo corta per il test ADF aumentato."; break;
        case 20: s = "k deve essere positivo."; break;
        case 21: s = "Numero di punti insufficiente per k cluster."; break;
        case 22: s = "Gli array real e imag devono avere la stessa lunghezza."; break;
        case 23: s = "d non può essere 0."; break;
        case 24: s = "L'array di dati per MEAN non può essere vuoto."; break;
        case 25: s = "L'array di dati per MEDIAN non può essere vuoto."; break;
        case 26: s = "L'array di dati per VARIANCE deve contenere almeno due elementi."; break;
        case 27: s = "L'array di dati per STDDEV deve contenere almeno due elementi."; break;
        case 28: s = "L'array di dati per SKEWNESS deve contenere almeno tre elementi."; break;
        case 29: s = "L'array di dati per KURTOSIS deve contenere almeno quattro elementi."; break;
        case 30: s = "Gli array di dati per CORRELATION non possono essere vuoti."; break;
        case 31: s = "Gli array di dati per CORRELATION devono avere la stessa lunghezza."; break;
        case 32: s = "L'array di dati per MIN non può essere vuoto."; break;
        case 33: s = "L'array di dati per MAX non può essere vuoto."; break;
        case 34: s = "Array vuoto"; break;
        case 35: s = "Il percentile deve essere tra 0 e 1"; break;
        case 36: s = "L'array di dati per MAD non può essere vuoto."; break;
        case 37: s = "La deviazione standard deve essere positiva."; break;
        case 38: s = "Il valore massimo deve essere maggiore del minimo."; break;
        case 39: s = "Parametri non validi."; break;
        case 40: s = "La probabilità p deve essere tra 0 e 1."; break;
        case 41: {
            char* out = (char*)malloc(96);
            if (out) snprintf(out, 96, "Il campione richiede almeno %lld osservazioni.", a);
            return out;
        }
        case 42: s = "Il campione contiene valori non finiti."; break;
        case 43: s = "CHI2 richiede vettori della stessa lunghezza."; break;
        case 44: s = "CHI2 richiede osservazioni non negative e attese positive."; break;
        case 45: s = "Le frequenze osservate e attese devono avere la stessa somma."; break;
        case 46: s = "FISHER richiede conteggi non negativi."; break;
        case 47: s = "La deviazione standard della popolazione deve essere positiva."; break;
        case 48: s = "SHAPIRO supporta al massimo 5000 osservazioni."; break;
        case 49: s = "I campioni devono avere la stessa lunghezza."; break;
        case 50: s = "Il t-test appaiato richiede campioni della stessa lunghezza."; break;
        case 51: s = "ANALYSIS: il kernel C non ha prodotto i coefficienti AR."; break;
        case 52: s = "ANALYSIS: il kernel C non ha prodotto i coefficienti MA."; break;
        case 53: s = "ANALYSIS: il kernel C non ha prodotto l'autocorrelazione."; break;
        case 54: s = "ANALYSIS: il kernel C non ha prodotto il test ADF."; break;
        case 55: s = "ANALYSIS: il kernel C non ha prodotto ANOVA."; break;
        case 56: s = "ANALYSIS: il kernel C non ha sottratto il vettore riga."; break;
        case 57: s = "ANALYSIS: il kernel C non ha prodotto Holt-Winters."; break;
        case 58: s = "ANALYSIS: il kernel C non ha prodotto PCA."; break;
        case 59: s = "ANALYSIS: il kernel C non ha prodotto la rolling regression."; break;
        case 60: s = "ANALYSIS: il kernel C non ha prodotto K-means."; break;
        case 61: s = "INTEGRATE: il kernel C non ha prodotto il trapezoid cumulativo."; break;
        case 62: s = "INTEGRATE: il kernel C non ha prodotto la soluzione ODE."; break;
        case 63: s = "ODE: il callback ha restituito meno di yd derivate."; break;
        case 64: s = "INTEGRATE: il kernel C non ha prodotto la traiettoria ODE."; break;
        case 65: s = "FFT: il kernel C non ha prodotto il risultato."; break;
        case 66: s = "FFT: il kernel C non ha prodotto fftfreq."; break;
        case 67: s = "FFT: il kernel C non ha prodotto lo shift."; break;
        case 68: s = "SIMULATION: il kernel C non ha prodotto TPE."; break;
        case 69: s = "y e x devono avere la stessa lunghezza."; break;
        default: s = ""; break;
    }
    size_t n = strlen(s) + 1;
    char* out = (char*)malloc(n);
    if (out) memcpy(out, s, n);
    return out;
}

char* gmb_anf_mod_inverse_error_text(const char* a, const char* n)
{
    const char* pa = a ? a : "";
    const char* pn = n ? n : "";
    size_t cap = strlen(pa) + strlen(pn) + 32;
    char* out = (char*)malloc(cap);
    if (out) snprintf(out, cap, "%s is not invertible in Z/%sZ.", pa, pn);
    return out;
}

char* gmb_anf_fft_invalid_text(int index, double re, double im)
{
    char* out = (char*)malloc(160);
    if (out) snprintf(out, 160, "Valore non valido in posizione %d: (%g, %g)", index, re, im);
    return out;
}

void gmb_anf_error_free(void* p) { free(p); }
