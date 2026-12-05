/* gmb_vecdb_ffi.c — adattatori ABI per le funzioni PURE di RAG-eval di VECTORDB.
 *
 * PERCHÉ. Le 17 funzioni di metrica/diagnostica (`gmb_rageval*.c`, runtime condiviso)
 * avevano ancora implementazioni C# separate su IL/PCode (`IlRuntime.VectorDb*`,
 * `PCodeProcessor.Builtins.Aivector.cs`). Questo file le espone all'FFI
 * (`shared/include/vectordb.inc`), una sola implementazione per tutte e quattro le gambe
 * (§0bis).
 *
 * STORAGE (fase 4). Dopo la rifondazione "C unico motore" `libgmb_bsp` linka la stessa
 * `libgmb_runtime_core` dell'eseguibile (e il C# vi chiama il registry provider): anche le
 * 11 funzioni di storage/ricerca possono stare qui, con UNA sola istanza di provider/RAG.
 *
 * DOVE VIVE. `libgmb_bsp` (target SHARED della VM/C), stessa sede di `ofx_grep_*` e
 * `ofx_computer_*`.
 *
 * ABI. Le funzioni del runtime ritornano `char*` malloc-ato; qui viene copiato in un buffer
 * per-thread e liberato (nessun leak, nessun tetto fisso). I double sono 1:1.
 */
#include "gmb_runtime.h"

#include <setjmp.h>
#include <stdlib.h>
#include <string.h>

#if defined(_MSC_VER)
#define GMB_VDB_TLS __declspec(thread)
#else
#define GMB_VDB_TLS __thread
#endif

static GMB_VDB_TLS char* g_vdb_buf;
static GMB_VDB_TLS size_t g_vdb_cap;

/* Copia una stringa malloc-ata nel buffer TLS (NUL-terminato) e libera l'originale. */
static const char* vdb_ret_str(char* s)
{
    size_t n = s ? strlen(s) : 0;
    if (n + 1 > g_vdb_cap)
    {
        char* nb = (char*)realloc(g_vdb_buf, n + 1);
        if (!nb) { free(s); return ""; }
        g_vdb_buf = nb;
        g_vdb_cap = n + 1;
    }
    if (n) memcpy(g_vdb_buf, s, n);
    g_vdb_buf[n] = 0;
    free(s);
    return g_vdb_buf;
}

/* ── metriche retrieval/generazione ── */
double ofx_rageval_precision_at(const char* retrieved, const char* ideal, double k)
{ return gmb_rageval_precision_at(retrieved, ideal, (int)k); }
double ofx_rageval_recall_at(const char* retrieved, const char* ideal, double k)
{ return gmb_rageval_recall_at(retrieved, ideal, (int)k); }
double ofx_rageval_mrr(const char* retrieved, const char* ideal)
{ return gmb_rageval_mrr(retrieved, ideal); }
double ofx_rageval_ndcg_at(const char* retrieved, const char* ideal, double k)
{ return gmb_rageval_ndcg_at(retrieved, ideal, (int)k); }
double ofx_rageval_faithfulness(const char* context, const char* answer)
{ return gmb_rageval_faithfulness(context, answer); }
double ofx_rageval_relevance(const char* question, const char* answer)
{ return gmb_rageval_relevance(question, answer); }
double ofx_rageval_hallucination(const char* context, const char* answer)
{ return gmb_rageval_hallucination(context, answer); }
double ofx_rageval_completeness(const char* question, const char* answer)
{ return gmb_rageval_completeness(question, answer); }

