/* ============================================================================
 * gmb_collections_flat.c — inoltro puro ai kernel condivisi delle collezioni
 * CommonLib non generiche (nessuna logica duplicata, §0bis).
 * ========================================================================== */
#include "gmb_collections_flat.h"
#include "gmb_runtime.h"
#include "gmb_collections.h"
#include "gmb_hll.h"
#include <stdio.h>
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

int gmb_colf_hll_serialized_size(void* h)
{
    return gmb_hll_serialized_size((const gmb_hll_t*)h);
}

int gmb_colf_hll_deserialize_checked(const char* data, size_t len, int expected_p,
                                     void** out, int* reason)
{
    gmb_hll_t* h = NULL;
    int rc = gmb_hll_deserialize_checked(data, len, expected_p, &h, reason);
    if (out) *out = h;
    return rc;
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
int gmb_colf_sparseset_check_init(int max_value, int capacity)
{
    return gmb_sparseset_check_init(max_value, capacity);
}
int gmb_colf_sparseset_check_value(int64_t h, int value)
{
    return gmb_sparseset_check_value(h, value);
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

/* Enqueue con policy CommonLib: se il ring e' pieno restituisce 1 e scrive in out_evicted
 * il token del piu' vecchio (sovrascritto contestualmente); 0 se non c'e' stata eviction. */
int gmb_colf_ring_enqueue_evicted(int64_t h, double token, double* out_evicted)
{
    if (out_evicted) *out_evicted = 0.0;
    int evicted = 0;
    if (out_evicted)
    {
        double oldest = 0.0;
        if (gmb_coll_capacity(h) > 0 && gmb_coll_count(h) == gmb_coll_capacity(h)
            && gmb_colf_ring_peek(h, &oldest))
        {
            *out_evicted = oldest;
            evicted = 1;
        }
    }
    gmb_coll_enqueue(h, gmb_make_val_double(token));
    return evicted;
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
int gmb_colf_ring_check_capacity(int capacity) { return gmb_coll_check_ring_capacity(capacity); }

/* ── helper token ────────────────────────────────────────────────────────── */

static int colf_to_double(gmb_val_t v, double* out)
{
    if (v.kind == GMB_TYPE_DOUBLE) { *out = v.v_double; return 1; }
    if (v.kind == GMB_TYPE_INT) { *out = (double)v.v_int; return 1; }
    return 0;
}

static int colf_to_i64(gmb_val_t v, int64_t* out)
{
    if (v.kind == GMB_TYPE_INT) { *out = v.v_int; return 1; }
    if (v.kind == GMB_TYPE_DOUBLE) { *out = (int64_t)v.v_double; return 1; }
    return 0;
}

/* ── BinaryHeap ──────────────────────────────────────────────────────────── */

void* gmb_colf_heap_new(gmb_heap_cmp_fn cmp, void* ctx) { return gmb_heap_new(cmp, ctx); }
void  gmb_colf_heap_free(void* h) { gmb_heap_free((gmb_heap_t*)h); }
void  gmb_colf_heap_clear(void* h) { gmb_heap_clear((gmb_heap_t*)h); }
int   gmb_colf_heap_count(void* h) { return gmb_heap_count((const gmb_heap_t*)h); }
int   gmb_colf_heap_add(void* h, double token) { return gmb_heap_add((gmb_heap_t*)h, token); }
int   gmb_colf_heap_peek(void* h, double* out) { return gmb_heap_peek((const gmb_heap_t*)h, out); }
int   gmb_colf_heap_extract(void* h, double* out) { return gmb_heap_extract((gmb_heap_t*)h, out); }
int   gmb_colf_heap_to_array(void* h, double* out, int cap)
{
    return gmb_heap_to_array((const gmb_heap_t*)h, out, cap);
}

/* ── Map-like generiche ─────────────────────────────────────────────────── */

int64_t gmb_colf_map_create(int type_code) { return gmb_collections_create(type_code); }
void    gmb_colf_map_free(int64_t h) { gmb_collections_free(h); }
void    gmb_colf_map_set_key_cmp(int64_t h, gmb_coll_key_cmp_fn cmp, void* ctx)
{
    gmb_coll_set_key_cmp(h, cmp, ctx);
}
void    gmb_colf_map_clear(int64_t h) { gmb_coll_clear(h); }
int     gmb_colf_map_count(int64_t h) { return (int)gmb_coll_count(h); }

int gmb_colf_map_find(int64_t h, double key_token, double* out_key, double* out_val)
{
    gmb_val_t k = gmb_make_val_double(key_token), ok, ov;
    if (!gmb_coll_kv_find_entry(h, k, &ok, &ov)) return 0;
    if (!colf_to_double(ok, out_key) || !colf_to_double(ov, out_val)) return 0;
    return 1;
}

int gmb_colf_map_set(int64_t h, double key_token, double val_token)
{
    return gmb_coll_kv_set(h, gmb_make_val_double(key_token),
                           gmb_make_val_double(val_token)) == 0;
}

int gmb_colf_map_remove(int64_t h, double key_token)
{
    return gmb_coll_kv_remove(h, gmb_make_val_double(key_token)) != 0;
}

int gmb_colf_map_min(int64_t h, double* out_key, double* out_val)
{
    return colf_to_double(gmb_coll_kv_min_key(h), out_key)
        && colf_to_double(gmb_coll_kv_min_value(h), out_val);
}

int gmb_colf_map_max(int64_t h, double* out_key, double* out_val)
{
    return colf_to_double(gmb_coll_kv_max_key(h), out_key)
        && colf_to_double(gmb_coll_kv_max_value(h), out_val);
}

int gmb_colf_map_check_bptree_order(int order) { return gmb_bptree_check_order(order); }

int gmb_colf_map_pairs(int64_t h, double* out_keys, double* out_vals, int cap)
{
    int n = 0;
    gmb_val_t* arr = gmb_coll_kv_pairs(h, &n);
    if (!arr) return 0;
    int cnt = 0;
    for (int i = 0; i + 1 < n && cnt < cap; i += 2)
    {
        double k, v;
        if (!colf_to_double(arr[i], &k) || !colf_to_double(arr[i + 1], &v)) continue;
        if (out_keys) out_keys[cnt] = k;
        if (out_vals) out_vals[cnt] = v;
        cnt++;
    }
    free(arr);
    return cnt;
}

/* ── Cache ───────────────────────────────────────────────────────────────── */

int64_t gmb_colf_cache_create(int capacity)
{
    int64_t h = gmb_collections_create(16);
    if (h < 0) return h;
    if (capacity > 0) gmb_coll_cache_set_capacity(h, capacity);
    return h;
}
void gmb_colf_cache_free(int64_t h) { gmb_collections_free(h); }
void gmb_colf_cache_set_capacity(int64_t h, int capacity)
{
    gmb_coll_cache_set_capacity(h, capacity);
}
void gmb_colf_cache_set(int64_t h, const char* key, double val_token, double ttl_seconds)
{
    gmb_coll_cache_set(h, key, gmb_make_val_double(val_token), ttl_seconds);
}
/* Policy CommonLib.Cache.Set: TTL espresso in tick .NET (100ns), 0/negativo = scadenza
 * immediata (-1), assente = nessuna scadenza (0). */
void gmb_colf_cache_set_ttl_ticks(int64_t h, const char* key, double val_token,
                                  int has_ttl, long long ttl_ticks)
{
    double ttl = 0.0;
    if (has_ttl) ttl = ttl_ticks <= 0 ? -1.0 : (double)ttl_ticks / 10000000.0;
    gmb_coll_cache_set(h, key, gmb_make_val_double(val_token), ttl);
}
int gmb_colf_cache_get(int64_t h, const char* key, double* out_val)
{
    return colf_to_double(gmb_coll_cache_get(h, key), out_val);
}
int gmb_colf_cache_contains(int64_t h, const char* key)
{
    return gmb_coll_cache_contains(h, key) != 0;
}
int gmb_colf_cache_remove(int64_t h, const char* key)
{
    return gmb_coll_cache_remove(h, key) != 0;
}
void gmb_colf_cache_clear(int64_t h) { gmb_coll_cache_clear(h); }
void gmb_colf_cache_cleanup(int64_t h) { gmb_coll_cache_cleanup(h); }
int  gmb_colf_cache_count(int64_t h) { return (int)gmb_coll_count(h); }
char** gmb_colf_cache_keys(int64_t h, int* out_len)
{
    return gmb_coll_cache_keys(h, out_len);
}

/* ── Timeline ────────────────────────────────────────────────────────────── */

int64_t gmb_colf_timeline_create(void) { return gmb_collections_create(18); }
void    gmb_colf_timeline_free(int64_t h) { gmb_collections_free(h); }
void    gmb_colf_timeline_clear(int64_t h) { gmb_coll_clear(h); }
int     gmb_colf_timeline_count(int64_t h) { return (int)gmb_coll_count(h); }

int gmb_colf_timeline_add(int64_t h, int64_t key, double val_token)
{
    return gmb_coll_kv_set(h, gmb_make_val_int(key),
                           gmb_make_val_double(val_token)) == 0;
}
int gmb_colf_timeline_get(int64_t h, int64_t key, double* out_val)
{
    gmb_val_t ok, ov;
    if (!gmb_coll_kv_find_entry(h, gmb_make_val_int(key), &ok, &ov)) return 0;
    return colf_to_double(ov, out_val);
}
int gmb_colf_timeline_contains(int64_t h, int64_t key)
{
    return gmb_coll_kv_contains(h, gmb_make_val_int(key)) != 0;
}
int gmb_colf_timeline_remove(int64_t h, int64_t key)
{
    return gmb_coll_kv_remove(h, gmb_make_val_int(key)) != 0;
}
int gmb_colf_timeline_min(int64_t h, int64_t* out_key, double* out_val)
{
    return colf_to_i64(gmb_coll_kv_min_key(h), out_key)
        && colf_to_double(gmb_coll_kv_min_value(h), out_val);
}
int gmb_colf_timeline_max(int64_t h, int64_t* out_key, double* out_val)
{
    return colf_to_i64(gmb_coll_kv_max_key(h), out_key)
        && colf_to_double(gmb_coll_kv_max_value(h), out_val);
}
int gmb_colf_timeline_pairs(int64_t h, int64_t lo, int64_t hi,
                            int64_t* out_keys, double* out_vals, int cap)
{
    int n = 0;
    gmb_val_t* arr = gmb_coll_kv_pairs(h, &n);
    if (!arr) return 0;
    int cnt = 0;
    for (int i = 0; i + 1 < n && cnt < cap; i += 2)
    {
        int64_t k;
        double v;
        if (!colf_to_i64(arr[i], &k) || !colf_to_double(arr[i + 1], &v)) continue;
        if (k < lo || k > hi) continue;
        if (out_keys) out_keys[cnt] = k;
        if (out_vals) out_vals[cnt] = v;
        cnt++;
    }
    free(arr);
    return cnt;
}

/* ── OrderedSet ──────────────────────────────────────────────────────────── */

int64_t gmb_colf_set_create(void) { return gmb_collections_create(3); }
void    gmb_colf_set_free(int64_t h) { gmb_collections_free(h); }
void    gmb_colf_set_clear(int64_t h) { gmb_coll_clear(h); }
int     gmb_colf_set_count(int64_t h) { return (int)gmb_coll_count(h); }
int     gmb_colf_set_add(int64_t h, double token)
{
    return gmb_coll_add(h, gmb_make_val_double(token)) == 0;
}
int gmb_colf_set_contains(int64_t h, double token)
{
    return gmb_coll_contains(h, gmb_make_val_double(token)) != 0;
}
int gmb_colf_set_remove(int64_t h, double token)
{
    return gmb_coll_remove(h, gmb_make_val_double(token)) != 0;
}
int gmb_colf_set_tokens(int64_t h, double* out, int cap)
{
    int n = 0;
    gmb_val_t* arr = gmb_coll_to_array(h, &n);
    if (!arr) return 0;
    int cnt = 0;
    for (int i = 0; i < n && cnt < cap; i++)
    {
        double t;
        if (colf_to_double(arr[i], &t)) out[cnt++] = t;
    }
    free(arr);
    return cnt;
}

/* ── Graph ───────────────────────────────────────────────────────────────── */

static char** colf_copy_strs(char** src, int n)
{
    if (!src || n <= 0) { free(src); return NULL; }
    char** out = (char**)calloc((size_t)n, sizeof(char*));
    if (!out) { free(src); return NULL; }
    for (int i = 0; i < n; i++) out[i] = strdup(src[i] ? src[i] : "");
    free(src);
    return out;
}

int64_t gmb_colf_graph_create(void) { return gmb_graph_create(); }
void    gmb_colf_graph_free(int64_t h) { gmb_graph_free(h); }
int     gmb_colf_graph_node_count(int64_t h) { return gmb_graph_node_count(h); }

int gmb_colf_graph_add_node(int64_t h, const char* node)
{
    return gmb_graph_add_node(h, node) == -1 ? 1 : 0;
}
int gmb_colf_graph_add_edge(int64_t h, const char* from, const char* to, double weight)
{
    return gmb_graph_add_edge(h, from, to, weight) == 0 ? 1 : 0;
}
int gmb_colf_graph_remove_node(int64_t h, const char* node)
{
    return gmb_graph_remove_node(h, node) != 0 ? 1 : 0;
}
int gmb_colf_graph_remove_edge(int64_t h, const char* from, const char* to)
{
    return gmb_graph_remove_edge(h, from, to) != 0 ? 1 : 0;
}
int gmb_colf_graph_has_node(int64_t h, const char* node)
{
    return gmb_graph_has_node(h, node) != 0 ? 1 : 0;
}
int gmb_colf_graph_has_edge(int64_t h, const char* from, const char* to)
{
    return gmb_graph_has_edge(h, from, to) != 0 ? 1 : 0;
}
int gmb_colf_graph_get_edge_weight(int64_t h, const char* from, const char* to, double* weight)
{
    return gmb_graph_get_edge_weight(h, from, to, weight) != 0 ? 1 : 0;
}
int gmb_colf_graph_get_indegree(int64_t h, const char* node)
{
    return gmb_graph_get_indegree(h, node);
}
int gmb_colf_graph_get_outdegree(int64_t h, const char* node)
{
    return gmb_graph_get_outdegree(h, node);
}
int gmb_colf_graph_get_degree(int64_t h, const char* node)
{
    return gmb_graph_get_degree(h, node);
}

char** gmb_colf_graph_nodes(int64_t h, int* out_len)
{
    int n = 0;
    char** src = gmb_graph_nodes(h, &n);
    char** out = colf_copy_strs(src, n);
    if (out_len) *out_len = out ? n : 0;
    return out;
}
char** gmb_colf_graph_bfs(int64_t h, const char* start, int* out_len)
{
    int n = 0;
    char** src = gmb_graph_bfs(h, start, &n);
    char** out = colf_copy_strs(src, n);
    if (out_len) *out_len = out ? n : 0;
    return out;
}
char** gmb_colf_graph_dfs(int64_t h, const char* start, int* out_len)
{
    int n = 0;
    char** src = gmb_graph_dfs(h, start, &n);
    char** out = colf_copy_strs(src, n);
    if (out_len) *out_len = out ? n : 0;
    return out;
}
char** gmb_colf_graph_shortest_path(int64_t h, const char* from, const char* to, int* out_len)
{
    int n = 0;
    char** src = gmb_graph_shortest_path(h, from, to, &n);
    char** out = colf_copy_strs(src, n);
    if (out_len) *out_len = out ? n : 0;
    return out;
}
char** gmb_colf_graph_dijkstra_path(int64_t h, const char* from, const char* to, int* out_len)
{
    int n = 0;
    char** src = gmb_graph_dijkstra_path(h, from, to, &n);
    char** out = colf_copy_strs(src, n);
    if (out_len) *out_len = out ? n : 0;
    return out;
}
char** gmb_colf_graph_find_path(int64_t h, const char* from, const char* to,
                                const char* strategy, int* out_len)
{
    int n = 0;
    char** src = gmb_graph_find_path(h, from, to, strategy, &n);
    char** out = colf_copy_strs(src, n);
    if (out_len) *out_len = out ? n : 0;
    return out;
}
char** gmb_colf_graph_astar(int64_t h, const char* from, const char* to,
                            void* heur, void* ctx, int* out_len)
{
    int n = 0;
    char** src = heur
        ? gmb_graph_astar_cb(h, from, to,
            (double (*)(void*, const char*, const char*))heur, ctx, &n)
        : gmb_graph_dijkstra_path(h, from, to, &n);
    char** out = colf_copy_strs(src, n);
    if (out_len) *out_len = out ? n : 0;
    return out;
}

gmb_colf_graph_named_t* gmb_colf_graph_neighbors(int64_t h, const char* node, int* out_len)
{
    int n = 0;
    gmb_graph_edge_t* src = gmb_graph_neighbors(h, node, &n);
    gmb_colf_graph_named_t* out = NULL;
    if (src && n > 0)
    {
        out = (gmb_colf_graph_named_t*)calloc((size_t)n, sizeof(gmb_colf_graph_named_t));
        for (int i = 0; i < n && out; i++)
        {
            out[i].node = strdup(src[i].node ? src[i].node : "");
            out[i].value = src[i].weight;
        }
    }
    if (out_len) *out_len = out ? n : 0;
    free(src);
    return out;
}

gmb_colf_graph_named_t* gmb_colf_graph_dijkstra(int64_t h, const char* start, int* out_len)
{
    int n = 0;
    gmb_graph_dist_t* src = gmb_graph_dijkstra(h, start, &n);
    gmb_colf_graph_named_t* out = NULL;
    if (src && n > 0)
    {
        out = (gmb_colf_graph_named_t*)calloc((size_t)n, sizeof(gmb_colf_graph_named_t));
        for (int i = 0; i < n && out; i++)
        {
            out[i].node = strdup(src[i].node ? src[i].node : "");
            out[i].value = src[i].dist;
        }
    }
    free(src);
    if (out_len) *out_len = out ? n : 0;
    return out;
}

gmb_colf_graph_named_t* gmb_colf_graph_pagerank(int64_t h, double damping, int iterations, int* out_len)
{
    int n = 0;
    gmb_graph_pagerank_t* src = gmb_graph_pagerank(h, damping, iterations, &n);
    gmb_colf_graph_named_t* out = NULL;
    if (src && n > 0)
    {
        out = (gmb_colf_graph_named_t*)calloc((size_t)n, sizeof(gmb_colf_graph_named_t));
        for (int i = 0; i < n && out; i++)
        {
            out[i].node = strdup(src[i].node ? src[i].node : "");
            out[i].value = src[i].rank;
        }
    }
    free(src);
    if (out && n > 1)
    {
        /* ordinamento stabile per rank decrescente (parita' OrderByDescending LINQ). */
        for (int i = 1; i < n; i++)
        {
            gmb_colf_graph_named_t key = out[i];
            int j = i - 1;
            while (j >= 0 && out[j].value < key.value) { out[j + 1] = out[j]; j--; }
            out[j + 1] = key;
        }
    }
    if (out_len) *out_len = out ? n : 0;
    return out;
}
gmb_colf_graph_named_t* gmb_colf_graph_bellman(int64_t h, const char* start,
                                               int* has_neg_cycle, int* out_len)
{
    int n = 0, neg = 0;
    gmb_graph_bellman_t* src = gmb_graph_bellman_ford(h, start, &neg, &n);
    gmb_colf_graph_named_t* out = NULL;
    if (src && n > 0)
    {
        out = (gmb_colf_graph_named_t*)calloc((size_t)n, sizeof(gmb_colf_graph_named_t));
        for (int i = 0; i < n && out; i++)
        {
            out[i].node = strdup(src[i].node ? src[i].node : "");
            out[i].value = src[i].dist;
        }
    }
    if (has_neg_cycle) *has_neg_cycle = neg;
    free(src);
    if (out_len) *out_len = out ? n : 0;
    return out;
}

gmb_colf_graph_named_t* gmb_colf_graph_betweenness(int64_t h, int* out_len)
{
    int n = 0;
    gmb_graph_centrality_t* src = gmb_graph_betweenness(h, &n);
    gmb_colf_graph_named_t* out = NULL;
    if (src && n > 0)
    {
        out = (gmb_colf_graph_named_t*)calloc((size_t)n, sizeof(gmb_colf_graph_named_t));
        for (int i = 0; i < n && out; i++)
        {
            out[i].node = strdup(src[i].node ? src[i].node : "");
            out[i].value = src[i].value;
        }
    }
    free(src);
    if (out_len) *out_len = out ? n : 0;
    return out;
}

static gmb_colf_graph_comp_t* colf_copy_comps(gmb_graph_comp_t* src, int n)
{
    gmb_colf_graph_comp_t* out = NULL;
    if (src && n > 0)
    {
        out = (gmb_colf_graph_comp_t*)calloc((size_t)n, sizeof(gmb_colf_graph_comp_t));
        for (int i = 0; i < n && out; i++)
        {
            out[i].node = strdup(src[i].node ? src[i].node : "");
            out[i].component = src[i].component;
        }
    }
    free(src);
    return out;
}

gmb_colf_graph_comp_t* gmb_colf_graph_connected_components(int64_t h, int* out_len)
{
    int n = 0;
    gmb_graph_comp_t* src = gmb_graph_connected_components(h, &n);
    gmb_colf_graph_comp_t* out = colf_copy_comps(src, n);
    if (out_len) *out_len = out ? n : 0;
    return out;
}

/* Componenti connesse (deboli) raggruppate e ordinate per dimensione decrescente,
 * con ordine stabile fra componenti di pari dimensione (parita' Graph.ConnectedComponents). */
char*** gmb_colf_graph_components_sorted(int64_t h, int* out_count)
{
    if (out_count) *out_count = 0;
    int n = 0;
    gmb_graph_comp_t* src = gmb_graph_connected_components(h, &n);
    if (!src || n <= 0) { free(src); return NULL; }
    int maxc = -1;
    for (int i = 0; i < n; i++) if (src[i].component > maxc) maxc = src[i].component;
    int k = maxc + 1;
    if (k <= 0) { free(src); return NULL; }
    int* sizes = (int*)calloc((size_t)k, sizeof(int));
    int* order = (int*)malloc((size_t)k * sizeof(int));
    if (!sizes || !order) { free(src); free(sizes); free(order); return NULL; }
    for (int i = 0; i < n; i++)
        if (src[i].component >= 0 && src[i].component < k) sizes[src[i].component]++;
    for (int j = 0; j < k; j++) order[j] = j;
    for (int i = 1; i < k; i++)
    {
        int key = order[i];
        int j = i - 1;
        while (j >= 0 && sizes[order[j]] < sizes[key]) { order[j + 1] = order[j]; j--; }
        order[j + 1] = key;
    }
    char*** out = (char***)calloc((size_t)k, sizeof(char**));
    if (!out) { free(src); free(sizes); free(order); return NULL; }
    for (int oi = 0; oi < k; oi++)
    {
        int comp = order[oi];
        int cnt = sizes[comp];
        out[oi] = (char**)calloc((size_t)cnt + 1, sizeof(char*));
        if (!out[oi]) continue;
        int p = 0;
        for (int i = 0; i < n && p < cnt; i++)
            if (src[i].component == comp)
                out[oi][p++] = strdup(src[i].node ? src[i].node : "");
    }
    free(src); free(sizes); free(order);
    if (out_count) *out_count = k;
    return out;
}

gmb_colf_graph_comp_t* gmb_colf_graph_louvain(int64_t h, double resolution, int* out_len)
{
    int n = 0;
    gmb_graph_comp_t* src = gmb_graph_louvain(h, resolution, &n);
    gmb_colf_graph_comp_t* out = colf_copy_comps(src, n);
    if (out_len) *out_len = out ? n : 0;
    return out;
}

char*** gmb_colf_graph_scc(int64_t h, int* out_count)
{
    int count = 0;
    char*** src = gmb_graph_scc(h, &count);
    if (!src || count <= 0) { gmb_graph_free_str_array_array(src, count); if (out_count) *out_count = 0; return NULL; }
    char*** out = (char***)calloc((size_t)count, sizeof(char**));
    if (!out) { gmb_graph_free_str_array_array(src, count); if (out_count) *out_count = 0; return NULL; }
    for (int i = 0; i < count; i++)
    {
        int len = 0;
        while (src[i][len]) len++;
        out[i] = (char**)calloc((size_t)(len + 1), sizeof(char*));
        if (!out[i]) continue;
        for (int j = 0; j < len; j++) out[i][j] = strdup(src[i][j] ? src[i][j] : "");
    }
    gmb_graph_free_str_array_array(src, count);
    if (out_count) *out_count = count;
    return out;
}

char** gmb_colf_graph_toposort(int64_t h, int* out_len)
{
    int n = 0;
    char** src = gmb_graph_toposort(h, &n);
    char** out = colf_copy_strs(src, n);
    if (out_len) *out_len = out ? n : 0;
    return out;
}

int gmb_colf_graph_has_cycle(int64_t h) { return gmb_graph_has_cycle(h) != 0 ? 1 : 0; }
int gmb_colf_graph_is_bipartite(int64_t h) { return gmb_graph_is_bipartite(h) != 0 ? 1 : 0; }
double gmb_colf_graph_closeness(int64_t h, const char* node) { return gmb_graph_closeness(h, node); }
double gmb_colf_graph_diameter(int64_t h) { return gmb_graph_diameter(h); }
double gmb_colf_graph_eccentricity(int64_t h, const char* node) { return gmb_graph_eccentricity(h, node); }
double gmb_colf_graph_clustering(int64_t h, const char* node) { return gmb_graph_clustering_coefficient(h, node); }
double gmb_colf_graph_maxflow(int64_t h, const char* source, const char* sink)
{
    return gmb_graph_maxflow(h, source, sink);
}

static gmb_colf_graph_edge_t* colf_copy_edges(gmb_graph_edge_full_t* src, int n)
{
    if (!src || n <= 0) { free(src); return NULL; }
    gmb_colf_graph_edge_t* out =
        (gmb_colf_graph_edge_t*)calloc((size_t)n, sizeof(gmb_colf_graph_edge_t));
    if (!out) { free(src); return NULL; }
    for (int i = 0; i < n; i++)
    {
        out[i].from = strdup(src[i].from ? src[i].from : "");
        out[i].to = strdup(src[i].to ? src[i].to : "");
        out[i].weight = src[i].weight;
    }
    free(src);
    return out;
}

gmb_colf_graph_edge_t* gmb_colf_graph_edges(int64_t h, int* out_len)
{
    int n = 0;
    gmb_graph_edge_full_t* src = gmb_graph_edge_list(h, &n);
    gmb_colf_graph_edge_t* out = colf_copy_edges(src, n);
    if (out_len) *out_len = out ? n : 0;
    return out;
}

gmb_colf_graph_edge_t* gmb_colf_graph_mst(int64_t h, int* out_len)
{
    int n = 0;
    gmb_graph_edge_full_t* src = gmb_graph_mst(h, &n);
    gmb_colf_graph_edge_t* out = colf_copy_edges(src, n);
    if (out_len) *out_len = out ? n : 0;
    return out;
}

int gmb_colf_graph_floyd(int64_t h, double* out, int cap)
{
    return gmb_graph_floyd_fill(h, out, cap);
}

void gmb_colf_graph_free_named(gmb_colf_graph_named_t* arr, int n)
{
    if (!arr) return;
    for (int i = 0; i < n; i++) free(arr[i].node);
    free(arr);
}
void gmb_colf_graph_free_comps(gmb_colf_graph_comp_t* arr, int n)
{
    if (!arr) return;
    for (int i = 0; i < n; i++) free(arr[i].node);
    free(arr);
}
void gmb_colf_graph_free_edges(gmb_colf_graph_edge_t* arr, int n)
{
    if (!arr) return;
    for (int i = 0; i < n; i++) { free(arr[i].from); free(arr[i].to); }
    free(arr);
}
void gmb_colf_graph_free_scc(char*** arr, int count)
{
    if (!arr) return;
    for (int i = 0; i < count; i++)
    {
        char** g = arr[i];
        if (!g) continue;
        for (int j = 0; g[j]; j++) free(g[j]);
        free(g);
    }
    free(arr);
}

static char* colf_err_dup(const char* s)
{
    size_t n = strlen(s) + 1;
    char* out = (char*)malloc(n);
    if (out) memcpy(out, s, n);
    return out;
}

static char* colf_err_fmt_s(const char* fmt, const char* s)
{
    const char* p = s ? s : "";
    size_t n = strlen(fmt) + strlen(p) + 1;
    char* out = (char*)malloc(n);
    if (out) snprintf(out, n, fmt, p);
    return out;
}

static char* colf_err_fmt_2i(const char* fmt, int a, int b)
{
    char* out = (char*)malloc(256);
    if (out) snprintf(out, 256, fmt, a, b);
    return out;
}

char* gmb_colf_error_text(int kind, int a, int b, const char* s)
{
    char* out = colf_err_dup("");
    if (!out) return NULL;
    switch (kind)
    {
        case 1: free(out); return colf_err_dup("L'ordine di un B+ Tree deve essere almeno 3.");
        case 2: free(out); return colf_err_dup("BinaryHeap: il runtime C non ha allocato l'heap.");
        case 3: free(out); return colf_err_dup("BinaryHeap: inserimento rifiutato dal runtime C.");
        case 4: free(out); return colf_err_dup("L'heap è vuoto.");
        case 5: free(out); return colf_err_dup("BinaryIndexedTree: il runtime C non ha allocato la struttura.");
        case 6: free(out); return colf_err_dup("Cache: il runtime C non ha allocato la cache.");
        case 7: free(out); return colf_err_dup("La capacità deve essere maggiore di 0.");
        case 8: free(out); return colf_err_dup("CircularQueue: il runtime C non ha allocato il buffer.");
        case 9: free(out); return colf_err_dup("La coda è vuota.");
        case 10: free(out); return colf_err_dup("ConsistentHash: il runtime C non ha allocato l'anello.");
        case 11: free(out); return colf_err_dup("L'anello di hashing non contiene nodi.");
        case 12: free(out); return colf_err_fmt_s("L'anello di hashing non contiene il nodo '%s'.", s);
        case 13: free(out); return colf_err_dup("Impossibile rimuovere un nodo che non è mai stato aggiunto.");
        case 14: free(out); return colf_err_dup("Graph: il runtime C non ha allocato il grafo.");
        case 15: free(out); return colf_err_dup("Entrambi i nodi devono esistere nel grafo per poter aggiungere un arco.");
        case 16: free(out); return colf_err_dup("Il nodo di partenza non esiste nel grafo.");
        case 17: free(out); return colf_err_dup("Graph.FloydWarshall: kernel C non disponibile.");
        case 18: free(out); return colf_err_dup("HLL: il runtime C non ha allocato lo sketch.");
        case 19: free(out); return colf_err_fmt_2i("HLL.Merge: precisioni diverse (%d vs %d). Servono sketch con lo stesso p.", a, b);
        case 20: free(out); return colf_err_dup("HLL.Serialize: dimensioni payload non valide.");
        case 21: free(out); return colf_err_dup("HLL.Serialize: serializzazione rifiutata dal runtime C.");
        case 22: free(out); return colf_err_dup("HLL.Load: dati troppo corti o non validi.");
        case 23: free(out); return colf_err_dup("HLL.Load: magic non valido.");
        case 24: free(out); return colf_err_dup("HLL.Load: hash id diverso (formato incompatibile).");
        case 25: free(out); return colf_err_fmt_2i("HLL.Load: precisione %d diversa da quella dello sketch (%d).", a, b);
        case 26: free(out); return colf_err_dup("HLL.Load: registri mancanti.");
        case 27: free(out); return colf_err_dup("OrderedSet: il runtime C non ha allocato l'insieme.");
        case 28: free(out); return colf_err_dup("Il valore massimo non può essere negativo.");
        case 29: free(out); return colf_err_dup("La capacità non può essere negativa.");
        case 30: free(out); return colf_err_dup("SparseSet: il runtime C non ha allocato la struttura.");
        case 31: free(out); return colf_err_fmt_2i("Il valore %d è fuori dall'intervallo consentito [0, %d].", a, b);
        case 32: free(out); return colf_err_dup("Lo Sparse Set ha raggiunto la sua capacità massima.");
        case 33: free(out); return colf_err_dup("Timeline: il runtime C non ha allocato la struttura.");
        case 34: free(out); return colf_err_dup("Timeline: inserimento rifiutato dal runtime C.");
        case 35: free(out); return colf_err_dup("La timeline è vuota.");
        case 36: free(out); return colf_err_dup("Trie: il runtime C non ha allocato la struttura.");
        case 37: free(out); return colf_err_dup("Map: il runtime C non ha allocato la struttura.");
        case 38: free(out); return colf_err_dup("Map: aggiornamento rifiutato dal runtime C.");
        case 39: free(out); return colf_err_dup("Map: inserimento rifiutato dal runtime C.");
        default: return out;
    }
}

void gmb_colf_free_text(char* p) { free(p); }
