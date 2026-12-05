/* ============================================================================
 * gmb_opaque_cover_selfcheck.c — skip dei controlli coperti da riempimento opaco.
 *
 * Verifica il contratto di `gmb_form.c` (copertura opaca): un controllo interamente
 * coperto da un riempimento opaco più in alto viene saltato, e il risultato a
 * schermo è IDENTICO a quello ottenuto disegnandolo (stessi pixel, stesso hash).
 *
 *  1. EQUIVALENZA — stessa scena (controllo coperto + copritore opaco) disegnata
 *     con skip ATTIVO e DISATTIVO: pixel e hash identici.
 *  2. SKIP CHE SCATTA — controllo interamente coperto: con skip attivo il
 *     contatore dei saltati è >= 1.
 *  3. SKIP CHE NON SCATTA — controllo con ombra che esce dal rect: anche se la
 *     base è coperta, l'ombra fuoriesce, quindi NON viene saltato (contatore 0)
 *     e i pixel restano identici.
 *
 * Eseguito da: ctest -R gmb_opaque_cover_selfcheck (SDL_VIDEODRIVER=dummy).
 * ============================================================================ */
#include "gmb_runtime.h"
#include "gmb_graphics.h"
#include "gmb_form.h"
#include "gmb_tui_widgets.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SCREEN_W 320
#define SCREEN_H 200
#define MAX_PX (SCREEN_W * SCREEN_H)

static uint32_t g_on[MAX_PX], g_off[MAX_PX];
static int g_npx = 0;
static int g_checks = 0;
static int g_fails = 0;

/* Dichiarazione runtime non presente negli header usati qui. */
extern void gmb_form_invalidate_all(void);

static void check(int cond, const char* what)
{
    g_checks++;
    if (!cond) { printf("FAIL: %s\n", what); g_fails++; }
}

static void render_frame(void)
{
    extern void gmb_tui_mark_dirty(void);
    gmb_tui_mark_dirty();
    gmb_form_invalidate_all();
    gmb_form_render_if_dirty();
}

static int grab(uint32_t* out)
{
    int w = 0, h = 0;
    const uint32_t* px = gmb_gfx_visible_pixels(&w, &h);
    size_t n = (size_t)w * (size_t)h;
    if (n > MAX_PX) n = MAX_PX;
    memcpy(out, px, n * sizeof(uint32_t));
    g_npx = (int)n;
    return (int)n;
}

static int same_px(const uint32_t* a, const uint32_t* b, int n)
{
    for (int i = 0; i < n; i++) if (a[i] != b[i]) return 0;
    return 1;
}

static uint64_t hash_px(const uint32_t* px, int n)
{
    uint64_t h = 1469598103934665603ull;
    for (int i = 0; i < n; i++) { h ^= px[i]; h *= 1099511628211ull; }
    return h;
}

/* Scena 1: controllo interamente coperto da un riempimento opaco. */
static void build_covered(void)
{
    gmb_form_reset();
    gmb_form_opaque_cover_reset_stats();
    gmb_form_add_progress_v(20, 20, 80, 50.0);
    gmb_form_add_button_css(10, 10, 120, 50, "", NULL, "flat bg=#FF3333");
}

/* Scena 2: controllo con ombra che esce dal rect (non deve essere saltato). */
static void build_shadow(void)
{
    gmb_form_reset();
    gmb_form_opaque_cover_reset_stats();
    gmb_form_add_button_css(20, 20, 60, 30, "X", NULL, "shadow=3,3");
    gmb_form_add_button_css(18, 18, 64, 34, "", NULL, "flat bg=#3333FF");
}

int main(void)
{
    setenv("SDL_VIDEODRIVER", "dummy", 1);
    gmb_gfx_init();
    gmb_gfx_screen(12, SCREEN_W, SCREEN_H, 32);
    gmb_ui_set_theme_name("turbovision");

    /* ---- Scena 1: coperto (skip scatta) ---- */
    gmb_form_set_opaque_cover_skip(1);
    build_covered();
    render_frame();
    int n_on = grab(g_on);
    uint64_t h_on = hash_px(g_on, n_on);
    int skipped_on = gmb_form_opaque_cover_skipped();

    gmb_form_set_opaque_cover_skip(0);
    build_covered();
    render_frame();
    int n_off = grab(g_off);
    uint64_t h_off = hash_px(g_off, n_off);

    check(n_on == n_off, "coperto: stesso numero di pixel");
    check(same_px(g_on, g_off, n_on), "coperto: pixel identici con/senza skip");
    check(h_on == h_off, "coperto: hash identico con/senza skip");
    check(skipped_on >= 1, "coperto: lo skip scatta davvero (>=1 saltato)");

    /* ---- Scena 2: ombra che esce (skip NON scatta) ---- */
    gmb_form_set_opaque_cover_skip(1);
    build_shadow();
    render_frame();
    int ns_on = grab(g_on);
    uint64_t hs_on = hash_px(g_on, ns_on);
    int skipped_shadow = gmb_form_opaque_cover_skipped();

    gmb_form_set_opaque_cover_skip(0);
    build_shadow();
    render_frame();
    int ns_off = grab(g_off);
    uint64_t hs_off = hash_px(g_off, ns_off);

    check(ns_on == ns_off, "ombra: stesso numero di pixel");
    check(same_px(g_on, g_off, ns_on), "ombra: pixel identici con/senza skip");
    check(hs_on == hs_off, "ombra: hash identico con/senza skip");
    check(skipped_shadow == 0, "ombra: lo skip NON scatta (ombra fuori dal rect)");

    /* ripristina lo stato di default */
    gmb_form_set_opaque_cover_skip(1);

    printf("%s: %d controlli, %d falliti\n", g_fails ? "FAIL" : "OK", g_checks, g_fails);
    return g_fails ? 1 : 0;
}
