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
 * COSA C'E' E COSA NO. Il present e' qui; l'INPUT (F12 passo B2) sta in
 * `gmb_gfx_input.c` (`gmb_gfx_host_input_pump`), perche' li' vivono le FIFO che
 * il drenaggio deve poter riempire senza perderne il conto. L'AUDIO (F12 passo D)
 * e' una pompa chiamata qui a ogni confine di frame e vive in
 * `gmb_audio_wasm.c`: rende il tempo trascorso con `gmb_synth_render` e lo
 * consegna alla pagina con l'import `gmbau.push`. Il RITMO non e' una
 * pompa asincrona: `DOEVENTS` chiude il frame e `SLEEP` dorme davvero (lo shim
 * WASI usa `Atomics.wait` quando la pagina e' cross-origin isolated), quindi il
 * programma decide il proprio passo senza congelare la UI.
 * ========================================================================== */
#if defined(__wasm32__) && defined(GMB_UI_WASM_CANVAS)

#include "gmb_graphics.h"
#include "gmb_graphics_internal.h"
#include "gmb_gfx_input.h"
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

/* AUDIO (F12 passo D): la pompa vive in `gmb_audio_wasm.c` (stessa condizione di
 * compilazione) e va chiamata a OGNI confine di frame, prima di ogni uscita
 * anticipata del present: un programma che suona senza grafica (`SCREEN 0`) ha
 * comunque bisogno che il tempo trascorso diventi PCM. */
extern void gmb_audio_wasm_pump(void);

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
void gmb_gfx_present_tick(void) { gmb_audio_wasm_pump(); wasm_canvas_present(0); }

/* DOEVENTS / WINDOW PUMP: chiude il frame. Nel browser non c'e' nulla da
 * pompare nel senso di un message loop (il wasm gira sincrono nel Worker), ma
 * il confine di frame e' il punto in cui gli eventi dell'host entrano nelle
 * FIFO: cosi' anche lo STATO (MOUSE.X/Y, tasti premuti) e' fresco a ogni frame,
 * come fa la pump SDL che gira di continuo. Il ritmo lo da' il clock a passo
 * fisso (`gmb_form_frame`), che con VIDEO_REAL=1 parcheggia fino al confine.
 *
 * Come nel pump nativo (`gmb_tui_controls_add.c`): in grafica si pompa il form
 * (`gmb_form_frame`), si drenano i tasti verso i controlli, si sincronizzano i
 * binding e si ridisegna solo se sporco; in modalita' testo si pompa il frame
 * TUI. Il present e' sempre quello del canvas. */
void gmb_ui_frame(int ms)
{
    gmb_audio_wasm_pump();
    gmb_gfx_host_input_pump();
    if (g_gfx.screen_on)
    {
        extern void gmb_form_frame(int frame_ms);
        extern void gmb_tui_process_pending_keys(void);
        extern void gmb_tui_sync_bindings(void);
        extern void gmb_form_render_if_dirty(void);
        extern int  gmb_form_active(void);
        extern void gmb_form_draw_overlays(void);
        gmb_form_frame(ms);
        gmb_tui_process_pending_keys();
        gmb_tui_sync_bindings();
        gmb_form_render_if_dirty();
        if (gmb_form_active()) gmb_form_draw_overlays();
    }
    else
    {
        extern int gmb_tui_controls_frame(int frame_ms);
        (void)gmb_tui_controls_frame(ms);
    }
    wasm_canvas_present(1);
}

/* Nel profilo canvas il video E' REALE: c'e' una pagina visibile e una tastiera
 * (il DOM). E' lo stesso criterio con cui il nativo distingue una finestra da
 * "dummy": con 1, `INKEY`/`WAITKEY` leggono la coda e ATTENDONO il timeout invece
 * di restituire subito ESC (comportamento headless), e `DOEVENTS` puo' cadenzare
 * il frame col clock a passo fisso. Con 0 l'input del browser non sarebbe mai
 * raggiungibile, perche' il programma non si fermerebbe ad aspettarlo. */
int gmb_gfx_present_video_is_real(void) { return 1; }

/* `gmb_tui_present_gfx` e' l'unico present che la semantica CONDIVISA conosce:
 * `gmb_gfx_present_frame` (chiude ogni corpo TICK) e `gmb_tui_screen_flush`
 * (flush periodico della TUI) la chiamano tutti e due, e sul nativo e' lei che
 * fa `present_start` + compone i layer. Nel profilo wasm il present e' gia'
 * qui: se la lasciassimo al no-op di `gmb_ui_null.c`, un gioco TICK non
 * mostrerebbe MAI un frame (misurato: PacMan `frames=0` pur stampando lo
 * score). Quindi la faccia e' la stessa di `gmb_ui_frame`: drena l'input
 * dell'host (stato fresco per INKEY del prossimo tick) e presenta la pagina
 * visibile a ogni confine di frame. Il ritmo lo danno i chiamanti (`gmb_tick_pace`
 * per TICK, `gmb_form_frame` per DOEVENTS), non un timer qui. */
void gmb_tui_present_gfx(void)
{
    gmb_audio_wasm_pump();
    gmb_gfx_host_input_pump();
    if (g_gfx.screen_on)
    {
        extern void gmb_form_render_if_dirty(void);
        extern int  gmb_form_active(void);
        extern void gmb_form_draw_overlays(void);
        gmb_form_render_if_dirty();
        if (gmb_form_active()) gmb_form_draw_overlays();
    }
    wasm_canvas_present(1);
}

int gmb_gfx_present_should_quit(void) { return gmb_wasm_canvas_should_quit(); }

#else
/* Fuori dal profilo canvas la TU e' vuota: il typedef evita la TU vuota, che
 * ISO C vieta (stessa convenzione degli altri file `__wasm32__` del runtime). */
typedef int gmb_ui_wasm_canvas_unused_t;
#endif
