/* ============================================================================
 * gmb_ui_wasm_canvas.c — PRESENTAZIONE su canvas del profilo wasm32-wasi
 * (F12 del piano `Piani/(open) - C99Native-Wasm32-Wasi-e-Gamba-GPM.md`, passo B).
 *
 * PERCHÉ ESISTE. Nel profilo wasm il disegno 2D e' gia' completo e verificato:
 * `gmb_graphics*` rasterizza in una pagina software (`g_gfx.pages[]`, RGBA32 in
 * formato 0xAARRGGBB) e `gmb_ui_wasm_text.c` ci scrive il testo a celle. Manca
 * solo l'ULTIMO passo: portare quella pagina su uno schermo. Sul nativo lo fa
 * `gmb_gfx_present_sdl.c` (SDL), che qui non esiste; in headless lo fa
 * `gmb_ui_null.c` con un warning. Nel browser lo fa questo file: chiama un
 * import (`gmbui.present`) che il glue JS realizza sul canvas 2D.
 *
 * DOVE STA IL CONFINE. Questo file NON disegna: la pagina e' la verita' del
 * programma (GRAPHICS.POINT/IMAGEGET leggono i colori originali) e qui si copia
 * uno stato gia' calcolato. Nessuna primitiva duplicata, nessuna traduzione di
 * coordinate: `w`/`h` sono quelli della pagina, il puntatore e' la sua riga 0.
 *
 * CHI LO COMPILA. Solo con `-DGMB_UI_WASM_CANVAS` (modalita' `--ui canvas` di
 * `tools/sh/wasm_probe.sh`). Il profilo headless resta senza import `gmbui`:
 * un `.wasm` testo continua a girare con il solo WASI, che e' il contratto di
 * `tools/sh/wasm_run.mjs` e dei gate.
 *
 * COSA NON C'E' (dichiarato, non simulato). Input e ritmo dei frame: un Worker
 * dentro una chiamata wasm sincrona non processa il proprio message loop, quindi
 * i tasti del DOM non possono entrare e `gmb_ui_frame` non puo' dormire senza
 * congelare la pagina. Serve la pompa GPM asincrona (sospensione Asyncify al
 * confine del modulo), che e' il passo successivo dichiarato nel piano. Qui
 * `gmb_ui_frame` PRESENTA e ritorna: il frame c'e', il ritmo no.
 * ========================================================================== */
#if defined(__wasm32__) && defined(GMB_UI_WASM_CANVAS)

#include "gmb_graphics.h"
#include "gmb_graphics_internal.h"
#include "gmb_clock.h"

#include <stdint.h>

/* --- Import: il canvas del browser ----------------------------------------
 * `px` e' la riga 0 della pagina (w*h uint32, 0xAARRGGBB), `w`/`h` le sue
 * dimensioni NATIVE. Il glue JS legge la memoria lineare (il modulo esporta
 * `memory`) e dipinge; nessun valore di ritorno: il present non puo' fallire il
 * programma (un canvas assente e' un problema della pagina, non del BASIC). */
__attribute__((import_module("gmbui"), import_name("present")))
void gmb_wasm_canvas_present(const void* px, int w, int h);

/* La pagina ha chiesto la chiusura (bottone Stop della UI). */
__attribute__((import_module("gmbui"), import_name("should_quit")))
int gmb_wasm_canvas_should_quit(void);

/* Ritmo del present da `present_tick` (PRINT/console): 60 fps. `gmb_ui_frame`
 * (DOEVENTS) invece presenta SEMPRE — e' il confine di frame dichiarato dal
 * programma, non un effetto collaterale di una stampa. */
#define GMB_WASM_PRESENT_MIN_NS (1000000000LL / 60)

static int64_t g_wasm_last_ns;   /* 0 = nessun frame ancora presentato */

/* La pagina che si VEDE: `visible_page` (SCREENSET), con l'attiva come ripiego
 * quando la visibile non e' allocata — stessa regola di `gmb_gfx_save_screen_png`. */
static gmb_gfx_page_t* wasm_visible_page(void)
{
    int vi = g_gfx.visible_page;
    if (vi < 0 || vi >= GMB_GFX_MAX_PAGES || !g_gfx.pages[vi].in_use) vi = g_gfx.active_page;
    if (vi < 0 || vi >= GMB_GFX_MAX_PAGES) return NULL;
    gmb_gfx_page_t* p = &g_gfx.pages[vi];
    return (p->in_use && p->pixels && p->w > 0 && p->h > 0) ? p : NULL;
}

static void wasm_canvas_present(int force)
{
    if (!g_gfx.screen_on) return;          /* SCREEN 0: nessuna pagina da mostrare */
    gmb_gfx_page_t* p = wasm_visible_page();
    if (!p) return;
    int64_t now = gmb_clock_now_ns();
    if (!force && g_wasm_last_ns) {
        int64_t d = now - g_wasm_last_ns;
        if (d >= 0 && d < GMB_WASM_PRESENT_MIN_NS) return;
    }
    g_wasm_last_ns = now;
    gmb_wasm_canvas_present(p->pixels, p->w, p->h);
}

/* --- Facce della tabella UI che nel profilo hanno questa definizione -------
 * Sono le stesse tre che `gmb_ui_null.c` / `gmb_ui_null_core.c` forniscono in
 * headless: li' sono protette da `#if !defined(GMB_UI_WASM_CANVAS)`, quindi non
 * esistono due definizioni forti nello stesso archivio. */
void gmb_gfx_present_tick(void) { wasm_canvas_present(0); }

/* DOEVENTS / WINDOW PUMP: chiude il frame. Nel browser non c'e' nulla da
 * pompare (e nessun modo di dormire senza congelare la pagina): si presenta. */
void gmb_ui_frame(int ms) { (void)ms; wasm_canvas_present(1); }

int gmb_gfx_present_should_quit(void) { return gmb_wasm_canvas_should_quit(); }

#else
/* Fuori dal profilo canvas la TU e' vuota: il typedef evita la TU vuota, che
 * ISO C vieta (stessa convenzione degli altri file `__wasm32__` del runtime). */
typedef int gmb_ui_wasm_canvas_unused_t;
#endif
