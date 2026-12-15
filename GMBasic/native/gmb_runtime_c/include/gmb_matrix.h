/* ============================================================================
 * gmb_matrix.h — Matrice unica (algebra lineare, come MathNet nel C#).
 * Un solo registry di handle → Matrix<double>. Usata sia da MATRIX (comandi
 * grafici) sia da LINALG (funzioni algebriche): stessa entità, due front-end.
 * ============================================================================ */
#ifndef GMB_MATRIX_H
#define GMB_MATRIX_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ---- Registry ---- */
void gmb_matrix_init(void);
void gmb_matrix_shutdown(void);

/* Crea una matrice rows×cols (identità se quadrata, altrimenti zeros).
   Ritorna handle (>0) o -1. */
int64_t gmb_matrix_create(int rows, int cols);

/* Crea matrice da array di valori (row-major). Ritorna handle o -1. */
int64_t gmb_matrix_create_from(int rows, int cols, const double* data);

/* Handle SCRATCH (slot riusati) per il ponte descrittore→handle: valido solo per la
 * chiamata immediata che lo riceve. Non fa crescere il registry (256 slot fissi). */
int64_t gmb_matrix_scratch(int rows, int cols, const double* data);
/* ---- Accesso ---- */
int gmb_matrix_rows(int64_t h);
int gmb_matrix_cols(int64_t h);
/* F2b: il registro handle è SEMPRE denso row-major → 1 se l'handle è valido, 0 altrimenti. */
int gmb_matrix_is_contiguous_h(int64_t h);
double gmb_matrix_get(int64_t h, int r, int c);
void gmb_matrix_set(int64_t h, int r, int c, double v);
/* Puntatore allo storage CONTIGUO row-major dell'handle (NULL se non valido). Valido
 * finché il registry non viene mutato: serve ai confini che richiedono un double*
 * (argomento array di una procedura, lettura diretta). */
double* gmb_matrix_data_ptr(int64_t h);
void gmb_matrix_free(int64_t h);

/* ---- Operazioni (modificano la matrice in place o creano nuova) ---- */
int gmb_matrix_identity(int64_t h);
/* A *= B (se compatibili). Ritorna 0 ok, -1 errore. */
int gmb_matrix_multiply_into(int64_t out, int64_t a, int64_t b);
/* Crea C = A * B. Ritorna handle o -1. */
int64_t gmb_matrix_multiply(int64_t a, int64_t b);
int64_t gmb_matrix_transpose(int64_t a);
int64_t gmb_matrix_inverse(int64_t a);
double gmb_matrix_determinant(int64_t a);

/* Trasformazioni (4x4, front-end grafico) — operano su una matrice 4x4 */
int gmb_matrix_translate(int64_t h, double x, double y, double z);
int gmb_matrix_rotate_x(int64_t h, double deg);
int gmb_matrix_rotate_y(int64_t h, double deg);
int gmb_matrix_rotate_z(int64_t h, double deg);
int gmb_matrix_scale(int64_t h, double x, double y, double z);

/* ---- Vettore (stessa filosofia: un solo tipo) ---- */
int64_t gmb_vector_create(double x, double y, double z, double w);
int gmb_vector_get(int64_t h, int i, double* out);          /* 0=x,1=y,2=z,3=w */
void gmb_vector_set(int64_t h, int i, double v);
void gmb_vector_add(int64_t h, int64_t other);
void gmb_vector_sub(int64_t h, int64_t other);
void gmb_vector_mul(int64_t h, double s);
void gmb_vector_div(int64_t h, double s);
double gmb_vector_norm(int64_t h);
double gmb_vector_dot(int64_t a, int64_t b);
double gmb_vector_dot_flat(const double* a, int alen, const double* b, int blen);
double gmb_vector_norm_flat(const double* a, int alen);
/* Metriche di distanza tra vettori (VECTOR namespace) */
double gmb_vector_manhattan(int64_t a, int64_t b);
double gmb_vector_chebyshev(int64_t a, int64_t b);
double gmb_vector_cosine(int64_t a, int64_t b);
double gmb_vector_minkowski(int64_t a, int64_t b, double p);
/* Varianti FLAT (P/Invoke dei backend managed: CommonLib.Numerics.VectorMetrics). */
double gmb_vector_manhattan_flat(const double* a, const double* b, int n);
double gmb_vector_chebyshev_flat(const double* a, const double* b, int n);
double gmb_vector_cosine_flat(const double* a, const double* b, int n);
double gmb_vector_minkowski_flat(const double* a, const double* b, int n, double p);
int64_t gmb_vector_op(int64_t ah, int64_t bh, double s, double t, int op);
double gmb_vector_angle_h(int64_t ah, int64_t bh);
double gmb_vector_distance_h(int64_t ah, int64_t bh);
void gmb_vector_fill_random(int64_t h, double lo, double hi);
void gmb_vector_wrap(int64_t h, double min, double max);
void gmb_vector_free(int64_t h);
/* Helper comandi VECTOR (forma handle, parità C99 con IL) */
int gmb_vector_valid(int64_t h);
double gmb_wrap_range(double v, double mn, double mx); /* semantica wrap IL (fmod) */
void gmb_vector_add_scalar(int64_t h, double s);
void gmb_vector_sub_scalar(int64_t h, double s);
void gmb_vector_mul_vec(int64_t h, int64_t other);
void gmb_vector_div_vec(int64_t h, int64_t other);
void gmb_vector_set_all(int64_t h, double val);
void gmb_vector_add_wrap_vec(int64_t h, int64_t other, double mn, double mx);
void gmb_vector_add_wrap_scalar(int64_t h, double s, double mn, double mx);
void gmb_vector_bounce2d(int64_t pos, int64_t vel, double width, double height);
void gmb_vector_bounce2d_xy(int64_t xp, int64_t yp, int64_t xv, int64_t yv,
    double xmin, double ymin, double xmax, double ymax);