/* ── diagnosi, calibrazione, gate, drift, A/B, compare ── */
const char* ofx_rageval_diagnose(const char* result)
{ return vdb_ret_str(gmb_rageval_diagnose(result)); }
const char* ofx_rageval_diagnose_report(void)
{ return vdb_ret_str(gmb_rageval_diagnose_report()); }
const char* ofx_rageval_calibrate(const char* cases)
{ return vdb_ret_str(gmb_rageval_calibrate(cases)); }
const char* ofx_rageval_eval_gate(const char* baseline, const char* current)
{ return vdb_ret_str(gmb_rageval_eval_gate(baseline, current)); }
const char* ofx_rageval_eval_diff(const char* baseline, const char* current)
{ return vdb_ret_str(gmb_rageval_eval_diff(baseline, current)); }
const char* ofx_rageval_baseline(const char* sample)
{ return vdb_ret_str(gmb_rageval_baseline(sample)); }
double ofx_rageval_drift(const char* baseline, const char* window)
{ return gmb_rageval_psi(baseline, window); }
const char* ofx_rageval_ab_test(const char* variantA, const char* variantB)
{ return vdb_ret_str(gmb_rageval_ab_test(variantA, variantB)); }
const char* ofx_rageval_compare(const char* configs)
{ return vdb_ret_str(gmb_rageval_compare(configs)); }

/* ── storage / ricerca (fase 4, core condivisa) ── */
static GMB_VDB_TLS double* g_emb_vals;
static GMB_VDB_TLS gmb_int_t g_emb_n;
static GMB_VDB_TLS char* g_emb_key;
static GMB_VDB_TLS int g_emb_dims;

static int vdb_emb_load(const char* text, int dims)
{
    const char* t = text ? text : "";
    if (g_emb_key && g_emb_dims == dims && strcmp(g_emb_key, t) == 0) return 1;
    free(g_emb_vals); g_emb_vals = NULL; g_emb_n = 0;
    free(g_emb_key); g_emb_key = NULL;
    gmb_int_t n = 0;
    double* v = gmb_aiv_embed(t, dims, &n);
    if (!v) return 0;
    g_emb_vals = v; g_emb_n = n; g_emb_dims = dims;
    g_emb_key = (char*)malloc(strlen(t) + 1);
    if (g_emb_key) memcpy(g_emb_key, t, strlen(t) + 1);
    return 1;
}

int64_t ofx_vecdb_embed_n(const char* text, double dims)
{
    if (!vdb_emb_load(text, (int)dims)) return 0;
    return (int64_t)g_emb_n;
}

double ofx_vecdb_embed_i(const char* text, double dims, int64_t idx)
{
    if (!vdb_emb_load(text, (int)dims)) return 0.0;
    if (idx < 0 || idx >= g_emb_n) return 0.0;
    return g_emb_vals[idx];
}

double ofx_vecdb_ensure_collection(const char* db, const char* coll, double dims, const char* format)
{
    return (double)gmb_aiv_ensure_collection_fmt(db, coll, (int)dims,
        (format && format[0]) ? format : NULL);
}

int64_t ofx_vecdb_index_text(const char* db, const char* coll, const char* source_id, const char* text)
{
    return (int64_t)gmb_aiv_index_source(db, coll, source_id, text);
}

int64_t ofx_vecdb_index_meta(const char* db, const char* coll, const char* source_id,
                             const char* text, const char* metadata)
{
    if (metadata && metadata[0])
        return (int64_t)gmb_aiv_index_meta(db, coll, source_id, text, metadata);
    return (int64_t)gmb_aiv_index_source(db, coll, source_id, text);
}

double ofx_vecdb_remove_source(const char* db, const char* coll, const char* source_id)
{
    return (double)gmb_aiv_remove_source(db, coll, source_id);
}

double ofx_vecdb_purge_deprecated(const char* db, const char* coll)
{
    return (double)gmb_aiv_purge_deprecated(db, coll);
}

int64_t ofx_vecdb_count(const char* db, const char* coll)
{
    return (int64_t)gmb_aiv_count(db, coll);
}

/* ABI = .inc: topK/hybrid/reranker/explain sono LONG (gmb_int_t, registri interi);
 * minEvidence è DOUBLE (registro FP). Con double qui la chiamata leggeva i double da
 * registri FP mai inizializzati (segfault). */
