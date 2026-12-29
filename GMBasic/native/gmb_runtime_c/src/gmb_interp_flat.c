/* gmb_interp_flat.c — PONTE SHARED delle interpolazioni del runtime condiviso.
 *
 * Nessuna formula qui: solo inoltro ai kernel di gmb_math.c (una sola implementazione). */
#include "gmb_interp_flat.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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

static int ipf_streq_ci(const char* a, const char* b) {
    if (!a || !b) return 0;
    while (*a && *b) {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) return 0;
        a++;
        b++;
    }
    return *a == '\0' && *b == '\0';
}

double gmb_ipf_generic(const double* x, const double* y, int nx, int ny,
                       double tx, const char* type, int clamp,
                       int* status, int* min_count) {
    int method;
    int minc;
    if (status) *status = 0;
    if (min_count) *min_count = 0;
    if (ipf_streq_ci(type, "LINEAR")) { method = 0; minc = 2; }
    else if (ipf_streq_ci(type, "SPLINE")) { method = 1; minc = 3; }
    else if (ipf_streq_ci(type, "POLY") || ipf_streq_ci(type, "POLYNOMIAL")) { method = 2; minc = 0; }
    else if (ipf_streq_ci(type, "PCHIP")) { method = 3; minc = 3; }
    else if (ipf_streq_ci(type, "STEP")) { method = 4; minc = 2; }
    else {
        if (status) *status = 7;
        return NAN;
    }
    if (min_count) *min_count = minc;

    if (clamp) {
        int st = gmb_ipf_validate(x, y, nx, ny, 2, 0);
        if (st != 0) {
            if (st == 4 && min_count) *min_count = 2;
            if (status) *status = st;
            return NAN;
        }
        if (tx < x[0]) return y[0];
        if (tx > x[nx - 1]) return y[ny - 1];
    }
    if (method == 2) return gmb_interp_polynomial(x, y, nx, tx);
    {
        int st = gmb_ipf_validate(x, y, nx, ny, minc, 1);
        if (st != 0) {
            if (status) *status = st;
            return NAN;
        }
    }
    switch (method) {
        case 0: return gmb_interp_linear(x, y, nx, tx);
        case 1: return gmb_interp_akima(x, y, nx, tx);
        case 3: return gmb_interp_pchip(x, y, nx, tx);
        case 4: return gmb_interp_step(x, y, nx, tx);
        default: return NAN;
    }
}

char* gmb_ipf_error_text(int kind, long long a, const char* type)
{
    const char* s = NULL;
    switch (kind) {
        case 1: s = "L'array dei punti X non può essere null."; break;
        case 2: s = "L'array dei punti Y non può essere null."; break;
        case 3: s = "Gli array di punti X e Y devono avere la stessa lunghezza."; break;
        case 5: s = "L'array xPoints deve essere ordinato in modo crescente."; break;
        case 6: s = "L'array xPoints non deve contenere duplicati."; break;
        case 8: s = "INTERP: il kernel C non ha prodotto SPLEV."; break;
        case 4: {
            char* out = (char*)malloc(128);
            if (out) snprintf(out, 128, "Servono almeno %lld punti per questo tipo di interpolazione.", a);
            return out;
        }
        case 7: {
            const char* t = type ? type : "";
            size_t cap = strlen(t) + 64;
            char* out = (char*)malloc(cap);
            if (out) snprintf(out, cap, "Tipo di interpolazione non supportato: %s", t);
            return out;
        }
        default: s = ""; break;
    }
    size_t n = strlen(s) + 1;
    char* out = (char*)malloc(n);
    if (out) memcpy(out, s, n);
    return out;
}

void gmb_ipf_error_free(void* p) { free(p); }
