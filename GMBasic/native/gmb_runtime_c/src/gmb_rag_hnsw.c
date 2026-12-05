/* gmb_rag_hnsw.c — indice HNSW in memoria per la ricerca vettoriale (parità C#
 * `Databases/VectorDB/VectorHnswIndex.cs`).
 *
 * PERCHÉ. Il C# usa un HNSW (M=16, MMax0=32, EfConstruction=64, efSearch>=64,
 * oversample=max(topK*3, topK+10)) sopra la soglia `ApproximateIndexMinCount` (default
 * 1000): era l'ultima feature di ricerca managed assente in C. Qui la stessa struttura,
 * in C, usata da `gmb_rag_search.c` quando i candidati superano la soglia; i risultati
 * sono approssimati (come in C#, che usa `Random.Shared` per i livelli e quindi non è
 * deterministico) e vengono poi ri-punteggiati esattamente col metrica della collezione.
 *
 * §0bis: nessuna logica duplicata — il modulo espone solo costruzione/ricerca/free; la
 * selezione e lo scoring restano in gmb_rag_search.c.
 */
#include "gmb_rag_internal.h"

#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define HNSW_M 16
#define HNSW_MMAX0 32
#define HNSW_EFC 64
#define HNSW_MAXLEVEL 16

typedef struct
{
    int64_t id;
    float* v;
    int level;
    int* cnt;
    int* cap;
    int** nb;
} hn_node;

struct gmb_hnsw
{
    int metric;   /* 0 = cosine, 1 = l2 (come gmb_rag.c) */
    int dims;
    hn_node* nodes;
    int n;
    int cap;
    int entry;
    int maxlevel;
    uint32_t rng;
};

/* Punteggio "piu' alto = meglio" come VectorMath.Score (e come rag_score in search). */
static float hn_score(int metric, const float* a, const float* b, int d)
{
    if (metric == 1)
    {
        double sum = 0.0;
        for (int i = 0; i < d; i++) { double t = (double)a[i] - (double)b[i]; sum += t * t; }
        return (float)(-sqrt(sum));
    }
    double dot = 0.0, na = 0.0, nb = 0.0;
    for (int i = 0; i < d; i++)
    {
        dot += (double)a[i] * (double)b[i];
        na += (double)a[i] * (double)a[i];
        nb += (double)b[i] * (double)b[i];
    }
    if (na == 0.0 || nb == 0.0) return 0.0f;
    return (float)(dot / (sqrt(na) * sqrt(nb)));
}

static float hn_dist(const gmb_hnsw_t* h, const float* a, const float* b)
{
    return -hn_score(h->metric, a, b, h->dims);
}

static int hn_rand_level(gmb_hnsw_t* h)
{
    int level = 0;
    while (level < HNSW_MAXLEVEL)
    {
        h->rng ^= h->rng << 13;
        h->rng ^= h->rng >> 17;
        h->rng ^= h->rng << 5;
        double u = (double)h->rng / 4294967296.0;
        if (u >= 0.5) break;
        level++;
    }
    return level;
}

/* ── min-heap di (id, dist) per i candidati ── */
typedef struct { int id; float d; } hn_pair;

static void heap_push(hn_pair* a, int* n, int id, float d)
{
    int i = (*n)++;
    a[i].id = id; a[i].d = d;
    while (i > 0)
    {
        int p = (i - 1) / 2;
        if (a[p].d <= a[i].d) break;
        hn_pair t = a[p]; a[p] = a[i]; a[i] = t;
        i = p;
    }
}

static hn_pair heap_pop(hn_pair* a, int* n)
{
    hn_pair r = a[0];
    a[0] = a[--(*n)];
    int i = 0;
    for (;;)
    {
        int l = 2 * i + 1, rr = l + 1, m = i;
        if (l < *n && a[l].d < a[m].d) m = l;
        if (rr < *n && a[rr].d < a[m].d) m = rr;
        if (m == i) break;
        hn_pair t = a[m]; a[m] = a[i]; a[i] = t;
        i = m;
    }
    return r;
}