/* ---- Decomposizioni (algoritmi reali) ---- */
/* Ritornano handle di decomposizione (primi due elementi: tipo, handle matrice base). */
int64_t gmb_matrix_lu(int64_t a);           /* LU con pivot parziale */
int64_t gmb_matrix_qr(int64_t a);           /* QR via Householder */
int64_t gmb_matrix_svd(int64_t a);          /* SVD via Jacobi one-sided */
int64_t gmb_matrix_evd(int64_t a);          /* EVD via Jacobi (simmetrica) */
int64_t gmb_matrix_cholesky(int64_t a);     /* Cholesky (simmetrica def. positiva) */
/* Funzioni matriciali (scipy.linalg) */
int64_t gmb_matrix_expm(int64_t a);
int64_t gmb_matrix_kron(int64_t a, int64_t b);
int64_t gmb_matrix_sqrtm(int64_t a);      /* scipy.linalg.sqrtm via EVD simmetrica */
int64_t gmb_matrix_logm(int64_t a);       /* scipy.linalg.logm via EVD simmetrica */
int64_t gmb_matrix_hessenberg(int64_t a); /* scipy.linalg.hessenberg (Householder) */
/* Completamento scipy.linalg (cosm..schur) */
int64_t gmb_matrix_cosm(int64_t a);
int64_t gmb_matrix_sinm(int64_t a);
int64_t gmb_matrix_tanm(int64_t a);
int64_t gmb_matrix_signm(int64_t a);
int64_t gmb_matrix_fractional_power(int64_t a, double p);
int64_t gmb_matrix_orth(int64_t a);
int gmb_matrix_subspace_angles(int64_t a, int64_t b, double** out);
int64_t gmb_matrix_polar(int64_t a);
double gmb_matrix_cond(int64_t a);
double gmb_matrix_nuclear_norm(int64_t a);
int64_t gmb_matrix_toeplitz(const double* c, const double* r, int n, int m);
int64_t gmb_matrix_hankel(const double* c, const double* r, int n, int m);
int64_t gmb_matrix_circulant(const double* c, int n);
int64_t gmb_matrix_solve_triangular(int64_t a, const double* b, int nb, int lower);
int64_t gmb_matrix_eig(int64_t a);
int64_t gmb_matrix_schur(int64_t a);
int64_t gmb_matrix_decomp_get_factor_named(int64_t decomp, const char* name);
/* Come sopra, con `owned`: 1 = l'handle restituito è NUOVO (fattore generato, es. EIG
 * DREAL) e il chiamante deve liberarlo; 0 = handle posseduto dalla decomposizione. */
int64_t gmb_matrix_decomp_get_factor_named_ex(int64_t decomp, const char* name, int* owned);
/* Come sopra ma con handle NUOVO (copia del fattore): da usare quando il fattore viene
 * restituito come VALORE al linguaggio (il chiamante libera l'handle; i fattori interni
 * della decomposizione NON vanno liberati). */
int64_t gmb_matrix_decomp_factor_copy_named(int64_t decomp, const char* name);
int64_t gmb_matrix_decomp_factor_copy(int64_t decomp, int idx);
/* Fattore in uno slot SCRATCH (handle riusato, nessuna crescita del registry): per le API
 * MATRIX.* handle-based chiamate subito (ROWCOUNT, GETVALUE, norme, ...). Il valore a
 * descrittore è `gmb_matrix_decomp_factor_value_named` (gmb_matrix_value.h). */
