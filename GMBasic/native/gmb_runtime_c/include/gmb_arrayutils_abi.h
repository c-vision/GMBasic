/* ============================================================================
 * gmb_arrayutils_abi.h — ABI callback-based per CommonLib.ArrayUtils:
 * gli algoritmi (shuffle/reverse/binary search/join/chunk/flatten/pad/zip)
 * vivono nel runtime C; il managed fornisce solo l'accesso all'Array .NET.
 * ============================================================================ */
#ifndef GMB_ARRAYUTILS_ABI_H
#define GMB_ARRAYUTILS_ABI_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*gmb_arr_swap_fn)(void* ctx, int i, int j);
typedef int  (*gmb_arr_cmp_fn)(void* ctx, int index);
typedef int  (*gmb_arr_strlen_fn)(void* ctx, int index);
typedef int  (*gmb_arr_strwrite_fn)(void* ctx, int index, char* buf, int cap);
typedef void (*gmb_arr_chunk_fn)(void* ctx, int chunk_index, int offset, int size);
typedef int  (*gmb_arr_isarray_fn)(void* ctx, int node);
typedef int  (*gmb_arr_childcount_fn)(void* ctx, int node);
typedef int  (*gmb_arr_childat_fn)(void* ctx, int node, int index);
typedef void (*gmb_arr_leaf_fn)(void* ctx, int node);
typedef void (*gmb_arr_pad_fn)(void* ctx, int dst_index, int src_index);
typedef int  (*gmb_arr_len_fn)(void* ctx, int array_index);
typedef void (*gmb_arr_zip_beginall_fn)(void* ctx, int min_len, int n_arrays);
typedef void (*gmb_arr_zip_row_fn)(void* ctx, int row);
typedef void (*gmb_arr_zip_cell_fn)(void* ctx, int row, int col);
typedef int  (*gmb_arr_compare_pair_fn)(void* ctx, int a, int b);

void  gmb_arr_shuffle(void* ctx, int n, gmb_arr_swap_fn swap);
void  gmb_arr_reverse(void* ctx, int n, gmb_arr_swap_fn swap);
int   gmb_arr_binary_search(void* ctx, int n, gmb_arr_cmp_fn cmp);
char* gmb_arr_join(void* ctx, int n, gmb_arr_strlen_fn len, gmb_arr_strwrite_fn write, const char* sep);
int   gmb_arr_chunk(void* ctx, int n, int chunk_size, gmb_arr_chunk_fn emit);
int   gmb_arr_flatten(void* ctx, int root, gmb_arr_isarray_fn is_array,
                      gmb_arr_childcount_fn child_count, gmb_arr_childat_fn child_at,
                      gmb_arr_leaf_fn leaf);
int   gmb_arr_check_pad_len(int new_len);
int   gmb_arr_pad(void* ctx, int old_len, int new_len, gmb_arr_pad_fn set);
int   gmb_arr_zip(void* ctx, int n_arrays, gmb_arr_len_fn array_len,
                  gmb_arr_zip_beginall_fn begin_all, gmb_arr_zip_row_fn begin_row,
                  gmb_arr_zip_cell_fn set_cell, gmb_arr_zip_row_fn end_row);
/* Indice dell'elemento minimo/massimo (want_max=1) secondo cmp(ctx, i, best):
 * <0 se i < best. Ritorna -1 su argomenti invalidi. */
int   gmb_arr_minmax_index(void* ctx, int n, int want_max, gmb_arr_compare_pair_fn cmp);
/* Indice scelto per Clamp tra [0]=valore, [1]=min, [2]=max secondo cmp(ctx,a,b):
 * 0 valore, 1 min, 2 max, -2 se min > max, -1 argomenti invalidi. */
int   gmb_arr_clamp_index(void* ctx, gmb_arr_compare_pair_fn cmp);
void  gmb_arr_free(void* p);
char* gmb_arr_error_text(int kind);
void  gmb_arr_error_free(void* p);

#ifdef __cplusplus
}
#endif

#endif /* GMB_ARRAYUTILS_ABI_H */
