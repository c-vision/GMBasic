/*
 * numerical_ffi.c — shim ABI per il namespace BASIC NUMERICAL (FFI, libgmbmath).
 *
 * FFT/IFFT (convenzione storica MathNet: forward ×1/√n, inverse ×1/√n dopo la
 * FFT non normalizzata), FFTFREQ/FFTSHIFT, interpolazione 1-D, integrazione
 * su dati (trapezoid/cumtrapezoid), quadratura adattiva G7-K15, Simpson,
 * derivata centrale, ODE (RK4 classica e solve_ivp RK45 adattivo).
 *
 * I callback BASIC arrivano come puntatori a funzione (FFI closures):
 *   scalar:  double (*)(double)
 *   ode:     double (*)(double t, double y)
 *   ivp:     double (*)(double t, double *y, int64_t n, double *dy)
 * Il risultato di SOLVEIVP è una matrice piatta rows×(n+1) in out_; meta
 * riceve [rows, cols].
 */
#include "gm_core.h"
#include "gm_fourier.h"
#include "gm_interp.h"
#include "gm_quad.h"
#include "gm_integrate.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

typedef long long i64;

/* gmi_ode.c (legacy interno della lib, stessa implementazione del runtime). */
double *gmi_solve_ivp_rk45(void (*f)(double, const double *, int, double *, void *),
                           void *ctx, const double *y0, int yd, double t0, double t1,
                           double rtol, double atol, int *out_rows);

/* ── FFT ──────────────────────────────────────────────────────────────────── */

static double fft_norm(i64 n) { return 1.0 / sqrt((double)n); }

static int fft_forward(const double *re_in, const double *im_in, i64 n,
                       double *re_out, double *im_out)
{
    if (!re_in || !re_out || !im_out || n <= 0) return -1;
    gm_cpx *a = (gm_cpx *)malloc((size_t)n * sizeof(gm_cpx));
    if (!a) return -1;
    for (i64 i = 0; i < n; i++)
    {
        a[i].re = re_in[i];
        a[i].im = im_in ? im_in[i] : 0.0;
    }
    if (gm_fft_cpx(a, (int)n, 0) != GM_OK) { free(a); return -1; }
    double s = fft_norm(n);
    for (i64 i = 0; i < n; i++) { re_out[i] = a[i].re * s; im_out[i] = a[i].im * s; }
    free(a);
    return 0;
}

static int fft_inverse(const double *re_in, const double *im_in, i64 n,
                       double *re_out, double *im_out)
{
    if (!re_in || !im_in || !re_out || !im_out || n <= 0) return -1;
    gm_cpx *a = (gm_cpx *)malloc((size_t)n * sizeof(gm_cpx));
    if (!a) return -1;
    for (i64 i = 0; i < n; i++) { a[i].re = re_in[i]; a[i].im = im_in[i]; }
    if (gm_fft_cpx(a, (int)n, 1) != GM_OK) { free(a); return -1; }
    double s = fft_norm(n);
    for (i64 i = 0; i < n; i++) { re_out[i] = a[i].re * s; im_out[i] = a[i].im * s; }
    free(a);
    return 0;
}

/* FFT(data, re, im) — spettro di un segnale reale. */
i64 ofx_num_fft(const double *data, i64 dn, double *re, i64 rn, double *im, i64 imn)
{
    if (!data || !re || !im || dn <= 0 || rn < dn || imn < dn) return -1;
    return fft_forward(data, NULL, dn, re, im);
}

/* IFFT(re, im, out_re, out_im). */
i64 ofx_num_ifft(const double *re, i64 rn, const double *im, i64 imn,
                 double *out_re, i64 orn, double *out_im, i64 oimn)
{
    if (!re || !im || !out_re || !out_im || rn <= 0 || imn < rn || orn < rn || oimn < rn)
        return -1;
    return fft_inverse(re, im, rn, out_re, out_im);
}

/* FFTCOMPLEX(re, im, out_re, out_im) / IFFTCOMPLEX. */
i64 ofx_num_fftcomplex(const double *re, i64 rn, const double *im, i64 imn,
                       double *out_re, i64 orn, double *out_im, i64 oimn)
{
    if (!re || !im || !out_re || !out_im || rn <= 0 || imn < rn || orn < rn || oimn < rn)
        return -1;
    return fft_forward(re, im, rn, out_re, out_im);
}

i64 ofx_num_ifftcomplex(const double *re, i64 rn, const double *im, i64 imn,
                        double *out_re, i64 orn, double *out_im, i64 oimn)
{
    return ofx_num_ifft(re, rn, im, imn, out_re, orn, out_im, oimn);
}

