/* ============================================================================
 * gmb_collections_flat.c — inoltro puro ai kernel condivisi delle collezioni
 * CommonLib non generiche (nessuna logica duplicata, §0bis).
 * ========================================================================== */
#include "gmb_collections_flat.h"
#include "gmb_runtime.h"
#include "gmb_collections.h"
#include "gmb_hll.h"
#include <stdlib.h>
#include <string.h>

/* ── HyperLogLog ─────────────────────────────────────────────────────────── */

void* gmb_colf_hll_new(int p) { return gmb_hll_new(p); }
void  gmb_colf_hll_free(void* h) { gmb_hll_free((gmb_hll_t*)h); }
void  gmb_colf_hll_clear(void* h) { gmb_hll_clear((gmb_hll_t*)h); }
int   gmb_colf_hll_precision(void* h) { return gmb_hll_precision((const gmb_hll_t*)h); }
double gmb_colf_hll_count(void* h) { return gmb_hll_count((const gmb_hll_t*)h); }
double gmb_colf_hll_error(void* h) { return gmb_hll_error((const gmb_hll_t*)h); }
int gmb_colf_hll_merge(void* dst, void* src)
{
    return gmb_hll_merge((gmb_hll_t*)dst, (const gmb_hll_t*)src);
}

uint64_t gmb_colf_hll_hash_bytes(const void* data, size_t len)
{
    static const unsigned char empty = 0;
    return gmb_hll_hash_bytes(len && data ? data : &empty, len);
}

uint64_t gmb_colf_hll_hash_nil(void)
{
    gmb_val_t v; memset(&v, 0, sizeof v); v.kind = GMB_TYPE_NIL;
    return gmb_hll_hash_val(v);
}

uint64_t gmb_colf_hll_hash_bool(int b)
{
    return gmb_hll_hash_val(gmb_make_val_bool(b ? 1 : 0));
}

uint64_t gmb_colf_hll_hash_double(double d)
{
    return gmb_hll_hash_val(gmb_make_val_double(d));
}

uint64_t gmb_colf_hll_hash_string(const void* data, size_t len)
{
    gmb_val_t v = gmb_make_val_string_counted_n((const char*)data, len);
    uint64_t h = gmb_hll_hash_val(v);
    gmb_val_discard(v);
    return h;
}

uint64_t gmb_colf_hll_hash_other(const void* json, size_t len)
{
    /* Stesso payload canonico di gmb_hll_hash_val (tag 0x05 + uint32 len + byte). */
    uint8_t* tmp = (uint8_t*)malloc(5 + len);
    if (!tmp) return 0;
    uint32_t n = (uint32_t)len;
    tmp[0] = 0x05;
    memcpy(tmp + 1, &n, 4);
    if (len && json) memcpy(tmp + 5, json, len);
    uint64_t h = gmb_hll_hash_bytes(tmp, 5 + len);
    free(tmp);
    return h;
}

void gmb_colf_hll_add_hash(void* h, uint64_t hash)
{
    gmb_hll_add_hash((gmb_hll_t*)h, hash);
}

int gmb_colf_hll_serialize(void* h, char* out, size_t cap)
{
    return gmb_hll_serialize((const gmb_hll_t*)h, out, cap);
}

void* gmb_colf_hll_deserialize(const char* data, size_t len)
{
    return gmb_hll_deserialize(data, len);
}

/* ── SparseSet ───────────────────────────────────────────────────────────── */

int64_t gmb_colf_sparseset_create(int max_value, int capacity)
{
    return gmb_sparseset_create(max_value, capacity);
}
void gmb_colf_sparseset_free(int64_t h) { gmb_sparseset_free(h); }
int  gmb_colf_sparseset_add(int64_t h, int value) { return gmb_sparseset_add(h, value); }
int  gmb_colf_sparseset_remove(int64_t h, int value) { return gmb_sparseset_remove(h, value); }
int  gmb_colf_sparseset_contains(int64_t h, int value) { return gmb_sparseset_contains(h, value); }
void gmb_colf_sparseset_clear(int64_t h) { gmb_sparseset_clear(h); }
int  gmb_colf_sparseset_count(int64_t h) { return gmb_sparseset_count(h); }
int  gmb_colf_sparseset_capacity(int64_t h) { return gmb_sparseset_capacity(h); }

int gmb_colf_sparseset_to_array(int64_t h, int* out, int cap)
{
    return gmb_sparseset_to_array(h, out, cap);
}

/* ── Trie ────────────────────────────────────────────────────────────────── */

