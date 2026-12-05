/* ============================================================================
 * gmb_ui_hover_states_selfcheck.c — riposo / hover / pressed sui preset di tema.
 *
 * Disegna un CHIP (`gmb_form_draw_chip`) e un WIDGET pixel (`gmb_px_draw_ex`,
 * kind PROGRESS a valore 0, cioè solo la traccia) nei tre stati del puntatore per
 * OGNI preset di tema e verifica due contratti:
 *
 *  1. STATI DISTINTI — riposo, hover e press devono dare immagini diverse, e la
 *     differenza deve stare sulla SUPERFICIE (>= S_MIN_DIFF pixel), non su un
 *     pixel di antialias: è la regressione qbasic, dove il preset mappa hover e
 *     press sullo STESSO colore (008080) e senza la derivazione in state_fill
 *     (gmb_form.c) i due stati erano indistinguibili a schermo. Vale sia per il
 *     chip (path keybar/button) sia per il widget (path draw_ex).
 *
 *  2. RIPOSO INVARIATO — il riposo non deve dipendere dai colori di hover/press
 *     e deve usare il fill dichiarato dal tema:
 *       a) la traccia del widget contiene il fill del tema (`style.fill`), quindi
 *          il riposo è la superficie del tema e non una tinta derivata;
 *       b) cambiando SOLO i colori di hover/press del tema (`active_bg`,
 *          `title_focus`) la scena a riposo resta identica al pixel: la
 *          derivazione tocca esclusivamente lo stato, mai il riposo.
 *
 * Nessuna golden: (2b) è un A/B sullo stesso codice e (2a) confronta con il fill
 * che il tema espone in `gmb_widget_style_current()`, quindi il test non si rompe
 * per un font o un antialias diverso né per una modifica legittima del tema.
 *
 * Eseguito da: ctest -R gmb_ui_hover_states_selfcheck (SDL_VIDEODRIVER=dummy).
 * ============================================================================ */
#include "gmb_graphics.h"
#include "gmb_tui_widgets.h"
#include "gmb_form.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define CHIP_X 20
#define CHIP_Y 24
#define CHIP_W 160
#define CHIP_H 32
#define WID_X  20
#define WID_Y  100
#define WID_W  200
#define WID_H  18

/* Una differenza più piccola di questa sono bordi/antialias, non superficie. */
#define S_MIN_DIFF 100

#define S_MAX_PX (320 * 200)

static int g_checks = 0;
static int g_fails = 0;
static size_t g_npx = 0;                                  /* pixel dell'ultimo draw */
static uint32_t g_a[S_MAX_PX], g_b[S_MAX_PX], g_c[S_MAX_PX];   /* riposo/hover/press */

static void check(int cond, const char* theme, const char* what)
{
    g_checks++;
    if (!cond) { printf("FAIL [%s]: %s\n", theme, what); g_fails++; }
}

/* Preset canonici di gmb_theme_named() (gmb_tui_theme.c): uno per famiglia. */
static const char* const k_themes[] = {
    "turbovision", "clipper", "qbasic", "vb6",
    "midnight", "nord", "dracula", "monokai", "solarized",
    "retrogreen", "amber", "light",
    "soft", "neon", "glass"
};

static uint64_t hash_px(const uint32_t* px, size_t n)
{
    uint64_t hsh = 1469598103934665603ull;   /* FNV-1a */
    for (size_t i = 0; i < n; i++) { hsh ^= px[i]; hsh *= 1099511628211ull; }
    return hsh;
}

/* Pixel in cui due schermate differiscono (equality vera, non solo hash). */
static int diff_px(const uint32_t* a, const uint32_t* b)
{
    int n = 0;
    for (size_t i = 0; i < g_npx; i++) if (a[i] != b[i]) n++;
    return n;
}

/* Quanti pixel hanno esattamente questa tinta (RGB): la superficie a riposo. */
static int count_rgb(const uint32_t* px, uint32_t rgb)
{
    int n = 0;
    for (size_t i = 0; i < g_npx; i++) if ((px[i] & 0xFFFFFFu) == (rgb & 0xFFFFFFu)) n++;
    return n;
}

/* Disegna e fotografa lo schermo in `out` (può essere NULL). */
static uint64_t grab(uint32_t* out)
{
    int w = 0, h = 0;
    const uint32_t* px = gmb_gfx_visible_pixels(&w, &h);
    g_npx = (size_t)w * h;
    if (g_npx > S_MAX_PX) g_npx = S_MAX_PX;
    if (out) memcpy(out, px, g_npx * sizeof(uint32_t));
    return hash_px(px, g_npx);
}

