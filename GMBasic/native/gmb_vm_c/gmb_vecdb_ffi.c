/* gmb_vecdb_ffi.c — adattatori ABI per le funzioni PURE di RAG-eval di VECTORDB.
 *
 * PERCHÉ. Le 17 funzioni di metrica/diagnostica (`gmb_rageval*.c`, runtime condiviso)
 * avevano ancora implementazioni C# separate su IL/PCode (`IlRuntime.VectorDb*`,
 * `PCodeProcessor.Builtins.Aivector.cs`). Questo file le espone all'FFI
 * (`shared/include/vectordb.inc`), una sola implementazione per tutte e quattro le gambe
 * (§0bis).
 *
 * PERCHÉ SOLO QUESTE. Le 11 funzioni di storage/ricerca restano builtin: dipendono dallo
 * stato GLOBALE del provider embedding (`AI SET ACTIVE %EMBEDDING`), che vive nella copia
 * di runtime del processo; `libgmb_bsp` ne linka una copia propria e non vedrebbe la
 * configurazione fatta dal programma (EMBED/ENSURE/INDEX/SEARCH fallirebbero). Le funzioni
 * qui sotto sono PURE e non hanno stato.
 *
 * DOVE VIVE. `libgmb_bsp` (target SHARED della VM/C), stessa sede di `ofx_grep_*` e
 * `ofx_computer_*`.
 *
 * ABI. Le funzioni del runtime ritornano `char*` malloc-ato; qui viene copiato in un buffer
 * per-thread e liberato (nessun leak, nessun tetto fisso). I double sono 1:1.
 */
#include "gmb_runtime.h"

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