int64_t gmb_colf_trie_create(void) { return gmb_collections_create(11); }
void    gmb_colf_trie_free(int64_t h) { gmb_collections_free(h); }
int     gmb_colf_trie_add(int64_t h, const char* s) { return gmb_coll_trie_add(h, s); }
int     gmb_colf_trie_remove(int64_t h, const char* s) { return gmb_coll_trie_remove(h, s); }
int     gmb_colf_trie_contains(int64_t h, const char* s) { return gmb_coll_trie_contains(h, s); }
int     gmb_colf_trie_startswith(int64_t h, const char* prefix)
{
    return gmb_coll_trie_startswith(h, prefix);
}
void gmb_colf_trie_clear(int64_t h) { gmb_coll_clear(h); }
int  gmb_colf_trie_count(int64_t h) { return (int)gmb_coll_count(h); }

char** gmb_colf_trie_words(int64_t h, int* out_len)
{
    *out_len = 0;
    int n = 0;
    gmb_val_t* arr = gmb_coll_to_array(h, &n);
    if (!arr || n <= 0) { free(arr); return NULL; }
    char** out = (char**)calloc((size_t)n, sizeof(char*));
    if (!out) { free(arr); return NULL; }
    int k = 0;
    for (int i = 0; i < n; i++)
    {
        const char* s = (arr[i].kind == GMB_TYPE_STRING && arr[i].v_string.data)
            ? arr[i].v_string.data : "";
        out[k] = strdup(s);
        if (!out[k]) break;
        k++;
    }
    free(arr);
    *out_len = k;
    return out;
}

char** gmb_colf_trie_find_all(int64_t h, const char* prefix, int* out_len)
{
    return gmb_coll_trie_find_all(h, prefix, out_len);
}

void gmb_colf_free_strings(char** arr, int n)
{
    if (!arr) return;
    for (int i = 0; i < n; i++) free(arr[i]);
    free(arr);
}

/* ── BinaryIndexedTree ───────────────────────────────────────────────────── */

int64_t gmb_colf_bitree_create(const double* vals, int n)
{
    int64_t h = gmb_collections_create(10);
    if (h < 0) return h;
    /* Come CommonLib: costruzione con Update sequenziali (stesso ordine di arrotondamento). */
    gmb_coll_bitree_init(h, NULL, n);
    for (int i = 0; i < n; i++)
        gmb_coll_bitree_update(h, i, vals ? vals[i] : 0.0);
    return h;
}

void gmb_colf_bitree_free(int64_t h) { gmb_collections_free(h); }

void gmb_colf_bitree_update(int64_t h, int idx, double delta)
{
    gmb_coll_bitree_update(h, idx, delta);
}

double gmb_colf_bitree_query(int64_t h, int idx)
{
    return gmb_coll_bitree_query(h, idx);
}

double gmb_colf_bitree_query_range(int64_t h, int lo, int hi)
{
    return gmb_coll_bitree_query_range(h, lo, hi);
}

/* ── ConsistentHash ──────────────────────────────────────────────────────── */

int64_t gmb_colf_hashring_create(int replicas)
{
    return gmb_hashring_create(replicas);
}

void gmb_colf_hashring_free(int64_t h) { gmb_hashring_free(h); }

int gmb_colf_hashring_add_node(int64_t h, const char* node)
{
    return gmb_hashring_add_node(h, node);
}

int gmb_colf_hashring_remove_node(int64_t h, const char* node)
{
    return gmb_hashring_remove_node(h, node);
}

const char* gmb_colf_hashring_get_node(int64_t h, const char* key)
{
    return gmb_hashring_get_node(h, key);
}

/* ── CircularQueue (typeCode 20) ─────────────────────────────────────────── */

int64_t gmb_colf_ring_create(int capacity)
{
    int64_t h = gmb_collections_create(20);
    if (h < 0) return h;
    gmb_val_t cap = gmb_make_val_double((double)capacity);
    gmb_coll_apply_ctor(h, &cap, 1);
    return h;
}

void gmb_colf_ring_free(int64_t h) { gmb_collections_free(h); }
void gmb_colf_ring_clear(int64_t h) { gmb_coll_clear(h); }

int gmb_colf_ring_enqueue(int64_t h, double token)
{
    return gmb_coll_enqueue(h, gmb_make_val_double(token));
}

static int gmb_colf_ring_take_val(gmb_val_t v, double* out_token)
{
    if (v.kind != GMB_TYPE_DOUBLE && v.kind != GMB_TYPE_INT) return 0;
    *out_token = (v.kind == GMB_TYPE_DOUBLE) ? v.v_double : (double)v.v_int;
    return 1;
}

int gmb_colf_ring_dequeue(int64_t h, double* out_token)
{
    return gmb_colf_ring_take_val(gmb_coll_dequeue(h), out_token);
}

int gmb_colf_ring_peek(int64_t h, double* out_token)
{
    return gmb_colf_ring_take_val(gmb_coll_peek(h), out_token);
}

int gmb_colf_ring_get(int64_t h, int idx, double* out_token)
{
    return gmb_colf_ring_take_val(gmb_coll_at(h, idx), out_token);
}

int gmb_colf_ring_count(int64_t h) { return (int)gmb_coll_count(h); }
int gmb_colf_ring_capacity(int64_t h) { return (int)gmb_coll_capacity(h); }
