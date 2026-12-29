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
#include "gmb_heap.h"
#include "gmb_collections.h"
#include "gmb_graph.h"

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
int      gmb_colf_hll_serialized_size(void* h);
int      gmb_colf_hll_deserialize_checked(const char* data, size_t len, int expected_p,
                                          void** out, int* reason);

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
int     gmb_colf_sparseset_check_init(int max_value, int capacity);
int     gmb_colf_sparseset_check_value(int64_t h, int value);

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
int     gmb_colf_ring_enqueue_evicted(int64_t h, double token, double* out_evicted);
int     gmb_colf_ring_dequeue(int64_t h, double* out_token);
int     gmb_colf_ring_peek(int64_t h, double* out_token);
int     gmb_colf_ring_get(int64_t h, int idx, double* out_token);
int     gmb_colf_ring_count(int64_t h);
int     gmb_colf_ring_capacity(int64_t h);
int     gmb_colf_ring_check_capacity(int capacity);

/* ── BinaryHeap (gmb_heap_*) ─────────────────────────────────────────────── */
void* gmb_colf_heap_new(gmb_heap_cmp_fn cmp, void* ctx);
void  gmb_colf_heap_free(void* h);
void  gmb_colf_heap_clear(void* h);
int   gmb_colf_heap_count(void* h);
int   gmb_colf_heap_add(void* h, double token);
int   gmb_colf_heap_peek(void* h, double* out_token);
int   gmb_colf_heap_extract(void* h, double* out_token);
int   gmb_colf_heap_to_array(void* h, double* out_tokens, int cap);

/* ── Map-like generiche (RedBlackTree 9 / BPlusTree 26) ─────────────────── */
int64_t gmb_colf_map_create(int type_code);
void    gmb_colf_map_free(int64_t h);
void    gmb_colf_map_set_key_cmp(int64_t h, gmb_coll_key_cmp_fn cmp, void* ctx);
void    gmb_colf_map_clear(int64_t h);
int     gmb_colf_map_count(int64_t h);
int     gmb_colf_map_find(int64_t h, double key_token, double* out_key, double* out_val);
int     gmb_colf_map_set(int64_t h, double key_token, double val_token);
int     gmb_colf_map_remove(int64_t h, double key_token);
int     gmb_colf_map_min(int64_t h, double* out_key, double* out_val);
int     gmb_colf_map_max(int64_t h, double* out_key, double* out_val);
int     gmb_colf_map_pairs(int64_t h, double* out_keys, double* out_vals, int cap);
int     gmb_colf_map_check_bptree_order(int order);

/* ── Cache (typeCode 16, chiavi string token, valori double token) ──────── */
int64_t gmb_colf_cache_create(int capacity);
void    gmb_colf_cache_free(int64_t h);
void    gmb_colf_cache_set_capacity(int64_t h, int capacity);
void    gmb_colf_cache_set(int64_t h, const char* key, double val_token, double ttl_seconds);
void    gmb_colf_cache_set_ttl_ticks(int64_t h, const char* key, double val_token,
                                     int has_ttl, long long ttl_ticks);
int     gmb_colf_cache_get(int64_t h, const char* key, double* out_val);
int     gmb_colf_cache_contains(int64_t h, const char* key);
int     gmb_colf_cache_remove(int64_t h, const char* key);
void    gmb_colf_cache_clear(int64_t h);
void    gmb_colf_cache_cleanup(int64_t h);
int     gmb_colf_cache_count(int64_t h);
char**  gmb_colf_cache_keys(int64_t h, int* out_len);

/* ── Timeline (typeCode 18, chiave int64 ticks, valore double token) ────── */
int64_t gmb_colf_timeline_create(void);
void    gmb_colf_timeline_free(int64_t h);
void    gmb_colf_timeline_clear(int64_t h);
int     gmb_colf_timeline_count(int64_t h);
int     gmb_colf_timeline_add(int64_t h, int64_t key, double val_token);
int     gmb_colf_timeline_get(int64_t h, int64_t key, double* out_val);
int     gmb_colf_timeline_contains(int64_t h, int64_t key);
int     gmb_colf_timeline_remove(int64_t h, int64_t key);
int     gmb_colf_timeline_min(int64_t h, int64_t* out_key, double* out_val);
int     gmb_colf_timeline_max(int64_t h, int64_t* out_key, double* out_val);
int     gmb_colf_timeline_pairs(int64_t h, int64_t lo, int64_t hi,
                                int64_t* out_keys, double* out_vals, int cap);

/* ── OrderedSet (typeCode 3, token double) ──────────────────────────────── */
int64_t gmb_colf_set_create(void);
void    gmb_colf_set_free(int64_t h);
void    gmb_colf_set_clear(int64_t h);
int     gmb_colf_set_count(int64_t h);
int     gmb_colf_set_add(int64_t h, double token);
int     gmb_colf_set_contains(int64_t h, double token);
int     gmb_colf_set_remove(int64_t h, double token);
int     gmb_colf_set_tokens(int64_t h, double* out, int cap);

