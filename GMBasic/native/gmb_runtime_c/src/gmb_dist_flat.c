/* gmb_dist_flat.c — PONTE SHARED delle distribuzioni del runtime condiviso.
 *
 * Nessuna formula qui: solo inoltro a gmb_math.c. L'ordine degli argomenti è quello dei kernel
 * (vedi la testata di gmb_dist_flat.h per le due famiglie con ordine diverso dal C#). */
#include "gmb_dist_flat.h"

double gmb_dstf_normal_pdf(double mean, double sd, double x) { return gmb_dist_normal_pdf(mean, sd, x); }
double gmb_dstf_normal_cdf(double mean, double sd, double x) { return gmb_dist_normal_cdf(mean, sd, x); }
double gmb_dstf_lognormal_pdf(double mu, double sigma, double x) { return gmb_dist_lognormal_pdf(mu, sigma, x); }
double gmb_dstf_lognormal_cdf(double mu, double sigma, double x) { return gmb_dist_lognormal_cdf(mu, sigma, x); }
double gmb_dstf_chi_pdf(double df, double x) { return gmb_dist_chi_pdf(df, x); }
double gmb_dstf_chi_cdf(double df, double x) { return gmb_dist_chi_cdf(df, x); }
double gmb_dstf_chi2_pdf(double df, double x) { return gmb_dist_chi2_pdf(df, x); }
double gmb_dstf_chi2_cdf(double df, double x) { return gmb_dist_chi2_cdf(df, x); }
double gmb_dstf_beta_pdf(double a, double b, double x) { return gmb_dist_beta_pdf(a, b, x); }
double gmb_dstf_beta_cdf(double a, double b, double x) { return gmb_dist_beta_cdf(a, b, x); }
double gmb_dstf_student_t_pdf(double df, double x) { return gmb_dist_student_t_pdf(df, x); }
double gmb_dstf_student_t_cdf(double df, double x) { return gmb_dist_student_t_cdf(df, x); }
double gmb_dstf_weibull_pdf(double shape, double scale, double x) { return gmb_dist_weibull_pdf(shape, scale, x); }
double gmb_dstf_weibull_cdf(double shape, double scale, double x) { return gmb_dist_weibull_cdf(shape, scale, x); }
double gmb_dstf_f_pdf(double d1, double d2, double x) { return gmb_dist_f_pdf(d1, d2, x); }
double gmb_dstf_f_cdf(double d1, double d2, double x) { return gmb_dist_f_cdf(d1, d2, x); }
double gmb_dstf_exp_pdf(double rate, double x) { return gmb_dist_exp_pdf(rate, x); }
double gmb_dstf_exp_cdf(double rate, double x) { return gmb_dist_exp_cdf(rate, x); }
double gmb_dstf_pareto_pdf(double xm, double alpha, double x) { return gmb_dist_pareto_pdf(xm, alpha, x); }
double gmb_dstf_pareto_cdf(double xm, double alpha, double x) { return gmb_dist_pareto_cdf(xm, alpha, x); }
double gmb_dstf_logistic_pdf(double mu, double s, double x) { return gmb_dist_logistic_pdf(mu, s, x); }
double gmb_dstf_logistic_cdf(double mu, double s, double x) { return gmb_dist_logistic_cdf(mu, s, x); }
double gmb_dstf_triangular_pdf(double min, double max, double mode, double x) { return gmb_dist_triangular_pdf(min, max, mode, x); }
double gmb_dstf_triangular_cdf(double min, double max, double mode, double x) { return gmb_dist_triangular_cdf(min, max, mode, x); }
double gmb_dstf_uniform_pdf(double a, double b, double x) { return gmb_dist_uniform_pdf(a, b, x); }
double gmb_dstf_skewnormal_pdf(double x, double location, double scale, double shape) { return gmb_dist_skewnormal_pdf(x, location, scale, shape); }
int gmb_dstf_check_positive(double v) { return gmb_dist_check_positive(v); }
int gmb_dstf_check_probability(double p) { return gmb_dist_check_probability(p); }
int gmb_dstf_check_binomial(double p, int n) { return gmb_dist_check_binomial(p, n); }
int gmb_dstf_check_negbinom(double r, double p) { return gmb_dist_check_negbinom(r, p); }
int gmb_dstf_check_bounds(double a, double b) { return gmb_dist_check_bounds(a, b); }
double gmb_dstf_bernoulli_pmf(double p, int k) { return gmb_dist_bernoulli_pmf(p, k); }
double gmb_dstf_binomial_pmf(double p, int n, int k) { return gmb_dist_binomial_pmf(p, n, k); }
double gmb_dstf_poisson_pmf(double lambda, int k) { return gmb_dist_poisson_pmf(lambda, k); }
double gmb_dstf_geometric_pmf(double p, int k) { return gmb_dist_geometric_pmf(p, k); }
double gmb_dstf_negbinom_pmf(double r, double p, int k) { return gmb_dist_negbinom_pmf(r, p, k); }
double gmb_dstf_hypergeom_pmf(int N, int K, int n, int k) { return gmb_dist_hypergeom_pmf(N, K, n, k); }

