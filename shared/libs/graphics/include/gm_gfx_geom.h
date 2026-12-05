/*
 * gm_gfx_geom.h — geometria 3D (riscrittura, dominio 3D).
 *
 * AABB, frustum (estrazione piani + test), matrici di proiezione/vista,
 * decomposizione SRT di una matrice affine.
 */
#ifndef GMMATH_GM_GFX_GEOM_H
#define GMMATH_GM_GFX_GEOM_H

#include "gm_core.h"
#include "gm_vec.h"
#include "gm_mat.h"
#include "gm_quat.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct gm_aabb { gm_vec3 min, max; } gm_aabb;

gm_aabb gm_aabb_make(gm_vec3 min, gm_vec3 max);
gm_aabb gm_aabb_from_points(const gm_vec3 *pts, int n);
int gm_aabb_valid(gm_aabb b);
gm_aabb gm_aabb_merge(gm_aabb a, gm_aabb b);
gm_aabb gm_aabb_transform(gm_aabb b, gm_mat4 m);
gm_vec3 gm_aabb_center(gm_aabb b);
gm_vec3 gm_aabb_extents(gm_aabb b);
int gm_aabb_test_point(gm_aabb b, gm_vec3 p);
int gm_aabb_intersect(gm_aabb a, gm_aabb b);

/* Sfera circoscritta (centro + raggio). Quella da AABB e' deterministica e non
 * iterativa: centro del box, raggio = distanza dall'angolo. `from_points` passa
 * dall'AABB dei punti, quindi non e' la sfera MINIMA (Welzl), ma la contiene. */
typedef struct gm_sphere { gm_vec3 center; gm_real radius; } gm_sphere;
gm_sphere gm_sphere_from_aabb(gm_aabb b);
gm_sphere gm_sphere_from_points(const gm_vec3 *pts, int n);

/* Proiezioni/vista (mat4 column-major, sistema destrorso, clip z in [-1,1]). */
gm_mat4 gm_mat4_perspective(gm_real fovy_rad, gm_real aspect, gm_real znear, gm_real zfar);
gm_mat4 gm_mat4_ortho(gm_real left, gm_real right, gm_real bottom, gm_real top,
                      gm_real znear, gm_real zfar);
gm_mat4 gm_mat4_look_at(gm_vec3 eye, gm_vec3 center, gm_vec3 up);

/* Frustum: 6 piani (a,b,c,d) con a*x+b*y+c*z+d >= 0 dentro. */
typedef struct gm_frustum { gm_vec4 planes[6]; } gm_frustum;
gm_frustum gm_frustum_from_matrix(gm_mat4 m);
int gm_frustum_test_point(gm_frustum f, gm_vec3 p);
int gm_frustum_intersect_aabb(gm_frustum f, gm_aabb b);

/* Decomposizione SRT: m = T * R * S. Ritorna 0 se la matrice è degenere. */
int gm_mat4_decompose_srt(gm_mat4 m, gm_vec3 *scale, gm_quat *rotation, gm_vec3 *translation);

/* ---- camera (da ZINC) ---- */
typedef struct gm_camera {
    gm_vec3 position, right, up, forward;
    gm_real fov, aspect, znear, zfar;
} gm_camera;

/* Camera prospettica da posizione, target e up. */
gm_camera gm_camera_make(gm_vec3 position, gm_vec3 target, gm_vec3 up);
gm_camera gm_camera_perspective(gm_vec3 position, gm_vec3 target, gm_vec3 up,
                                gm_real fov_rad, gm_real aspect, gm_real znear, gm_real zfar);
gm_mat4 gm_camera_view(const gm_camera *c);
gm_mat4 gm_camera_projection(const gm_camera *c);
gm_mat4 gm_camera_view_projection(const gm_camera *c);
/* Orbita attorno a target: yaw/pitch (radianti), radius. */
void gm_camera_orbit(gm_camera *c, gm_vec3 target, gm_real yaw, gm_real pitch, gm_real radius);
void gm_camera_translate(gm_camera *c, gm_vec3 delta);
/* Direzione del raggio dal NDC ([-1,1]²) nel mondo. */
gm_vec3 gm_camera_ndc_ray_dir(const gm_camera *c, gm_real ndc_x, gm_real ndc_y);

/* ---- proiezione schermo (pixel) ----
 *
 * `view_proj` = projection * view (clip z in [-1,1], come il kernel). Il viewport
 * e' in pixel e usa la stessa mappa del rasterizzatore: (0,0) e' l'angolo in alto
 * a sinistra, y cresce verso il basso, il pixel x va da 0 a viewport_w-1.
 * `screen.z` e' la profondita' NDC ([-1,1], vicino = -1), non il valore di depth
 * del target (distanza di vista).
 * Ritorno: 1 = proiettato, 0 = punto non proiettabile (w <= 0, dietro la camera)
 * o matrice non invertibile, -1 = argomenti invalidi. In caso 0/-1 non scrive. */
int gm_mat4_project(gm_mat4 view_proj, gm_vec3 world,
                    gm_real viewport_w, gm_real viewport_h, gm_vec3 *screen);
int gm_mat4_unproject(gm_mat4 view_proj, gm_vec3 screen,
                      gm_real viewport_w, gm_real viewport_h, gm_vec3 *world);

/* ---- angoli di Eulero ----
 *
 * Inversa della convenzione del motore: R = Ry(yaw) * Rx(pitch) * Rz(roll),
 * destrorsa, radianti, matrice column-major. Legge la sola parte rotazionale:
 * le colonne vengono normalizzate, quindi tollera la scala (m = T*R*S) ma non
 * lo shear. Caso gimbal (|cos pitch| ~ 0): roll = 0 e yaw assorbe la differenza,
 * l'unica coppia rappresentabile.
 * Ritorno: 1 = scritto, 0 = matrice degenere (colonna nulla), non scrive. */
int gm_mat4_extract_euler(gm_mat4 m, gm_real *yaw, gm_real *pitch, gm_real *roll);

#ifdef __cplusplus
}
#endif

#endif /* GMMATH_GM_GFX_GEOM_H */