/* ── Graph<TNode> (gmb_graph_* / gmb_graph_alg.c) ────────────────────────── */
typedef struct { char* node; double value; } gmb_colf_graph_named_t;
typedef struct { char* from; char* to; double weight; } gmb_colf_graph_edge_t;
typedef struct { char* node; int32_t component; } gmb_colf_graph_comp_t;

int64_t gmb_colf_graph_create(void);
void    gmb_colf_graph_free(int64_t h);
int     gmb_colf_graph_node_count(int64_t h);
int     gmb_colf_graph_add_node(int64_t h, const char* node);
int     gmb_colf_graph_add_edge(int64_t h, const char* from, const char* to, double weight);
int     gmb_colf_graph_remove_node(int64_t h, const char* node);
int     gmb_colf_graph_remove_edge(int64_t h, const char* from, const char* to);
int     gmb_colf_graph_has_node(int64_t h, const char* node);
int     gmb_colf_graph_has_edge(int64_t h, const char* from, const char* to);
int     gmb_colf_graph_get_edge_weight(int64_t h, const char* from, const char* to, double* weight);
int     gmb_colf_graph_get_indegree(int64_t h, const char* node);
int     gmb_colf_graph_get_outdegree(int64_t h, const char* node);
int     gmb_colf_graph_get_degree(int64_t h, const char* node);
char**  gmb_colf_graph_nodes(int64_t h, int* out_len);
char**  gmb_colf_graph_bfs(int64_t h, const char* start, int* out_len);
char**  gmb_colf_graph_dfs(int64_t h, const char* start, int* out_len);
char**  gmb_colf_graph_shortest_path(int64_t h, const char* from, const char* to, int* out_len);
char**  gmb_colf_graph_dijkstra_path(int64_t h, const char* from, const char* to, int* out_len);
char**  gmb_colf_graph_find_path(int64_t h, const char* from, const char* to,
                                 const char* strategy, int* out_len);
char**  gmb_colf_graph_astar(int64_t h, const char* from, const char* to,
                             void* heur, void* ctx, int* out_len);
gmb_colf_graph_named_t* gmb_colf_graph_neighbors(int64_t h, const char* node, int* out_len);
gmb_colf_graph_named_t* gmb_colf_graph_dijkstra(int64_t h, const char* start, int* out_len);
gmb_colf_graph_named_t* gmb_colf_graph_pagerank(int64_t h, double damping, int iterations, int* out_len);
gmb_colf_graph_named_t* gmb_colf_graph_bellman(int64_t h, const char* start,
                                               int* has_neg_cycle, int* out_len);
gmb_colf_graph_comp_t* gmb_colf_graph_connected_components(int64_t h, int* out_len);
char*** gmb_colf_graph_components_sorted(int64_t h, int* out_count);
char*** gmb_colf_graph_scc(int64_t h, int* out_count);
char**  gmb_colf_graph_toposort(int64_t h, int* out_len);
int     gmb_colf_graph_has_cycle(int64_t h);
int     gmb_colf_graph_is_bipartite(int64_t h);
double  gmb_colf_graph_closeness(int64_t h, const char* node);
gmb_colf_graph_named_t* gmb_colf_graph_betweenness(int64_t h, int* out_len);
double  gmb_colf_graph_diameter(int64_t h);
double  gmb_colf_graph_eccentricity(int64_t h, const char* node);
double  gmb_colf_graph_clustering(int64_t h, const char* node);
gmb_colf_graph_edge_t* gmb_colf_graph_edges(int64_t h, int* out_len);
gmb_colf_graph_edge_t* gmb_colf_graph_mst(int64_t h, int* out_len);
double  gmb_colf_graph_maxflow(int64_t h, const char* source, const char* sink);
gmb_colf_graph_comp_t* gmb_colf_graph_louvain(int64_t h, double resolution, int* out_len);
int     gmb_colf_graph_floyd(int64_t h, double* out, int cap);
void    gmb_colf_graph_free_named(gmb_colf_graph_named_t* arr, int n);
void    gmb_colf_graph_free_comps(gmb_colf_graph_comp_t* arr, int n);
void    gmb_colf_graph_free_edges(gmb_colf_graph_edge_t* arr, int n);
void    gmb_colf_graph_free_scc(char*** arr, int count);

/* Messaggi di errore delle collezioni CommonLib (heap, liberare con gmb_colf_free_text):
 * kind 1..39 (B+Tree/heap/bitree/cache/queue/hashring/graph/HLL/set/sparseset/timeline/trie/map);
 * a/b interi per kind parametrici, s stringa (nodo). */
char* gmb_colf_error_text(int kind, int a, int b, const char* s);
void  gmb_colf_free_text(char* p);

#ifdef __cplusplus
}
#endif

#endif /* GMB_COLLECTIONS_FLAT_H */
