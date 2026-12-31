/* ============================================================================
 * gmb_arrayutils_abi.c — algoritmi ArrayUtils sul runtime C condiviso.
 * Il managed fornisce callback di accesso all'Array .NET (adattatore host).
 * ============================================================================ */
#include "gmb_arrayutils_abi.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern void gmb_secure_random_bytes(void* out, size_t n);

void gmb_arr_shuffle(void* ctx, int n, gmb_arr_swap_fn swap)
{
    if (!swap || n <= 3) {
        if (swap && n > 1) {
            for (int i = n - 1; i > 0; i--) {
                uint32_t r = 0;
                gmb_secure_random_bytes(&r, sizeof(r));
                int j = (int)(r % (uint32_t)(i + 1));
                if (i != j) swap(ctx, i, j);
            }
        }
        return;
    }
    for (int i = n - 1; i > 0; i--) {
        uint32_t r = 0;
        gmb_secure_random_bytes(&r, sizeof(r));
        int j = (int)(r % (uint32_t)(i + 1));
        if (i != j) swap(ctx, i, j);
    }
}

void gmb_arr_reverse(void* ctx, int n, gmb_arr_swap_fn swap)
{
    if (!swap) return;
    int left = 0, right = n - 1;
    while (left < right) {
        swap(ctx, left++, right--);
    }
}

int gmb_arr_binary_search(void* ctx, int n, gmb_arr_cmp_fn cmp)
{
    if (!cmp || n <= 0) return -1;
    int left = 0, right = n - 1;
    while (left <= right) {
        int mid = (left + right) / 2;
        int c = cmp(ctx, mid);
        if (c == 0) return mid;
        if (c < 0) left = mid + 1;
        else right = mid - 1;
    }
    return -1;
}

char* gmb_arr_join(void* ctx, int n, gmb_arr_strlen_fn len, gmb_arr_strwrite_fn write, const char* sep)
{
    if (!sep) sep = "";
    size_t seplen = strlen(sep);
    size_t total = 0;
    int* lens = NULL;
    if (n > 0) {
        lens = (int*)malloc((size_t)n * sizeof(int));
        if (!lens) return NULL;
        if (!len || !write) { free(lens); return NULL; }
        for (int i = 0; i < n; i++) {
            int l = len(ctx, i);
            if (l < 0) l = 0;
            lens[i] = l;
            total += (size_t)l;
            if (i + 1 < n) total += seplen;
        }
    }
    char* out = (char*)malloc(total + 1);
    if (!out) { free(lens); return NULL; }
    size_t pos = 0;
    for (int i = 0; i < n; i++) {
        int l = lens[i];
        if (l > 0) {
            int got = write(ctx, i, out + pos, l);
            if (got <= 0) { free(out); free(lens); return NULL; }
            pos += (size_t)l;
        }
        if (i + 1 < n && seplen > 0) {
            memcpy(out + pos, sep, seplen);
            pos += seplen;
        }
    }
    out[pos] = '\0';
    free(lens);
    return out;
}

int gmb_arr_chunk(void* ctx, int n, int chunk_size, gmb_arr_chunk_fn emit)
{
    if (chunk_size <= 0) return -1;
    if (!emit || n < 0) return 0;
    int chunks = 0;
    for (int i = 0; i < n; i += chunk_size) {
        int size = n - i < chunk_size ? n - i : chunk_size;
        emit(ctx, chunks, i, size);
        chunks++;
    }
    return chunks;
}

int gmb_arr_flatten(void* ctx, int root, gmb_arr_isarray_fn is_array,
                    gmb_arr_childcount_fn child_count, gmb_arr_childat_fn child_at,
                    gmb_arr_leaf_fn leaf)
{
    if (!is_array || !child_count || !child_at || !leaf) return -1;
    typedef struct { int node; int index; } frame_t;
    size_t cap = 64, top = 0;
    frame_t* stack = (frame_t*)malloc(cap * sizeof(frame_t));
    if (!stack) return -1;
    stack[top].node = root;
    stack[top].index = 0;
    top++;
    int leaves = 0;
    int rc = 0;
    while (top > 0) {
        frame_t* f = &stack[top - 1];
        int count = child_count(ctx, f->node);
        if (f->index >= count) { top--; continue; }
        int child = child_at(ctx, f->node, f->index++);
        if (is_array(ctx, child)) {
            if (top >= cap) {
                size_t nc = cap * 2;
                frame_t* ns = (frame_t*)realloc(stack, nc * sizeof(frame_t));
                if (!ns) { rc = -1; break; }
                stack = ns; cap = nc;
            }
            stack[top].node = child;
            stack[top].index = 0;
            top++;
        } else {
            leaf(ctx, child);
            leaves++;
        }
    }
    free(stack);
    return rc < 0 ? -1 : leaves;
}

int gmb_arr_check_pad_len(int new_len) { return new_len < 0 ? 1 : 0; }

int gmb_arr_pad(void* ctx, int old_len, int new_len, gmb_arr_pad_fn set)
{
    if (new_len < 0 || !set) return -1;
    for (int i = 0; i < new_len; i++) {
        int src = i < old_len ? i : -1;
        set(ctx, i, src);
    }
    return new_len;
}

int gmb_arr_zip(void* ctx, int n_arrays, gmb_arr_len_fn array_len,
                gmb_arr_zip_beginall_fn begin_all, gmb_arr_zip_row_fn begin_row,
                gmb_arr_zip_cell_fn set_cell, gmb_arr_zip_row_fn end_row)
{
    if (n_arrays <= 0 || !array_len || !begin_all || !begin_row || !set_cell || !end_row) return -1;
    int min_len = array_len(ctx, 0);
    for (int j = 1; j < n_arrays; j++) {
        int l = array_len(ctx, j);
        if (l < min_len) min_len = l;
    }
    if (min_len < 0) min_len = 0;
    begin_all(ctx, min_len, n_arrays);
    for (int i = 0; i < min_len; i++) {
        begin_row(ctx, i);
        for (int j = 0; j < n_arrays; j++) set_cell(ctx, i, j);
        end_row(ctx, i);
    }
    return min_len;
}

int gmb_arr_minmax_index(void* ctx, int n, int want_max, gmb_arr_compare_pair_fn cmp)
{
    if (!ctx || !cmp || n <= 0) return -1;
    int best = 0;
    for (int i = 1; i < n; i++) {
        int c = cmp(ctx, i, best);
        if (want_max ? (c > 0) : (c < 0)) best = i;
    }
    return best;
}

int gmb_arr_clamp_index(void* ctx, gmb_arr_compare_pair_fn cmp)
{
    if (!ctx || !cmp) return -1;
    if (cmp(ctx, 1, 2) > 0) return -2;
    if (cmp(ctx, 0, 1) < 0) return 1;
    if (cmp(ctx, 0, 2) > 0) return 2;
    return 0;
}

void gmb_arr_free(void* p) { free(p); }

char* gmb_arr_error_text(int kind)
{
    const char* s = NULL;
    switch (kind) {
        case 1: s = "Devi fornire almeno un array a Zip."; break;
        case 2: s = "MinMaxIndex: indice non valido."; break;
        default: s = ""; break;
    }
    size_t n = strlen(s) + 1;
    char* out = (char*)malloc(n);
    if (out) memcpy(out, s, n);
    return out;
}

void gmb_arr_error_free(void* p) { free(p); }
