/* ============================================================================
 * gmb_matrix_flat.h — ABI PIATTA dei kernel matriciali per i backend MANAGED.
 *
 * Perché esiste: IL e PCodeVM implementavano SINM/TANM/ORTH con MathNet, mentre
 * VM/C e C99Native usano i kernel del runtime C (`gmb_matrix.c`). Sono due
 * implementazioni indipendenti dello stesso algoritmo: i risultati coincidono a
 * meno di pochi ulp, che diventano visibili quando un sample stampa 15 cifre
 * (parity4 confronta il testo esatto) — `MatrixFunctionsSciPyParity2`.
 *
 * Direzione unica (AGENTS): il C# chiama il C. Qui si espone una funzione con
 * buffer piatti (nessun handle, nessuno stato condiviso): il managed appiattisce
 * la matrice, chiama, ricostruisce. Stessa sorgente, stessi bit delle altre due
 * gambe C. Se la libreria non è disponibile il managed ricade sull'implementazione
 * gestita (i backend managed restano autosufficienti).
 *
 * op: 1 = SINM, 2 = TANM, 3 = ORTH.
 * `out` ha capacità `out_cap` (row-major); *out_rows/*out_cols dicono quanto è
 * stato scritto (ORTH può avere meno colonne: n×rank).
 * Ritorna 1 = ok, 0 = errore (input non valido, op sconosciuta, buffer piccolo).
 * ============================================================================ */
#ifndef GMB_MATRIX_FLAT_H
#define GMB_MATRIX_FLAT_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

int gmb_matrix_solve_lin(int64_t n, const double* a, const double* b, double* x, double tol);
int gmb_matrix_flat_op(const double* a, int64_t rows, int64_t cols, int op,
                       double* out, int64_t out_cap,
                       int64_t* out_rows, int64_t* out_cols);

/* Validazioni di forma SimdMatrix: 0 = valido, 1 = non valido. */
int  gmb_mxf_check_flat_len(int len, int rows, int cols);
int  gmb_mxf_check_same_shape(int r1, int c1, int r2, int c2);
int  gmb_mxf_check_dim_eq(int a, int b);
int  gmb_mxf_check_square(int rows, int cols);
int  gmb_mxf_check_reshape(int r1, int c1, int r2, int c2);

/* Utility SimdMatrix (Matrice row-major piatta). */
void gmb_mxf_identity(double* data, int rows, int cols);
int  gmb_mxf_equal_tol(const double* a, const double* b, int len, double epsilon);
void gmb_mxf_swap_rows(double* data, int rows, int cols, int ra, int rb);
void gmb_mxf_swap_cols(double* data, int rows, int cols, int ca, int cb);

/* Utility SimdMatrix: clamp/fill/map elementi e ToString ("0.###" culture-aware). */
void gmb_mxf_clamp(double* data, int len, double min, double max);
void gmb_mxf_fill(double* data, int len, double value);
typedef double (*gmb_mxf_map_fn)(double value, void* ctx);
void gmb_mxf_map_in_place(double* data, int len, gmb_mxf_map_fn fn, void* ctx);
void gmb_mxf_map_new(const double* src, double* dst, int len, gmb_mxf_map_fn fn, void* ctx);
char* gmb_mxf_to_string(const double* data, int rows, int cols,
                        const char* dec_sep, const char* neg_sign,
                        const char* nan_sym, const char* pos_inf_sym, const char* neg_inf_sym,
                        const char* newline);

/* Serializzazione SimdMatrix (CSV/JSON) e load da file. */
char* gmb_mxf_to_csv(const double* data, int rows, int cols, const char* sep);
char* gmb_mxf_to_json(const double* data, int rows, int cols);
int   gmb_mxf_load_csv(const char* path, const char* sep, double** out, int* rows, int* cols);
int   gmb_mxf_load_json(const char* path, double** out, int* rows, int* cols);
/* Status espliciti CommonLib: save 0 ok,1 path vuoto,2 errore; load 0 ok,1 file assente,2 formato/lettura. */
int   gmb_mxf_save_csv(const char* path, const double* data, int rows, int cols, const char* sep);
int   gmb_mxf_save_json(const char* path, const double* data, int rows, int cols);
int   gmb_mxf_load_csv_status(const char* path, const char* sep, double** out, int* rows, int* cols);
int   gmb_mxf_load_json_status(const char* path, double** out, int* rows, int* cols);
void  gmb_mxf_free(void* p);

/* Descrittore CommonLib.MatrixValue (mirror di gmb_matrix_t a valore sul managed):
 * stesse regole di gmb_matrix_is_contiguous/view/transpose/clone, senza copiare nel
 * modello managed la logica di stride/offset. */
void  gmb_matrix_desc_fill_identity(double* storage, int64_t rows, int64_t cols,
                                    int64_t row_stride, int64_t col_stride, int64_t offset);
int   gmb_matrix_desc_is_contiguous(int64_t rows, int64_t cols,
                                    int64_t row_stride, int64_t col_stride);
int   gmb_matrix_desc_view(int64_t rows, int64_t cols, int64_t row_stride, int64_t col_stride,
                           int64_t offset, int64_t r0, int64_t c0, int64_t vrows, int64_t vcols,
                           int64_t* out_rows, int64_t* out_cols,
                           int64_t* out_row_stride, int64_t* out_col_stride, int64_t* out_offset);
void  gmb_matrix_desc_transpose(int64_t rows, int64_t cols, int64_t row_stride, int64_t col_stride,
                                int64_t offset, int64_t* out_rows, int64_t* out_cols,
                                int64_t* out_row_stride, int64_t* out_col_stride, int64_t* out_offset);
void  gmb_matrix_desc_copy(const double* src, int64_t rows, int64_t cols,
                           int64_t src_row_stride, int64_t src_col_stride, int64_t src_offset,
                           double* dst, int64_t dst_row_stride, int64_t dst_col_stride,
                           int64_t dst_offset);
/* Dimensione del rettangolo intersezione tra due matrici (min righe/colonne, clamp >= 0). */
void  gmb_matrix_desc_intersection(int64_t rows1, int64_t cols1, int64_t rows2, int64_t cols2,
                                   int64_t* out_rows, int64_t* out_cols);

/* Messaggi errore aree Matrix/SimdMatrix: kind 1..38; kind 1..5/7..11 usano argomenti. */
char* gmb_mxf_error_text(int kind, const char* a, const char* b);
void  gmb_mxf_error_free(void* p);

#ifdef __cplusplus
}
#endif

#endif /* GMB_MATRIX_FLAT_H */
