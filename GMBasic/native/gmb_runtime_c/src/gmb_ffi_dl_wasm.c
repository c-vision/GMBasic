/* ============================================================================
 * gmb_ffi_dl_wasm.c — "loader" FFI del profilo wasm32-wasi (F6 del piano
 * `Piani/(open) - C99Native-Wasm32-Wasi-e-Gamba-GPM.md`).
 *
 * PERCHÉ ESISTE. Su wasm non c'è `dlopen`: la gamba usa una tabella statica
 * `nome → puntatore` generata DAL C EMESSO (`tools/sh/wasm_ffi_thunk_gen.sh`,
 * F6bis). Le tre funzioni che il C emesso chiama (`gmb_ffi_dl_open`,
 * `gmb_ffi_dl_sym`, `gmb_ffi_dl_set_quiet`) non possono quindi vivere in
 * `src/gmb_ffi_dl.c` (che include <dlfcn.h>): prima le definiva il file di stub
 * dello strumento di test. Ora sono QUI, cioè nel profilo: lo strumento linka,
 * non decide più il comportamento del runtime.
 *
 * SEMANTICA — fail-loud, nessuno stub silenzioso:
 *  - `open` non ha nulla da aprire: ritorna un SENTINELLA non-NULL, così il C
 *    emesso non prende il ramo «libreria non trovata» (errore 53). La lib è
 *    già dentro il modulo, per costruzione.
 *  - `sym` interroga la tabella. Se il simbolo NON c'è ritorna NULL e il C
 *    emesso solleva `gmb_raise_error(5, "[FFI] simbolo '...' non trovato in
 *    '...'")`: sulla gamba wasm F4a lo trasforma in uscita con codice 5 e il
 *    testo canonico. Qui non si stampa nulla (rumore su stderr = output del
 *    MiniTest) e non si inventa un puntatore: un simbolo assente è un errore.
 *    NB: di norma un simbolo assente fallisce già al LINK (il thunk chiama la
 *    funzione vera), quindi questo ramo è la rete di sicurezza, non il caso
 *    comune.
 *  - `set_quiet`/`preload` sono no-op: non esiste un loader da zittire né lib
 *    da pre-caricare. Restano definite perché i call site sono gli stessi.
 * ========================================================================== */
#if defined(__wasm32__)

#include <stddef.h>
#include "gmb_runtime.h"

/* Fornita da `ffimap.c`, generato dal C emesso (F6bis). */
void* gmb_ffimap_lookup(const char* name);

/* Sentinella: «la libreria è presente», non un handle di dlopen. */
#define GMB_FFI_WASM_LIB ((void*)1)

void* gmb_ffi_dl_open(const char* path) {
    (void)path;               /* il nome resta nel C emesso solo come metadato */
    return GMB_FFI_WASM_LIB;
}

void* gmb_ffi_dl_sym(void* lib, const char* name) {
    (void)lib;
    return name ? gmb_ffimap_lookup(name) : NULL;
}

void gmb_ffi_dl_set_quiet(int quiet) { (void)quiet; }

void gmb_ffi_dl_preload(const char* abs_path) { (void)abs_path; }

#else
/* Fuori da wasm le definizioni vere sono in src/gmb_ffi_dl.c: qui nessun simbolo
 * (il typedef evita la TU vuota, che ISO C vieta). */
typedef int gmb_ffi_dl_wasm_unused_t;
#endif
