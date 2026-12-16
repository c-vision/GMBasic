/* gmb_3d_light.c — luce del motore 3D (P4): ambiente, lampade, luce direzionale
 * per pixel e luce COLORATA per canale (M-LIGHT, M-LIGHT-N, M-LIGHT-COLOR).
 *
 * Estratto da gmb_3d_frame.c senza cambiare una sola operazione: `gmb_3d_light_eval`
 * e la variante RGB (`gmb_3d_light_eval_rgb`) condividono lo stesso nucleo di
 * lampade, fog e color map, cosi' un numero atteso non dipende da una seconda
 * implementazione. Il percorso scalare resta byte per byte quello di P4; il
 * percorso RGB entra solo quando `SCENE LIGHT` dichiara un colore diverso dal
 * bianco (`mat->light_rgb` = 1).
 */
#include "gmb_3d_internal.h"

#include <math.h>
#include <string.h>
#include <strings.h>
#include "gm_gfx_raster.h"

/* gmb_opt_get: registro opzioni condiviso (definito in gmb_opts.c e risolto
 * dall'host come gli altri simboli gmb_* della dylib). */
extern int gmb_opt_get(const char* name, char* out, int cap);

void gmb_3d_env_clear(gmb_3d_env_t* env)
{
    if (env != NULL) memset(env, 0, sizeof(*env));
}

/* |dir| e cos(half_angle) per lampada: sono costanti per pixel (dipendono solo
 * dalla lampada), quindi si calcolano QUI una volta, con le stesse espressioni
 * float che il kernel usava nel loop. Cosi' i byte restano identici. */
void gmb_3d_env_prepare(gmb_3d_env_t* env)
{
    int nl;
    if (env == NULL) return;
    nl = env->nlamps;
    if (nl > GMB_3D_MAX_LAMPS) nl = GMB_3D_MAX_LAMPS;
    env->inv_fog = (env->fog > 0.0f) ? 1.0f / env->fog : 0.0f;
    /* M-LIGHT-D: la direzione si normalizza UNA volta per draw (il nucleo la
     * legge per pixel). Una direzione nulla spegne la direzionale invece di
     * dividere per zero: `SCENE LIGHT` la rifiuta gia' al comando. */
    if (env->dir_level > 0)
    {
        float dl = sqrtf(env->dir[0] * env->dir[0] + env->dir[1] * env->dir[1]
                         + env->dir[2] * env->dir[2]);
        if (dl > 1e-6f)
        {
            env->dir[0] /= dl; env->dir[1] /= dl; env->dir[2] /= dl;
        }
        else
            env->dir_level = 0;
    }
    for (int i = 0; i < nl; i++)
    {
        gmb_3d_lamp_t* L = &env->lamps[i];
        float dl = sqrtf(L->dir[0] * L->dir[0] + L->dir[1] * L->dir[1] + L->dir[2] * L->dir[2]);
        L->cos_half = cosf(L->half_angle);
        L->inv_dl = (dl > 1e-6f) ? 1.0f / dl : 0.0f;
        L->inv_radius = (L->radius > 0.0f) ? 1.0f / L->radius : 0.0f;
        L->inv_1mch = (1.0f - L->cos_half > 1e-6f) ? 1.0f / (1.0f - L->cos_half) : 0.0f;
    }
    env->prep = 1;   /* da qui in poi i derivati di TUTTO l'ambiente sono validi */
}

/* Somma delle lampade accese nel punto: UNA formula per il nucleo scalare e per
 * quello RGB. Le lampade sono additive neutre, quindi il contributo e' lo stesso
 * intero per tutti i canali (M-LIGHT). */
