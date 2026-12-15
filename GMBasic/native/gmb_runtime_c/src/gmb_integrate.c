/* ============================================================================
 * gmb_integrate.c — nuclei scipy.integrate (quad/simpson/trapezoid/ODE RK4).
 * Estratto da gmb_math.c per non far crescere il file oltre la baseline; stesse
 * funzioni e stesse formule, più la variante con tolleranza esplicita usata dal
 * managed (CommonLib.Numerics.Integrate via gmb_analysis_flat).
 * ============================================================================ */

#include "gmb_runtime.h"
#include <math.h>
#include <stdlib.h>

/* Le funzioni closure-based (quad/simpson/ode) usano un callback context-aware:
   la VM/C passa un wrapper su gmb_vm_call_closure_sync con (vm, task, closure). */

static const double gmb_k15_nodes[7] = {
    0.9914553711208126, 0.9491079123427585, 0.8648644233597691, 0.7415311855993944,
    0.5860872354676911, 0.4058451513773972, 0.2077849550078985
};
static const double gmb_k15_w[8] = {
    0.0229353220105292, 0.0630920926299786, 0.1047900103222501, 0.1406532597155259,
    0.1690047266392679, 0.1903505780647854, 0.2044329400752989, 0.2094821410847278
};
static const double gmb_k7_w[4] = {
    0.1294849661688697, 0.2797053914892767, 0.3818300505051189, 0.4179591836734694
};

static double gmb_gk15(double (*f)(double, void*), void* ctx, double a, double b, double* err)
{
    double mid = 0.5 * (a + b), half = 0.5 * (b - a);
    double s15 = gmb_k15_w[7] * f(mid, ctx);
    double s7 = gmb_k7_w[3] * f(mid, ctx);
    int gidx[3] = { 1, 3, 5 }, g = 0;
    for (int i = 0; i < 7; i++)
    {
        double dx = half * gmb_k15_nodes[i];
        double f1 = f(mid - dx, ctx), f2 = f(mid + dx, ctx);
        s15 += gmb_k15_w[i] * (f1 + f2);
        if (g < 3 && i == gidx[g]) { s7 += gmb_k7_w[g] * (f1 + f2); g++; }
    }
    double r15 = s15 * half;
    *err = fabs(r15 - s7 * half);
    return r15;
}

static double gmb_gk_adaptive(double (*f)(double, void*), void* ctx, double a, double b, double thresh, int depth, double* err)
{
    double mid = 0.5 * (a + b), e1, e2;
    double L = gmb_gk15(f, ctx, a, mid, &e1);
    double R = gmb_gk15(f, ctx, mid, b, &e2);
    double e = e1 + e2;
    if (depth < 24 && e > thresh)
    {
        double tl, tr;
        double e2v = gmb_gk_adaptive(f, ctx, a, mid, thresh * 0.5, depth + 1, &tl)
                     + gmb_gk_adaptive(f, ctx, mid, b, thresh * 0.5, depth + 1, &tr);
        *err = e2v;
        return tl + tr;
    }
    *err = e;
    return L + R;
}

double gmb_quad_gk_tol(double (*f)(double, void*), void* ctx, double a, double b, double tol)
{
    if (a == b) return 0.0;
    double e;
    double s = gmb_gk15(f, ctx, a, b, &e);
    double thresh = tol * (1.0 + fabs(s));
    return gmb_gk_adaptive(f, ctx, a, b, thresh, 0, &e);
}

double gmb_quad_gk_error(double (*f)(double, void*), void* ctx, double a, double b, double tol)
{
    if (a == b) return 0.0;
    double e;
    double s = gmb_gk15(f, ctx, a, b, &e);
    double thresh = tol * (1.0 + fabs(s));
    gmb_gk_adaptive(f, ctx, a, b, thresh, 0, &e);
    return e;
}

double gmb_quad_gk(double (*f)(double, void*), void* ctx, double a, double b)
{
    return gmb_quad_gk_tol(f, ctx, a, b, 1e-12);
}

double gmb_simpson_ctx(double (*f)(double, void*), void* ctx, double a, double b, int n)
{
    if (n < 2) n = 2;
    if (n % 2) n++;
    double h = (b - a) / n;
    double sum = f(a, ctx) + f(b, ctx);
    for (int i = 1; i < n; i++) sum += (i % 2 == 1 ? 4.0 : 2.0) * f(a + i * h, ctx);
    return sum * h / 3.0;
}

double gmb_trapezoid(const double* y, const double* x, int n)
{
    if (n < 2) return 0.0;
    double s = 0;
    for (int i = 0; i < n - 1; i++) s += 0.5 * (y[i] + y[i + 1]) * (x[i + 1] - x[i]);
    return s;
}

double* gmb_cumtrapezoid(const double* y, const double* x, int n, gmb_int_t* outn)
{
    if (n < 2) { *outn = 0; return NULL; }
    double* r = (double*)malloc(sizeof(double) * (size_t)(n - 1));
    if (!r) { *outn = 0; return NULL; }
    double acc = 0;
    for (int i = 0; i < n - 1; i++)
    {
        acc += 0.5 * (y[i] + y[i + 1]) * (x[i + 1] - x[i]);
        r[i] = acc;
    }
    *outn = n - 1;
    return r;
}

static double gmb_solve_ode_tramp(double t, double y, void* ctx)
{
    gmb_fn_t fn = *(const gmb_fn_t*)ctx;
    return ((double(*)(void*, double, double))fn.fn)(fn.ctx, t, y);
}

double* gmb_solve_ode_c99(gmb_fn_t fn, double y0, double t0, double t1, int steps, gmb_int_t* outn)
{
    return gmb_solve_ode_ctx(gmb_solve_ode_tramp, &fn, y0, t0, t1, steps, outn);
}

double* gmb_solve_ode_ctx(double (*f)(double, double, void*), void* ctx, double y0, double t0, double t1, int steps, gmb_int_t* outn)
{
    if (steps < 1) steps = 1;
    double h = (t1 - t0) / steps;
    double* ys = (double*)malloc(sizeof(double) * (size_t)(steps + 1));
    if (!ys) { *outn = 0; return NULL; }
    double t = t0, y = y0;
    ys[0] = y0;
    for (int i = 0; i < steps; i++)
    {
        double k1 = f(t, y, ctx);
        double k2 = f(t + 0.5 * h, y + 0.5 * h * k1, ctx);
        double k3 = f(t + 0.5 * h, y + 0.5 * h * k2, ctx);
        double k4 = f(t + h, y + h * k3, ctx);
        y += (h / 6.0) * (k1 + 2.0 * k2 + 2.0 * k3 + k4);
        t += h;
        ys[i + 1] = y;
    }
    *outn = steps + 1;
    return ys;
}
