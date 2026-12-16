/* gmb_heap.c — heap binario (min-heap secondo comparatore) su token double. */
#include "gmb_heap.h"
#include <stdlib.h>
#include <string.h>

struct gmb_heap {
    double* items;
    int count;
    int cap;
    gmb_heap_cmp_fn cmp;
    void* ctx;
};

static int heap_cmp(const gmb_heap_t* h, double a, double b)
{
    if (h && h->cmp) return h->cmp(h->ctx, a, b);
    return a < b ? -1 : (a > b ? 1 : 0);
}

gmb_heap_t* gmb_heap_new(gmb_heap_cmp_fn cmp, void* ctx)
{
    gmb_heap_t* h = (gmb_heap_t*)calloc(1, sizeof(gmb_heap_t));
    if (!h) return NULL;
    h->cmp = cmp;
    h->ctx = ctx;
    h->cap = 16;
    h->items = (double*)malloc((size_t)h->cap * sizeof(double));
    if (!h->items) { free(h); return NULL; }
    return h;
}

void gmb_heap_free(gmb_heap_t* h)
{
    if (!h) return;
    free(h->items);
    free(h);
}

void gmb_heap_clear(gmb_heap_t* h)
{
    if (h) h->count = 0;
}

int gmb_heap_count(const gmb_heap_t* h) { return h ? h->count : 0; }

static void heap_swap(gmb_heap_t* h, int i, int j)
{
    double t = h->items[i];
    h->items[i] = h->items[j];
    h->items[j] = t;
}

int gmb_heap_add(gmb_heap_t* h, double token)
{
    if (!h) return 0;
    if (h->count == h->cap)
    {
        int nc = h->cap * 2;
        double* ni = (double*)realloc(h->items, (size_t)nc * sizeof(double));
        if (!ni) return 0;
        h->items = ni;
        h->cap = nc;
    }
    int idx = h->count++;
    h->items[idx] = token;
    while (idx > 0)
    {
        int parent = (idx - 1) / 2;
        if (heap_cmp(h, h->items[idx], h->items[parent]) >= 0) break;
        heap_swap(h, idx, parent);
        idx = parent;
    }
    return 1;
}

int gmb_heap_peek(const gmb_heap_t* h, double* out_token)
{
    if (!h || h->count == 0) return 0;
    if (out_token) *out_token = h->items[0];
    return 1;
}

int gmb_heap_extract(gmb_heap_t* h, double* out_token)
{
    if (!h || h->count == 0) return 0;
    if (out_token) *out_token = h->items[0];
    h->count--;
    if (h->count > 0)
    {
        h->items[0] = h->items[h->count];
        int idx = 0;
        for (;;)
        {
            int left = 2 * idx + 1;
            int right = 2 * idx + 2;
            int smallest = idx;
            if (left < h->count && heap_cmp(h, h->items[left], h->items[smallest]) < 0)
                smallest = left;
            if (right < h->count && heap_cmp(h, h->items[right], h->items[smallest]) < 0)
                smallest = right;
            if (smallest == idx) break;
            heap_swap(h, idx, smallest);
            idx = smallest;
        }
    }
    return 1;
}

int gmb_heap_to_array(const gmb_heap_t* h, double* out_tokens, int cap)
{
    if (!h || !out_tokens || cap <= 0) return 0;
    int n = h->count < cap ? h->count : cap;
    if (n > 0) memcpy(out_tokens, h->items, (size_t)n * sizeof(double));
    return n;
}
