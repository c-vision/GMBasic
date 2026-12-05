/* ============================================================================
 * gmb_ctx_wasm.c — contesto GPM su wasm32-wasi con Asyncify (F7 del piano
 * `Piani/(open) - C99Native-Wasm32-Wasi-e-Gamba-GPM.md` §5).
 *
 * Qui vivono DUE cose che devono stare insieme e fuori dagli altri rami:
 *   1. il PARCHEGGIO di un task (`gmb_ctx_wasm_park`): traduce gmb_block/
 *      gmb_yield/gmb_task_exit nel protocollo Asyncify (start_unwind, e al
 *      replay stop_rewind);
 *   2. il PUMP single-thread (`gmb_ctx_wasm_run`): l'unico che chiama
 *      stop_unwind e start_rewind, cioè il "runtime support code" che il pass
 *      NON instrumenta (altrimenti l'unwind uscirebbe dal modulo).
 *
 * Perché un file suo: `gmb_c99gpm.c` è già oltre la soglia di 1200 righe e il
 * codice wasm-specifico non deve accumularsi lì. Il pump usa cinque helper di
 * scheduling esportati da `gmb_c99gpm.c` solo per `__wasm32__` (coda, stato
 * dei task, deadlock): nessuna logica di scheduler è duplicata.
 *
 * Su qualunque host diverso da wasm questo file è VUOTO per costruzione.
 * ========================================================================== */
#if defined(__wasm32__)

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "gmb_c99gpm.h"

/* 1 = il pump ha avviato un REWIND: il primo park replayato deve chiamare
 * stop_rewind, NON un nuovo start_unwind. Single-thread: basta un globale. */
static int g_wasm_replaying = 0;

void gmb_ctx_wasm_fatal(const char* what) {
    fprintf(stderr,
        "[GMBASIC] wasm32-wasi: %s non disponibile in questo profilo "
        "(commutazione di contesto task→task: i generatori non sono portabili "
        "con Asyncify; piano C99Native-Wasm32-Wasi §5)\n",
        what ? what : "GPM");
    fflush(stderr);
    exit(GMB_CTX_WASM_EXIT);
}

void gmb_ctx_make(gmb_ctx_t* ctx, void (*fn)(void), char* stack, size_t sz) {
    /* Nessun mapping di stack: su wasm lo stack del modulo è uno solo. Il
     * buffer Asyncify contiene solo indici di chiamata e locali salvati. */
    (void)stack;
    (void)sz;
    ctx->entry = fn;
    ctx->registered = 1;
    ctx->started = 0;
    ctx->asyncify_size = GMB_CTX_WASM_ASYNCIFY_BYTES;
    ctx->asyncify = malloc(ctx->asyncify_size);
    if (!ctx->asyncify) {
        fprintf(stderr, "[GMBASIC] wasm32-wasi: memoria insufficiente per lo stack Asyncify (%zu byte)\n",
                ctx->asyncify_size);
        fflush(stderr);
        exit(GMB_CTX_WASM_EXIT);
    }
    /* Layout Asyncify: { i32 pos; i32 end; area… }, INDIRIZZI assoluti,
     * crescita verso l'alto. start_unwind verifica pos <= end. */
    {
        uint32_t* h = (uint32_t*)ctx->asyncify;
        h[0] = (uint32_t)((char*)ctx->asyncify + 8);
        h[1] = (uint32_t)((char*)ctx->asyncify + ctx->asyncify_size);
    }
}

void gmb_ctx_wasm_destroy(gmb_ctx_t* ctx) {
    free(ctx->asyncify);
    ctx->asyncify = NULL;
    ctx->asyncify_size = 0;
    ctx->started = 0;
}

void gmb_ctx_wasm_park(gmb_ctx_t* ctx) {
    if (g_wasm_replaying) {
        /* Replay dello STESSO park che aveva iniziato l'unwind: il frame è
         * stato ricostruito fino a qui, si torna all'esecuzione normale. */
        g_wasm_replaying = 0;
        gmb_wasm_asyncify_stop_rewind();
        return;
    }
    {
        uint32_t* h = (uint32_t*)ctx->asyncify;
        h[0] = (uint32_t)((char*)ctx->asyncify + 8);
        h[1] = (uint32_t)((char*)ctx->asyncify + ctx->asyncify_size);
    }
    gmb_wasm_asyncify_start_unwind(ctx->asyncify);
    /* Da qui in poi il chiamante instrumentato vede lo stato UNWINDING e
     * ritorna salvando il proprio frame, fino a gmb_ctx_wasm_run. */
}

void gmb_ctx_wasm_run(void (*main_entry)(void*)) {
    gmb_gpm_wasm_boot(main_entry);
    for (;;) {
        gmb_task_t* t = gmb_gpm_wasm_pick();
        if (!t) break;
        gmb_gpm_wasm_begin(t);
        if (t->ctx.started) {
            /* Ripresa: si ricostruisce la catena fino al park replayato. La
             * funzione d'ingresso richiamata è la STESSA del primo giro
             * (gmb_task_trampoline → entry_fn), requisito di Asyncify. */
            g_wasm_replaying = 1;
            gmb_wasm_asyncify_start_rewind(t->ctx.asyncify);
        } else {
            t->ctx.started = 1;
        }
        gmb_task_trampoline();
        /* Se il trampoline è tornato per un park, l'unwind è concluso qui: si
         * torna in stato normale. Su un task finito è già normale (no-op). */
        gmb_wasm_asyncify_stop_unwind();
        g_wasm_replaying = 0;
        gmb_gpm_wasm_end(t);
    }
    gmb_gpm_wasm_shutdown();
}

void gmb_ctx_switch(gmb_ctx_t* from, gmb_ctx_t* to) {
    (void)from;
    (void)to;
    /* Difensivo: il pump non usa mai lo switch. Ci si arriva solo dai
     * GENERATORI (gmb_gen_*, task→task), che Asyncify non può riavvolgere. */
    gmb_ctx_wasm_fatal("commutazione di contesto (generatori)");
}

#else
/* Fuori da wasm: nessun simbolo. Il typedef evita la TU vuota (ISO C la vieta
 * e alcuni compilatori la segnalano come errore). */
typedef int gmb_ctx_wasm_unused_t;
#endif