static int gmb3d_lamps_add(const gmb_3d_env_t* env, float x, float y, float z,
                           float nx, float ny, float nz, int have_n)
{
    int add = 0;
    int nl = env->nlamps;
    if (nl > GMB_3D_MAX_LAMPS) nl = GMB_3D_MAX_LAMPS;
    for (int i = 0; i < nl; i++)
    {
        const gmb_3d_lamp_t* L = &env->lamps[i];
        if (!(L->radius > 0.0f) || L->amount == 0) continue;
        float dx = x - L->x, dy = y - L->y, dz = z - L->z;
        float d2 = dx * dx + dy * dy + dz * dz;
        if (d2 >= L->radius * L->radius) continue;     /* fuori dal raggio */
        float d = sqrtf(d2);
        /* UNA divisione per lampada: il reciproco serve a falloff, N.L e cono. */
        float inv_d = 1.0f / d;
        float f = 1.0f - d * L->inv_radius;            /* falloff lineare */
        if (f < 0.0f) f = 0.0f;
        if (have_n)
        {
            /* L (verso la lampada) = -(dx,dy,dz)/d: N.L > 0 solo se la faccia la vede. */
            float ndl = -(dx * nx + dy * ny + dz * nz) * inv_d;
            if (ndl <= 0.0f) continue;
            f *= ndl;
        }

        /* `inv_dl` > 0 dice anche che la direzione esiste (era il test su |dir|). */
        if (L->inv_dl > 0.0f && L->half_angle > 0.0f)    /* cono spot */
        {
            float dot = dx * L->dir[0] + dy * L->dir[1] + dz * L->dir[2];
            float cosT = dot * inv_d * L->inv_dl;
            float s = L->inv_1mch > 0.0f ? (cosT - L->cos_half) * L->inv_1mch
                                         : (cosT >= 1.0f ? 1.0f : 0.0f);
            if (s < 0.0f) s = 0.0f;
            if (s > 1.0f) s = 1.0f;
            f *= s;
        }
        add += (int)((float)L->amount * f + 0.5f);
    }
    return add;
}

/* Normalizza la normale del punto (M-LIGHT-N): 1 = normale valida, 0 = assente. */
static int gmb3d_normalize_n(const float n[3], float* nx, float* ny, float* nz)
{
    *nx = 0.0f; *ny = 0.0f; *nz = 0.0f;
    if (n == NULL) return 0;
    float nl2 = n[0] * n[0] + n[1] * n[1] + n[2] * n[2];
    if (!(nl2 > 1e-12f)) return 0;
    float inv = 1.0f / sqrtf(nl2);
    *nx = n[0] * inv; *ny = n[1] * inv; *nz = n[2] * inv;
    return 1;
}

/* Fog e color map: UNA formula per il nucleo scalare e per ogni canale RGB.
 * M-FOG-COLOR: `fogc` e' il colore d'arrivo del canale; la forma a 1 argomento
 * (fogc = 0) resta esattamente `lv*k + 0.5`. */
static int gmb3d_fog_apply_c(int lv, int fogc, const gmb_3d_env_t* env, float dist)
{
    float k = 1.0f - dist * env->inv_fog;
    if (k < 0.0f) k = 0.0f;
    if (k > 1.0f) k = 1.0f;
    if (fogc == 0) return (int)((float)lv * k + 0.5f);
    int v = (int)((float)lv * k + (float)fogc * (1.0f - k) + 0.5f);
    if (v < 0) v = 0; else if (v > 255) v = 255;
    return v;
}

static int gmb3d_fog_apply(int lv, const gmb_3d_env_t* env, float dist)
{
    return gmb3d_fog_apply_c(lv, 0, env, dist);
}

static int gmb3d_colormap_apply(int lv)
{
    int q = (lv * 31 + 127) / 255;
    if (q < 0) q = 0;
    if (q > 31) q = 31;
    return q * 255 / 31;
}

/* Nucleo UNICO di M-LIGHT/M-LIGHT-N. `n` NULL = nessun orientamento: e' il
 * percorso di P4, con le stesse operazioni di prima (niente normalizzazione,
 * niente prodotto scalare), quindi gli stessi byte. Con `n`, ogni lampada conta
 * solo su una superficie che la guarda: f *= max(0, N.L), L verso la lampada. */
