/* gmb_3d_shadow.c — SCENE SHADOWS: mappa d'ombra della luce direzionale.
 *
 * La luce di `SCENE LIGHT` è un sole direzionale: le ombre si calcolano con una
 * mappa di profondità ORTOGRAFICA bassa (64×64) vista da quella direzione, una
 * volta per RENDER, senza allocazioni. Il nucleo luce attenua il solo termine
 * direzionale dove il punto è coperto (l'ambiente resta), con la stessa
 * formula dell'ombra del rilievo (P11.4): `shade` 0 = in ombra, 1 = in luce.
 *
 * Modalità (comando `SCENE SHADOWS 0..2`):
 *   0 spenta (default): nessuna mappa, byte del frame identici a prima;
 *   1 dura: un campione per punto (texel della mappa);
 *   2 PCF 2×2: media di quattro campioni vicini, bordo morbido di un texel.
 *
 * La mappa copre l'AABB mondo di tutta la geometria disegnata (geometria
 * EFFETTIVA: LOD, instancing e skinning come il disegno). Bias costante in
 * profondità normalizzata: evita l'auto-ombra del ricevente senza buchi.
 */
#include "gmb_3d_internal.h"

#include <math.h>
#include <string.h>

#define GMB3D_SHADOW_BIAS 0.02f

static gmb_3d_shadow_t g_shadow;

void gmb_3d_shadow_set(int mode)
{
    if (mode < 0) mode = 0;
    else if (mode > 2) mode = 2;
    g_shadow.mode = mode;
}

int gmb_3d_shadow_get(void)
{
    return g_shadow.mode;
}

/* Ortho column-major, clip z in [-1,1] (stessa convenzione di gmb_3d_m4_*). */
static void shadow_ortho(float* m, float l, float r, float b, float t, float n, float f)
{
    memset(m, 0, 16 * sizeof(float));
    m[0] = 2.0f / (r - l);
    m[5] = 2.0f / (t - b);
    m[10] = -2.0f / (f - n);
    m[12] = -(r + l) / (r - l);
    m[13] = -(t + b) / (t - b);
    m[14] = -(f + n) / (f - n);
    m[15] = 1.0f;
}

/* Vertice mondo → spazio della mappa (pixel + profondità 0..1). */
static int shadow_project(const float* m, const float* v, float out[3])
{
    const float x = v[0], y = v[1], z = v[2];
    const float cx = m[0] * x + m[4] * y + m[8] * z + m[12];
    const float cy = m[1] * x + m[5] * y + m[9] * z + m[13];
    const float cz = m[2] * x + m[6] * y + m[10] * z + m[14];
    const float cw = m[3] * x + m[7] * y + m[11] * z + m[15];
    if (!(cw > 1e-6f)) return 0;
    out[0] = (cx / cw * 0.5f + 0.5f) * (float)GMB3D_SHADOW_RES;
    out[1] = (cy / cw * 0.5f + 0.5f) * (float)GMB3D_SHADOW_RES;
    out[2] = cz / cw * 0.5f + 0.5f;
    return 1;
}

/* Riempie un triangolo nello spazio della mappa: vince la profondità minore
 * (più vicino alla luce). Stessa edge function del rasterizzatore, accettando
 * entrambi i versi (le ombre non fanno back-face cull). */
static void shadow_tri(const float s[3][2], const float d[3], float* map)
{
    const float area = (s[1][0] - s[0][0]) * (s[2][1] - s[0][1])
                     - (s[1][1] - s[0][1]) * (s[2][0] - s[0][0]);
    if (fabsf(area) < 1e-9f) return;
    const float inv_area = 1.0f / area;
    float bax[3], bay[3], bac[3];
    for (int k = 0; k < 3; k++)
    {
        int ka = (k + 1) % 3, kb = (k + 2) % 3;
        float ex = s[kb][0] - s[ka][0];
        float ey = s[kb][1] - s[ka][1];
        bax[k] = -ey * inv_area;
        bay[k] = ex * inv_area;
        bac[k] = (ey * s[ka][0] - ex * s[ka][1]) * inv_area;
    }
    int minx = (int)floorf(fminf(fminf(s[0][0], s[1][0]), s[2][0]));
    int maxx = (int)ceilf (fmaxf(fmaxf(s[0][0], s[1][0]), s[2][0]));
    int miny = (int)floorf(fminf(fminf(s[0][1], s[1][1]), s[2][1]));
    int maxy = (int)ceilf (fmaxf(fmaxf(s[0][1], s[1][1]), s[2][1]));
    if (minx < 0) minx = 0;
    if (miny < 0) miny = 0;
    if (maxx > GMB3D_SHADOW_RES - 1) maxx = GMB3D_SHADOW_RES - 1;
    if (maxy > GMB3D_SHADOW_RES - 1) maxy = GMB3D_SHADOW_RES - 1;
    if (minx > maxx || miny > maxy) return;
    for (int y = miny; y <= maxy; y++)
    {
        const float py = (float)y + 0.5f;
        for (int x = minx; x <= maxx; x++)
        {
            const float px = (float)x + 0.5f;
            const float b0 = bax[0] * px + bay[0] * py + bac[0];
            const float b1 = bax[1] * px + bay[1] * py + bac[1];
            const float b2 = bax[2] * px + bay[2] * py + bac[2];
            if (b0 < 0.0f || b1 < 0.0f || b2 < 0.0f) continue;
            const float dep = b0 * d[0] + b1 * d[1] + b2 * d[2];
            const size_t i = (size_t)y * GMB3D_SHADOW_RES + (size_t)x;
            if (dep < map[i]) map[i] = dep;
        }
    }
}

