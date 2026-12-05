/* ============================================================================
 * gmb_ui_null_core.c — facce UI che il CORE referenzia ma che il profilo wasm
 * non ha (F5 del piano `Piani/(open) - C99Native-Wasm32-Wasi-e-Gamba-GPM.md`).
 *
 * PERCHÉ NON IN gmb_ui_null.c. `gmb_ui_null.c` esiste già ed è il no-op della
 * variante MINIMA nativa; i tre simboli qui sotto NON sono lì perché su nativo
 * hanno una definizione vera (`gmb_tui.c`, `gmb_tui_clipper.c`, `gmb_ui_gfx.c`)
 * e due definizioni forti nello stesso archivio romperebbero il link. Questo file
 * entra SOLO nel profilo wasm: tutto il contenuto è sotto `__wasm32__`, quindi
 * sui RID nativi è una translation unit vuota (il typedef finale evita la TU
 * vuota, che ISO C vieta).
 *
 * `gmb_ui_gfx` NON è qui: è una tabella dati del CORE (`src/gmb_ui_gfx.c`, vuota
 * finché il modulo UI non la installa) esclusa dal profilo wasm solo per il nome
 * `gmb_ui_*`. Si compila per wasm in `WASM_EXTRA` di `tools/sh/wasm_probe.sh`:
 * è la definizione vera, non un surrogato.
 * ========================================================================== */
#if defined(__wasm32__)

#include <stdio.h>
#include <stddef.h>
#include "gmb_tui.h"          /* gmb_screen_buffer_t, gmb_screen_new, gmb_render_screen */
#include "gmb_tui_clipper.h"  /* gmb_clipper_state_t, gmb_clipper_global_state */

/* ── ClipperGlobal ────────────────────────────────────────────────────────────
 * Lo stato globale esiste (i chiamanti del core lo dereferenziano), ma qui NON
 * c'è una console TUI: il buffer è uno screen 80x24 reale, così ogni percorso
 * che scrive nel buffer resta sicuro, e la resa a terminale passa da
 * `gmb_render_screen` qui sotto, che non produce frame. */
static gmb_clipper_state_t g_wasm_clipper_state;

gmb_clipper_state_t* gmb_clipper_global_state(void) {
    if (!g_wasm_clipper_state.buffer) {
        g_wasm_clipper_state.buffer = gmb_screen_new(80, 24);
    }
    return &g_wasm_clipper_state;
}

/* ── Renderer testuale ────────────────────────────────────────────────────────
 * Nessuna pagina a celle su questo profilo: non si rende nulla e si dice una
 * volta sola che il frame è stato scartato. L'avviso sta QUI e non nell'accessor
 * di stato: un programma che fa solo PRINT non passa da questa funzione, quindi
 * non si sporca l'output (e il confronto con l'oracolo) dei programmi che non
 * usano SCREEN/TEXTMODE. */
size_t gmb_render_screen(const gmb_screen_buffer_t* b, char* out, size_t out_cap) {
    static int warned;
    (void)b;
    if (out && out_cap) out[0] = 0;
    if (!warned) {
        warned = 1;
        fprintf(stderr, "[ui] wasm32-wasi: nessuna pagina a celle in questo profilo"
                        " (SCREEN/TEXTMODE non rende; prima chiamata: gmb_render_screen).\n");
    }
    return 0;
}

#else
/* Fuori da wasm: nessun simbolo (le definizioni vere sono in gmb_tui.c,
 * gmb_tui_clipper.c e gmb_ui_gfx.c). Il typedef evita la TU vuota. */
typedef int gmb_ui_null_core_unused_t;
#endif