static unsigned char gmb3d_light_core(const gmb_3d_env_t* env, float x, float y, float z,
                                      const float n[3], unsigned char base, float dist,
                                      float shade)
{
    int lv = (int)base;
    if (env == NULL) return (unsigned char)lv;

    float nx, ny, nz;
    int have_n = gmb3d_normalize_n(n, &nx, &ny, &nz);

    /* Un ambiente non preparato (chiamante che riempie la struct a mano) si copia
     * e si prepara UNA volta qui: il ciclo legge solo derivati e non ha un
     * ternario per lampada né sqrtf di riserva nel corpo caldo. Il frame passa
     * sempre da `gmb_3d_env_prepare`, quindi questo ramo non si prende. */
    gmb_3d_env_t local;
    if (!env->prep)
    {
        local = *env;
        gmb_3d_env_prepare(&local);
        env = &local;
    }

    lv += gmb3d_lamps_add(env, x, y, z, nx, ny, nz, have_n);

    /* M-LIGHT-D: direzionale per PIXEL sulle mesh con normali di vertice. Il
     * livello di `SCENE LIGHT` e' la FORZA: a 255 il contrasto e' pieno e il
     * versante girato resta al 18% (ambiente), cosi' una pendice in ombra si legge
     * ancora invece di diventare nera. N = normale interpolata, L = verso la luce. */
    if (env->dir_level > 0 && have_n)
    {
        const float amb = 0.18f;
        float ndl = nx * env->dir[0] + ny * env->dir[1] + nz * env->dir[2];
        if (ndl < 0.0f) ndl = 0.0f;
        /* P11.4: l'ombra del rilievo attenua il solo termine direzionale. Con
         * `shade = 1` (nessuna ombra) la formula è identica a prima, bit per bit. */
        /* M-SHADOWS: la mappa d'ombra della direzionale si moltiplica allo
         * stesso fattore; senza mappa (NULL) non si tocca nulla. */
        if (env->shadow != NULL)
            shade *= gmb_3d_shadow_factor(env->shadow, x, y, z);
        if (shade < 0.0f) shade = 0.0f;
        else if (shade > 1.0f) shade = 1.0f;
        const float k = (float)env->dir_level * (1.0f / 255.0f);
        const float f = amb + (1.0f - amb) * ndl * shade;
        lv = (int)((float)lv * (1.0f - k + k * f) + 0.5f);
    }

    if (lv > 255) lv = 255;

    if (env->fog > 0.0f)                              /* buio alla distanza fog */
        lv = gmb3d_fog_apply(lv, env, dist);
    if (env->colormap)                                /* 32 livelli (C-SAME-COLORMAP) */
        lv = gmb3d_colormap_apply(lv);
    return (unsigned char)lv;
}

/* Nucleo RGB di M-LIGHT-COLOR: stessa sequenza del nucleo scalare (lampade,
 * direzionale per pixel, fog, color map), ma i tre canali si portano separati.
 * La direzionale colorata moltiplica il solo termine direzionale:
 *   lv_c = lv_c * (1 - k + k * f * col_c)
 * Con col = (1,1,1) la formula coincide con quella scalare. */
static void gmb3d_light_core_rgb(const gmb_3d_env_t* env, float x, float y, float z,
                                 const float n[3], const unsigned char base[3], float dist,
                                 float shade, unsigned char out[3])
{
    int lv[3] = { (int)base[0], (int)base[1], (int)base[2] };
    if (env == NULL)
    {
        out[0] = (unsigned char)lv[0];
        out[1] = (unsigned char)lv[1];
        out[2] = (unsigned char)lv[2];
        return;
    }

    float nx, ny, nz;
    int have_n = gmb3d_normalize_n(n, &nx, &ny, &nz);

    gmb_3d_env_t local;
    if (!env->prep)
    {
        local = *env;
        gmb_3d_env_prepare(&local);
        env = &local;
    }

    const int add = gmb3d_lamps_add(env, x, y, z, nx, ny, nz, have_n);
    lv[0] += add; lv[1] += add; lv[2] += add;

    if (env->dir_level > 0 && have_n)
    {
        const float amb = 0.18f;
        float ndl = nx * env->dir[0] + ny * env->dir[1] + nz * env->dir[2];
        if (ndl < 0.0f) ndl = 0.0f;
        if (env->shadow != NULL)
            shade *= gmb_3d_shadow_factor(env->shadow, x, y, z);
        if (shade < 0.0f) shade = 0.0f;
        else if (shade > 1.0f) shade = 1.0f;
        const float k = (float)env->dir_level * (1.0f / 255.0f);
        const float f = amb + (1.0f - amb) * ndl * shade;
        const float col[3] = {
            env->dir_colored ? (float)env->dir_r * (1.0f / 255.0f) : 1.0f,
            env->dir_colored ? (float)env->dir_g * (1.0f / 255.0f) : 1.0f,
            env->dir_colored ? (float)env->dir_b * (1.0f / 255.0f) : 1.0f
        };
        for (int c = 0; c < 3; c++)
            lv[c] = (int)((float)lv[c] * (1.0f - k + k * f * col[c]) + 0.5f);
    }

    for (int c = 0; c < 3; c++)
        if (lv[c] > 255) lv[c] = 255;

    if (env->fog > 0.0f)
    {
        if (env->fog_colored)
        {
            const int fc[3] = { env->fog_r, env->fog_g, env->fog_b };
            for (int c = 0; c < 3; c++) lv[c] = gmb3d_fog_apply_c(lv[c], fc[c], env, dist);
        }
        else
        {
            for (int c = 0; c < 3; c++) lv[c] = gmb3d_fog_apply(lv[c], env, dist);
        }
    }
    if (env->colormap)
        for (int c = 0; c < 3; c++) lv[c] = gmb3d_colormap_apply(lv[c]);
    for (int c = 0; c < 3; c++) out[c] = (unsigned char)lv[c];
}