/* Inserisce in `res` (ordinato per distanza crescente, best-first) tenendo al massimo ef. */
static void res_insert(hn_pair* res, int* n, int ef, int id, float d)
{
    int i = *n;
    if (i < ef) (*n)++;
    else if (d >= res[i - 1].d) return;   /* peggiore dell'attuale peggiore */
    else i = ef - 1;
    while (i > 0 && res[i - 1].d > d)
    {
        res[i] = res[i - 1];
        i--;
    }
    res[i].id = id; res[i].d = d;
}

/* SearchLayer del C# (visited, candidati min-heap, risultati best-first max ef).
 * Ritorna in `out` gli id in ordine best-first; ritorna il numero. */
static int hn_search_layer(gmb_hnsw_t* h, const float* q, int entry, int level, int ef,
                           int* out, int out_cap, int* visited)
{
    int nv = h->n;
    memset(visited, 0, sizeof(int) * (size_t)nv);
    hn_pair* cand = (hn_pair*)malloc(sizeof(hn_pair) * (size_t)(nv > 0 ? nv : 1));
    hn_pair* res = (hn_pair*)malloc(sizeof(hn_pair) * (size_t)(ef > 0 ? ef + 1 : 2));
    if (!cand || !res) { free(cand); free(res); return 0; }
    int nc = 0, nr = 0;
    visited[entry] = 1;
    float de = hn_dist(h, q, h->nodes[entry].v);
    heap_push(cand, &nc, entry, de);
    res[0].id = entry; res[0].d = de; nr = 1;
    float worst = de;

    while (nc > 0)
    {
        hn_pair cur = heap_pop(cand, &nc);
        if (cur.d > worst) break;
        hn_node* cn = &h->nodes[cur.id];
        int cnt = cn->cnt[level];
        for (int k = 0; k < cnt; k++)
        {
            int nb = cn->nb[level][k];
            if (nb < 0 || nb >= nv || visited[nb]) continue;
            visited[nb] = 1;
            float d = hn_dist(h, q, h->nodes[nb].v);
            if (nr < ef || d < worst)
            {
                heap_push(cand, &nc, nb, d);
                /* C#: inserisce, e SOLO quando i risultati superano ef elimina il peggiore
                 * aggiornando `worst` (prima lo si stringeva troppo presto e la ricerca
                 * potava candidati validi → recall bassa). */
                res_insert(res, &nr, ef + 1, nb, d);
                if (nr > ef) { nr = ef; worst = res[nr - 1].d; }
            }
        }
    }
    int m = nr < out_cap ? nr : out_cap;
    for (int i = 0; i < m; i++) out[i] = res[i].id;
    free(cand); free(res);
    return m;
}

gmb_hnsw_t* gmb_hnsw_new(int metric, int dims)
{
    if (dims <= 0) return NULL;
    gmb_hnsw_t* h = (gmb_hnsw_t*)calloc(1, sizeof(*h));
    if (!h) return NULL;
    h->metric = metric;
    h->dims = dims;
    h->entry = -1;
    h->maxlevel = 0;
    h->rng = 0x9E3779B9u;
    return h;
}

static int hn_add_node(gmb_hnsw_t* h, int64_t id, const float* v);

int gmb_hnsw_add(gmb_hnsw_t* h, int64_t id, const float* v)
{
    return h ? hn_add_node(h, id, v) : 0;
}