static uint64_t chip_state(int state, uint32_t* out)
{
    gmb_gfx_cls(0xFF000000);
    gmb_form_draw_chip(CHIP_X, CHIP_Y, CHIP_W, CHIP_H, "OK", state);
    return grab(out);
}

/* Progress a valore 0: solo la TRACCIA, quindi tutta la superficie del widget è
 * il fill dello stato (nessun riempimento accent da distinguere). */
static uint64_t widget_state(int hovered, int pressed, uint32_t* out)
{
    gmb_gfx_cls(0xFF000000);
    gmb_px_draw_ex(GMB_PX_PROGRESS, WID_X, WID_Y, WID_W, WID_H,
                   "", NULL, 0, 0.0, 0.0, 100.0, NULL, 0, NULL, 0,
                   hovered, pressed);
    return grab(out);
}

/* I tre stati devono differire fra loro, e di una superficie vera. */
static void check_states(const char* name, const char* what)
{
    char msg[128];
    snprintf(msg, sizeof(msg), "%s: hover diverso dal riposo", what);
    check(diff_px(g_a, g_b) >= S_MIN_DIFF, name, msg);
    snprintf(msg, sizeof(msg), "%s: press diverso dal riposo", what);
    check(diff_px(g_a, g_c) >= S_MIN_DIFF, name, msg);
    snprintf(msg, sizeof(msg), "%s: hover e press distinti fra loro", what);
    check(diff_px(g_b, g_c) >= S_MIN_DIFF, name, msg);
}

int main(void)
{
    gmb_gfx_init();
    gmb_gfx_screen(12, 320, 200, 32);

    for (unsigned t = 0; t < sizeof(k_themes) / sizeof(k_themes[0]); t++)
    {
        const char* name = k_themes[t];
        gmb_ui_set_theme_name(name);
        check(strcmp(gmb_ui_theme_name(), name) == 0, name, "preset selezionato");

        /* ---- 1. stati distinti: chip ---- */
        uint64_t cr = chip_state(0, g_a);
        uint64_t ch = chip_state(1, g_b);
        uint64_t cp = chip_state(2, g_c);
        check(cr != ch && cr != cp && ch != cp, name, "chip: tre immagini diverse");
        check_states(name, "chip");

        /* ---- 1. stati distinti: widget ---- */
        uint64_t wr = widget_state(0, 0, g_a);
        uint64_t wh = widget_state(1, 0, g_b);
        uint64_t wp = widget_state(0, 1, g_c);
        check(wr != wh && wr != wp && wh != wp, name, "widget: tre immagini diverse");
        check_states(name, "widget");

        /* ---- 2a. riposo = fill del tema, non una tinta derivata ---- */
        gmb_widget_style_t s = gmb_widget_style_current();
        widget_state(0, 0, g_a);
        check(count_rgb(g_a, s.fill) > 200, name,
              "riposo: la superficie e' il fill dichiarato dal tema");

        /* ---- 2b. riposo indipendente dai colori di hover/press ---- */
        uint64_t cr2 = chip_state(0, g_a);          /* riferimento: chip a riposo */
        uint64_t wr2 = widget_state(0, 0, g_b);     /* riferimento: widget a riposo */
        gmb_theme_t pert = gmb_ui_theme();
        pert.active_bg   = crgb(255, 0, 255);
        pert.title_focus = crgb(0, 255, 255);
        gmb_ui_set_theme(&pert);
        check(chip_state(0, g_c) == cr2 && diff_px(g_c, g_a) == 0, name,
              "riposo invariato al variare dei colori hover/press (chip)");
        check(widget_state(0, 0, g_c) == wr2 && diff_px(g_c, g_b) == 0, name,
              "riposo invariato al variare dei colori hover/press (widget)");
        gmb_ui_set_theme_name(name);   /* ripristina il preset canonico */
    }

    /* Il caso che ha generato il test: qbasic, hover e press sullo stesso colore. */
    gmb_ui_set_theme_name("qbasic");
    chip_state(0, g_a); chip_state(1, g_b); chip_state(2, g_c);
    check(diff_px(g_b, g_c) >= S_MIN_DIFF, "qbasic", "chip: hover e press distinti");
    widget_state(0, 0, g_a); widget_state(1, 0, g_b); widget_state(0, 1, g_c);
    check(diff_px(g_b, g_c) >= S_MIN_DIFF, "qbasic", "widget: hover e press distinti");

    printf("%s: %d controlli, %d falliti\n", g_fails ? "FAIL" : "OK", g_checks, g_fails);
    return g_fails ? 1 : 0;
}