unsigned char gmb_3d_light_eval(const gmb_3d_env_t* env, float x, float y, float z,
                                unsigned char base, float dist)
{
    return gmb3d_light_core(env, x, y, z, NULL, base, dist, 1.0f);
}

unsigned char gmb_3d_light_eval_n(const gmb_3d_env_t* env, float x, float y, float z,
                                  const float n[3], unsigned char base, float dist)
{
    return gmb3d_light_core(env, x, y, z, n, base, dist, 1.0f);
}

unsigned char gmb_3d_light_eval_n_shadow(const gmb_3d_env_t* env, float x, float y, float z,
                                         const float n[3], unsigned char base, float dist,
                                         float shade)
{
    return gmb3d_light_core(env, x, y, z, n, base, dist, shade);
}

void gmb_3d_light_eval_rgb(const gmb_3d_env_t* env, float x, float y, float z,
                           const float n[3], const unsigned char base[3], float dist,
                           float shade, unsigned char out[3])
{
    gmb3d_light_core_rgb(env, x, y, z, n, base, dist, shade, out);
}

/* M-LIGHT-COLOR — luce per faccia (oggetti senza normali): la normale si calcola
 * sulle posizioni MONDO, il coseno quantizza in 0..255 e la miscela ambiente(40)
 * → livello resta intera (scalare neutro: stessi byte di sempre). Con il colore
 * della direzionale la stessa miscela si fa per canale (luce RGB in `lit_rgb`). */
