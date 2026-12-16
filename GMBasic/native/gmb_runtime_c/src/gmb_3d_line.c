/* gmb_3d_line.c — segmenti 3D di `SCENE LINE` (P8/M-LINE).
 *
 * Perché esiste: il rasterizzatore disegna triangoli, e un wireframe vero non si
 * ottiene da una mesh (un bordo è un segmento, non due triangoli degeneri). Prima
 * di questo file l'unica linea della scena era `SCENE DEBUG 1`, un OVERLAY
 * diagnostico che non scrive la profondità e non ha colore né materiale.
 *
 * Il kernel è uno solo per le quattro gambe (§0bis: nessuna copia): la facciata
 * `gmb_scene_line` accoda i segmenti all'oggetto, `RENDER` li passa qui con la
 * stessa matrice MVP dei triangoli dell'oggetto.
 *
 * Geometria: clip di un segmento contro i sei piani del frustum in CLIP SPACE
 * (|x|,|y|,|z| <= w) con il parametro t di Liang-Barsky, divisione prospettica,
 * DDA in screen space e z-buffer. La profondità interpolata è `1/w` (distanza di
 * vista), la stessa convenzione del rasterizzatore: 0 = niente disegnato, vince
 * la più piccola. Il confronto usa lo stesso bias relativo dell'overlay
 * (`d*1.02 + 0.02`), così un segmento sopra una faccia coplanare resta visibile
 * invece di z-fightare.
 *
 * Colore: la tinta dell'oggetto moltiplicata per la sua luce base 0..255, esatta
 * come il percorso senza texture del rasterizzatore. Le lampade per pixel non si
 * applicano ai segmenti: un filo non ha una normale con cui calcolare N·L.
 */
#include "gmb_3d_internal.h"

#include <math.h>
#include <stdint.h>
#include <string.h>

/* Sei piani del frustum in clip space: n·p >= 0 con p = (x, y, z, w). */
static const float g_line_plane[6][4] = {
    {  1.0f, 0.0f, 0.0f, 1.0f },   /*  x + w >= 0  →  x >= -w */
    { -1.0f, 0.0f, 0.0f, 1.0f },   /* -x + w >= 0  →  x <=  w */
    { 0.0f,  1.0f, 0.0f, 1.0f },
    { 0.0f, -1.0f, 0.0f, 1.0f },
    { 0.0f, 0.0f,  1.0f, 1.0f },
    { 0.0f, 0.0f, -1.0f, 1.0f },
};

/* Clip del segmento a → b. 0 = interamente fuori (niente da disegnare).
 * `a2`/`b2` ricevono gli estremi accettati, sempre con w > 0. */
static int line_clip(const float a[4], const float b[4], float a2[4], float b2[4])
{
    float t0 = 0.0f, t1 = 1.0f;
    for (int p = 0; p < 6; p++)
    {
        const float* n = g_line_plane[p];
        float fa = n[0] * a[0] + n[1] * a[1] + n[2] * a[2] + n[3] * a[3];
        float fb = n[0] * b[0] + n[1] * b[1] + n[2] * b[2] + n[3] * b[3];
        if (fa < 0.0f && fb < 0.0f) return 0;         /* tutto dal lato sbagliato */
        if (fa < 0.0f || fb < 0.0f)
        {
            float den = fa - fb;
            if (den == 0.0f) return 0;
            float t = fa / den;                        /* attraversamento del piano */
            if (fa < 0.0f) { if (t > t0) t0 = t; }     /* entra */
            else           { if (t < t1) t1 = t; }     /* esce  */
            if (t0 > t1) return 0;
        }
    }
    for (int k = 0; k < 4; k++)
    {
        a2[k] = a[k] + (b[k] - a[k]) * t0;
        b2[k] = a[k] + (b[k] - a[k]) * t1;
    }
    return (a2[3] > 1e-6f && b2[3] > 1e-6f);
}