/* Ricostruisce la mappa dal sole direzionale (dir = verso la luce, livello >
 * 0). Restituisce la mappa da mettere in env->shadow, NULL = ombre spente o
 * scena senza triangoli. Nessuna allocazione: la mappa vive in g_shadow. */
const gmb_3d_shadow_t* gmb_3d_shadow_prepare(const float dir_in[3], int level)
{
    if (g_shadow.mode <= 0 || level <= 0 || dir_in == NULL) return NULL;
    float dir[3] = { dir_in[0], dir_in[1], dir_in[2] };
    float dl = sqrtf(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
    if (!(dl > 1e-6f)) return NULL;
    dir[0] /= dl; dir[1] /= dl; dir[2] /= dl;

    gmb_3d_scene_geom_t* g = gmb_3d_scene_geom();
    if (g == NULL || g->nobj <= 0 || g->nt <= 0) return NULL;
    float eye[3], yaw, pitch;
    gmb_3d_scene_camera_get(eye, &yaw, &pitch);

    /* 1) AABB mondo della geometria disegnata (stessa risoluzione del draw). */
    float bmin[3] = { 0.0f, 0.0f, 0.0f }, bmax[3] = { 0.0f, 0.0f, 0.0f };
    int any = 0;
    for (int oi = 0; oi < g->nobj; oi++)
    {
        const gmb_scene_obj_t* o = &g->obj[oi];
        if (o->hidden) continue;
        const int gidx = gmb_3d_inst_geom(oi, eye);
        if (gidx < 0 || gidx >= g->nobj) continue;
        const gmb_scene_obj_t* go = &g->obj[gidx];
        if (go->ntri <= 0 || go->nvert <= 0) continue;
        const float* pos = gmb_3d_skin_pos(gidx);
        if (pos == NULL) pos = g->pos;
        pos += (size_t)go->first_vert * 3u;
        float model[16];
        gmb_3d_m4_model_trs(model, o->x, o->y, o->z, o->yaw, o->pitch, o->roll);
        for (int i = 0; i < go->nvert; i++)
        {
            const float* p = pos + (size_t)i * 3u;
            const float wx = model[0] * p[0] + model[4] * p[1] + model[8]  * p[2] + model[12];
            const float wy = model[1] * p[0] + model[5] * p[1] + model[9]  * p[2] + model[13];
            const float wz = model[2] * p[0] + model[6] * p[1] + model[10] * p[2] + model[14];
            if (!any)
            {
                bmin[0] = bmax[0] = wx;
                bmin[1] = bmax[1] = wy;
                bmin[2] = bmax[2] = wz;
                any = 1;
            }
            else
            {
                if (wx < bmin[0]) bmin[0] = wx; else if (wx > bmax[0]) bmax[0] = wx;
                if (wy < bmin[1]) bmin[1] = wy; else if (wy > bmax[1]) bmax[1] = wy;
                if (wz < bmin[2]) bmin[2] = wz; else if (wz > bmax[2]) bmax[2] = wz;
            }
        }
    }
    if (!any) return NULL;

    const float cx = (bmin[0] + bmax[0]) * 0.5f;
    const float cy = (bmin[1] + bmax[1]) * 0.5f;
    const float cz = (bmin[2] + bmax[2]) * 0.5f;
    const float ex = bmax[0] - bmin[0];
    const float ey = bmax[1] - bmin[1];
    const float ez = bmax[2] - bmin[2];
    const float radius = 0.5f * sqrtf(ex * ex + ey * ey + ez * ez);
    if (!(radius > 1e-4f)) return NULL;

    /* 2) Camera ortografica sul centro dell'AABB, lungo la direzione della luce. */
    float up[3] = { 0.0f, 1.0f, 0.0f };
    if (fabsf(dir[1]) > 0.99f) { up[0] = 0.0f; up[1] = 0.0f; up[2] = 1.0f; }
    const float leye[3] = { cx + dir[0] * radius, cy + dir[1] * radius, cz + dir[2] * radius };
    const float at[3] = { cx, cy, cz };
    float view[16], ortho[16];
    gmb_3d_m4_look_at(view, leye, at, up);
    const float ext = radius * 1.05f + 0.01f;
    shadow_ortho(ortho, -ext, ext, -ext, ext, 0.01f, 2.0f * radius + 1.0f);
    gmb_3d_m4_mul(g_shadow.light_vp, ortho, view);

    /* 3) Mappa di profondità: triangoli di ogni oggetto visibile. */
    const size_t np = (size_t)GMB3D_SHADOW_RES * (size_t)GMB3D_SHADOW_RES;
    for (size_t i = 0; i < np; i++) g_shadow.depth[i] = 1.0f;
    for (int oi = 0; oi < g->nobj; oi++)
    {
        const gmb_scene_obj_t* o = &g->obj[oi];
        if (o->hidden) continue;
        const int gidx = gmb_3d_inst_geom(oi, eye);
        if (gidx < 0 || gidx >= g->nobj) continue;
        const gmb_scene_obj_t* go = &g->obj[gidx];
        if (go->ntri <= 0 || go->nvert <= 0) continue;
        const float* pos = gmb_3d_skin_pos(gidx);
        if (pos == NULL) pos = g->pos;
        pos += (size_t)go->first_vert * 3u;
        float model[16];
        gmb_3d_m4_model_trs(model, o->x, o->y, o->z, o->yaw, o->pitch, o->roll);
        for (int t = 0; t < go->ntri; t++)
        {
            const int* tri = g->idx + (size_t)(go->first_tri + t) * 3u;
            if (tri[0] < 0 || tri[1] < 0 || tri[2] < 0
                || tri[0] >= go->nvert || tri[1] >= go->nvert || tri[2] >= go->nvert)
                continue;
            float s[3][2], d[3];
            int ok = 1;
            for (int k = 0; k < 3 && ok; k++)
            {
                const float* p = pos + (size_t)tri[k] * 3u;
                const float wv[3] = {
                    model[0] * p[0] + model[4] * p[1] + model[8]  * p[2] + model[12],
                    model[1] * p[0] + model[5] * p[1] + model[9]  * p[2] + model[13],
                    model[2] * p[0] + model[6] * p[1] + model[10] * p[2] + model[14]
                };
                float pr[3];
                if (!shadow_project(g_shadow.light_vp, wv, pr)) ok = 0;
                else { s[k][0] = pr[0]; s[k][1] = pr[1]; d[k] = pr[2]; }
            }
            if (ok) shadow_tri(s, d, g_shadow.depth);
        }
    }
    return &g_shadow;
}

/* 1 = in luce, 0 = coperto: un texel della mappa. Fuori mappa = luce. */
static float shadow_lit_tap(const gmb_3d_shadow_t* s, int ix, int iy, float d)
{
    if (ix < 0 || iy < 0 || ix >= GMB3D_SHADOW_RES || iy >= GMB3D_SHADOW_RES) return 1.0f;
    const float stored = s->depth[(size_t)iy * GMB3D_SHADOW_RES + (size_t)ix];
    return (stored < d - GMB3D_SHADOW_BIAS) ? 0.0f : 1.0f;
}

/* Fattore 0..1 per il termine direzionale nel punto MONDO (x, y, z):
 * 1 = in luce, 0 = in ombra. NULL = nessuna ombra. */
float gmb_3d_shadow_factor(const gmb_3d_shadow_t* s, float x, float y, float z)
{
    if (s == NULL || s->mode <= 0) return 1.0f;
    const float* m = s->light_vp;
    const float cx = m[0] * x + m[4] * y + m[8]  * z + m[12];
    const float cy = m[1] * x + m[5] * y + m[9]  * z + m[13];
    const float cz = m[2] * x + m[6] * y + m[10] * z + m[14];
    const float cw = m[3] * x + m[7] * y + m[11] * z + m[15];
    if (!(cw > 1e-6f)) return 1.0f;
    const float nx = cx / cw, ny = cy / cw, nz = cz / cw;
    if (nx < -1.0f || nx > 1.0f || ny < -1.0f || ny > 1.0f
        || nz < -1.0f || nz > 1.0f)
        return 1.0f;
    const float d = nz * 0.5f + 0.5f;
    const float sx = (nx * 0.5f + 0.5f) * (float)GMB3D_SHADOW_RES;
    const float sy = (ny * 0.5f + 0.5f) * (float)GMB3D_SHADOW_RES;
    const int ix = (int)floorf(sx);
    const int iy = (int)floorf(sy);
    if (s->mode == 1) return shadow_lit_tap(s, ix, iy, d);
    const float f = shadow_lit_tap(s, ix, iy, d) + shadow_lit_tap(s, ix + 1, iy, d)
                  + shadow_lit_tap(s, ix, iy + 1, d) + shadow_lit_tap(s, ix + 1, iy + 1, d);
    return f * 0.25f;
}
