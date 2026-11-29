/*
 * vector_ffi.c — shim ABI per il namespace BASIC VECTOR (FFI, libgmbmath).
 *
 * I vettori sono array DOUBLE (2/3/4 componenti; le operazioni a 4 componenti
 * usano 0 per le mancanti, come il runtime storico). Le uscite componentwise
 * sono scritte in out_() dal chiamante. Semantica identica a gmb_vector_*.
 */
#include "gm_core.h"

#include <math.h>
#include <stdint.h>
#include <string.h>

typedef long long i64;

#define VN 4

static void vload(const double *a, i64 an, double *v)
{
    for (int i = 0; i < VN; i++) v[i] = (a && i < an) ? a[i] : 0.0;
}

i64 ofx_vector_create(double x, double y, double z, double *out, i64 on)
{
    if (!out || on < VN) return -1;
    out[0] = x; out[1] = y; out[2] = z; out[3] = 0.0;
    return 0;
}

double ofx_vector_get(const double *a, i64 an, i64 i)
{
    if (!a || i < 0 || i >= an) return 0.0;
    return a[i];
}

double ofx_vector_dot(const double *a, i64 an, const double *b, i64 bn)
{
    double va[VN], vb[VN];
    vload(a, an, va); vload(b, bn, vb);
    double s = 0;
    for (int i = 0; i < VN; i++) s += va[i] * vb[i];
    return s;
}

double ofx_vector_euclidea(const double *a, i64 an)
{
    double va[VN];
    vload(a, an, va);
    double s = 0;
    for (int i = 0; i < VN; i++) s += va[i] * va[i];
    return sqrt(s);
}

double ofx_vector_manhattan(const double *a, i64 an, const double *b, i64 bn)
{
    double va[VN], vb[VN];
    vload(a, an, va); vload(b, bn, vb);
    double s = 0;
    for (int i = 0; i < VN; i++) s += fabs(va[i] - vb[i]);
    return s;
}

double ofx_vector_chebyshev(const double *a, i64 an, const double *b, i64 bn)
{
    double va[VN], vb[VN];
    vload(a, an, va); vload(b, bn, vb);
    double m = 0;
    for (int i = 0; i < VN; i++) { double d = fabs(va[i] - vb[i]); if (d > m) m = d; }
    return m;
}

double ofx_vector_cosine(const double *a, i64 an, const double *b, i64 bn)
{
    double va[VN], vb[VN];
    vload(a, an, va); vload(b, bn, vb);
    double dot = 0, na = 0, nb = 0;
    for (int i = 0; i < VN; i++) { dot += va[i] * vb[i]; na += va[i] * va[i]; nb += vb[i] * vb[i]; }
    double den = sqrt(na) * sqrt(nb);
    return den == 0 ? NAN : 1.0 - dot / den;
}

double ofx_vector_minkowski(const double *a, i64 an, const double *b, i64 bn, double p)
{
    double va[VN], vb[VN];
    vload(a, an, va); vload(b, bn, vb);
    if (p <= 0 || isnan(p)) return NAN;
    double s = 0;
    for (int i = 0; i < VN; i++) s += pow(fabs(va[i] - vb[i]), p);
    return pow(s, 1.0 / p);
}

/* op: 0 add, 1 sub, 2 mul, 3 div, 4 scale, 5 normalize, 6 lerp, 7 cross, 8 min, 9 max */
static i64 vop(const double *a, i64 an, const double *b, i64 bn, double s, double t, int op,
               double *out, i64 on)
{
    double va[VN], vb[VN], r[VN];
    vload(a, an, va); vload(b, bn, vb);
    if (!out || on < VN) return -1;
    if (op == 5)
    {
        double n = sqrt(va[0]*va[0] + va[1]*va[1] + va[2]*va[2] + va[3]*va[3]);
        for (int i = 0; i < VN; i++) r[i] = n > 0 ? va[i] / n : va[i];
    }
    else if (op == 7)
    {
        r[0] = va[1]*vb[2] - va[2]*vb[1];
        r[1] = va[2]*vb[0] - va[0]*vb[2];
        r[2] = va[0]*vb[1] - va[1]*vb[0];
        r[3] = 0.0;
    }
    else
    {
        for (int i = 0; i < VN; i++)
        {
            double x = va[i], y = vb[i];
            switch (op)
            {
            case 0: r[i] = x + y; break;
            case 1: r[i] = x - y; break;
            case 2: r[i] = x * y; break;
            case 3: r[i] = y != 0.0 ? x / y : 0.0; break;
            case 4: r[i] = x * s; break;
            case 6: r[i] = x + (y - x) * t; break;
            case 8: r[i] = x < y ? x : y; break;
            case 9: r[i] = x > y ? x : y; break;
            default: r[i] = x; break;
            }
        }
    }
    for (int i = 0; i < VN; i++) out[i] = r[i];
    return 0;
}

