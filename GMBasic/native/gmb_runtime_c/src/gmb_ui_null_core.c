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
#include "gmb_tui_widgets.h"  /* gmb_window_kind_t (gmb_base_window_set_kind) */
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

/* ── Facce UI/GRAFICA che `gmb_graphics.c` referenzia nella tabella iface ──────
 * F12 passo A: il sottosistema gmb_graphics e' nel profilo, quindi il suo blocco
 * `.surface_autoattach/.winstmt_render_all/.browse_draw_px/.init` referenzia i moduli
 * TUI/UI, che restano fuori. Qui stanno i simboli con la semantica vera del profilo:
 * nessuna superficie a celle da agganciare, nessuna finestra TUI da ridisegnare,
 * registry dei renderer PIXEL vuoto (stato documentato in gmb_px_renderer.h:
 * "in headless il registry è vuoto → nessun renderer pixel"). Non sono stub di
 * funzioni mancanti: sono le facce che in questo profilo NON hanno lavoro da fare,
 * e il present le chiama solo dai percorsi TUI, che qui non esistono. */
/* Nel profilo canvas (`-DGMB_UI_WASM_CANVAS`) le tre facce sotto hanno la
 * definizione vera in `gmb_ui_wasm_canvas.c` (present + quit); qui restano le
 * facce headless: due definizioni forti nello stesso archivio non linkerebbero. */
#if !defined(GMB_UI_WASM_CANVAS)
int gmb_gfx_present_should_quit(void) { return 0; }   /* nessuna finestra: mai quit */
#endif
void gmb_tui_refresh_window(void) { }
void gmb_winstmt_render_all(void) { }
void gmb_px_renderers_install(void) { }               /* registry vuoto: nessun widget TUI */
void gmb_px_browse_draw(void* browse, void* buffer) { (void)browse; (void)buffer; }
void gmb_surface_autoattach(gmb_screen_buffer_t* buffer) { (void)buffer; }
/* Finestra base della TUI (`gmb_tui_control.c`) e invalidazione del form (`gmb_form.c`):
 * li chiamano `gmb_graphics.c` (sync_base_window) e `gmb_color_filter.c` (cambio filtro
 * colore). In questo profilo non c'è né albero di finestre TUI né registro di form, quindi
 * non c'è niente da aggiornare; il prossimo present ricompone comunque il framebuffer. */
void gmb_base_window_set_kind(gmb_window_kind_t kind) { (void)kind; }
void gmb_form_invalidate_all(void) { }
/* Form: in questo profilo non c'è registro di controlli né disegno di form. */
int  gmb_form_active(void) { return 0; }
int  gmb_form_in_form_draw(void) { return 0; }
/* Pompaggio eventi UI (`DOEVENTS`/`WINDOW PUMP`, emessi come gmb_ui_frame): la definizione
 * vera è in `gmb_tui_controls_add.c` e alterna form PIXEL (SDL) e frame TUI. In questo
 * profilo non esiste né finestra né registro controlli né coda tasti: non c'è alcun frame
 * da pompare. È la semantica HEADLESS dichiarata, non uno stub di un lavoro mancante: il
 * GPM e lo scheduler restano attivi per conto loro e `ms` non ha nulla da far scadere.
 * Nel profilo canvas (`GMB_UI_WASM_CANVAS`) la definizione vera è in
 * `gmb_ui_wasm_canvas.c`: chiude il frame presentando la pagina. */
#if !defined(GMB_UI_WASM_CANVAS)
void gmb_ui_frame(int ms) { (void)ms; }
#endif

#else
/* Fuori da wasm: nessun simbolo (le definizioni vere sono in gmb_tui.c,
 * gmb_tui_clipper.c e gmb_ui_gfx.c). Il typedef evita la TU vuota. */
typedef int gmb_ui_null_core_unused_t;
#endif
