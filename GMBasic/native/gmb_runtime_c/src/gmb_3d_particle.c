/* gmb_3d_particle.c — SCENE PARTICLE: particelle billboard della scena (M-PARTICLE).
 *
 * `SCENE PARTICLE n, x, y, z, size, r, g, b` dichiara una particella nello slot
 * n (0..63): un quadrato colorato di lato `size` nel mondo, centrato in
 * (x, y, z), sempre rivolto alla camera (billboard). Il disegno passa da
 * `gmb_3d_mesh_draw_env`: clip, depth test, lampade, fog e color map sono gli
 * stessi di ogni altra mesh, e software e hardware danno gli stessi byte.
 *
 * Stato della SCENA: RESET e CLEAR azzerano gli slot come thing e geometria.
 * Nessuna allocazione per frame; colore 0..255 clampato e arrotondato.
 */
#include "gmb_3d_internal.h"

#include <math.h>
#include <string.h>

#define GMB_3D_PARTICLE_SLOTS 64

typedef struct {
    int used;
    float x, y, z, size;
    unsigned char r, g, b;
} gmb_3d_particle_t;

static gmb_3d_particle_t g_particles[GMB_3D_PARTICLE_SLOTS];

void gmb_3d_particle_reset(void)
{
    memset(g_particles, 0, sizeof g_particles);
}

int gmb_3d_particle_any(void)
{
    for (int i = 0; i < GMB_3D_PARTICLE_SLOTS; i++)
        if (g_particles[i].used) return 1;
    return 0;
}

static unsigned char particle_color(double v)
{
    if (v <= 0.0) return 0;
    if (v >= 255.0) return 255;
    return (unsigned char)(int)(v + 0.5);
}

int64_t gmb_scene_particle(int64_t n, double x, double y, double z, double size,
                           double r, double g, double b)
{
    if (n < 0 || n >= GMB_3D_PARTICLE_SLOTS)
    {
        gmb_3d_set_error("SCENE PARTICLE: lo slot deve essere tra 0 e 63");
        return GMB_3D_E_ARG;
    }
    if (!isfinite(x) || !isfinite(y) || !isfinite(z))
    {
        gmb_3d_set_error("SCENE PARTICLE: posizione non finita");
        return GMB_3D_E_ARG;
    }
    if (!isfinite(size) || !(size > 0.0))
    {
        gmb_3d_set_error("SCENE PARTICLE: dimensione positiva e finita");
        return GMB_3D_E_ARG;
    }
    if (!isfinite(r) || !isfinite(g) || !isfinite(b))
    {
        gmb_3d_set_error("SCENE PARTICLE: colore non finito");
        return GMB_3D_E_ARG;
    }
    gmb_3d_particle_t* p = &g_particles[n];
    p->used = 1;
    p->x = (float)x;
    p->y = (float)y;
    p->z = (float)z;
    p->size = (float)size;
    p->r = particle_color(r);
    p->g = particle_color(g);
    p->b = particle_color(b);
    gmb_3d_set_error("");
    return GMB_3D_OK;
}

int gmb_3d_particles_draw(gmb_3d_target_t* t, const float* view, const float* proj,
                          const gmb_3d_env_t* env, gmb_3d_draw_stats_t* stats)
{
    if (t == NULL || view == NULL || proj == NULL) return GMB_3D_E_ARG;
    gmb_3d_draw_stats_t local;
    if (stats == NULL) { stats = &local; memset(stats, 0, sizeof(*stats)); }

    float mvp[16];
    gmb_3d_m4_mul(mvp, proj, view);
    const float rx = view[0], ry = view[4], rz = view[8];
    const float ux = view[1], uy = view[5], uz = view[9];
    const int idx[6] = { 0, 1, 2, 0, 2, 3 };

    for (int i = 0; i < GMB_3D_PARTICLE_SLOTS; i++)
    {
        const gmb_3d_particle_t* p = &g_particles[i];
        if (!p->used) continue;
        const float h = p->size * 0.5f;
        const float pos[12] = {
            p->x - rx * h - ux * h, p->y - ry * h - uy * h, p->z - rz * h - uz * h,
            p->x + rx * h - ux * h, p->y + ry * h - uy * h, p->z + rz * h - uz * h,
            p->x + rx * h + ux * h, p->y + ry * h + uy * h, p->z + rz * h + uz * h,
            p->x - rx * h + ux * h, p->y - ry * h + uy * h, p->z - rz * h + uz * h
        };
        gmb_3d_mesh_t m;
        memset(&m, 0, sizeof(m));
        m.pos = pos;
        m.nv = 4;
        m.idx = idx;
        m.nt = 2;
        gmb_3d_material_t mat;
        memset(&mat, 0, sizeof(mat));
        mat.tint_r = p->r;
        mat.tint_g = p->g;
        mat.tint_b = p->b;
        mat.light = 255;
        mat.two_sided = 1;
        gmb_3d_draw_stats_t s;
        int rc = gmb_3d_mesh_draw_env(t, mvp, &m, &mat, env, &s);
        if (rc != GMB_3D_OK) return rc;
        stats->tris_drawn += s.tris_drawn;
        stats->tris_culled += s.tris_culled;
        stats->pixels += s.pixels;
    }
    return GMB_3D_OK;
}