/* ── Inverse (ppf/isf) e CDF uniforme ─────────────────────────────────────────────────────── */

double gmb_dstf_normal_ppf(double mean, double sd, double p) { return gmb_dist_normal_ppf(mean, sd, p); }
double gmb_dstf_normal_isf(double mean, double sd, double p) { return gmb_dist_normal_isf(mean, sd, p); }
double gmb_dstf_lognormal_ppf(double mu, double sigma, double p) { return gmb_dist_lognormal_ppf(mu, sigma, p); }
double gmb_dstf_lognormal_isf(double mu, double sigma, double p) { return gmb_dist_lognormal_isf(mu, sigma, p); }
double gmb_dstf_chi_ppf(double df, double p) { return gmb_dist_chi_ppf(df, p); }
double gmb_dstf_chi_isf(double df, double p) { return gmb_dist_chi_isf(df, p); }
double gmb_dstf_chi2_ppf(double df, double p) { return gmb_dist_chi2_ppf(df, p); }
double gmb_dstf_chi2_isf(double df, double p) { return gmb_dist_chi2_isf(df, p); }
double gmb_dstf_beta_ppf(double a, double b, double p) { return gmb_dist_beta_ppf(a, b, p); }
double gmb_dstf_beta_isf(double a, double b, double p) { return gmb_dist_beta_isf(a, b, p); }
double gmb_dstf_student_t_ppf(double df, double p) { return gmb_dist_student_t_ppf(df, p); }
double gmb_dstf_student_t_isf(double df, double p) { return gmb_dist_student_t_isf(df, p); }
double gmb_dstf_f_ppf(double d1, double d2, double p) { return gmb_dist_f_ppf(d1, d2, p); }
double gmb_dstf_f_isf(double d1, double d2, double p) { return gmb_dist_f_isf(d1, d2, p); }
double gmb_dstf_exp_ppf(double rate, double p) { return gmb_dist_exp_ppf(rate, p); }
double gmb_dstf_exp_isf(double rate, double p) { return gmb_dist_exp_isf(rate, p); }
double gmb_dstf_weibull_ppf(double shape, double scale, double p) { return gmb_dist_weibull_ppf(shape, scale, p); }
double gmb_dstf_weibull_isf(double shape, double scale, double p) { return gmb_dist_weibull_isf(shape, scale, p); }
double gmb_dstf_logistic_ppf(double loc, double scale, double p) { return gmb_dist_logistic_ppf(loc, scale, p); }
double gmb_dstf_logistic_isf(double loc, double scale, double p) { return gmb_dist_logistic_isf(loc, scale, p); }
double gmb_dstf_uniform_ppf(double a, double b, double p) { return gmb_dist_uniform_ppf(a, b, p); }
double gmb_dstf_uniform_isf(double a, double b, double p) { return gmb_dist_uniform_isf(a, b, p); }
double gmb_dstf_uniform_cdf(double a, double b, double x) { return gmb_dist_uniform_cdf(a, b, x); }
double gmb_dstf_pareto_ppf(double scale, double shape, double p) { return gmb_dist_pareto_ppf(scale, shape, p); }
double gmb_dstf_pareto_isf(double scale, double shape, double p) { return gmb_dist_pareto_isf(scale, shape, p); }
double gmb_dstf_triangular_ppf(double min, double max, double mode, double p) { return gmb_dist_triangular_ppf(min, max, mode, p); }
double gmb_dstf_triangular_isf(double min, double max, double mode, double p) { return gmb_dist_triangular_isf(min, max, mode, p); }