const char* ofx_vecdb_search(const char* db, const char* coll, const char* query,
                             int64_t topk, int64_t hybrid, const char* filter,
                             int64_t reranker, double min_evidence, int64_t explain)
{
    return vdb_ret_str(gmb_rag_search_sel(db, coll, query, (int)topk, (int)hybrid,
        (filter && filter[0]) ? filter : NULL, (int)reranker, min_evidence, (int)explain));
}

const char* ofx_vecdb_list_collections(const char* db)
{
    return vdb_ret_str(gmb_aiv_list_collections(db));
}

double ofx_vecdb_load_documents(const char* db, const char* coll, const char* path, const char* pattern)
{
    return (double)gmb_aiv_load_documents(db, coll, path, pattern ? pattern : "");
}

const char* ofx_vecdb_gentest(const char* coll, const char* n_str, const char* types)
{
    return vdb_ret_str(gmb_vectordb_gentest(coll, coll, n_str, types));
}

/* ── AI.VECTOR (namespace AI, stessi motori di VECTORDB) ──────────────────────────────
 * Le funzioni `AI.*` di vettori/RAG hanno la stessa semantica di VECTORDB (motore rag C
 * condiviso), tranne RAGCONTEXT/ASK/RERANK che hanno wrapper propri. Stanno qui perché
 * `libgmb_bsp` è l'unica dylib FFI del namespace AI (come `Agent.inc`/`brains.inc`), e il
 * runtime è la core condivisa: nessuna copia di stato. */

/* RAGCONTEXT/ASK possono ALZARE un errore (senza provider embedding) e su IL/PCode la
 * chiamata arriva via P/Invoke: un `gmb_raise_error` non gestito chiama exit(6) e
 * ucciderebbe il processo (il runner xUnit: "arresto anomalo del processo host"). Al
 * confine FFI l'errore diventa un VALORE ("ERROR: <messaggio>"), la convenzione già usata
 * da LISTCOLLECTIONS: mai silenzio, mai morte del processo. Il testo è quello canonico
 * (`gmb_err_description`), identico sulle 4 gambe. */
static GMB_VDB_TLS jmp_buf g_ai_ctx_jmp;

static char* ai_err_str(void)
{
    const char* d = gmb_err_description();
    if (!d || !*d) d = "errore nel motore RAG";
    size_t n = strlen(d) + 8;
    char* e = (char*)malloc(n);
    if (e) snprintf(e, n, "ERROR: %s", d);
    return e;
}

const char* ofx_ai_ragcontext(const char* db, const char* coll, const char* query,
                              int64_t topk, int64_t rerank, double min_evidence)
{
    volatile char* out = NULL;
    jmp_buf* prev = gmb_err_set_handler(&g_ai_ctx_jmp);
    if (setjmp(g_ai_ctx_jmp) == 0)
        out = gmb_rag_context_sel(db, coll, query, (int)topk, (int)rerank, min_evidence);
    else
        out = ai_err_str();
    gmb_err_set_handler(prev);
    return vdb_ret_str((char*)out);
}

const char* ofx_ai_ask(const char* db, const char* coll, const char* question,
                       int64_t topk, int64_t rerank, double min_evidence)
{
    volatile char* out = NULL;
    jmp_buf* prev = gmb_err_set_handler(&g_ai_ctx_jmp);
    if (setjmp(g_ai_ctx_jmp) == 0)
        out = gmb_rag_ask_sel(db, coll, question, (int)topk, (int)rerank, min_evidence);
    else
        out = ai_err_str();
    gmb_err_set_handler(prev);
    return vdb_ret_str((char*)out);
}

const char* ofx_ai_rerank(const char* query, const char* json_results, int64_t top_k)
{
    return vdb_ret_str(gmb_ai_rerank(query, json_results, (int)top_k));
}
