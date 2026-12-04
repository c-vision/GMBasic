/* gmb_3d_raster.c — riempimento dei triangoli già in screen space (P3).
 *
 * Estratto da gmb_3d_frame.c senza cambiare una sola operazione: il frame
 * decide clip, far, cull e winding e chiama gmb3d_tri; qui stanno il test di
 * copertura, l'interpolazione prospettica, la texture, la luce per pixel e il
 * wireframe di DEBUG. Cosi' la facciata resta sotto le 1200 righe (§0quater) e
 * il rasterizzatore si può cambiare da solo.
 *
 * Nessuna allocazione e nessuno stato proprio: solo il target e i vertici.
 */
#include "gmb_3d_internal.h"

#include <math.h>
#include "gm_gfx_raster.h"

static unsigned gmb3d_clamp255(int v)
{
    return (v < 0) ? 0u : (v > 255 ? 255u : (unsigned)v);
}

/* Un triangolo già in screen space (y verso il basso), con 1/w e UV per vertice.
 * Winding: una faccia frontale è CCW vista da fuori, e con y verso il basso la sua
 * area calcolata da gmb3d_edge resta POSITIVA (verificato dai check dell'oracolo:
 * «pixel centrale = tint» sul quad frontale e «back-face non scrive pixel» su
 * quello invertito). Il cull lo decide il chiamante sul segno dell'area. */
