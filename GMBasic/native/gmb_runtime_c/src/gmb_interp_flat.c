/* gmb_interp_flat.c — PONTE SHARED delle interpolazioni del runtime condiviso.
 *
 * Nessuna formula qui: solo inoltro ai kernel di gmb_math.c (una sola implementazione). */
#include "gmb_interp_flat.h"

double gmb_ipf_linear(const double* x, const double* y, int n, double tx) {
    return gmb_interp_linear(x, y, n, tx);
}

double gmb_ipf_step(const double* x, const double* y, int n, double tx) {
    return gmb_interp_step(x, y, n, tx);
}

double gmb_ipf_polynomial(const double* x, const double* y, int n, double tx) {
    return gmb_interp_polynomial(x, y, n, tx);
}

double gmb_ipf_akima(const double* x, const double* y, int n, double tx) {
    return gmb_interp_akima(x, y, n, tx);
}

double gmb_ipf_pchip(const double* x, const double* y, int n, double tx) {
    return gmb_interp_pchip(x, y, n, tx);
}

double gmb_ipf_cubic_spline(const double* x, const double* y, int n, double tx) {
    return gmb_cubic_spline(x, y, n, tx);
}

gmb_double_t* gmb_ipf_splev(const gmb_double_t* spline, int slen, const gmb_double_t* xq, int nq, gmb_int_t* outn) {
    return gmb_splev(spline, slen, xq, nq, outn);
}

int gmb_ipf_validate(const double* x, const double* y, int nx, int ny, int min_count, int check_order) {
    if (!x) return 1;
    if (!y) return 2;
    if (nx != ny) return 3;
    if (nx < min_count) return 4;
    if (check_order) {
        for (int i = 1; i < nx; i++)
            if (x[i] <= x[i - 1]) return 5;
        for (int i = 0; i < nx; i++)
            for (int j = i + 1; j < nx; j++)
                if (x[i] == x[j]) return 6;
    }
    return 0;
}

int gmb_ipf_clamp_bounds(const double* x, const double* y, int n, double tx, double* out_val) {
    if (!x || !y || n <= 0 || !out_val) return 0;
    if (tx < x[0]) { *out_val = y[0]; return 1; }
    if (tx > x[n - 1]) { *out_val = y[n - 1]; return 1; }
    return 0;
}
