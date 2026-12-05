/* ============================================================================
 * gmb_ctx_wasm.h — QUARTO ramo di `gmb_ctx_t`: wasm32-wasi (F2 del piano
 * `Piani/(open) - C99Native-Wasm32-Wasi-e-Gamba-GPM.md`, tappa G1).
 *
 * PERCHÉ ESISTE UN RAMO A SÉ. La GPM è stackful: `gmb_block()` parcheggia un
 * task DENTRO una procedura BASIC e lo riprende dopo, con lo stack di chiamata
 * intatto. Su wasm non esiste alcun modo portabile di salvare/ripristinare lo
 * stack: niente `ucontext` (WASI non lo ha), niente assembly con `sp`/`pc`
 * (wasm non espone registri di stack manipolabili), niente sjlj (misurato:
 * `catchret` non selezionabile). Prima di questo ramo, `gmb_c99gpm.h` includeva
 * `<ucontext.h>` in OGNI programma emesso, anche in quelli che non usano GO.
 *
 * PROFILO G1 = FAIL-LOUD, NON UN PORT FINTO. `gmb_ctx_make` registra il task e
 * `gmb_ctx_switch` NON commuta: termina con un errore esplicito e un codice
 * d'uscita dedicato (`GMB_CTX_WASM_EXIT`). La soluzione vera (Asyncify di
 * binaryen, piano §5) è una fase successiva: fino ad allora un programma con
 * GPM deve FERMARSI dicendo perché, mai girare su un contesto finto.
 *
 * I programmi SENZA GO/CHANNEL/WAIT non eseguono mai questo codice: non
 * chiamano `gmb_gpm_start` (l'emitter emette il prologo solo per chi usa la GPM).
 * ========================================================================== */
#ifndef GMB_CTX_WASM_H
#define GMB_CTX_WASM_H

#if !defined(__wasm32__)
    #error "gmb_ctx_wasm.h: incluso fuori dal ramo __wasm32__ (solo gmb_c99gpm.h deve farlo)"
#endif

#include <stddef.h>

/* Codice d'uscita DEDICATO del profilo: distingue «GPM non disponibile su wasm»
 * sia da un errore BASIC a runtime (6, canonico di gmb_raise_error) sia da un
 * guasto di link (5, tabella FFI) sia dall'uso dei tool (2/3/4). Lo riconoscono
 * `tools/sh/wasm_test_boot.sh` e `tools/sh/wasm_probe.sh run`, che lo trattano
 * come esito ATTESO (non un fallimento) per i programmi che usano la GPM. */
#define GMB_CTX_WASM_EXIT 69

/* Il contesto wasm NON possiede stack: registra soltanto il punto d'ingresso.
 * È la stessa forma che avrà il ramo Asyncify (piano §5.2: `ctx->stack = NULL`). */
typedef struct {
    void (*entry)(void);
    int registered;
} gmb_ctx_t;

/* `gmb_ctx_make` registra il task (lo stack non esiste su wasm); `gmb_ctx_switch`
 * NON commuta ed è fail-loud. Le firme replicano quelle dei rami nativi, così
 * `gmb_c99gpm.c` non ha un call site in più. */
void gmb_ctx_make(gmb_ctx_t* ctx, void (*fn)(void), char* stack, size_t sz);
void gmb_ctx_switch(gmb_ctx_t* from, gmb_ctx_t* to);

/* Errore fatale del profilo, condiviso da `gmb_ctx_switch` e da `gmb_gpm_start`
 * (quest'ultimo lo chiama PRIMA di avviare i worker: senza worker il pump del
 * main thread girerebbe per sempre invece di dire cosa manca). */
void gmb_ctx_wasm_fatal(const char* what);

#endif /* GMB_CTX_WASM_H */
