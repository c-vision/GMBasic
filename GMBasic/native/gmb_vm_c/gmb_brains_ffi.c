/* FILE: native/gmb_vm_c/gmb_brains_ffi.c
 * Adattatori ABI del namespace FFI BRAINS (grafo del cervello).
 *
 * PERCHÉ UN FILE A SÉ. `shared/include/brains.inc` dichiara `ofx_brains_*` con
 * `LIB "gmb_bsp"`: stanno nel target SHARED `gmb_bsp` come gli altri adattatori. Ma il
 * profilo wasm32-wasi non compila `gmb_cua_ffi.c` (trascina CUA/compress/grep, fuori
 * perimetro): questo file isola le tre funzioni del GRAFO, che dipendono solo dal runtime
 * condiviso, così la stessa implementazione entra sia in `gmb_bsp` sia nell'archivio wasm.
 * Nessuna logica duplicata (§0bis): la semantica resta in `gmb_graph_engine.c` /
 * `gmb_graph_export.c`; qui c'è solo l'adattamento della stringa di ritorno.
 */
#include "gmb_runtime.h"
#include "gmb_ffi_tls.h"

#include <stdlib.h>

/* ---- BRAINS: grafo del cervello (gmb_graph_engine.c / gmb_graph_export.c) ----
 * `gmb_graph_query_multi`, `gmb_graph_brain_query`, `gmb_graph_active_name` sono esportati
 * dal runtime condiviso. Le funzioni sono di sola lettura (caricano il grafo JSON del brain):
 * nessuno stato condiviso, nessun comando da allineare. */
const char* ofx_brains_query_multi(const char* query, const char* brains)
{
    return gmb_ffi_tls_owned(gmb_graph_query_multi(query ? query : "", brains ? brains : ""));
}
const char* ofx_brains_query(const char* brain, const char* op, const char* a1, const char* a2)
{
    /* Nessun caso speciale per il cervello VUOTO: la semantica (e il messaggio JSON
     * `brain '<nome>' non disponibile come graph`, stile System.Text.Json) sta in UNA sola
     * implementazione, `gmb_graph_brain_query` — è quella che l'EXPECT dei `gen_GRAPH_*`
     * registra. Prima qui c'era `"Error: BRAINS richiede il nome del cervello"`, che su
     * TUTTE le gambe divergeva dall'oracolo (e non era JSON come il resto della superficie). */
    return gmb_ffi_tls_owned(gmb_graph_brain_query(brain ? brain : "", op ? op : "", a1, a2, 0));
}
double ofx_brains_is_valid(const char* brain)
{
    if (!brain || !*brain) return 0.0;
    char* r = gmb_graph_brain_query(brain, "ISVALID", NULL, NULL, 0);
    double v = r ? atof(r) : 0.0;
    free(r);
    return v;
}
