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
                      const float uv2[3][2], int has_uv2,
                      const float wp[3][3], const float nm[3][3], int has_nm,
                      const float shade[3], int has_shade,
                      gmb_3d_draw_stats_t* st)
{
    float area = gmb3d_edge(s[0][0], s[0][1], s[1][0], s[1][1], s[2][0], s[2][1]);
    if (area == 0.0f) return;

    /* Barycentriche a COEFFICIENTI: gmb3d_edge(a,b,p) = (px-ax)*(by-ay) -
     * (py-ay)*(bx-ax) è un piano in p, quindi si riscrive A*x + B*y + C una volta
     * per triangolo, già diviso per l'area. La divisione si paga UNA volta per
     * triangolo invece di tre volte per pixel, e il pixel fa due moltiplicazioni
     * e due somme per bordo (nessuna sottrazione di vertice, nessuna divisione). */
    float inv_area = 1.0f / area;
    float bax[3], bay[3], bac[3];
    for (int k = 0; k < 3; k++)
    {
        int ka = (k + 1) % 3, kb = (k + 2) % 3;   /* b_k = edge(a,b,p) con a,b i due lati */
        float ex = s[kb][0] - s[ka][0];           /* bx - ax */
        float ey = s[kb][1] - s[ka][1];           /* by - ay */
        bax[k] = ey * inv_area;
        bay[k] = -ex * inv_area;
        bac[k] = (s[ka][1] * ex - s[ka][0] * ey) * inv_area;
    }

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

    /* Addendi prospettici pronti per il triangolo: uv*iw (e wp*iw, nm*iw quando
     * servono), così il pixel moltiplica tre volte invece di moltiplicare due e
     * dividere per componente. Tutto quello che non si usa non si calcola. */
    float uvx[3], uvy[3];
    if (mat->rgba != NULL)
    {
        for (int k = 0; k < 3; k++)
        {
            uvx[k] = uv[k][0] * iw[k];
            uvy[k] = uv[k][1] * iw[k];
        }
    }
    float wpx[3], wpy[3], wpz[3];
    if (env != NULL)
    {
        for (int k = 0; k < 3; k++)
        {
            wpx[k] = wp[k][0] * iw[k];
            wpy[k] = wp[k][1] * iw[k];
            wpz[k] = wp[k][2] * iw[k];
        }
    }
    float nmx[3], nmy[3], nmz[3];
    if (env != NULL && has_nm)
    {
        for (int k = 0; k < 3; k++)
        {
            nmx[k] = nm[k][0] * iw[k];
            nmy[k] = nm[k][1] * iw[k];
            nmz[k] = nm[k][2] * iw[k];
        }
    }
    /* P11.4 — ombra del rilievo: un fattore per vertice, interpolato come i
     * colori (prospettico). Senza banda `shade` (scena o mesh senza ombra) il
     * percorso resta quello di sempre. */
    const int use_sh = (env != NULL && has_shade);
    float shx[3];
    if (use_sh)
    {
        for (int k = 0; k < 3; k++) shx[k] = shade[k] * iw[k];
    }
    /* P11.6 — normal map di dettaglio: UV2 prospettiche interpolate come l'UV. */
    const int use_det = (env != NULL && has_uv2 && has_nm && mat->detail != NULL);
    float d2x[3], d2y[3];
    if (use_det)
    {
        for (int k = 0; k < 3; k++)
        {
            d2x[k] = uv2[k][0] * iw[k];
            d2y[k] = uv2[k][1] * iw[k];
        }
    }

    for (int y = miny; y <= maxy; y++)
    {
        float py = (float)y + 0.5f;
        for (int x = minx; x <= maxx; x++)
        {
            float px = (float)x + 0.5f;
            float b0 = bax[0] * px + bay[0] * py + bac[0];
            float b1 = bax[1] * px + bay[1] * py + bac[1];
            float b2 = bax[2] * px + bay[2] * py + bac[2];
            if (b0 < 0.0f || b1 < 0.0f || b2 < 0.0f) continue;

            float iws = b0 * iw[0] + b1 * iw[1] + b2 * iw[2];
            if (iws <= 0.0f) continue;
            float d = 1.0f / iws;   /* distanza di vista: l'unica divisione per pixel */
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
                float u = (b0 * uvx[0] + b1 * uvx[1] + b2 * uvx[2]) * d;
                float v = (b0 * uvy[0] + b1 * uvy[1] + b2 * uvy[2]) * d;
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
             * Senza ambiente la formula e' quella di P3, byte per byte.
             * M-LIGHT-COLOR: con `mat->light_rgb` la stessa luce si porta sui tre
             * canali (colore della direzionale compreso); M-FOG-COLOR: con nebbia
             * colorata lo stesso nucleo RGB fonde i canali verso il colore, quindi
             * si usa anche per i materiali senza `light_rgb`; altrimenti resta il
             * percorso scalare di sempre. Qui luce e fog sono valutate PER PIXEL
             * (l'hardware le valuta per vertice e le interpola sulla faccia). */
            if (mat->light_rgb || (env != NULL && env->fog_colored && env->fog > 0.0f))
            {
                unsigned char base[3] = { mat->light_r, mat->light_g, mat->light_b };
                if (!mat->light_rgb)
                    base[0] = base[1] = base[2] = mat->light;
                unsigned char lo[3] = { base[0], base[1], base[2] };
                if (env != NULL)
                {
                    float wx = (b0 * wpx[0] + b1 * wpx[1] + b2 * wpx[2]) * d;
                    float wy = (b0 * wpy[0] + b1 * wpy[1] + b2 * wpy[2]) * d;
                    float wz = (b0 * wpz[0] + b1 * wpz[1] + b2 * wpz[2]) * d;
                    const float shd = use_sh
                        ? (b0 * shx[0] + b1 * shx[1] + b2 * shx[2]) * d : 1.0f;
                    if (has_nm)
                    {
                        float n[3];
                        n[0] = (b0 * nmx[0] + b1 * nmx[1] + b2 * nmx[2]) * d;
                        n[1] = (b0 * nmy[0] + b1 * nmy[1] + b2 * nmy[2]) * d;
                        n[2] = (b0 * nmz[0] + b1 * nmz[1] + b2 * nmz[2]) * d;
                        if (use_det)
                        {
                            const float du = (b0 * d2x[0] + b1 * d2x[1] + b2 * d2x[2]) * d;
                            const float dv = (b0 * d2y[0] + b1 * d2y[1] + b2 * d2y[2]) * d;
                            gmb_3d_light_eval_rgb_detail(env, wx, wy, wz, n, base, d, shd,
                                    mat->detail, mat->detail_w, mat->detail_h,
                                    mat->bilinear, du, dv, lo);
                        }
                        else
                            gmb_3d_light_eval_rgb(env, wx, wy, wz, n, base, d, shd, lo);
                    }
                    else
                        gmb_3d_light_eval_rgb(env, wx, wy, wz, NULL, base, d, shd, lo);
                }
                cr = (cr * (int)lo[0]) / 255;
                cg = (cg * (int)lo[1]) / 255;
                cb = (cb * (int)lo[2]) / 255;
            }
            else
            {
                int lv = mat->light;
                if (env != NULL)
                {
                    float wx = (b0 * wpx[0] + b1 * wpx[1] + b2 * wpx[2]) * d;
                    float wy = (b0 * wpy[0] + b1 * wpy[1] + b2 * wpy[2]) * d;
                    float wz = (b0 * wpz[0] + b1 * wpz[1] + b2 * wpz[2]) * d;
                    if (has_nm)   /* M-LIGHT-N: normale interpolata, poi normalizzata nel nucleo */
                    {
                        float n[3];
                        n[0] = (b0 * nmx[0] + b1 * nmx[1] + b2 * nmx[2]) * d;
                        n[1] = (b0 * nmy[0] + b1 * nmy[1] + b2 * nmy[2]) * d;
                        n[2] = (b0 * nmz[0] + b1 * nmz[1] + b2 * nmz[2]) * d;
                        if (use_det)
                        {
                            const float shd = use_sh
                                ? (b0 * shx[0] + b1 * shx[1] + b2 * shx[2]) * d : 1.0f;
                            const float du = (b0 * d2x[0] + b1 * d2x[1] + b2 * d2x[2]) * d;
                            const float dv = (b0 * d2y[0] + b1 * d2y[1] + b2 * d2y[2]) * d;
                            lv = (int)gmb_3d_light_eval_n_detail(env, wx, wy, wz, n,
                                    mat->light, d, shd, mat->detail, mat->detail_w,
                                    mat->detail_h, mat->bilinear, du, dv);
                        }
                        else if (use_sh)
                        {
                            const float shd = (b0 * shx[0] + b1 * shx[1] + b2 * shx[2]) * d;
                            lv = (int)gmb_3d_light_eval_n_shadow(env, wx, wy, wz, n,
                                                                 mat->light, d, shd);
                        }
                        else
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
