/* gmb_interp_flat.h — PONTE delle INTERPOLAZIONI per i backend MANAGED (P/Invoke C#→C).
 *
 * PERCHÉ. `CommonLib/Numerics/Interpolation.cs` calcolava in C# (MathNet + barycentric + sistema
 * not-a-knot) le stesse interpolazioni che `gmb_math.c` implementa per VM/C e C99Native: due
 * sorgenti. Qui il managed chiama i kernel del runtime (come `gmb_matrix_flat`).
 *
 * CONTRATTO. Solo inoltro: `n` è il numero di punti (x e y della stessa lunghezza). */
#ifndef GMB_INTERP_FLAT_H
#define GMB_INTERP_FLAT_H

#include "gmb_runtime.h"

#ifdef __cplusplus
extern "C" {
#endif

double gmb_ipf_linear(const double* x, const double* y, int n, double tx);
double gmb_ipf_step(const double* x, const double* y, int n, double tx);
double gmb_ipf_polynomial(const double* x, const double* y, int n, double tx);
double gmb_ipf_akima(const double* x, const double* y, int n, double tx);
double gmb_ipf_pchip(const double* x, const double* y, int n, double tx);
double gmb_ipf_cubic_spline(const double* x, const double* y, int n, double tx);
gmb_double_t* gmb_ipf_splev(const gmb_double_t* spline, int slen, const gmb_double_t* xq, int nq, gmb_int_t* outn);

/* Validazione input interpolazione: 0 ok; 1 x null; 2 y null; 3 lunghezze diverse;
 * 4 punti insufficienti; 5 x non strettamente crescente; 6 duplicati in x. */
int gmb_ipf_validate(const double* x, const double* y, int nx, int ny, int min_count, int check_order);
/* Clamp ai bordi: ritorna 1 e scrive out_val se tx < x[0] o > x[n-1], altrimenti 0. */
int gmb_ipf_clamp_bounds(const double* x, const double* y, int n, double tx, double* out_val);
/* Interpolazione generica: seleziona il metodo in C (LINEAR/SPLINE/POLY|POLYNOMIAL/PCHIP/STEP,
 * case-insensitive), applica validazione e clamp. status = 0 ok; 1..6 come gmb_ipf_validate;
 * 7 tipo non supportato. min_count = punti minimi richiesti per il messaggio del chiamante. */
double gmb_ipf_generic(const double* x, const double* y, int nx, int ny,
                       double tx, const char* type, int clamp,
                       int* status, int* min_count);
/* Messaggi errore interpolazione: kind 1..8; kind 4 usa a = min_count, kind 7 usa type. */
char* gmb_ipf_error_text(int kind, long long a, const char* type);
void  gmb_ipf_error_free(void* p);

#ifdef __cplusplus
}
#endif

#endif /* GMB_INTERP_FLAT_H */
