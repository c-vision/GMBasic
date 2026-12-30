/* ============================================================================
 * gmb_palette.c — registro palette condiviso: built-in (VGA16/VGA256/C64/...),
 * 21 named e palette custom registrate da SettingsLoader. Thread-safe.
 * ============================================================================ */
#include "gmb_color_palette.h"
#include "gmb_screen_config.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

typedef struct {
    char* name;
    unsigned char* rgb;
    int count;
} pal_entry_t;

static pthread_mutex_t g_pal_lock = PTHREAD_MUTEX_INITIALIZER;
static int g_pal_inited = 0;
static pal_entry_t* g_pals = NULL;
static int g_pal_n = 0, g_pal_cap = 0;

int gmb_color_palette_name_status(const char* name)
{
    if (!name) return 1;
    while (*name == ' ' || *name == '\t' || *name == '\r' || *name == '\n' || *name == '\v' || *name == '\f') name++;
    return *name == '\0' ? 2 : 0;
}

static int pal_set_unlocked(const char* name, const unsigned char* rgb, int count)
{
    if (gmb_color_palette_name_status(name) != 0 || count < 0) return 0;
    if (count > 0 && !rgb) return 0;
    int idx = -1;
    for (int i = 0; i < g_pal_n; i++)
        if (strcasecmp(g_pals[i].name, name) == 0) { idx = i; break; }
    unsigned char* copy = NULL;
    if (count > 0) {
        copy = (unsigned char*)malloc((size_t)count * 3);
        if (!copy) return 0;
        memcpy(copy, rgb, (size_t)count * 3);
    }
    if (idx >= 0) {
        free(g_pals[idx].rgb);
        g_pals[idx].rgb = copy;
        g_pals[idx].count = count;
        return 1;
    }
    if (g_pal_n >= g_pal_cap) {
        int nc = g_pal_cap ? g_pal_cap * 2 : 32;
        pal_entry_t* np = (pal_entry_t*)realloc(g_pals, (size_t)nc * sizeof(pal_entry_t));
        if (!np) { free(copy); return 0; }
        g_pals = np; g_pal_cap = nc;
    }
    char* nm = (char*)malloc(strlen(name) + 1);
    if (!nm) { free(copy); return 0; }
    memcpy(nm, name, strlen(name) + 1);
    g_pals[g_pal_n].name = nm;
    g_pals[g_pal_n].rgb = copy;
    g_pals[g_pal_n].count = count;
    g_pal_n++;
    return 1;
}

static void pal_init_unlocked(void)
{
    unsigned char flat[256 * 3];
    unsigned char p16[16][3];
    gmb_screen_palette_vga16(p16);
    memcpy(flat, p16, sizeof p16); pal_set_unlocked("VGA16", flat, 16);
    gmb_screen_palette_vga256((unsigned char (*)[3])flat);
    pal_set_unlocked("VGA256", flat, 256);
    gmb_screen_palette_c64(p16); memcpy(flat, p16, sizeof p16); pal_set_unlocked("C64", flat, 16);
    gmb_screen_palette_c64_crt(p16); memcpy(flat, p16, sizeof p16); pal_set_unlocked("C64CRT", flat, 16);
    gmb_screen_palette_c64_classic(p16); memcpy(flat, p16, sizeof p16); pal_set_unlocked("C64Classic", flat, 16);

    char names[64][32];
    int n = gmb_screen_palette_named_list(names, 64);
    for (int i = 0; i < n; i++) {
        if (gmb_screen_palette_named(names[i], p16)) {
            memcpy(flat, p16, sizeof p16);
            pal_set_unlocked(names[i], flat, 16);
        }
    }
}

static void pal_ensure_init(void)
{
    pthread_mutex_lock(&g_pal_lock);
    if (!g_pal_inited) { pal_init_unlocked(); g_pal_inited = 1; }
    pthread_mutex_unlock(&g_pal_lock);
}

int gmb_color_palette_register(const char* name, const unsigned char* rgb, int count)
{
    pal_ensure_init();
    pthread_mutex_lock(&g_pal_lock);
    int ok = pal_set_unlocked(name, rgb, count);
    pthread_mutex_unlock(&g_pal_lock);
    return ok;
}

int gmb_color_palette_count(const char* name)
{
    if (!name) return -1;
    pal_ensure_init();
    pthread_mutex_lock(&g_pal_lock);
    int n = -1;
    for (int i = 0; i < g_pal_n; i++)
        if (strcasecmp(g_pals[i].name, name) == 0) { n = g_pals[i].count; break; }
    pthread_mutex_unlock(&g_pal_lock);
    return n;
}

int gmb_color_palette_get(const char* name, unsigned char* out, int cap_colors)
{
    if (!name) return -1;
    pal_ensure_init();
    pthread_mutex_lock(&g_pal_lock);
    int n = -1;
    for (int i = 0; i < g_pal_n; i++) {
        if (strcasecmp(g_pals[i].name, name) == 0) {
            int c = g_pals[i].count;
            if (c > cap_colors) c = cap_colors;
            if (out && c > 0) memcpy(out, g_pals[i].rgb, (size_t)c * 3);
            n = c;
            break;
        }
    }
    pthread_mutex_unlock(&g_pal_lock);
    return n;
}

void gmb_color_palette_flatten_rows(const unsigned char* const* rows, const int* lens,
                                    int count, unsigned char* out)
{
    if (!out || count <= 0) return;
    for (int i = 0; i < count; i++) {
        size_t off = (size_t)i * 3;
        out[off] = out[off + 1] = out[off + 2] = 0;
        const unsigned char* c = rows ? rows[i] : NULL;
        int len = lens ? lens[i] : 0;
        if (!c || len <= 0) continue;
        out[off] = c[0];
        if (len > 1) out[off + 1] = c[1];
        if (len > 2) out[off + 2] = c[2];
    }
}

char* gmb_color_palette_error_text(int kind, const char* name)
{
    if (kind == 2 || kind == 3) {
        const char* pn = name ? name : "";
        const char* fmt = kind == 2 ? "Registrazione palette fallita: '%s'"
                                    : "Nessuna palette con nome '%s' è stata trovata nel registro.";
        size_t cap = strlen(fmt) + strlen(pn) + 8;
        char* out = (char*)malloc(cap);
        if (out) snprintf(out, cap, fmt, pn);
        return out;
    }
    const char* s = NULL;
    switch (kind) {
        case 1: s = "Il nome della palette non può essere vuoto."; break;
        case 4: s = "PaletteConverter: risoluzione palette C fallita."; break;
        default: s = ""; break;
    }
    size_t n = strlen(s) + 1;
    char* out = (char*)malloc(n);
    if (out) memcpy(out, s, n);
    return out;
}

void gmb_color_palette_error_free(void* p) { free(p); }
