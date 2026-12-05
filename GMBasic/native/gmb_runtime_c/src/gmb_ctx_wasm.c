/* ============================================================================
 * gmb_ctx_wasm.c — implementazione del PROFILO G1 (fail-loud) del contesto GPM
 * su wasm32-wasi. Dichiarazioni e motivazione: include/gmb_ctx_wasm.h.
 *
 * Su qualunque host diverso da wasm questo file è VUOTO per costruzione: il
 * ramo è selezionato solo da `__wasm32__` e nessun'altra gamba lo compila
 * (l'header stesso rifiuta di essere incluso fuori da wasm). Il typedef finale
 * esiste solo per non lasciare una translation unit vuota nel build nativo.
 * ========================================================================== */
#if defined(__wasm32__)

#include <stdio.h>
#include <stdlib.h>
#include "gmb_ctx_wasm.h"

void gmb_ctx_wasm_fatal(const char* what) {
    fprintf(stderr,
        "[GMBASIC] wasm32-wasi: %s non disponibile in questo profilo "
        "(la GPM e' stackful: serve Asyncify, piano C99Native-Wasm32-Wasi §5)\n",
        what ? what : "GPM");
    fflush(stderr);
    exit(GMB_CTX_WASM_EXIT);
}

void gmb_ctx_make(gmb_ctx_t* ctx, void (*fn)(void), char* stack, size_t sz) {
    /* Nessun mapping di stack: su wasm lo stack del modulo è uno solo e non è
     * manipolabile. Il ramo Asyncify riuserà questa stessa forma (stack = NULL). */
    (void)stack;
    (void)sz;
    ctx->entry = fn;
    ctx->registered = 1;
}

void gmb_ctx_switch(gmb_ctx_t* from, gmb_ctx_t* to) {
    (void)from;
    (void)to;
    /* Difensivo: `gmb_gpm_start` ferma già il programma prima di avviare i worker.
     * Qui ci si arriva solo se un domani qualcuno chiamasse lo switch diretto. */
    gmb_ctx_wasm_fatal("commutazione di contesto (GO/CHANNEL/WAIT)");
}

#else
/* Fuori da wasm: nessun simbolo. Il typedef evita la TU vuota (ISO C la vieta
 * e alcuni compilatori la segnalano come errore). */
typedef int gmb_ctx_wasm_unused_t;
#endif
