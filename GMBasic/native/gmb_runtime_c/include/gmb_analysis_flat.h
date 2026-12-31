/* gmb_analysis_flat.h — PONTE di analisi/regressione per i backend MANAGED (P/Invoke C#→C).
 *
 * PERCHÉ. `CommonLib/Numerics/Advanced.cs` calcolava in C# (MathNet o formule inline) le stesse
 * grandezze che `gmb_math.c`/`gmb_stats.c` calcolano per VM/C e C99Native. Qui il managed chiama
 * i kernel del runtime: una sola fonte numerica.
 *
 * CONTRATTO. I buffer ritornati sono allocati dal runtime: il chiamante copia e libera con free();
 * `*out_len = 0` quando il kernel rifiuta l'input. */
#ifndef GMB_ANALYSIS_FLAT_H
#define GMB_ANALYSIS_FLAT_H

#include "gmb_runtime.h"
#include <stdint.h>
typedef uint64_t gmb_uint64_t;

#ifdef __cplusplus
extern "C" {
#endif

/* Messaggi errore CommonLib.Numerics.Math (heap, liberare con gmb_anf_error_free):
 * kind 1 SQR, 2 ASIN, 3 ACOS, 4 Trunc decimali, 5 lista vuota, 6/7 non comparabili,
 * 8 min>max, 9 Factorial negativo, 10 Factorial>20, 11 Perm/Comb, 12 mod inverse (a,n). */
char* gmb_anf_error_text(int kind, long long a, long long b);
char* gmb_anf_mod_inverse_error_text(const char* a, const char* n);
char* gmb_anf_fft_invalid_text(int index, double re, double im);
void  gmb_anf_error_free(void* p);

double  gmb_anf_euclidean_distance_squared(const double* a, const double* b, int n);
void    gmb_anf_linear_regression(const double* x, const double* y, int n,
                                  double* slope, double* intercept, double* r2);
/* Stessa regressione ma con policy commonlength in C: n = min(nx, ny). */
void    gmb_anf_linear_regression_min(const double* x, int nx, const double* y, int ny,
                                      double* slope, double* intercept, double* r2);
double* gmb_anf_yule_walker(const double* acf, int n, int p, gmb_int_t* out_len);
double* gmb_anf_ma_coefficients(const double* residuals, int n, int q, gmb_int_t* out_len);
double  gmb_anf_min_semivariance(const double* returns, int n, double threshold);

/* ── Fitting (gmb_fit_*) ──────────────────────────────────────────────────────────────────── */
double  gmb_anf_cheb_eval(double x, const double* coef, int m);
double  gmb_anf_pade_eval(double x, const double* a, int na, const double* b, int nb);
double  gmb_anf_poly_eval(double x, const double* coef, int m);
double  gmb_anf_poly_ls(const double* x, const double* y, int n, int m, double* coef);
/* Come gmb_anf_poly_ls ma n = min(nx, ny) (policy CommonLib in C). */
double  gmb_anf_poly_ls_min(const double* x, int nx, const double* y, int ny, int m, double* coef);
void    gmb_anf_rsquared(const double* data, int n, double* r2, double* angle);
double  gmb_anf_rsquared_test(const double* data, int n);

/* ── signal/fft (gmb_welch, gmb_rfft, gmb_irfft) ──────────────────────────────────────────── */
double* gmb_anf_welch(const double* x, int n, int nperseg, double fs, int* out_rows);
double* gmb_anf_rfft(const double* x, int n, gmb_int_t* outn);
double* gmb_anf_irfft(const double* re, const double* im, int m, gmb_int_t* outn);

/* ── FFT discreta (gmb_fft_matrix / gmb_fft_complex_matrix / gmb_fftfreq/shift) ─────────── *
 * Buffer piatti: `out` = n righe × 2 (re, im) con la stessa scala MathNet 1/sqrt(N) delle
 * gambe C. Ritorna 1 (FFT) oppure n (freq/shift) = ok, 0 = input non valido/buffer piccolo. */
int gmb_anf_fft(const double* x, int n, int inverse, double* out, int out_cap);
int gmb_anf_fft_complex(const double* re, const double* im, int n, int inverse, double* out, int out_cap);
int gmb_anf_fftfreq(int n, double d, double* out, int out_cap);
int gmb_anf_fftshift(const double* arr, int n, double* out, int out_cap);
int gmb_anf_ifftshift(const double* arr, int n, double* out, int out_cap);

/* ── Metriche vettoriali (gmb_vector_*_flat) ─────────────────────────────────────────────── */
double gmb_anf_vector_manhattan(const double* a, const double* b, int n);
double gmb_anf_vector_chebyshev(const double* a, const double* b, int n);
double gmb_anf_vector_cosine(const double* a, const double* b, int n);
double gmb_anf_vector_minkowski(const double* a, const double* b, int n, double p);
/* Varianti con guardie di dominio (CommonLib.Numerics.VectorMetrics): lunghezze
 * DICHIARATE, NaN se array mancante/lunghezze diverse; Minkowski richiede p > 0 e non NaN. */
double gmb_anf_vector_manhattan_checked(const double* a, int alen, const double* b, int blen);
double gmb_anf_vector_chebyshev_checked(const double* a, int alen, const double* b, int blen);
double gmb_anf_vector_cosine_checked(const double* a, int alen, const double* b, int blen);
double gmb_anf_vector_minkowski_checked(const double* a, int alen, const double* b, int blen, double p);

/* ── Math scalare (CommonLib.Numerics.Math) ──────────────────────────────────────────────── */
double gmb_anf_sqr(double v);
int    gmb_anf_check_nonneg(double v);
int    gmb_anf_check_unit_range(double v);
int    gmb_anf_check_factorial(int n);
int    gmb_anf_check_perm_comb(int n, int k);
int    gmb_anf_check_finite_index(const double* a, const double* b, int n);
int    gmb_anf_check_zero(double v);
int    gmb_anf_check_interval(double a, double b);
int    gmb_anf_is_numeric(const char* s);
int    gmb_anf_check_pair_shape(const double* a, int na, const double* b, int nb, int min_len);
double gmb_anf_fix(double v);
double gmb_anf_fact(double v);
double gmb_anf_perm(double n, double k);
double gmb_anf_comb(double n, double k);
double gmb_anf_hypot(double x, double y);
double gmb_anf_dist2d(double x1, double y1, double x2, double y2);
double gmb_anf_dist3d(double x1, double y1, double z1, double x2, double y2, double z2);
double gmb_anf_polarx(double radius, double angle_deg);
double gmb_anf_polary(double radius, double angle_deg);
double gmb_anf_angle2d(double x1, double y1, double x2, double y2);

/* ── Bayesian optimization / gambler / causal inference (CommonLib.Numerics.Bo) ─────────── */
double gmb_anf_bo_ei(double mu, double sd, double best, double xi);
double gmb_anf_bo_pi(double mu, double sd, double best, double xi);
double gmb_anf_bo_ucb(double mu, double sd, double kappa);
double gmb_anf_gambler_prob(double i, double n, double p);
double gmb_anf_gambler_duration(double i, double n, double p);
double gmb_anf_ate_ipw(const double* t, const double* y, const double* ps, int n);
double gmb_anf_ate_matching(const double* t, const double* y, const double* ps, int n);
/* Varianti con policy min-lunghezza nel C (n = min delle 3 lunghezze). */
double gmb_anf_ate_ipw_min(const double* t, int nt, const double* y, int ny,
                           const double* ps, int np);
double gmb_anf_ate_matching_min(const double* t, int nt, const double* y, int ny,
                                const double* ps, int np);

/* ── Gradient boosting (CommonLib.Numerics.Boost) ────────────────────────────────────────── */
double* gmb_anf_boost_fit(const double* X, int n, int p, const double* y,
                          int engine, int n_est, double lr, int max_depth, gmb_int_t* outn);
double gmb_anf_boost_predict(const double* model, int mlen, const double* x);
double gmb_anf_boost_predict_n(const double* model, int mlen, const double* x, int xlen);
double gmb_anf_boost_score(const double* model, int mlen, const double* X, int n, int p, const double* y);

/* ── RNG deterministico (CommonLib.Numerics.Simulation) ─────────────────────────────────── */
void gmb_anf_sim_seed(gmb_uint64_t seed);
double gmb_anf_sim_uniform(void);
double gmb_anf_sim_normal(void);
double gmb_anf_sim_exponential(double rate);
double gmb_anf_sim_bernoulli(double p);
double gmb_anf_sim_binomial(double n, double p);

/* ── TPE / ParticleFilter / BoNext (CommonLib.Numerics.Simulation/Bo) ────────────────────── */
typedef double (*gmb_anf_tpe_fn_t)(const double* x, void* ctx);
/* Guardie di dominio usate dal managed prima di allocare/callback (1 = parametri validi):
 * tpe: delegate presente, d>=1, hi abbastanza lungo, n_iter>=1, n_init>=2;
 * particle filter: T>=1, N>=2. */
int gmb_anf_sim_tpe_ready(int has_f, int d, int hi_len, int n_iter, int n_init);
int gmb_anf_sim_particle_filter_ready(int t, int n_particles);
int gmb_anf_sim_tpe(gmb_anf_tpe_fn_t f, void* ctx, const double* lo, const double* hi, int d,
                    int n_iter, int n_init, double seed, double* out, int out_cap);
int gmb_anf_sim_particle_filter(const double* obs, int T, double a, double q, double r,
                                int N, double seed, double* mean_out, double* var_out, int cap);
int gmb_anf_bo_next(const double* x, const double* y, int n, const double* cand, int m,
                    double l2, double noise, double kappa, double* out_index, double* out_value);

/* ── AdfTest / ArimaFit / Anova (CommonLib.Numerics.Analysis/Advanced) ───────────────────── */
int gmb_anf_adf_test(const double* y, int n, double* statistic, double* pvalue);
int gmb_anf_arima_nd(int n, int d);
int gmb_anf_arima_fit(const double* y, int n, int p, int d, int q,
                      double* ar_c, double* ma_c, double* aic, double* fitted, int fitted_cap);
int gmb_anf_anova(const double* groups, const int* sizes, int k,
                  double* f, double* p, double* ssb, double* ssw);

/* ── HoltWinters / PCA / CholeskySolve (CommonLib.Numerics.Advanced) ─────────────────────── */
int gmb_anf_holt_winters(const double* y, int n, double alpha, double beta, double gamma, int period,
                         double* fitted_out, int fitted_n, double* mse_out,
                         double* forecast_out, int horizon);
int gmb_anf_pca(const double* data, int m, int n, double* eigenvals, double* eigenvecs);
int gmb_anf_cholesky_solve(const double* a, const double* b, int n, double* x);

/* ── Utility Analysis/Advanced (Outliers/RollingRegression/KMeans/MaxDrawdown/CVaR) ─────── */
int gmb_anf_rolling_regression(const double* x, const double* y, int n, int window,
                               double* out_slopes, int out_cap);
/* Variante allocante con policy CommonLib: n = min(nx, ny); finestra invalida o n<=0 →
 * vettore di zeri (len=n) / vuoto (len=0); errore kernel → NULL con *out_len=-1. */
double* gmb_anf_rolling_regression_alloc(const double* x, int nx, const double* y, int ny,
                                         int window, int* out_len);
int gmb_anf_outliers(const double* data, int n, double threshold, double* out_idx, int out_cap);
double gmb_anf_max_drawdown(const double* r, int n);
double gmb_anf_conditional_var(const double* r, int n, double confidence);
int gmb_anf_check_kmeans(int n, int k);
int gmb_anf_kmeans(const double* data, int n, int k, int max_iter, double* centroids, int cap);

/* ── Integrazione / ODE (CommonLib.Numerics.Integrate) ───────────────────────────────────── */
typedef double (*gmb_anf_fn_dd_t)(double, void*);
typedef double (*gmb_anf_fn_ode1_t)(double, double, void*);
typedef void   (*gmb_anf_fn_ode_t)(double, const double*, int, double*, void*);
double gmb_anf_quad(gmb_anf_fn_dd_t f, void* ctx, double a, double b, double tol);
double gmb_anf_quad_error(gmb_anf_fn_dd_t f, void* ctx, double a, double b, double tol);
double gmb_anf_simpson(gmb_anf_fn_dd_t f, void* ctx, double a, double b, int n);
double gmb_anf_trapezoid(const double* y, const double* x, int n);
int gmb_anf_cumtrapezoid(const double* y, const double* x, int n, double* out, int out_cap);
int gmb_anf_solve_ode(gmb_anf_fn_ode1_t f, void* ctx, double y0, double t0, double t1,
                      int steps, double* out, int out_cap);
/* Policy CommonLib: steps<1→1, t0==t1→[y0] senza callback; buffer malloc (free dal chiamante). */
double* gmb_anf_solve_ode_alloc(gmb_anf_fn_ode1_t f, void* ctx, double y0, double t0, double t1,
                                int steps, int* out_len);
double* gmb_anf_solve_ivp(gmb_anf_fn_ode_t f, void* ctx, const double* y0, int yd,
                          double t0, double t1, double rtol, double atol, int* out_rows);

/* ── Prodotto/norma vettoriale flat (CommonLib.Numerics.LinAlg) ──────────────────────────── */
double gmb_anf_vector_dot(const double* a, int alen, const double* b, int blen);
double gmb_anf_vector_norm(const double* a, int alen);

/* ── Descrittive (gmb_math.c) ─────────────────────────────────────────────────────────────── */
double  gmb_anf_mean(const double* a, int n);
double  gmb_anf_median(const double* a, int n);
double  gmb_anf_variance(const double* a, int n);
double  gmb_anf_stddev(const double* a, int n);
double  gmb_anf_skewness(const double* a, int n);
double  gmb_anf_kurtosis(const double* a, int n);
double  gmb_anf_correlation(const double* x, const double* y, int n);
double  gmb_anf_min(const double* a, int n);
double  gmb_anf_max(const double* a, int n);
/* `percent` è in PERCENTUALE 0..100 (come gmb_percentile), non in frazione. */
double  gmb_anf_percentile(const double* a, int n, double percent);
/* Frazione percentile 0..1 (API CommonLib.Numerics.Percentile): converte in percentuale
 * con arrotondamento ties-to-even (parita' Math.Round) e chiama gmb_percentile. */
double  gmb_anf_percentile_fraction(const double* a, int n, double fraction);
double  gmb_anf_mad(const double* a, int n);

/* ── RMT e SVM (MULTIVARIATE) ─────────────────────────────────────────────────────────────── */
double gmb_anf_rmt_lambda_plus(int n, int T, double sigma2);
double gmb_anf_rmt_lambda_minus(int n, int T, double sigma2);
double gmb_anf_rmt_coherence(const double* v, int n);
double gmb_anf_rmt_spectral_norm(const double* a, int n);
double gmb_anf_rmt_davis_kahan(double e_norm, double gap);
double gmb_anf_rmt_principal_angle(const double* u, const double* v, int n);
/* Come gmb_anf_rmt_principal_angle ma n = min(nu, nv). */
double gmb_anf_rmt_principal_angle_min(const double* u, int nu, const double* v, int nv);
double gmb_anf_rmt_tightness(double observed, double bound);
void   gmb_anf_svm_fit(const double* x, const double* y, int n, int d, int k, double c, int max_iter, double* w);
int    gmb_anf_svm_predict(const double* w, const double* x, int d, int k);

/* ── Distribuzioni multivariate e copule (CommonLib.Numerics.Stats) ──────────────────────── */
double gmb_anf_mv_gauss_logpdf(int d, const double* x, const double* loc, const double* cov);
double gmb_anf_mv_gauss_pdf(int d, const double* x, const double* loc, const double* cov);
double gmb_anf_mv_student_pdf(int d, const double* x, const double* loc, const double* cov, double nu);
double gmb_anf_copula_clayton_cdf(double u, double v, double theta);
double gmb_anf_copula_gumbel_cdf(double u, double v, double theta);
double gmb_anf_copula_frank_cdf(double u, double v, double theta);

/* ── Advanced: ACF (lag 0..max_lag) e subtract row vector ──────────────────────────────── */
double* gmb_anf_autocorrelation(const double* x, int n, int max_lag, int* out_len);
int     gmb_anf_subtract_row_vector(const double* matrix, int rows, int cols,
                                    const double* vec, double* out);

/* ── Scalari (CommonLib.Numerics.cs / Math.cs) ──────────────────────────────────────────── */
double    gmb_anf_add(double a, double b);
double    gmb_anf_sub(double a, double b);
double    gmb_anf_mul(double a, double b);
double    gmb_anf_div(double a, double b);
double    gmb_anf_mod(double a, double b);
double    gmb_anf_pow(double a, double b);
double    gmb_anf_neg(double a);
int       gmb_anf_cmp(double a, double b);
int       gmb_anf_is_zero(double v);
double    gmb_anf_clamp_scalar(double v, double lo, double hi);
long long gmb_anf_floor_i(double v);
long long gmb_anf_ceiling_i(double v);
long long gmb_anf_round_i(double v);
long long gmb_anf_truncate_i(double v);
double    gmb_anf_abs(double v);
double    gmb_anf_sqrt(double v);
double    gmb_anf_sin(double v);
double    gmb_anf_cos(double v);
double    gmb_anf_tan(double v);
double    gmb_anf_atan2(double y, double x);
double    gmb_anf_asin(double v);
double    gmb_anf_acos(double v);
double    gmb_anf_log(double v);
double    gmb_anf_log10(double v);
double    gmb_anf_exp(double v);
double    gmb_anf_min_scalar(double a, double b);
double    gmb_anf_max_scalar(double a, double b);
double    gmb_anf_deg2rad(double deg);
double    gmb_anf_rad2deg(double rad);
long long gmb_anf_gcd_ll(long long a, long long b);
long long gmb_anf_lcm_ll(long long a, long long b);
long long gmb_anf_mod_mul_inverse(long long a, long long n, int* ok);
double    gmb_anf_sum_d(const double* a, int n);
double    gmb_anf_average_d(const double* a, int n);
double    gmb_anf_factorial_ld(long long n);
int       gmb_anf_check_array(const double* a, int n, int min_len);
int       gmb_anf_check_correlation(const double* a, int na, const double* b, int nb);
int       gmb_anf_check_fraction(double fraction);
int       gmb_anf_check_same_len(int a, int b);
int       gmb_anf_check_anova(int k, const int* sizes);
int       gmb_anf_check_svm(int n, int d, int k, double C, int max_iter);
int       gmb_anf_check_rmt_spectral(int n, int len);
int       gmb_anf_check_mv_dim(int d, int loc_len, int cov_len);
int       gmb_anf_check_mv_student(double nu, int d, int loc_len, int cov_len);

#ifdef __cplusplus
}
#endif

#endif /* GMB_ANALYSIS_FLAT_H */