i64 ofx_vector_add(const double *a, i64 an, const double *b, i64 bn, double *o, i64 on)
{ return vop(a, an, b, bn, 0, 0, 0, o, on); }
i64 ofx_vector_sub(const double *a, i64 an, const double *b, i64 bn, double *o, i64 on)
{ return vop(a, an, b, bn, 0, 0, 1, o, on); }
i64 ofx_vector_mul(const double *a, i64 an, const double *b, i64 bn, double *o, i64 on)
{ return vop(a, an, b, bn, 0, 0, 2, o, on); }
i64 ofx_vector_div(const double *a, i64 an, const double *b, i64 bn, double *o, i64 on)
{ return vop(a, an, b, bn, 0, 0, 3, o, on); }
i64 ofx_vector_scale(const double *a, i64 an, double s, double *o, i64 on)
{ return vop(a, an, NULL, 0, s, 0, 4, o, on); }
i64 ofx_vector_normalize(const double *a, i64 an, double *o, i64 on)
{ return vop(a, an, NULL, 0, 0, 0, 5, o, on); }
i64 ofx_vector_lerp(const double *a, i64 an, const double *b, i64 bn, double t, double *o, i64 on)
{ return vop(a, an, b, bn, 0, t, 6, o, on); }
i64 ofx_vector_cross(const double *a, i64 an, const double *b, i64 bn, double *o, i64 on)
{ return vop(a, an, b, bn, 0, 0, 7, o, on); }
i64 ofx_vector_min(const double *a, i64 an, const double *b, i64 bn, double *o, i64 on)
{ return vop(a, an, b, bn, 0, 0, 8, o, on); }
i64 ofx_vector_max(const double *a, i64 an, const double *b, i64 bn, double *o, i64 on)
{ return vop(a, an, b, bn, 0, 0, 9, o, on); }

double ofx_vector_angle(const double *a, i64 an, const double *b, i64 bn)
{
    double va[VN], vb[VN];
    vload(a, an, va); vload(b, bn, vb);
    double dot = 0, na = 0, nb = 0;
    for (int i = 0; i < VN; i++) { dot += va[i] * vb[i]; na += va[i] * va[i]; nb += vb[i] * vb[i]; }
    if (na <= 0.0 || nb <= 0.0) return NAN;
    double c = fabs(dot) / sqrt(na * nb);
    if (c > 1.0) c = 1.0;
    return acos(c);
}

double ofx_vector_dist(const double *a, i64 an, const double *b, i64 bn)
{
    double va[VN], vb[VN];
    vload(a, an, va); vload(b, bn, vb);
    double s = 0;
    for (int i = 0; i < VN; i++) { double d = va[i] - vb[i]; s += d * d; }
    return sqrt(s);
}

double ofx_vector_euclid_sq(const double *x, i64 xn, const double *y, i64 yn)
{
    i64 n = xn < yn ? xn : yn;
    double s = 0;
    for (i64 i = 0; i < n; i++) { double d = x[i] - y[i]; s += d * d; }
    return s;
}

double ofx_vector_dist2d(double x1, double y1, double x2, double y2)
{
    return sqrt((x1 - x2) * (x1 - x2) + (y1 - y2) * (y1 - y2));
}
double ofx_vector_dist3d(double x1, double y1, double z1, double x2, double y2, double z2)
{
    return sqrt((x1 - x2) * (x1 - x2) + (y1 - y2) * (y1 - y2) + (z1 - z2) * (z1 - z2));
}
double ofx_vector_polarx(double r, double deg)
{
    return r * cos(deg * 3.141592653589793 / 180.0);
}
double ofx_vector_polary(double r, double deg)
{
    return r * sin(deg * 3.141592653589793 / 180.0);
}
double ofx_vector_angle2d(double x1, double y1, double x2, double y2)
{
    return atan2(y2 - y1, x2 - x1) * 180.0 / 3.141592653589793;
}
