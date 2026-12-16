/* gmb_3d_fx.c — SCENE FX: post-effect a stampo sul frame (vignette, FXAA-lite).
 *
 * Stato del modulo 3D (sopravvive a RESET/CLEAR, come SHADOWS/DEBUG/AA):
 *   0 spento (default): nessuna modifica, byte del frame identici a prima;
 *   1 vignette: scurisce verso i bordi, il centro resta invariato;
 *   2 FXAA-lite: media 5 punti (peso 2 al centro) dove il contrasto di luma
 *     con almeno un vicino ortogonale supera 24/255, aree piatte intatte;
 *   3 entrambi: prima vignette, poi FXAA-lite.
 *
 * Si applica dopo il readback hardware/tonemap e prima dell'overlay DEBUG,
 * quindi software e hardware danno gli stessi byte e PIXEL/HASH/SAVE vedono
 * il frame finito. Formula intera, deterministica, nessuna variabile d'ambiente.
 */
#include "gmb_3d_internal.h"

#include <stdlib.h>

#define GMB3D_FX_VIGNETTE_STRENGTH 150   /* 255 - 150 = 105 agli angoli */
#define GMB3D_FX_EDGE_THRESHOLD 24        /* luma 0..255 */

static int g_fx_mode;

int64_t gmb_scene_fx(int64_t mode)
{
    if (mode < 0 || mode > 3)
    {
        gmb_3d_set_error("SCENE FX: modo 0..3 (0 spento, 1 vignette, 2 FXAA, 3 entrambi)");
        return GMB_3D_E_ARG;
    }
    g_fx_mode = (int)mode;
    gmb_3d_set_error("");
    return GMB_3D_OK;
}

static void fx_vignette(uint32_t* px, int w, int h)
{
    const long long mw = (long long)(w - 1), mh = (long long)(h - 1);
    const long long max_d = mw * mw + mh * mh;
    if (max_d <= 0) return;
    for (int y = 0; y < h; y++)
    {
        const long long dy = 2LL * y - mh;
        for (int x = 0; x < w; x++)
        {
            const long long dx = 2LL * x - mw;
            long long d2 = dx * dx + dy * dy;
            if (d2 > max_d) d2 = max_d;
            const unsigned int f = (unsigned int)(255
                - (long long)GMB3D_FX_VIGNETTE_STRENGTH * d2 / max_d);
            const uint32_t v = px[(size_t)y * (size_t)w + (size_t)x];
            const unsigned int r = (unsigned int)((v >> 16) & 0xFFu);
            const unsigned int g = (unsigned int)((v >> 8) & 0xFFu);
            const unsigned int b = (unsigned int)(v & 0xFFu);
            px[(size_t)y * (size_t)w + (size_t)x] =
                (((r * f + 127u) / 255u) << 16)
              | (((g * f + 127u) / 255u) << 8)
              |  ((b * f + 127u) / 255u);
        }
    }
}

static int fx_luma(uint32_t v)
{
    return (int)((77u * ((v >> 16) & 0xFFu)
                + 150u * ((v >> 8) & 0xFFu)
                + 29u * (v & 0xFFu)) >> 8);
}

static int fx_abs(int v) { return v < 0 ? -v : v; }

/* FXAA-lite: un solo passaggio, 5 punti (centro peso 2, 4 vicini peso 1)
 * solo sui pixel di bordo (contrasto di luma > soglia). I vicini fuori
 * dai bordi del frame sono limitati al bordo (clamp). */
static void fx_fxaa(uint32_t* px, int w, int h)
{
    const size_t np = (size_t)w * (size_t)h;
    uint32_t* src = (uint32_t*)malloc(np * sizeof(uint32_t));
    if (src == NULL) return;
    for (size_t i = 0; i < np; i++) src[i] = px[i];
    for (int y = 0; y < h; y++)
    {
        const int yu = y > 0 ? y - 1 : 0;
        const int yd = y + 1 < h ? y + 1 : h - 1;
        for (int x = 0; x < w; x++)
        {
            const int xl = x > 0 ? x - 1 : 0;
            const int xr = x + 1 < w ? x + 1 : w - 1;
            const size_t i = (size_t)y * (size_t)w + (size_t)x;
            const uint32_t c = src[i];
            const uint32_t l = src[(size_t)y * (size_t)w + (size_t)xl];
            const uint32_t r = src[(size_t)y * (size_t)w + (size_t)xr];
            const uint32_t u = src[(size_t)yu * (size_t)w + (size_t)x];
            const uint32_t d = src[(size_t)yd * (size_t)w + (size_t)x];
            const int lc = fx_luma(c);
            int md = fx_abs(fx_luma(l) - lc);
            int t = fx_abs(fx_luma(r) - lc); if (t > md) md = t;
            t = fx_abs(fx_luma(u) - lc); if (t > md) md = t;
            t = fx_abs(fx_luma(d) - lc); if (t > md) md = t;
            if (md < GMB3D_FX_EDGE_THRESHOLD) continue;
            const unsigned int cr = (c >> 16) & 0xFFu, cg = (c >> 8) & 0xFFu, cb = c & 0xFFu;
            const unsigned int lr = (l >> 16) & 0xFFu, lg = (l >> 8) & 0xFFu, lb = l & 0xFFu;
            const unsigned int rr = (r >> 16) & 0xFFu, rg = (r >> 8) & 0xFFu, rb = r & 0xFFu;
            const unsigned int ur = (u >> 16) & 0xFFu, ug = (u >> 8) & 0xFFu, ub = u & 0xFFu;
            const unsigned int dr = (d >> 16) & 0xFFu, dg = (d >> 8) & 0xFFu, db = d & 0xFFu;
            px[i] = (((2u * cr + lr + rr + ur + dr + 3u) / 6u) << 16)
                  | (((2u * cg + lg + rg + ug + dg + 3u) / 6u) << 8)
                  |  ((2u * cb + lb + rb + ub + db + 3u) / 6u);
        }
    }
    free(src);
}

void gmb_3d_fx_apply(uint32_t* px, int w, int h)
{
    if (g_fx_mode <= 0 || px == NULL || w <= 0 || h <= 0) return;
    if (g_fx_mode & 1) fx_vignette(px, w, h);
    if (g_fx_mode & 2) fx_fxaa(px, w, h);
}