static int hn_add_neighbor(hn_node* node, int nb, int level, int metric, gmb_hnsw_t* h)
{
    int cnt = node->cnt[level];
    for (int i = 0; i < cnt; i++) if (node->nb[level][i] == nb) return 1;
    if (cnt == node->cap[level])
    {
        int nc = node->cap[level] ? node->cap[level] * 2 : 4;
        int* grown = (int*)realloc(node->nb[level], sizeof(int) * (size_t)nc);
        if (!grown) return 0;
        node->nb[level] = grown;
        node->cap[level] = nc;
    }
    node->nb[level][node->cnt[level]++] = nb;
    int maxc = level == 0 ? HNSW_MMAX0 : HNSW_M;
    if (node->cnt[level] <= maxc) return 1;
    /* rimuove il piu' LONTANO dal nodo (parità AddNeighbor C#). */
    int far = 0; float fd = hn_dist(h, node->v, h->nodes[node->nb[level][0]].v);
    for (int i = 1; i < node->cnt[level]; i++)
    {
        float d = hn_dist(h, node->v, h->nodes[node->nb[level][i]].v);
        if (d > fd) { fd = d; far = i; }
    }
    node->nb[level][far] = node->nb[level][node->cnt[level] - 1];
    node->cnt[level]--;
    (void)metric;
    return 1;
}

static int hn_add_node(gmb_hnsw_t* h, int64_t id, const float* v)
{
    if (h->n == h->cap)
    {
        int nc = h->cap ? h->cap * 2 : 64;
        hn_node* nn = (hn_node*)realloc(h->nodes, sizeof(hn_node) * (size_t)nc);
        if (!nn) return 0;
        h->nodes = nn;
        h->cap = nc;
    }
    int level = hn_rand_level(h);
    hn_node* node = &h->nodes[h->n];
    memset(node, 0, sizeof(*node));
    node->id = id;
    node->level = level;
    node->v = (float*)malloc(sizeof(float) * (size_t)h->dims);
    if (!node->v) return 0;
    memcpy(node->v, v, sizeof(float) * (size_t)h->dims);
    node->cnt = (int*)calloc((size_t)level + 1, sizeof(int));
    node->cap = (int*)calloc((size_t)level + 1, sizeof(int));
    node->nb = (int**)calloc((size_t)level + 1, sizeof(int*));
    if (!node->cnt || !node->cap || !node->nb) return 0;
    int nid = h->n;
    h->n++;

    if (h->entry < 0) { h->entry = nid; h->maxlevel = level; return 1; }

    int* visited = (int*)malloc(sizeof(int) * (size_t)(h->n > 0 ? h->n : 1));
    int* tmp = (int*)malloc(sizeof(int) * (size_t)(HNSW_EFC > 0 ? HNSW_EFC : 1));
    if (!visited || !tmp) { free(visited); free(tmp); return 1; }
    int entry = h->entry;
    if (level < h->maxlevel)
    {
        int one[1];
        if (hn_search_layer(h, node->v, entry, h->maxlevel, 1, one, 1, visited) > 0) entry = one[0];
    }
    int top = level < h->maxlevel ? level : h->maxlevel;
    for (int lc = top; lc >= 0; lc--)
    {
        int ncand = hn_search_layer(h, node->v, entry, lc, HNSW_EFC, tmp, HNSW_EFC, visited);
        /* SelectNeighbors: primi M (o MMax0 a livello 0) per distanza (tmp è già best-first). */
        int maxn = lc == 0 ? HNSW_MMAX0 : HNSW_M;
        int take = ncand < maxn ? ncand : maxn;
        for (int i = 0; i < take; i++)
        {
            int nb = tmp[i];
            if (nb == nid) continue;
            hn_add_neighbor(&h->nodes[nid], nb, lc, h->metric, h);
            hn_add_neighbor(&h->nodes[nb], nid, lc, h->metric, h);
        }
        if (ncand > 0) entry = tmp[0];
    }
    free(visited); free(tmp);
    if (level > h->maxlevel) { h->maxlevel = level; h->entry = nid; }
    return 1;
}