void gmb3d_tri(gmb_3d_target_t* t, const gmb_3d_material_t* mat,
                      const gmb_3d_env_t* env,
                      const float s[3][2], const float iw[3], const float uv[3][2],
                      const float wp[3][3], const float nm[3][3], int has_nm,
                      gmb_3d_draw_stats_t* st)
{
    float area = gmb3d_edge(s[0][0], s[0][1], s[1][0], s[1][1], s[2][0], s[2][1]);
    if (area == 0.0f) return;

    int minx = (int)floorf(fminf(fminf(s[0][0], s[1][0]), s[2][0]));
    int maxx = (int)ceilf (fmaxf(fmaxf(s[0][0], s[1][0]), s[2][0]));
    int miny = (int)floorf(fminf(fminf(s[0][1], s[1][1]), s[2][1]));
    int maxy = (int)ceilf (fmaxf(fmaxf(s[0][1], s[1][1]), s[2][1]));
    if (minx < 0) minx = 0;
    if (miny < 0) miny = 0;
    if (maxx > t->w - 1) maxx = t->w - 1;
    if (maxy > t->h - 1) maxy = t->h - 1;
    if (minx > maxx || miny > maxy) return;

    gm_tex tx;
    tx.w = mat->tw;
    tx.h = mat->th;
    tx.rgba = (unsigned char*)mat->rgba;   /* sola lettura: il campionatore non scrive */

    for (int y = miny; y <= maxy; y++)
    {
        float py = (float)y + 0.5f;
        for (int x = minx; x <= maxx; x++)
        {
            float px = (float)x + 0.5f;
            float b0 = gmb3d_edge(s[1][0], s[1][1], s[2][0], s[2][1], px, py) / area;
            float b1 = gmb3d_edge(s[2][0], s[2][1], s[0][0], s[0][1], px, py) / area;
            float b2 = gmb3d_edge(s[0][0], s[0][1], s[1][0], s[1][1], px, py) / area;
            if (b0 < 0.0f || b1 < 0.0f || b2 < 0.0f) continue;

            float iws = b0 * iw[0] + b1 * iw[1] + b2 * iw[2];
            if (iws <= 0.0f) continue;
            float d = 1.0f / iws;                       /* distanza di vista */
            size_t idx = (size_t)y * (size_t)t->w + (size_t)x;
            /* Depth = distanza (convenzione di gm_sector_render): 0 = niente
             * disegnato, altrimenti vince la distanza PIU' PICCOLA (più vicino).
             * Così un pass di mesh dopo i settori testa contro i loro valori
             * senza conversioni, e l'ordine di disegno non conta. */
            if (t->depth[idx] != 0.0f && d >= t->depth[idx]) continue;

            int cr, cg, cb;
            float tex_a = 1.0f;                 /* alpha del texel (M-PALALPHA) */
            if (mat->rgba != NULL)
            {
                float u = (b0 * uv[0][0] * iw[0] + b1 * uv[1][0] * iw[1] + b2 * uv[2][0] * iw[2]) / iws;
                float v = (b0 * uv[0][1] * iw[0] + b1 * uv[1][1] * iw[1] + b2 * uv[2][1] * iw[2]) / iws;
                /* Il kernel è tutto in float: si campiona con la variante float
                 * (stesso wrap e stesso filtro). Il campionatore double resta
                 * intatto e resta l'oracolo delle altre gambe. */
                float rgb[3];
                float a = 1.0f;
                gm_tex_sample_f(&tx, u, v, mat->bilinear, rgb, &a);
                if (mat->masked && a <= 0.0f) continue;  /* alpha-test */
                tex_a = a;
                cr = (int)((gmb3d_clamp255((int)(rgb[0] * 255.0f + 0.5f)) * mat->tint_r) / 255u);
                cg = (int)((gmb3d_clamp255((int)(rgb[1] * 255.0f + 0.5f)) * mat->tint_g) / 255u);
                cb = (int)((gmb3d_clamp255((int)(rgb[2] * 255.0f + 0.5f)) * mat->tint_b) / 255u);
            }
            else
            {
                cr = mat->tint_r;
                cg = mat->tint_g;
                cb = mat->tint_b;
            }
            /* Luce per pixel: base dell'oggetto + lampade, poi fog (M-LIGHT/M-FOG).
             * Senza ambiente la formula e' quella di P3, byte per byte. */
            int lv = mat->light;
            if (env != NULL)
            {
                float wx = (b0 * wp[0][0] * iw[0] + b1 * wp[1][0] * iw[1] + b2 * wp[2][0] * iw[2]) / iws;
                float wy = (b0 * wp[0][1] * iw[0] + b1 * wp[1][1] * iw[1] + b2 * wp[2][1] * iw[2]) / iws;
                float wz = (b0 * wp[0][2] * iw[0] + b1 * wp[1][2] * iw[1] + b2 * wp[2][2] * iw[2]) / iws;
                if (has_nm)   /* M-LIGHT-N: normale interpolata, poi normalizzata nel nucleo */
                {
                    float n[3];
                    n[0] = (b0 * nm[0][0] * iw[0] + b1 * nm[1][0] * iw[1] + b2 * nm[2][0] * iw[2]) / iws;
                    n[1] = (b0 * nm[0][1] * iw[0] + b1 * nm[1][1] * iw[1] + b2 * nm[2][1] * iw[2]) / iws;
                    n[2] = (b0 * nm[0][2] * iw[0] + b1 * nm[1][2] * iw[1] + b2 * nm[2][2] * iw[2]) / iws;
                    lv = (int)gmb_3d_light_eval_n(env, wx, wy, wz, n, mat->light, d);
                }
                else
                    lv = (int)gmb_3d_light_eval(env, wx, wy, wz, mat->light, d);
            }
            if (lv != 255)
            {
                cr = (cr * lv) / 255;
                cg = (cg * lv) / 255;
                cb = (cb * lv) / 255;
            }
            /* Traslucido (M-PALALPHA): alpha 255 = meta' e meta', alpha < 255 = quella
             * frazione, alpha 0 = niente. Masked e opachi non arrivano qui col blend. */
            if (mat->translucent)
            {
                float f = (mat->rgba != NULL) ? (tex_a >= 1.0f ? 0.5f : tex_a) : 0.5f;
                if (f <= 0.0f) continue;
                uint32_t old = t->argb[idx];
                int orr = (int)((old >> 16) & 0xFFu), og = (int)((old >> 8) & 0xFFu), ob = (int)(old & 0xFFu);
                cr = (int)((float)cr * f + (float)orr * (1.0f - f) + 0.5f);
                cg = (int)((float)cg * f + (float)og * (1.0f - f) + 0.5f);
                cb = (int)((float)cb * f + (float)ob * (1.0f - f) + 0.5f);
            }
            t->argb[idx] = ((uint32_t)cr << 16) | ((uint32_t)cg << 8) | (uint32_t)cb;
            t->depth[idx] = d;
            /* SCENE PICK: il pixel che vince il depth test porta l'id dell'oggetto.
             * Buffer NULL (spento) = nessuna scrittura: byte di sempre. */
            if (t->id != NULL) t->id[idx] = mat->id;
            st->pixels++;
        }
    }

    /* SCENE DEBUG 1+: bordi del triangolo APPENA riempito (stessi vertici, stessa
     * profondità). Un triangolo scartato da clip/cull/far non arriva qui, quindi il
     * wireframe mostra esattamente ciò che il rasterizzatore ha disegnato. */
    if (g_debug_mode >= 1)
    {
        float dd[3];
        for (int k = 0; k < 3; k++) dd[k] = (iw[k] > 1e-12f) ? 1.0f / iw[k] : 0.0f;
        for (int k = 0; k < 3; k++)
        {
            int hn = (k + 1) % 3;
            dbg_line(t, s[k][0], s[k][1], dd[k], s[hn][0], s[hn][1], dd[hn], DBG_WIRE);
        }
    }
}