int64_t gmb_matrix_decomp_factor_scratch_named(int64_t decomp, const char* name);
double* gmb_matrix_subspace_angles_alloc(int64_t a, int64_t b, int64_t* outn);
double* gmb_matrix_row_sums_alloc(int64_t h, int64_t* outn);
double* gmb_matrix_row_means_alloc(int64_t h, int64_t* outn);
double* gmb_matrix_col_means_alloc(int64_t h, int64_t* outn);
double* gmb_matrix_col_sums_alloc(int64_t h, int64_t* outn);
double* gmb_matrix_row_variances_alloc(int64_t h, int64_t* outn);
double* gmb_matrix_col_variances_alloc(int64_t h, int64_t* outn);
double* gmb_matrix_argmax_alloc(int64_t h, int64_t* outn);
double* gmb_matrix_argmin_alloc(int64_t h, int64_t* outn);
double gmb_matrix_frobenius_norm(int64_t h);
double gmb_matrix_infinity_norm(int64_t h);
double gmb_matrix_one_norm(int64_t h);
double gmb_matrix_max_value(int64_t h);
double gmb_matrix_min_value(int64_t h);
int gmb_matrix_is_lower_triangular(int64_t h);
int gmb_matrix_is_upper_triangular(int64_t h);
int gmb_matrix_is_symmetric(int64_t h);
int gmb_matrix_is_orthogonal(int64_t h);
int64_t gmb_matrix_clone(int64_t h);
int64_t gmb_matrix_reshape(int64_t h, int new_rows, int new_cols);
int64_t gmb_matrix_concat_rows(int64_t a, int64_t b);
int64_t gmb_matrix_concat_cols(int64_t a, int64_t b);
bool* gmb_matrix_above_mask_alloc(int64_t h, double threshold, int64_t* outn);
bool* gmb_matrix_above_matrix_alloc(int64_t h, double threshold, int64_t* outn);
int64_t gmb_matrix_add_row_vector(int64_t h, const double* v, int vlen);
int64_t gmb_matrix_add_col_vector(int64_t h, const double* v, int vlen);
double* gmb_matrix_multiply_vector_alloc(int64_t h, const double* v, int vlen, int64_t* outn);
double* gmb_matrix_multiply_left_vector_alloc(const double* v, int vlen, int64_t h, int64_t* outn);
double* gmb_matrix_slice_alloc(int64_t h, int r0, int r1, int c0, int c1, int64_t* outn);
char* gmb_matrix_as_csv(int64_t h);
char* gmb_matrix_as_json(int64_t h);
int64_t gmb_matrix_load_csv(const char* path);
int64_t gmb_matrix_load_json(const char* path);
int64_t gmb_matrix_slice(int64_t h, int r0, int r1, int c0, int c1);


double* gmb_matrix_solve_triangular_alloc(int64_t a, const double* b, int nb, int lower, int64_t* outn);
double* gmb_matrix_solve_alloc(int64_t a, const double* b, int nb, int64_t* outn);

/* GetFactor(decomp, idx): idx 0=L,1=U (LU); 0=Q,1=R (QR); 0=U,1=S,2=V (SVD);
   0=Valori,1=Vettori (EVD); 0=L (Cholesky). Ritorna handle matrice o -1. */
int64_t gmb_matrix_decomp_get_factor(int64_t decomp, int idx);
int64_t gmb_matrix_decomp_get_factor_ex(int64_t decomp, int idx, int* owned);
void gmb_matrix_decomp_free(int64_t decomp);
/* Tipo della decomposizione: 0=LU,1=QR,2=SVD,3=EVD,4=Cholesky,5=POLAR,6=EIG,7=SCHUR, -1. */
int gmb_matrix_decomp_type(int64_t decomp);

/* ---- Linalg aggiuntive (port CommonLib/Numerics/LinAlg.cs) ----
   Convenzione ritorno: matrice → handle int64_t (nuova matrice); scalare → double;
   rank → int. I risultati "vettore" (LuSolve/Lstsq) sono matrici N×1. */
int gmb_matrix_rank(int64_t a);
double gmb_matrix_trace(int64_t a);
double gmb_matrix_norm(int64_t a);
int64_t gmb_matrix_pseudo_inverse(int64_t a);
int64_t gmb_matrix_null_space(int64_t a);
int64_t gmb_matrix_lu_solve(int64_t a, int64_t b);
int64_t gmb_matrix_kronecker(int64_t a, int64_t b);
int64_t gmb_matrix_block_diag(const int64_t* handles, int count);
/* Operazioni elementwise e proprietà con tolleranza (SimdMatrix via gmb_matrix_flat). */
int64_t gmb_matrix_add_new(int64_t a, int64_t b);
int64_t gmb_matrix_sub_new(int64_t a, int64_t b);
int64_t gmb_matrix_scale_new(int64_t a, double s);
int gmb_matrix_is_symmetric_tol(int64_t a, double tol);
int gmb_matrix_is_orthogonal_tol(int64_t a, double tol);
int gmb_matrix_is_upper_triangular_tol(int64_t a, double tol);
int gmb_matrix_is_lower_triangular_tol(int64_t a, double tol);
int64_t gmb_matrix_diag_of_product(int64_t a, int64_t b);

#ifdef __cplusplus
}
#endif

#endif /* GMB_MATRIX_H */

int64_t gmb_matrix_from_flat(const double* flat, int rows, int cols);
