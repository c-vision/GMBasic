/* gmb_heap.h — heap binario generico su token double con comparatore opzionale.
 * Unica implementazione C per il wrapper managed CommonLib.Collections.BinaryHeap<T>. */
#ifndef GMB_HEAP_H
#define GMB_HEAP_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef int (*gmb_heap_cmp_fn)(void* ctx, double a, double b);
typedef struct gmb_heap gmb_heap_t;

gmb_heap_t* gmb_heap_new(gmb_heap_cmp_fn cmp, void* ctx);
void gmb_heap_free(gmb_heap_t* h);
void gmb_heap_clear(gmb_heap_t* h);
int  gmb_heap_count(const gmb_heap_t* h);
int  gmb_heap_add(gmb_heap_t* h, double token);
int  gmb_heap_peek(const gmb_heap_t* h, double* out_token);
int  gmb_heap_extract(gmb_heap_t* h, double* out_token);
int  gmb_heap_to_array(const gmb_heap_t* h, double* out_tokens, int cap);

#ifdef __cplusplus
}
#endif

#endif /* GMB_HEAP_H */
