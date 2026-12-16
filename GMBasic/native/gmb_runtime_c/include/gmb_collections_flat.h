/* ============================================================================
 * gmb_collections_flat.h — ABI piatta per le collezioni CommonLib non generiche
 * usate dai backend managed (IL/PCodeVM). Inoltro puro ai kernel condivisi:
 *   - HyperLogLog → gmb_hll_* (gmb_hll.c)
 *   - SparseSet   → gmb_sparseset_* (gmb_collections_extra.c)
 *   - Trie        → gmb_collections_create(11)/gmb_coll_trie_* (gmb_collections.c)
 * ========================================================================== */
#ifndef GMB_COLLECTIONS_FLAT_H
#define GMB_COLLECTIONS_FLAT_H

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ── HyperLogLog (handle raw gmb_hll_t*) ─────────────────────────────────── */
void*    gmb_colf_hll_new(int p);
void     gmb_colf_hll_free(void* h);
void     gmb_colf_hll_clear(void* h);
int      gmb_colf_hll_precision(void* h);
double   gmb_colf_hll_count(void* h);
double   gmb_colf_hll_error(void* h);
int      gmb_colf_hll_merge(void* dst, void* src);
uint64_t gmb_colf_hll_hash_bytes(const void* data, size_t len);
uint64_t gmb_colf_hll_hash_nil(void);
uint64_t gmb_colf_hll_hash_bool(int b);
uint64_t gmb_colf_hll_hash_double(double d);
uint64_t gmb_colf_hll_hash_string(const void* data, size_t len);
uint64_t gmb_colf_hll_hash_other(const void* json, size_t len);
void     gmb_colf_hll_add_hash(void* h, uint64_t hash);
int      gmb_colf_hll_serialize(void* h, char* out, size_t cap);
void*    gmb_colf_hll_deserialize(const char* data, size_t len);

/* ── SparseSet ───────────────────────────────────────────────────────────── */
int64_t gmb_colf_sparseset_create(int max_value, int capacity);
void    gmb_colf_sparseset_free(int64_t h);
int     gmb_colf_sparseset_add(int64_t h, int value);
int     gmb_colf_sparseset_remove(int64_t h, int value);
int     gmb_colf_sparseset_contains(int64_t h, int value);
void    gmb_colf_sparseset_clear(int64_t h);
int     gmb_colf_sparseset_count(int64_t h);
int     gmb_colf_sparseset_capacity(int64_t h);
int     gmb_colf_sparseset_to_array(int64_t h, int* out, int cap);

/* ── Trie ────────────────────────────────────────────────────────────────── */
int64_t gmb_colf_trie_create(void);
void    gmb_colf_trie_free(int64_t h);
int     gmb_colf_trie_add(int64_t h, const char* s);
int     gmb_colf_trie_remove(int64_t h, const char* s);
int     gmb_colf_trie_contains(int64_t h, const char* s);
int     gmb_colf_trie_startswith(int64_t h, const char* prefix);
void    gmb_colf_trie_clear(int64_t h);
int     gmb_colf_trie_count(int64_t h);
char**  gmb_colf_trie_words(int64_t h, int* out_len);
char**  gmb_colf_trie_find_all(int64_t h, const char* prefix, int* out_len);
void    gmb_colf_free_strings(char** arr, int n);

/* ── BinaryIndexedTree (typeCode 10) ─────────────────────────────────────── */
int64_t gmb_colf_bitree_create(const double* vals, int n);
void    gmb_colf_bitree_free(int64_t h);
void    gmb_colf_bitree_update(int64_t h, int idx, double delta);
double  gmb_colf_bitree_query(int64_t h, int idx);
double  gmb_colf_bitree_query_range(int64_t h, int lo, int hi);

/* ── ConsistentHash (typeCode 19 / gmb_hashring_*) ───────────────────────── */
int64_t     gmb_colf_hashring_create(int replicas);
void        gmb_colf_hashring_free(int64_t h);
int         gmb_colf_hashring_add_node(int64_t h, const char* node);
int         gmb_colf_hashring_remove_node(int64_t h, const char* node);
const char* gmb_colf_hashring_get_node(int64_t h, const char* key);

/* ── CircularQueue / RingBuffer (typeCode 20) — valori = token double ─────── */
int64_t gmb_colf_ring_create(int capacity);
void    gmb_colf_ring_free(int64_t h);
void    gmb_colf_ring_clear(int64_t h);
int     gmb_colf_ring_enqueue(int64_t h, double token);
int     gmb_colf_ring_dequeue(int64_t h, double* out_token);
int     gmb_colf_ring_peek(int64_t h, double* out_token);
int     gmb_colf_ring_get(int64_t h, int idx, double* out_token);
int     gmb_colf_ring_count(int64_t h);
int     gmb_colf_ring_capacity(int64_t h);

#ifdef __cplusplus
}
#endif

#endif /* GMB_COLLECTIONS_FLAT_H */