double gmb_dstf_gamma_pdf(double shape, double scale, double x) { return gmb_gamma_pdf(shape, scale, x); }
double gmb_dstf_gamma_cdf(double shape, double scale, double x) { return gmb_gamma_cdf(shape, scale, x); }
double gmb_dstf_gamma_sf(double shape, double scale, double x) { return gmb_gamma_sf(shape, scale, x); }
double gmb_dstf_gamma_ppf(double shape, double scale, double p) { return gmb_gamma_ppf(shape, scale, p); }
double gmb_dstf_gamma_isf(double shape, double scale, double p) { return gmb_gamma_isf(shape, scale, p); }
double gmb_dstf_chi_sf(double df, double x) { return 1.0 - gmb_dist_chi_cdf(df, x); }
double gmb_dstf_beta_sf(double a, double b, double x) { return 1.0 - gmb_dist_beta_cdf(a, b, x); }
double gmb_dstf_logistic_sf(double mu, double s, double x) { return 1.0 - gmb_dist_logistic_cdf(mu, s, x); }
double gmb_dstf_triangular_sf(double min, double max, double mode, double x) { return 1.0 - gmb_dist_triangular_cdf(min, max, mode, x); }
double gmb_dstf_uniform_sf(double a, double b, double x) { return 1.0 - gmb_dist_uniform_cdf(a, b, x); }
double gmb_dstf_ztpoisson_pmf(double lambda, int k) { return gmb_dist_ztpoisson_pmf(lambda, k); }
double gmb_dstf_ztpoisson_cdf(double lambda, int k) { return gmb_dist_ztpoisson_cdf(lambda, k); }
double gmb_dstf_mode(const double* a, int n) { return gmb_mode(a, n); }
double gmb_dstf_moment(const double* a, int n, int order) { return gmb_moment(a, n, order); }
double gmb_dstf_iqr(const double* a, int n) { return gmb_iqr(a, n); }

/* ── Non-centrali ─────────────────────────────────────────────────────────────────────────── */
double gmb_dstf_nc_chi2_pdf(double df, double nc, double x) { return gmb_dist_nc_chi2_pdf(df, nc, x); }
double gmb_dstf_nc_chi2_cdf(double df, double nc, double x) { return gmb_dist_nc_chi2_cdf(df, nc, x); }
double gmb_dstf_nc_chi2_sf(double df, double nc, double x) { return gmb_dist_nc_chi2_sf(df, nc, x); }
double gmb_dstf_nc_chi2_ppf(double df, double nc, double p) { return gmb_dist_nc_chi2_ppf(df, nc, p); }
double gmb_dstf_nc_chi2_isf(double df, double nc, double p) { return gmb_dist_nc_chi2_isf(df, nc, p); }
double gmb_dstf_nc_beta_pdf(double a, double b, double nc, double x) { return gmb_dist_nc_beta_pdf(a, b, nc, x); }
double gmb_dstf_nc_beta_cdf(double a, double b, double nc, double x) { return gmb_dist_nc_beta_cdf(a, b, nc, x); }
double gmb_dstf_nc_beta_sf(double a, double b, double nc, double x) { return gmb_dist_nc_beta_sf(a, b, nc, x); }
double gmb_dstf_nc_beta_ppf(double a, double b, double nc, double p) { return gmb_dist_nc_beta_ppf(a, b, nc, p); }
double gmb_dstf_nc_beta_isf(double a, double b, double nc, double p) { return gmb_dist_nc_beta_isf(a, b, nc, p); }
double gmb_dstf_nc_gamma_pdf(double shape, double nc, double x) { return gmb_dist_nc_gamma_pdf(shape, nc, x); }
double gmb_dstf_nc_gamma_cdf(double shape, double nc, double x) { return gmb_dist_nc_gamma_cdf(shape, nc, x); }
double gmb_dstf_nc_gamma_sf(double shape, double nc, double x) { return gmb_dist_nc_gamma_sf(shape, nc, x); }
double gmb_dstf_nc_gamma_ppf(double shape, double nc, double p) { return gmb_dist_nc_gamma_ppf(shape, nc, p); }
double gmb_dstf_nc_gamma_isf(double shape, double nc, double p) { return gmb_dist_nc_gamma_isf(shape, nc, p); }
double gmb_dstf_nc_f_pdf(double d1, double d2, double nc, double x) { return gmb_dist_nc_f_pdf(d1, d2, nc, x); }
double gmb_dstf_nc_f_cdf(double d1, double d2, double nc, double x) { return gmb_dist_nc_f_cdf(d1, d2, nc, x); }
double gmb_dstf_nc_f_sf(double d1, double d2, double nc, double x) { return gmb_dist_nc_f_sf(d1, d2, nc, x); }
double gmb_dstf_nc_f_ppf(double d1, double d2, double nc, double p) { return gmb_dist_nc_f_ppf(d1, d2, nc, p); }
double gmb_dstf_nc_f_isf(double d1, double d2, double nc, double p) { return gmb_dist_nc_f_isf(d1, d2, nc, p); }
double gmb_dstf_nc_t_pdf(double df, double nc, double x) { return gmb_dist_nc_t_pdf(df, nc, x); }
double gmb_dstf_nc_t_cdf(double df, double nc, double x) { return gmb_dist_nc_t_cdf(df, nc, x); }
double gmb_dstf_nc_t_sf(double df, double nc, double x) { return gmb_dist_nc_t_sf(df, nc, x); }
double gmb_dstf_nc_t_ppf(double df, double nc, double p) { return gmb_dist_nc_t_ppf(df, nc, p); }
double gmb_dstf_nc_t_isf(double df, double nc, double p) { return gmb_dist_nc_t_isf(df, nc, p); }
