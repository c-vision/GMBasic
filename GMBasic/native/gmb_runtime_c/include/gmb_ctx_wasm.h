/* ============================================================================
 * gmb_ctx_wasm.h — QUARTO ramo di `gmb_ctx_t`: wasm32-wasi (piano
 * `Piani/(open) - C99Native-Wasm32-Wasi-e-Gamba-GPM.md`, tappe G1 e F7).
 *
 * PERCHÉ ESISTE UN RAMO A SÉ. La GPM è stackful: `gmb_block()` parcheggia un
 * task DENTRO una procedura BASIC e lo riprende dopo, con lo stack di chiamata
 * intatto. Su wasm non esiste alcun modo portabile di salvare/ripristinare lo
 * stack: niente `ucontext` (WASI non lo ha), niente assembly con `sp`/`pc`
 * (wasm non espone registri di stack manipolabili), niente sjlj (misurato:
 * `catchret` non selezionabile). La risposta canonica è **Asyncify** di
 * binaryen (piano §5): il modulo viene instrumentato e una chiamata può
 * "srotolare" lo stack linear memory e "riavvolgerlo" dopo.
 *
 * MAPPATURA (piano §5.2). Lo scheduler `gmb_gpm_start` sta già in cima allo
 * stack, che è il requisito di Asyncify:
 *
 *   gmb_block/gmb_yield/gmb_task_exit  →  gmb_ctx_wasm_park(): start_unwind
 *   lo srotolamento arriva al pump     →  asyncify_stop_unwind()
 *   il pump riprende il task           →  asyncify_start_rewind() + trampoline
 *   il park replayato                  →  asyncify_stop_rewind() e si prosegue
 *
 * Le DUE funzioni che iniziano/fermano un unwind (`gmb_ctx_wasm_park` e il pump
 * `gmb_ctx_wasm_run`) chiamano gli import `asyncify.*` DIRETTAMENTE: il pass
 * NON instrumenta le funzioni che chiamano quegli import ("runtime support
 * code", Asyncify.cpp). È il motivo per cui il pump è il "root" dello
 * srotolamento e non un chiamante qualsiasi.
 *
 * PROFILO. Un programma senza GO/CHANNEL/WAIT non esegue mai questo codice:
 * l'emitter emette il prologo GPM solo per chi usa la GPM (`uses_gpm`).
 * `gmb_ctx_switch` resta fail-loud: serve solo ai GENERATORI (task→task, che
 * Asyncify non può riavvolgere) e non deve mai diventare un no-op silenzioso.
 * ========================================================================== */
#ifndef GMB_CTX_WASM_H
#define GMB_CTX_WASM_H

#if !defined(__wasm32__)
    #error "gmb_ctx_wasm.h: incluso fuori dal ramo __wasm32__ (solo gmb_c99gpm.h deve farlo)"
#endif

#include <stddef.h>
#include <stdint.h>

/* Codice d'uscita DEDICATO del profilo (fail-loud di `gmb_ctx_switch`, cioè
 * generatori/usi non supportati). Distinto dagli errori BASIC (6), dal link (5)
 * e dai tool (2/3/4). */
#define GMB_CTX_WASM_EXIT 69

/* Stack Asyncify per task. Non è uno stack di esecuzione: contiene gli indici
 * di chiamata e i locali vivi salvati durante l'unwind. 512 KiB coprono con
 * ampio margine i programmi BASIC testuali; l'area è toccata solo durante un
 * park (il resto del tempo non è residente). */
#define GMB_CTX_WASM_ASYNCIFY_BYTES (512u * 1024u)

/* --- Import in-module di Asyncify -----------------------------------------
 * I nomi devono essere esattamente `asyncify.start_unwind|stop_unwind|
 * start_rewind|stop_rewind`: `wasm-opt --asyncify` li riconosce, li rimuove e
 * li sostituisce con le funzioni che crea nel modulo (vedi Asyncify.cpp). */
__attribute__((import_module("asyncify"), import_name("start_unwind")))
void gmb_wasm_asyncify_start_unwind(void* data);
__attribute__((import_module("asyncify"), import_name("stop_unwind")))
void gmb_wasm_asyncify_stop_unwind(void);
__attribute__((import_module("asyncify"), import_name("start_rewind")))
void gmb_wasm_asyncify_start_rewind(void* data);
__attribute__((import_module("asyncify"), import_name("stop_rewind")))
void gmb_wasm_asyncify_stop_rewind(void);

/* Contesto del task. Nessuno stack di coroutine: `asyncify` punta al buffer
 * `{ i32 pos; i32 end; area… }` descritto da Asyncify.cpp (pos ed end sono
 * INDIRIZZI assoluti nella linear memory, la crescita è verso l'alto). */
typedef struct {
    void (*entry)(void);
    int registered;
    int started;          /* 0 = mai eseguito; 1 = frame Asyncify salvato */
    void* asyncify;       /* buffer per-task (malloc) */
    size_t asyncify_size;
} gmb_ctx_t;

/* Registra il punto d'ingresso e alloca il buffer Asyncify (lo stack non
 * esiste su wasm); libera il buffer con `gmb_ctx_wasm_destroy`. */
void gmb_ctx_make(gmb_ctx_t* ctx, void (*fn)(void), char* stack, size_t sz);
void gmb_ctx_wasm_destroy(gmb_ctx_t* ctx);

/* Parcheggia il task corrente: in esecuzione normale inizia un unwind verso il
 * pump; durante il REWIND (replay dello stesso park) ferma il rewind e torna.
 * Chiamata da gmb_block/gmb_yield/gmb_yield_ticks/gmb_task_exit. */
void gmb_ctx_wasm_park(gmb_ctx_t* ctx);

/* Pump single-thread: esegue i task uno alla volta, gestendo park e riprese
 * con Asyncify. È il "root" non instrumentato dello srotolamento. */
void gmb_ctx_wasm_run(void (*main_entry)(void*));

/* Fail-loud dei percorsi NON portabili (commutazione diretta task→task dei
 * generatori): termina con GMB_CTX_WASM_EXIT e un messaggio esplicito. */
void gmb_ctx_switch(gmb_ctx_t* from, gmb_ctx_t* to);
void gmb_ctx_wasm_fatal(const char* what);

#endif /* GMB_CTX_WASM_H */