int gmb_3d_line_draw(gmb_3d_target_t* t, const float* mvp,
                     const float p0[3], const float p1[3],
                     unsigned char r, unsigned char g, unsigned char b,
                     unsigned char light, unsigned id,
                     gmb_3d_draw_stats_t* stats)
{
    gmb_3d_draw_stats_t local;
    if (stats == NULL) stats = &local;
    memset(stats, 0, sizeof(*stats));

    /* NULL mode o target non allocato: lo stato avanza, il disegno no — la stessa
     * regola del rasterizzatore (R8/T-NULL). */
    if (t == NULL || t->argb == NULL || t->depth == NULL) return GMB_3D_OK;
    if (t->w <= 0 || t->h <= 0) return GMB_3D_OK;
    if (mvp == NULL || p0 == NULL || p1 == NULL)
    {
        gmb_3d_set_error("SCENE LINE: matrice o estremi mancanti");
        return GMB_3D_E_ARG;
    }

    float ca[4], cb[4];
    ca[0] = mvp[0] * p0[0] + mvp[4] * p0[1] + mvp[8]  * p0[2] + mvp[12];
    ca[1] = mvp[1] * p0[0] + mvp[5] * p0[1] + mvp[9]  * p0[2] + mvp[13];
    ca[2] = mvp[2] * p0[0] + mvp[6] * p0[1] + mvp[10] * p0[2] + mvp[14];
    ca[3] = mvp[3] * p0[0] + mvp[7] * p0[1] + mvp[11] * p0[2] + mvp[15];
    cb[0] = mvp[0] * p1[0] + mvp[4] * p1[1] + mvp[8]  * p1[2] + mvp[12];
    cb[1] = mvp[1] * p1[0] + mvp[5] * p1[1] + mvp[9]  * p1[2] + mvp[13];
    cb[2] = mvp[2] * p1[0] + mvp[6] * p1[1] + mvp[10] * p1[2] + mvp[14];
    cb[3] = mvp[3] * p1[0] + mvp[7] * p1[1] + mvp[11] * p1[2] + mvp[15];

    float a2[4], b2[4];
    if (!line_clip(ca, cb, a2, b2)) return GMB_3D_OK;   /* fuori dal frustum */

    /* PH: in hardware il segmento va a GL_LINES con lo stesso clip e lo
     * stesso bias di profondita' del DDA; PIXELS resta del software (0). */
    if (gmb_3d_hw_frame_active())
    {
        gmb_3d_hw_line(a2, b2, r, g, b, light);
        gmb_3d_set_error("");
        return GMB_3D_OK;
    }

    float iwa = 1.0f / a2[3], iwb = 1.0f / b2[3];
    float ax = (a2[0] * iwa * 0.5f + 0.5f) * (float)(t->w - 1);
    float ay = (0.5f - a2[1] * iwa * 0.5f) * (float)(t->h - 1);
    float bx = (b2[0] * iwb * 0.5f + 0.5f) * (float)(t->w - 1);
    float by = (0.5f - b2[1] * iwb * 0.5f) * (float)(t->h - 1);

    float dx = bx - ax, dy = by - ay;
    float fx = fabsf(dx), fy = fabsf(dy);
    int steps = (int)ceilf(fx > fy ? fx : fy);
    if (steps < 1) steps = 1;
    if (steps > 4 * (t->w + t->h)) return GMB_3D_OK;    /* degenere: niente */
    if (light == 0) return GMB_3D_OK;                  /* nero su nero: inutile */

    int cr = ((int)r * light) / 255;
    int cg = ((int)g * light) / 255;
    int cb2 = ((int)b * light) / 255;

    for (int i = 0; i <= steps; i++)
    {
        float s = (float)i / (float)steps;
        int x = (int)(ax + dx * s + 0.5f);
        int y = (int)(ay + dy * s + 0.5f);
        if (x < 0 || y < 0 || x >= t->w || y >= t->h) continue;
        float iw = iwa + (iwb - iwa) * s;
        if (!(iw > 0.0f)) continue;
        float d = 1.0f / iw;                            /* distanza di vista */
        size_t idx = (size_t)y * (size_t)t->w + (size_t)x;
        if (t->depth[idx] != 0.0f && d > t->depth[idx] * 1.02f + 0.02f) continue;
        t->argb[idx] = ((uint32_t)cr << 16) | ((uint32_t)cg << 8) | (uint32_t)cb2;
        t->depth[idx] = d;
        if (t->id != NULL) t->id[idx] = id;
        stats->pixels++;
    }
    gmb_3d_set_error("");
    return GMB_3D_OK;
}