/* FFTFREQ(n, d, out). */
i64 ofx_num_fftfreq(i64 n, double d, double *out, i64 out_n)
{
    if (!out || n <= 0 || out_n < n) return -1;
    if (d == 0.0) d = 1.0;
    i64 pos = n - n / 2;
    for (i64 i = 0; i < pos; i++) out[i] = (double)i / ((double)n * d);
    for (i64 i = pos; i < n; i++) out[i] = (double)(i - n) / ((double)n * d);
    return 0;
}

/* FFTSHIFT/IFFTSHIFT. */
i64 ofx_num_fftshift(const double *data, i64 dn, double *out, i64 out_n)
{
    if (!data || !out || dn < 2 || out_n < dn) return -1;
    i64 shift = dn - dn / 2;
    for (i64 i = 0; i < dn; i++) out[i] = data[(i + shift) % dn];
    return 0;
}

i64 ofx_num_ifftshift(const double *data, i64 dn, double *out, i64 out_n)
{
    if (!data || !out || dn < 2 || out_n < dn) return -1;
    i64 shift = dn / 2;
    for (i64 i = 0; i < dn; i++) out[i] = data[(i + shift) % dn];
    return 0;
}

/* ── interpolazione ──────────────────────────────────────────────────────── */

/* Interpolazione lineare con ESTREMI ESTRAPOLATI (stessa semantica del runtime
 * storico/MathNet LinearSpline): fuori range si prosegue sulla retta del primo/
 * ultimo segmento. gm_interp_linear clampa ai bordi, quindi non si usa qui. */
static double num_interp_linear(const double *x, const double *y, int n, double tx)
{
    if (n < 2) return y[0];
    if (tx <= x[0]) {
        if (x[1] == x[0]) return y[0];
        return y[0] + (tx - x[0]) * (y[1] - y[0]) / (x[1] - x[0]);
    }
    if (tx >= x[n - 1]) {
        if (x[n - 1] == x[n - 2]) return y[n - 1];
        return y[n - 1] + (tx - x[n - 1]) * (y[n - 1] - y[n - 2]) / (x[n - 1] - x[n - 2]);
    }
    int i = 0;
    for (i = 0; i < n - 1; i++) if (tx <= x[i + 1]) break;
    double t = (tx - x[i]) / (x[i + 1] - x[i]);
    return y[i] + t * (y[i + 1] - y[i]);
}

double ofx_num_interp_linear(const double *x, i64 xn, const double *y, i64 yn, double tx)
{
    if (!x || !y || xn < 2 || yn < xn) return 0.0;
    return num_interp_linear(x, y, (int)xn, tx);
}
double ofx_num_interp_spline(const double *x, i64 xn, const double *y, i64 yn, double tx)
{
    if (!x || !y || xn < 2 || yn < xn) return 0.0;
    return gm_interp_cubic_spline(x, y, (int)xn, tx);
}
double ofx_num_interp_polynomial(const double *x, i64 xn, const double *y, i64 yn, double tx)
{
    if (!x || !y || xn < 1 || yn < xn) return 0.0;
    return gm_interp_polynomial(x, y, (int)xn, tx);
}
double ofx_num_interp_pchip(const double *x, i64 xn, const double *y, i64 yn, double tx)
{
    if (!x || !y || xn < 2 || yn < xn) return 0.0;
    return gm_interp_pchip(x, y, (int)xn, tx);
}
double ofx_num_interp_step(const double *x, i64 xn, const double *y, i64 yn, double tx)
{
    if (!x || !y || xn < 2 || yn < xn) return 0.0;
    return gm_interp_step(x, y, (int)xn, tx);
}
double ofx_num_interp_clamp(const double *x, i64 xn, const double *y, i64 yn, double tx)
{
    if (!x || !y || xn < 2 || yn < xn) return 0.0;
    if (tx < x[0]) return y[0];
    if (tx > x[xn - 1]) return y[xn - 1];
    return gm_interp_cubic_spline(x, y, (int)xn, tx);
}
double ofx_num_cubicspline(const double *x, i64 xn, const double *y, i64 yn, double tx)
{
    if (!x || !y || xn < 2 || yn < xn) return 0.0;
    return gm_interp_cubic_spline(x, y, (int)xn, tx);
}