int gmb_hnsw_search(gmb_hnsw_t* h, const float* q, int topk, int ef, int64_t* out, int out_cap)
{
    if (!h || !q || topk <= 0 || h->n == 0) return 0;
    if (ef < topk) ef = topk;
    int* visited = (int*)malloc(sizeof(int) * (size_t)h->n);
    int* ids = (int*)malloc(sizeof(int) * (size_t)ef);
    if (!visited || !ids) { free(visited); free(ids); return 0; }
    int entry = h->entry;
    for (int lc = h->maxlevel; lc > 0; lc--)
    {
        int one[1];
        if (hn_search_layer(h, q, entry, lc, 1, one, 1, visited) > 0) entry = one[0];
    }
    int m = hn_search_layer(h, q, entry, 0, ef, ids, ef, visited);
    int n = 0;
    for (int i = 0; i < m && n < out_cap && n < topk; i++) out[n++] = h->nodes[ids[i]].id;
    free(visited); free(ids);
    return n;
}

void gmb_hnsw_free(gmb_hnsw_t* h)
{
    if (!h) return;
    for (int i = 0; i < h->n; i++)
    {
        hn_node* n = &h->nodes[i];
        free(n->v);
        if (n->nb) for (int l = 0; l <= n->level; l++) free(n->nb[l]);
        free(n->cnt); free(n->cap); free(n->nb);
    }
    free(h->nodes);
    free(h);
}

/* Self-check con oracoli chiusi: HNSW vs forza bruta su 2000 vettori sintetici
 * deterministici (recall top-10) + metrica L2. 0 = OK, altrimenti numero di fallimenti. */
int gmb_hnsw_selfcheck(void)
{
    enum { N = 2000, D = 16, K = 10 };
    float* vecs = (float*)malloc(sizeof(float) * (size_t)N * D);
    if (!vecs) return 1;
    {
        uint32_t rs = 0x12345678u;
        for (int i = 0; i < N; i++)
            for (int k = 0; k < D; k++)
            {
                rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5;
                vecs[(size_t)i * D + k] = (float)((double)rs / 4294967296.0 * 2.0 - 1.0);
            }
    }

    int fails = 0;
    gmb_hnsw_t* h = gmb_hnsw_new(0, D);
    if (!h) { free(vecs); return 1; }
    for (int i = 0; i < N; i++) gmb_hnsw_add(h, i, &vecs[(size_t)i * D]);

    for (int q = 0; q < 5; q++)
    {
        const float* qv = &vecs[(size_t)(q * 97) * D];
        int64_t got[K];
        int ng = gmb_hnsw_search(h, qv, K, 64, got, K);
        if (ng <= 0) { fails++; continue; }
        /* top-K esatto */
        int64_t exact[K]; float es[K];
        for (int i = 0; i < K; i++) { exact[i] = -1; es[i] = -2.0f; }
        for (int i = 0; i < N; i++)
        {
            float sc = hn_score(0, qv, &vecs[(size_t)i * D], D);
            if (sc > es[K - 1])
            {
                int j = K - 1;
                while (j > 0 && es[j - 1] < sc) { es[j] = es[j - 1]; exact[j] = exact[j - 1]; j--; }
                es[j] = sc; exact[j] = i;
            }
        }
        int hit = 0;
        for (int i = 0; i < ng; i++)
            for (int j = 0; j < K; j++)
                if (exact[j] == got[i]) { hit++; break; }
        if (hit < 7) fails++;
    }
    gmb_hnsw_free(h);

    /* L2: il più vicino esatto deve essere il primo. */
    {
        gmb_hnsw_t* h2 = gmb_hnsw_new(1, 2);
        float a[2] = {0, 0}, b[2] = {10, 0}, c[2] = {1, 1};
        if (h2)
        {
            gmb_hnsw_add(h2, 1, a);
            gmb_hnsw_add(h2, 2, b);
            gmb_hnsw_add(h2, 3, c);
            int64_t ids[3];
            int n = gmb_hnsw_search(h2, c, 1, 16, ids, 3);
            if (n != 1 || ids[0] != 3) fails++;
            gmb_hnsw_free(h2);
        }
        else fails++;
    }

    free(vecs);
    return fails;
}