#define GMB3D_FACE_AMBIENT 40
void gmb_3d_light_faces(const float* model, const float* pos, const int* idx,
                        int ntri, int first_vert, int first_tri,
                        const double dir[3], int level,
                        int colored, int lr, int lg, int lb,
                        const gmb_3d_shadow_t* shadow,
                        unsigned char* lit_tri, unsigned char* lit_rgb)
{
    const int cols[3] = { lr, lg, lb };
    double dcol[3] = { 0.0, 0.0, 0.0 };
    if (colored)
        for (int c = 0; c < 3; c++) dcol[c] = (double)level * (double)cols[c] / 255.0;
    for (int t = 0; t < ntri; t++)
    {
        const float* pa = pos + (size_t)(first_vert + idx[(size_t)(first_tri + t) * 3 + 0]) * 3;
        const float* pb = pos + (size_t)(first_vert + idx[(size_t)(first_tri + t) * 3 + 1]) * 3;
        const float* pc = pos + (size_t)(first_vert + idx[(size_t)(first_tri + t) * 3 + 2]) * 3;
        double ax = (double)model[0] * pa[0] + (double)model[4] * pa[1] + (double)model[8]  * pa[2] + (double)model[12];
        double ay = (double)model[1] * pa[0] + (double)model[5] * pa[1] + (double)model[9]  * pa[2] + (double)model[13];
        double az = (double)model[2] * pa[0] + (double)model[6] * pa[1] + (double)model[10] * pa[2] + (double)model[14];
        double bx = (double)model[0] * pb[0] + (double)model[4] * pb[1] + (double)model[8]  * pb[2] + (double)model[12];
        double by = (double)model[1] * pb[0] + (double)model[5] * pb[1] + (double)model[9]  * pb[2] + (double)model[13];
        double bz = (double)model[2] * pb[0] + (double)model[6] * pb[1] + (double)model[10] * pb[2] + (double)model[14];
        double cx = (double)model[0] * pc[0] + (double)model[4] * pc[1] + (double)model[8]  * pc[2] + (double)model[12];
        double cy = (double)model[1] * pc[0] + (double)model[5] * pc[1] + (double)model[9]  * pc[2] + (double)model[13];
        double cz = (double)model[2] * pc[0] + (double)model[6] * pc[1] + (double)model[10] * pc[2] + (double)model[14];
        double e1x = bx - ax, e1y = by - ay, e1z = bz - az;
        double e2x = cx - ax, e2y = cy - ay, e2z = cz - az;
        double nx = e1y * e2z - e1z * e2y;
        double ny = e1z * e2x - e1x * e2z;
        double nz = e1x * e2y - e1y * e2x;
        double nl = sqrt(nx * nx + ny * ny + nz * nz);
        int q = 0;                       /* coseno quantizzato 0..255 */
        if (nl > 1e-12)
        {
            double dot = (nx * dir[0] + ny * dir[1] + nz * dir[2]) / nl;
            if (dot > 0.0)
            {
                q = (int)(dot * 255.0 + 0.5);
                if (q > 255) q = 255;
            }
        }
        /* M-SHADOWS: ombra al centro della faccia (un campione o PCF 2×2).
         * Attenua il solo termine direzionale: q scala di `shade`, così in
         * ombra la faccia resta all'ambiente. Senza mappa q non cambia. */
        if (shadow != NULL && q > 0)
        {
            const float sf = gmb_3d_shadow_factor(shadow,
                (float)((ax + bx + cx) / 3.0), (float)((ay + by + cy) / 3.0),
                (float)((az + bz + cz) / 3.0));
            q = (int)((double)q * (double)sf + 0.5);
            if (q < 0) q = 0; else if (q > 255) q = 255;
        }
        if (!colored)
        {
            int l = GMB3D_FACE_AMBIENT + ((level - GMB3D_FACE_AMBIENT) * q) / 255;
            if (l < 0) l = 0; else if (l > 255) l = 255;
            lit_tri[t] = (unsigned char)l;
        }
        else
        {
            for (int c = 0; c < 3; c++)
            {
                int l = (int)(GMB3D_FACE_AMBIENT + (dcol[c] - GMB3D_FACE_AMBIENT) * (double)q / 255.0 + 0.5);
                if (l < 0) l = 0; else if (l > 255) l = 255;
                lit_rgb[(size_t)t * 3u + (size_t)c] = (unsigned char)l;
            }
        }
    }
}

/* M-TONE — tonemap Reinhard con esposizione 2 letto dall'opzione `scene.tone`
 * (`AI SET OPTION`, nessuna variabile d'ambiente): `x = 2c/255`,
 * `out = round(255*x/(1+x)) = (1022c + 255)/(510 + 4c)`. Intero, deterministico. */
int gmb_3d_tone_active(void)
{
    char v[64];
    if (gmb_opt_get("scene.tone", v, (int)sizeof v) != 0) return 0;
    if (v[0] == '\0' || strcmp(v, "0") == 0) return 0;
    if (strcasecmp(v, "off") == 0 || strcasecmp(v, "false") == 0
        || strcasecmp(v, "no") == 0) return 0;
    return 1;
}