/* INTERPOLATEGENERIC(method, x, y, tx). */
double ofx_num_interp_generic(const char *method, const double *x, i64 xn,
                              const double *y, i64 yn, double tx)
{
    if (!method) return 0.0;
    if (!strcasecmp(method, "LINEAR")) return ofx_num_interp_linear(x, xn, y, yn, tx);
    if (!strcasecmp(method, "SPLINE")) return ofx_num_interp_spline(x, xn, y, yn, tx);
    if (!strcasecmp(method, "POLY") || !strcasecmp(method, "POLYNOMIAL"))
        return ofx_num_interp_polynomial(x, xn, y, yn, tx);
    if (!strcasecmp(method, "PCHIP")) return ofx_num_interp_pchip(x, xn, y, yn, tx);
    if (!strcasecmp(method, "STEP")) return ofx_num_interp_step(x, xn, y, yn, tx);
    return 0.0;
}

/* ── integrazione su dati ───────────────────────────────────────────────── */

double ofx_num_trapezoid(const double *y, i64 yn, const double *x, i64 xn)
{
    if (!y || !x || yn < 2 || xn < 2) return 0.0;
    return gm_integrate_trapezoid(y, x, (int)(yn < xn ? yn : xn));
}

i64 ofx_num_cumtrapezoid(const double *y, i64 yn, const double *x, i64 xn,
                         double *out, i64 out_n)
{
    i64 n = yn < xn ? yn : xn;
    if (!y || !x || !out || n < 2 || out_n < n - 1) return -1;
    return gm_integrate_cumtrapezoid(y, x, (int)n, out) == GM_OK ? 0 : -1;
}

/* ── callback scalar (integrazione/derivata) ────────────────────────────── */

static double qbridge(gm_real x, void *ctx)
{
    double (*cb)(double) = (double (*)(double))ctx;
    return cb(x);
}

double ofx_num_integrate(double (*cb)(double), double a, double b)
{
    if (!cb) return 0.0;
    return gm_quad_gauss_kronrod(qbridge, (void *)cb, a, b, NULL);
}

double ofx_num_simpson(double (*cb)(double), double a, double b, i64 n)
{
    if (!cb) return 0.0;
    return gm_integrate_simpson(qbridge, (void *)cb, a, b, (int)n);
}

double ofx_num_differentiate(double (*cb)(double), double x)
{
    if (!cb) return 0.0;
    const double h = 1e-6;
    return (cb(x + h) - cb(x - h)) / (2.0 * h);
}

/* ── ODE ────────────────────────────────────────────────────────────────── */

/* SOLVEODE(cb, y0, t0, t1, steps, out) — RK4 classica, out steps+1. */
i64 ofx_num_solveode(double (*cb)(double, double), double y0, double t0, double t1,
                     i64 steps, double *out, i64 out_n)
{
    if (!cb || !out || steps < 1 || out_n < steps + 1) return -1;
    double h = (t1 - t0) / (double)steps;
    double t = t0, y = y0;
    out[0] = y0;
    for (i64 i = 0; i < steps; i++)
    {
        double k1 = cb(t, y);
        double k2 = cb(t + 0.5 * h, y + 0.5 * h * k1);
        double k3 = cb(t + 0.5 * h, y + 0.5 * h * k2);
        double k4 = cb(t + h, y + h * k3);
        y += (h / 6.0) * (k1 + 2.0 * k2 + 2.0 * k3 + k4);
        t += h;
        out[i + 1] = y;
    }
    return 0;
}

/* Adapter: callback FFI f(t, y[], n, dy) → gmi_ode_fn. */
typedef struct { double (*cb)(double *, i64, double, double *); } ivp_ctx_t;

static void ivp_adapter(double t, const double *y, int n, double *dy, void *ctx)
{
    ivp_ctx_t *c = (ivp_ctx_t *)ctx;
    (void)c->cb((double *)y, (i64)n, t, dy);
}

/* SOLVEIVP(cb, y0, t0, t1, out, meta) — traiettoria rows×(n+1) in out_;
 * meta(0)=righe, meta(1)=colonne (n+1). */
i64 ofx_num_solveivp(double (*cb)(double *, i64, double, double *),
                     const double *y0, i64 yn, double t0, double t1,
                     double *out, i64 out_n, i64 *meta, i64 meta_n)
{
    if (!cb || !y0 || !out || !meta || yn <= 0 || meta_n < 2) return -1;
    int rows = 0;
    ivp_ctx_t ctx = { cb };
    double *traj = gmi_solve_ivp_rk45(ivp_adapter, &ctx, y0, (int)yn, t0, t1,
                                      1e-6, 1e-9, &rows);
    if (!traj || rows <= 0) { free(traj); return -1; }
    i64 cols = yn + 1;
    i64 need = (i64)rows * cols;
    if (out_n < need) { free(traj); return -1; }
    memcpy(out, traj, (size_t)need * sizeof(double));
    meta[0] = rows;
    meta[1] = cols;
    free(traj);
    return 0;
}