void gmb_3d_tone_apply(uint32_t* px, int w, int h)
{
    const size_t np = (size_t)w * (size_t)h;
    for (size_t i = 0; i < np; i++)
    {
        uint32_t v = px[i];
        int r = (int)((v >> 16) & 0xFFu);
        int g = (int)((v >> 8) & 0xFFu);
        int b = (int)(v & 0xFFu);
        r = (1022 * r + 255) / (510 + 4 * r);
        g = (1022 * g + 255) / (510 + 4 * g);
        b = (1022 * b + 255) / (510 + 4 * b);
        px[i] = ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
    }
}

/* P11.6 — normal map/dettaglio: campiona la seconda immagine in (du, dv) e
 * ruota la normale nel piano tangente prima del nucleo luce. T = est proiettato
 * nel piano della faccia, B = T × N (nord quando la faccia guarda in alto),
 * N = normale del vertice. I byte decodificano (c − 128)/127, così 128 è lo
 * zero esatto e una mappa piatta (128, 128, 255) lascia la normale identica. */
static void gmb3d_detail_normal(const float n[3], float nn[3],
                                const unsigned char* dtex, int dw, int dh,
                                int bilinear, float du, float dv)
{
    nn[0] = n[0]; nn[1] = n[1]; nn[2] = n[2];
    if (dtex == NULL || dw <= 0 || dh <= 0) return;
    gm_tex tx;
    tx.w = dw; tx.h = dh; tx.rgba = (unsigned char*)dtex;
    float rgb[3];
    float a = 1.0f;
    gm_tex_sample_f(&tx, du, dv, bilinear, rgb, &a);
    float vx = (rgb[0] * 255.0f - 128.0f) / 127.0f;
    float vy = (rgb[1] * 255.0f - 128.0f) / 127.0f;
    float vz = (rgb[2] * 255.0f - 128.0f) / 127.0f;
    if (vx < -1.0f) vx = -1.0f; else if (vx > 1.0f) vx = 1.0f;
    if (vy < -1.0f) vy = -1.0f; else if (vy > 1.0f) vy = 1.0f;
    if (vz < -1.0f) vz = -1.0f; else if (vz > 1.0f) vz = 1.0f;
    float N[3] = { n[0], n[1], n[2] };
    float nl = sqrtf(N[0] * N[0] + N[1] * N[1] + N[2] * N[2]);
    if (nl > 1e-12f) { N[0] /= nl; N[1] /= nl; N[2] /= nl; }
    else { N[0] = 0.0f; N[1] = 1.0f; N[2] = 0.0f; }
    float T[3] = { 1.0f - N[0] * N[0], -N[0] * N[1], -N[0] * N[2] };
    float tl = sqrtf(T[0] * T[0] + T[1] * T[1] + T[2] * T[2]);
    if (tl > 1e-6f) { T[0] /= tl; T[1] /= tl; T[2] /= tl; }
    else { T[0] = 0.0f; T[1] = 0.0f; T[2] = 1.0f; }
    float B[3] = { T[1] * N[2] - T[2] * N[1],
                   T[2] * N[0] - T[0] * N[2],
                   T[0] * N[1] - T[1] * N[0] };
    nn[0] = T[0] * vx + B[0] * vy + N[0] * vz;
    nn[1] = T[1] * vx + B[1] * vy + N[1] * vz;
    nn[2] = T[2] * vx + B[2] * vy + N[2] * vz;
}

unsigned char gmb_3d_light_eval_n_detail(const gmb_3d_env_t* env, float x, float y, float z,
                                         const float n[3], unsigned char base, float dist,
                                         float shade, const unsigned char* dtex,
                                         int dw, int dh, int bilinear, float du, float dv)
{
    float nn[3];
    gmb3d_detail_normal(n, nn, dtex, dw, dh, bilinear, du, dv);
    return gmb3d_light_core(env, x, y, z, nn, base, dist, shade);
}

void gmb_3d_light_eval_rgb_detail(const gmb_3d_env_t* env, float x, float y, float z,
                                  const float n[3], const unsigned char base[3], float dist,
                                  float shade, const unsigned char* dtex,
                                  int dw, int dh, int bilinear, float du, float dv,
                                  unsigned char out[3])
{
    float nn[3];
    gmb3d_detail_normal(n, nn, dtex, dw, dh, bilinear, du, dv);
    gmb3d_light_core_rgb(env, x, y, z, nn, base, dist, shade, out);
}
