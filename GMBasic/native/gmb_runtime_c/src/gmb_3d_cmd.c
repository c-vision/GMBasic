/* gmb_3d_cmd.c — superficie dei comandi BASIC del motore 3D (P2, specifica §2.4).
 *
 * Il BASIC non maneggia handle: il dominio `WORLD` lavora su UN mondo corrente,
 * come gli altri domini a stato globale (DBF, ISAM, …). Questo file è SOLO la
 * faccia C delle funzioni `gmb_3d_*`: nessuna logica, nessuna copia di stato
 * (§0bis: la logica vive una volta sola, in gmb_3d_time.c/gmb_3d_io.c).
 *
 * Comandi:  WORLD LOAD|CLOSE|TICK, SECMOVE, HEIGHT, ANIM, SCROLL, LIGHTFX, LAMP
 * Letture:  WORLD.MOVING, WORLD.LIGHTNOW, WORLD.TIME, WORLD.FLOORZ, WORLD.CEILZ
 *           (funzioni: leggono e basta)
 *
 * In coda la superficie SCENE (P3): le stesse funzioni servono i comandi
 * `SCENE` delle quattro gambe e le `DECLARE NATIVE ... LIB "gmb_3d"`.
 */
/* png_decode + read_whole_file: l'UNICO decode PNG del runtime (gmb_image.c usa gli
 * stessi due, §0bis). Sono in gmb_graphics_internal.h perché servono anche a texture
 * 2D, sprite e screenshot. */
#include "gmb_3d_internal.h"
#include "gmb_graphics_internal.h"
/* Guardia GPM di SCENE PRESENT: gmb_c99gpm_active()/gmb_cur() — gli stessi simboli
 * (riferimenti FORTI) con cui gmb_3d_frame.c protegge il claim del renderer. */
#include "gmb_c99gpm.h"
/* gmb_raise_error: l'errore controllato delle superfici SCENE diventa un errore
 * BASIC catturabile (ON ERROR/TRY) sulla gamba C99Native. */
#include "gmb_runtime.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

/* ═══ SCENE — superficie del renderer mesh (P3) ═════════════════════════════
 *
 * Un solo stato di scena per processo, come WORLD (§2.0: il BASIC non maneggia
 * handle). Qui vive SOLO l'accumulo della geometria e la scelta del materiale;
 * il disegno è `gmb_3d_mesh_draw` (gmb_3d_frame.c), la profondità è la sua e il
 * campionamento delle texture è `gm_tex_sample` (§0bis: nessuna copia).
 *
 * Una implementazione, due facce: i comandi `SCENE` (piano §4.2) e le
 * `DECLARE NATIVE ... LIB "gmb_3d"` chiamano queste stesse funzioni. L'ABI è
 * `int64_t`/`double`/`const char*` perché è quella che il FFI sa passare.
 *
 * Winding: antiorario VISTO DA FUORI (come il kernel). `BOX` riusa la geometria
 * del cubo unitario con le facce già orientate; una faccia inversa finisce nei
 * contatori come back-face, non sullo schermo.
 */

/* I tetti statici sono diventati CAPACITÀ DINAMICA (gmb_3d_scene_buf.c, P5):
 * si parte dai valori storici e si raddoppia alla dichiarazione della
 * geometria, così i 200k triangoli dell'accettazione ci stanno. Qui resta solo
 * il fondo della scena. */
#define GMB_SCENE_BG        0x0F1729u   /* lo stesso fondo dell'oracolo */
#define GMB_SCENE_PI        3.14159265358979

/* Una faccia del cubo unitario ha una luce fissa: il kernel ha UNA luce per
 * draw, quindi l'ombreggiatura delle 6 facce si ottiene con 6 draw (tinta per
 * faccia, non una seconda illuminazione). */
static const unsigned char g_scene_face_light[6] = { 220, 160, 255, 110, 190, 140 };

static const float g_scene_unit_pos[24 * 3] = {
    /* +X */  1,-1,-1,  1, 1,-1,  1, 1, 1,  1,-1, 1,
    /* -X */ -1,-1, 1, -1, 1, 1, -1, 1,-1, -1,-1,-1,
    /* +Y */ -1, 1,-1, -1, 1, 1,  1, 1, 1,  1, 1,-1,
    /* -Y */ -1,-1, 1, -1,-1,-1,  1,-1,-1,  1,-1, 1,
    /* +Z */ -1,-1, 1,  1,-1, 1,  1, 1, 1, -1, 1, 1,
    /* -Z */  1,-1,-1, -1,-1,-1, -1, 1,-1,  1, 1,-1
};
/* Le stesse 4 UV per ognuna delle 6 facce (indice locale del vertice = i & 3). */
static const float g_scene_unit_uv[4 * 2] = {
    0,1, 1,1, 1,0, 0,0
};
static const int g_scene_unit_idx[12 * 3] = {
     0, 1, 2,  0, 2, 3,
     4, 5, 6,  4, 6, 7,
     8, 9,10,  8,10,11,
    12,13,14, 12,14,15,
    16,17,18, 16,18,19,
    20,21,22, 20,22,23
};

/* La geometria (vertici, triangoli, oggetti) e i suoi scratch vivono in
 * gmb_3d_scene_buf.c, che ne possiede i buffer e la crescita dinamica: qui si
 * nomina solo, così la facciata resta una facciata (§0bis: una sola sede).
 * `gmb_scene_obj_t` e le capacità (INIT/MAX) stanno in gmb_3d_internal.h. */
#define g_scene (*gmb_3d_scene_geom())

#define GMB_SCENE_MAX_THINGS 256

/* Il thing (M-THINGS) è dichiarato in gmb_3d_internal.h: lo leggono anche i raggi
 * (gmb_3d_ray.c), che ne hanno un accessore in sola lettura qui sotto. */
typedef gmb_3d_scene_thing_rt gmb_scene_thing_t;

static gmb_3d_target_t g_scene_target;   /* argb != NULL = target allocato */
static double  g_scene_fov = 60.0;
/* Far del tronco di vista del RENDER (P10): 300 unità è il default storico — con il
 * terreno (tile da ~1,9 km) servono migliaia di unità, quindi la forma a quattro
 * argomenti di `SCENE VIEW` lo dichiara. Senza, tutto resta come prima: un valore di
 * scena, non un parametro di ogni comando. */
static double  g_scene_proj_far = 300.0;
/* Destinazione nella pagina 2D attiva (SCENE VIEW a 5 argomenti). 0,0 = forma a tre
 * argomenti: la copia di PRESENT parte dall'angolo in alto a sinistra, come sempre. */
static int     g_scene_view_dx = 0;
static int     g_scene_view_dy = 0;
static float   g_scene_eye[3] = { 0.0f, 1.5f, 6.0f };
static float   g_scene_yaw = 0.0f, g_scene_pitch = 0.0f, g_scene_roll = 0.0f;
/* Buffer della geometria: puntatori e capacità stanno in `g_scene` (vedi sopra). */

/* Luce direzionale per faccia (idea #4). `SCENE LIGHT dx, dy, dz, livello` imposta la
 * direzione VERSO la luce (il vettore L di Lambert); la normale di faccia si calcola a
 * ogni RENDER dalle posizioni MONDO (dopo il modello), quindi anche un cubo ruotato si
 * illumina come è davvero. Aritmetica: normale e prodotto scalare in double (la
 * geometria è in virgola), ma il coseno viene quantizzato UNA volta in un intero 0..255
 * e da lì la miscela ambiente→luce è intera: `amb + (livello - amb) * q / 255`. Il
 * calcolo sta in `gmb_3d_light.c` (una sola sede), quindi le quattro gambe danno gli
 * stessi byte.
 *
 * Con LIGHT attiva la luce calcolata SOSTITUISCE la tabella fissa delle 6 facce del cubo
 * (che è una stilizzazione); senza LIGHT tutto resta com'era, hash compresi. */

static int      g_scene_lit = 0;
static double   g_scene_light_dir[3] = { 0.0, 1.0, 0.0 };
static int      g_scene_light_level = 255;
/* M-LIGHT-COLOR: colore della direzionale 0..255 per canale. 255,255,255 è il
 * bianco (percorso di sempre); la forma a 4 argomenti lo riporta a bianco. */
static int      g_scene_light_r = 255, g_scene_light_g = 255, g_scene_light_b = 255;
/* `g_scene.lit_tri`: luce calcolata per triangolo quando LIGHT è attiva. */

/* Flag di MATERIALE (idea #5): il kernel li ha già in `gmb_3d_material_t` (bilinear,
 * masked, two_sided) ma il BASIC non li raggiungeva. `SCENE SMOOTH|ALPHA|TWOSIDED on|off`
 * li espone senza toccare il rasterizzatore. I default sono quelli STORICI — bilineare
 * attivo, alpha-test attivo, back-face cull attivo — quindi ogni scena che non chiama i
 * nuovi verbi dà gli stessi byte di prima (hash dei MiniTest invariati). Sono stato del
 * materiale: sopravvivono a RESET, come TEXTURE e LIGHT. */
static int g_scene_smooth = 1;        /* 1 = bilineare, 0 = nearest */
static int g_scene_alpha = 1;         /* 1 = alpha 0 scartato (alpha-test) */
static int g_scene_two_sided = 0;     /* 1 = niente back-face cull */
static int g_scene_aa = 0;            /* 1 = SSAA 2x per draw (spento: come P4) */
/* Contatori in `g_scene`: nv, nt, nobj, cur (capacità: cap_v, cap_t, cap_o). */
/* Banco delle texture (SCENE v2): il BASIC può nominare fino a OTTO slot, ma la
 * scena ne disegna UNA alla volta. Lo slot selezionato è «la texture corrente», e
 * `g_scene_tex` punta sempre al suo buffer: RENDER, SKY e THING leggono quella
 * sola sede, quindi non esiste una seconda copia della texture corrente.
 * Il numero di slot è GMB_3D_SCENE_TEXTURE_SLOTS (gmb_3d.h): lo legge anche il gate. */
/* P8/TEX-SHARE: `key` è la chiave di CONDIVISIONE dell'immagine (percorso canonico
 * del file, o hash dei pixel per le immagini dentro il GLB). Due caricamenti che
 * producono la stessa chiave usano lo STESSO slot: l'immagine si decodifica e si
 * occupa una volta sola. NULL = slot nato da una scacchiera procedurale. */
typedef struct { unsigned char* px; int w, h; char* key; } scene_tex_slot_t;
static scene_tex_slot_t g_tex_bank[GMB_3D_SCENE_TEXTURE_SLOTS];
static int     g_tex_cur = 0;                 /* 0-based: slot 1 del BASIC */
static unsigned char* g_scene_tex = NULL;
static int     g_scene_tex_w = 0, g_scene_tex_h = 0;

/* Riallinea la texture corrente al suo slot. Unico punto in cui i due stati
 * possono divergere, quindi lo chiama solo set_texture e il selettore di slot. */
static void scene_tex_sync(void)
{
    g_scene_tex = g_tex_bank[g_tex_cur].px;
    g_scene_tex_w = g_tex_bank[g_tex_cur].w;
    g_scene_tex_h = g_tex_bank[g_tex_cur].h;
}
static gmb_3d_draw_stats_t g_scene_stats;
static uint64_t g_scene_hash = 0;

/* P4 — ambiente della scena: lampade (M-LIGHT), fog e FAR (M-FOG), colormap a
 * 32 livelli (C-SAME-COLORMAP), cielo per angolo (M-SKY) e thing (M-THINGS).
 * Sono stato della SCENA e sopravvivono a RESET? No: RESET azzera tutto tranne
 * texture e flag di materiale, come gia' faceva per la geometria. */
static gmb_3d_env_t g_scene_env;
static int      g_scene_colormap = 0;
static unsigned char* g_scene_sky = NULL;
static int      g_scene_sky_w = 0, g_scene_sky_h = 0;
static float    g_scene_sky_repeat = 1.0f, g_scene_sky_shift = 0.0f;
static gmb_scene_thing_t g_scene_thing[GMB_SCENE_MAX_THINGS];

/* accessore MUTABILE per i verbi per-thing (gmb_3d_scene_obj.c): l'array resta di
 * questo file, una sola copia (§0bis). NULL = slot fuori range o mai dichiarato:
 * i verbi rispondono con lo stesso messaggio canonico. */
gmb_3d_scene_thing_rt* gmb_3d_scene_thing_mut(int64_t n)
{
    if (n < 0 || n >= GMB_SCENE_MAX_THINGS) return NULL;
    if (!g_scene_thing[n].used) return NULL;
    return (gmb_3d_scene_thing_rt*)&g_scene_thing[n];
}

/* accessore in sola lettura per i raggi (gmb_3d_ray.c): l'array resta di questo
 * file, una sola copia (§0bis). */
const gmb_3d_scene_thing_rt* gmb_3d_scene_things(int* count)
{
    if (count) *count = GMB_SCENE_MAX_THINGS;
    return g_scene_thing;
}

/* Matrici e culling per oggetto vivono in gmb_3d_scene.c (P5): qui si chiamano
 * soltanto, così questo file resta la facciata dei comandi e sta sotto le 1200
 * righe (§0quater). */

/* --- accumulo della geometria -------------------------------------------- */

/* `n` NULL = vertice senza normale. Le normali sono per OGGETTO, non per vertice:
 * il primo vertice decide, e uno che non concorda e' un errore esplicito (non si
 * mescolano vertici con e senza, altrimenti la normale sarebbe 0 per alcuni). */
/* Messaggio canonico + E_ARG: UNA sede per le superfici SCENE. Il testo arriva
 * alle quattro gambe tramite gmb_3d_last_error() e diventa un errore BASIC di
 * runtime, quindi deve essere stabile e identico ovunque (suite negativa
 * tools/sh/check_scene_negatives.sh). */
static int g_scene_err(const char* msg)
{
    gmb_3d_set_error(msg);
    return GMB_3D_E_ARG;
}

/* NaN e Inf non hanno senso in una scena: entrano nel kernel come coordinate e
 * producono pixel casuali in silenzio. Qui si rifiutano. */
static int g_scene_finite(const char* msg, double v)
{
    return isfinite(v) ? GMB_3D_OK : g_scene_err(msg);
}

static int g_scene_push_vert_ex(float x, float y, float z, float u, float v, const float* n)
{
    if (g_scene.cur < 0)
        return g_scene_err("SCENE VERTEX: nessun oggetto corrente (SCENE OBJECT prima)");
    /* P5: crescita dinamica (raddoppio) alla DICHIARAZIONE, mai nel frame. */
    if (gmb_3d_scene_reserve_verts(g_scene.nv + 1) != GMB_3D_OK) return GMB_3D_E_ARG;
    gmb_scene_obj_t* o = &g_scene.obj[g_scene.cur];
    int has = (n != NULL);
    if (o->nvert == 0) o->has_nrm = (unsigned char)has;
    else if (o->has_nrm != has)
        return g_scene_err("SCENE VERTEX: normali miste con e senza nello stesso oggetto");
    int fc = g_scene_finite("SCENE VERTEX: coordinate non finite", x);
    if (fc == GMB_3D_OK) fc = g_scene_finite("SCENE VERTEX: coordinate non finite", y);
    if (fc == GMB_3D_OK) fc = g_scene_finite("SCENE VERTEX: coordinate non finite", z);
    if (fc == GMB_3D_OK) fc = g_scene_finite("SCENE VERTEX: UV non finite", u);
    if (fc == GMB_3D_OK) fc = g_scene_finite("SCENE VERTEX: UV non finite", v);
    if (fc != GMB_3D_OK) return fc;
    g_scene.pos[g_scene.nv * 3 + 0] = x;
    g_scene.pos[g_scene.nv * 3 + 1] = y;
    g_scene.pos[g_scene.nv * 3 + 2] = z;
    /* P5: il primo vertice dell'oggetto apre l'AABB, gli altri lo allargano. */
    if (o->nvert == 0)
    {
        o->bmin[0] = o->bmax[0] = x;
        o->bmin[1] = o->bmax[1] = y;
        o->bmin[2] = o->bmax[2] = z;
    }
    else
    {
        if (x < o->bmin[0]) o->bmin[0] = x; else if (x > o->bmax[0]) o->bmax[0] = x;
        if (y < o->bmin[1]) o->bmin[1] = y; else if (y > o->bmax[1]) o->bmax[1] = y;
        if (z < o->bmin[2]) o->bmin[2] = z; else if (z > o->bmax[2]) o->bmax[2] = z;
    }
    g_scene.uv[g_scene.nv * 2 + 0] = u;
    g_scene.uv[g_scene.nv * 2 + 1] = v;
    if (has)
    {
        g_scene.nrm[g_scene.nv * 3 + 0] = n[0];
        g_scene.nrm[g_scene.nv * 3 + 1] = n[1];
        g_scene.nrm[g_scene.nv * 3 + 2] = n[2];
    }
    /* P11.4: un vertice nuovo nasce in luce; solo il terreno con SHADOW acceso
     * riscrive la sua voce nella banda d'ombra. */
    if (g_scene.shade != NULL) g_scene.shade[g_scene.nv] = 255;
    g_scene.nv++;
    o->nvert++;
    return GMB_3D_OK;
}

static int g_scene_push_vert(float x, float y, float z, float u, float v)
{
    return g_scene_push_vert_ex(x, y, z, u, v, NULL);
}

static int g_scene_push_tri_tex(int a, int b, int c, unsigned char light, unsigned char tex)
{
    if (g_scene.cur < 0)
        return g_scene_err("SCENE QUAD: nessun oggetto corrente (SCENE OBJECT prima)");
    if (gmb_3d_scene_reserve_tris(g_scene.nt + 1) != GMB_3D_OK) return GMB_3D_E_ARG;
    if (a < 0 || b < 0 || c < 0
        || a >= g_scene.obj[g_scene.cur].nvert || b >= g_scene.obj[g_scene.cur].nvert
        || c >= g_scene.obj[g_scene.cur].nvert)
        return g_scene_err("SCENE QUAD: indice di vertice fuori range");
    g_scene.idx[g_scene.nt * 3 + 0] = a;
    g_scene.idx[g_scene.nt * 3 + 1] = b;
    g_scene.idx[g_scene.nt * 3 + 2] = c;
    g_scene.light[g_scene.nt] = light;
    /* P8/GLTF-MULTI: 0 = texture dell'oggetto (TRI/QUAD/BOX restano byte identici). */
    if (g_scene.tri_tex != NULL) g_scene.tri_tex[g_scene.nt] = tex;
    g_scene.nt++;
    g_scene.obj[g_scene.cur].ntri++;
    return GMB_3D_OK;
}

static int g_scene_push_tri(int a, int b, int c, unsigned char light)
{
    return g_scene_push_tri_tex(a, b, c, light, 0u);
}

static int g_scene_clampi(int64_t v)
{
    return (v < 0) ? 0 : (v > 255 ? 255 : (int)v);
}

/* Canale di colore 0..255: il clamp viene PRIMA del cast, così un double finito
 * enorme (es. 1e30) non arriva mai a un cast intero fuori range (UB in C).
 * Dopo i guard 0..255 il valore è già nel range e il cast è sicuro. */
static int g_scene_color_byte(double v)
{
    if (v <= 0.0) return 0;
    if (v >= 255.0) return 255;
    return (int)(v + 0.5);
}

/* --- comandi -------------------------------------------------------------- */

int64_t gmb_scene_reset(void)
{
    /* Contatori a zero, capacità CONSERVATA: un RESET non alloca. */
    gmb_3d_scene_geom_clear();
    memset(&g_scene_stats, 0, sizeof(g_scene_stats));
    g_scene_hash = 0;
    gmb_3d_env_clear(&g_scene_env);
    g_scene_colormap = 0;
    memset(g_scene_thing, 0, sizeof(g_scene_thing));
    gmb_3d_ray_reset();
    gmb_3d_stats_reset();   /* renders/renders_max del frame (M-STATS) */
    gmb_3d_key_reset(); gmb_3d_skin_reset(); gmb_3d_sound_reset();   /* M-KEY/M-SKIN/M-SND */
    gmb_3d_particle_reset();   /* M-PARTICLE: le particelle sono contenuto della scena */
    gmb_3d_terrain_scene_cleared();   /* P10: i tile non sono più nella scena */
    free(g_scene_sky);
    g_scene_sky = NULL;
    g_scene_sky_w = g_scene_sky_h = 0;
    g_scene_sky_repeat = 1.0f;
    g_scene_sky_shift = 0.0f;
    g_scene_eye[0] = 0.0f; g_scene_eye[1] = 1.5f; g_scene_eye[2] = 6.0f;
    g_scene_yaw = 0.0f;
    g_scene_pitch = 0.0f;
    g_scene_roll = 0.0f;
    gmb_3d_actor_reset();   /* corpo ai default M-PLAYER, zone azzerate */
    g_scene_fov = 60.0;
    g_scene_proj_far = 300.0;
    g_scene_view_dx = 0;   /* la destinazione appartiene alla vista, non al target */
    g_scene_view_dy = 0;
    gmb_3d_set_error("");
    return GMB_3D_OK;
}

int64_t gmb_scene_target_close(void)
{
    gmb_3d_target_free(&g_scene_target);
    memset(&g_scene_target, 0, sizeof(g_scene_target));
    gmb_scene_pick_attach(&g_scene_target);   /* distacca il buffer di pick dal target chiuso */
    gmb_3d_set_error("");
    return GMB_3D_OK;
}

/* Unica sede della vista: la forma a tre argomenti è quella a cinque con origine 0,0
 * e far 300; la forma a quattro (w, h, fov, far) dichiara il far del tronco.
 * `x, y` non toccano il target né la rasterizzazione: dicono solo DOVE la copia di
 * PRESENT atterra nella pagina 2D (sotto-rettangolo, scissor ai bordi della pagina). */
#define GMB_SCENE_FAR_DEFAULT 300.0
#define GMB_SCENE_FAR_MAX 10000000.0   /* un milione di km: oltre non è più scena terrestre */
static int64_t scene_view_core(int64_t x, int64_t y, int64_t w, int64_t h,
                               double fov_deg, double far_plane)
{
    if (w <= 0 || h <= 0 || w > 8192 || h > 8192)
        return g_scene_err("SCENE VIEW: w e h devono essere tra 1 e 8192");
    if (x < 0 || y < 0 || x > 8192 || y > 8192)
        return g_scene_err("SCENE VIEW: x e y devono essere tra 0 e 8192");
    if (!isfinite(fov_deg))
        return g_scene_err("SCENE VIEW: fov deve essere un numero finito");
    if (fov_deg <= 1.0 || fov_deg >= 179.0)
        return g_scene_err("SCENE VIEW: fov deve essere tra 1 e 179 gradi");
    if (!isfinite(far_plane))
        return g_scene_err("SCENE VIEW: far deve essere un numero finito");
    /* Il near resta 0,1: il far deve stare sopra, altrimenti il tronco è degenere. */
    if (far_plane <= 0.1 || far_plane > GMB_SCENE_FAR_MAX)
        return g_scene_err("SCENE VIEW: far deve essere tra 0.1 e 1e7");
    int rc = gmb_3d_target_alloc(&g_scene_target, (int)w, (int)h);
    if (rc != GMB_3D_OK) return rc;
    g_scene_fov = fov_deg;
    g_scene_proj_far = far_plane;
    g_scene_view_dx = (int)x;
    g_scene_view_dy = (int)y;
    rc = gmb_3d_target_clear(&g_scene_target, GMB_SCENE_BG, 0.0f);
    if (rc != GMB_3D_OK) return rc;
    return gmb_scene_pick_attach(&g_scene_target);   /* SCENE PICK acceso: id della nuova dimensione */
}

int64_t gmb_scene_view_at(int64_t x, int64_t y, int64_t w, int64_t h, double fov_deg)
{
    return scene_view_core(x, y, w, h, fov_deg, GMB_SCENE_FAR_DEFAULT);
}

int64_t gmb_scene_view(int64_t w, int64_t h, double fov_deg)
{
    return scene_view_core(0, 0, w, h, fov_deg, GMB_SCENE_FAR_DEFAULT);
}

int64_t gmb_scene_view_far(int64_t w, int64_t h, double fov_deg, double far_plane)
{
    return scene_view_core(0, 0, w, h, fov_deg, far_plane);
}

void gmb_scene_view_origin(int* x, int* y)
{
    if (x) *x = g_scene_view_dx;
    if (y) *y = g_scene_view_dy;
}

/* SCENE SHADOWS 0..2 — ombre della luce direzionale (M-SHADOWS). Lo stato e la
 * mappa vivono in `gmb_3d_shadow.c`: qui solo superficie e validazione. È
 * un'impostazione di resa, quindi sopravvive a RESET come DEBUG/AA/PICK. */
int64_t gmb_scene_shadows(int64_t mode)
{
    if (mode < 0 || mode > 2)
        return g_scene_err("SCENE SHADOWS: modo 0..2 (0 spento, 1 dura, 2 PCF)");
    gmb_3d_shadow_set((int)mode);
    gmb_3d_set_error("");
    return GMB_3D_OK;
}

/* SCENE DEBUG 0..3 — overlay diagnostico (P3 §4.3). Lo stato e il disegno vivono nel
 * modulo del rasterizzatore (`gmb_3d_frame.c`): qui solo la superficie del comando e la
 * validazione. È un'impostazione di visualizzazione, quindi sopravvive a RESET come i
 * flag di materiale; `SCENE DEBUG 0` la spegne. */
int64_t gmb_scene_debug(int64_t mode)
{
    if (mode < 0 || mode > 3)
        return g_scene_err("SCENE DEBUG: modo 0..3 (0 spento, 1 wireframe, 2 +frustum, 3 +normali)");
    gmb_3d_debug_set((int)mode);
    gmb_3d_set_error("");
    return GMB_3D_OK;
}

/* Chiave di condivisione a partire da un percorso: il file canonico, così due
 * modelli che citano lo stesso PNG con percorsi relativi diversi (o `SCENE TEXTURE
 * "x.png"` dalla cwd) trovano lo stesso slot. Se il percorso non si canonicalizza
 * (file assente) vale la stringa com'è: identica = stessa immagine. */
void gmb_3d_tex_key_path(const char* path, char* out, size_t cap)
{
    if (out == NULL || cap == 0) return;
    out[0] = '\0';
    if (path == NULL || *path == '\0') return;
    char real[1024];
    if (realpath(path, real) != NULL) snprintf(out, cap, "%s", real);
    else snprintf(out, cap, "%s", path);
}

static char* scene_dup(const char* s)
{
    size_t n = strlen(s) + 1u;
    char* p = (char*)malloc(n);
    if (p != NULL) memcpy(p, s, n);
    return p;
}

static void scene_tex_slot_clear(int i)
{
    free(g_tex_bank[i].px);
    free(g_tex_bank[i].key);
    g_tex_bank[i].px = NULL;
    g_tex_bank[i].key = NULL;
    g_tex_bank[i].w = g_tex_bank[i].h = 0;
}

/* Sostituzione ATOMICA della texture corrente, unica sede: la usano la
 * scacchiera procedurale (gmb_3d_scene_tex.c) e il PNG, e la leggono RENDER,
 * SKY e THING. Con una chiave lo slot entra nel giro della condivisione. */
static void scene_set_texture_key(unsigned char* buf, int w, int h, const char* key)
{
    scene_tex_slot_clear(g_tex_cur);
    g_tex_bank[g_tex_cur].px = buf;
    g_tex_bank[g_tex_cur].w = w;
    g_tex_bank[g_tex_cur].h = h;
    if (key != NULL && *key != '\0') g_tex_bank[g_tex_cur].key = scene_dup(key);
    scene_tex_sync();
}

void gmb_3d_scene_set_texture(unsigned char* buf, int w, int h)
{
    scene_set_texture_key(buf, w, h, NULL);
}

/* SCENE TEXTURE "file.png": il PNG diventa il materiale di tutti i draw successivi.
 *
 * ATOMICO: la texture si sostituisce solo a decode e conversione riusciti, così un
 * percorso sbagliato non lascia la scena senza texture (e l'errore resta leggibile
 * da gmb_3d_last_error(), come per WORLD LOAD). La riga 0 del PNG resta in ALTO:
 * è la convenzione che il kernel (`gm_tex_sample`) e `SCENE BOX` già usano. */
/* Decodifica di un PNG in RGBA8 (0xAARRGGBB del decoder → RGBA del materiale):
 * UNA sede, la usano `SCENE TEXTURE` e l'immagine del terreno (P11.1b). `who` è
 * il nome del comando, così il messaggio d'errore nomina l'elemento giusto.
 * ATOMICO: su errore non produce buffer e il chiamante non tocca nulla. */
static int64_t scene_load_png(const char* who, const char* path,
                              unsigned char** out_buf, int* out_w, int* out_h)
{
    char msg[160];
    *out_buf = NULL; *out_w = 0; *out_h = 0;
    if (path == NULL || *path == '\0')
    {
        snprintf(msg, sizeof msg, "%s: manca il percorso del PNG", who);
        gmb_3d_set_error(msg);
        return GMB_3D_E_ARG;
    }

    size_t len = 0;
    unsigned char* data = read_whole_file(path, &len);
    if (data == NULL)
    {
        snprintf(msg, sizeof msg, "%s: file non leggibile", who);
        gmb_3d_set_error(msg);
        return GMB_3D_E_IO;
    }

    uint32_t* px = NULL;
    int w = 0, h = 0;
    int rc = png_decode(data, len, &px, &w, &h);
    free(data);
    if (rc != 0 || px == NULL)
    {
        free(px);
        snprintf(msg, sizeof msg, "%s: PNG non decodificabile", who);
        gmb_3d_set_error(msg);
        return GMB_3D_E_IO;
    }
    if (w <= 0 || h <= 0 || w > 4096 || h > 4096)
    {
        free(px);
        snprintf(msg, sizeof msg, "%s: dimensioni fuori limite (max 4096 per lato)", who);
        gmb_3d_set_error(msg);
        return GMB_3D_E_ARG;
    }

    /* 0xAARRGGBB (decoder) -> RGBA8 (materiale). */
    size_t np = (size_t)w * (size_t)h;
    unsigned char* buf = (unsigned char*)malloc(np * 4u);
    if (buf == NULL)
    {
        free(px);
        return GMB_3D_E_NOMEM;
    }
    for (size_t i = 0; i < np; i++)
    {
        uint32_t v = px[i];
        buf[i * 4 + 0] = (unsigned char)((v >> 16) & 0xFFu);
        buf[i * 4 + 1] = (unsigned char)((v >> 8) & 0xFFu);
        buf[i * 4 + 2] = (unsigned char)(v & 0xFFu);
        buf[i * 4 + 3] = (unsigned char)((v >> 24) & 0xFFu);
    }
    free(px);
    *out_buf = buf; *out_w = w; *out_h = h;
    return GMB_3D_OK;
}

int64_t gmb_scene_texture_file(const char* path)
{
    unsigned char* buf = NULL;
    int w = 0, h = 0;
    const int64_t rc = scene_load_png("SCENE TEXTURE", path, &buf, &w, &h);
    if (rc != GMB_3D_OK) return rc;

    /* Sostituzione nello SLOT corrente (set_texture è l'unica sede): le due forme
     * di SCENE TEXTURE restano atomiche, slot compreso. La chiave è il file, così
     * un modello che cita lo stesso PNG riusa questo slot invece di decodificarlo. */
    char key[1024];
    gmb_3d_tex_key_path(path, key, sizeof(key));
    scene_set_texture_key(buf, w, h, key);
    gmb_3d_set_error("");
    return GMB_3D_OK;
}

/* --- banco delle texture: SCENE TEXTURE n, <sorgente> --------------------
 * `n` è lo slot 1..8 (1-based, come gli id di SCENE.PICK e gli oggetti di
 * KEY/LOD). Caricare uno slot lo RENDE corrente: la scena ne disegna una sola,
 * quindi «carica e seleziona» è un solo gesto. Lo slot precedente resta intatto:
 * un errore di decode non lascia la scena senza texture (atomico come la forma a
 * un argomento). 0 non significa «corrente»: uno slot inesistente è E_ARG. */
static int64_t scene_tex_slot_check(int64_t n)
{
    if (n < 1 || n > GMB_3D_SCENE_TEXTURE_SLOTS)
        return g_scene_err("SCENE TEXTURE: lo slot deve essere tra 1 e 8");
    return GMB_3D_OK;
}

/* Scacchiera procedurale in uno slot (TEXTURE n, celle). */
int64_t gmb_scene_texture_slot(int64_t n, int64_t cells)
{
    int64_t rc = scene_tex_slot_check(n);
    if (rc != GMB_3D_OK) return rc;
    const int save = g_tex_cur;
    g_tex_cur = (int)n - 1;
    rc = gmb_scene_checker(cells);
    if (rc != GMB_3D_OK)
    {
        g_tex_cur = save;
        scene_tex_sync();
    }
    return rc;
}

/* PNG in uno slot (TEXTURE n, "file.png"). */
int64_t gmb_scene_texture_slot_file(int64_t n, const char* path)
{
    int64_t rc = scene_tex_slot_check(n);
    if (rc != GMB_3D_OK) return rc;
    const int save = g_tex_cur;
    g_tex_cur = (int)n - 1;
    rc = gmb_scene_texture_file(path);
    if (rc != GMB_3D_OK)
    {
        g_tex_cur = save;
        scene_tex_sync();
    }
    return rc;
}

/* Sola lettura per il disegno (gmb_3d_scene_obj.c e il ciclo dei thing): la
 * texture di uno slot, o NULL se è vuoto. Nessuna copia, nessun lock. */
const unsigned char* gmb_3d_scene_tex_slot_px(int slot, int* w, int* h)
{
    if (slot < 1 || slot > GMB_3D_SCENE_TEXTURE_SLOTS) return NULL;
    const scene_tex_slot_t* s = &g_tex_bank[slot - 1];
    if (s->px == NULL || s->w <= 0 || s->h <= 0) return NULL;
    if (w) *w = s->w;
    if (h) *h = s->h;
    return s->px;
}

/* P8/GLTF: primo slot libero del banco (0 = nessuno). Il caricatore dei modelli
 * ci mette la texture del file senza rubare lo slot corrente della scena. */
int gmb_3d_scene_alloc_texture_slot(void)
{
    for (int i = 0; i < GMB_3D_SCENE_TEXTURE_SLOTS; i++)
        if (g_tex_bank[i].px == NULL) return i + 1;
    return 0;
}

/* P11.1b: primo slot libero che NON è quello corrente (0 = nessuno). L'immagine
 * del terreno non deve finire nello slot che `SCENE TEXTURE "file.png"`
 * sostituisce, altrimenti una texture di scena cancellerebbe quella del rilievo. */
int gmb_3d_scene_alloc_texture_slot_other(void)
{
    for (int i = 0; i < GMB_3D_SCENE_TEXTURE_SLOTS; i++)
        if (g_tex_bank[i].px == NULL && i != g_tex_cur) return i + 1;
    return 0;
}

/* P8/GLTF-MULTI: quanti slot sono liberi. Il caricatore confronta questo numero
 * con le immagini del modello PRIMA di accodare: o entrano tutte o non entra
 * niente (un modello a metà, con materiali sbagliati, era il difetto da togliere). */
int gmb_3d_scene_texture_slots_free(void)
{
    int free_slots = 0;
    for (int i = 0; i < GMB_3D_SCENE_TEXTURE_SLOTS; i++)
        if (g_tex_bank[i].px == NULL) free_slots++;
    return free_slots;
}

/* P8/TEX-SHARE: lo slot che contiene GIÀ una texture con questa chiave (0 =
 * nessuno). È il cuore della condivisione: il caricatore lo interroga PRIMA di
 * decodificare, quindi la seconda copia di un'immagine non costa né memoria né
 * slot. Una scacchiera procedurale non ha chiave e non entra mai qui. */
int gmb_3d_scene_tex_find(const char* key)
{
    if (key == NULL || *key == '\0') return 0;
    for (int i = 0; i < GMB_3D_SCENE_TEXTURE_SLOTS; i++)
        if (g_tex_bank[i].px != NULL && g_tex_bank[i].key != NULL
            && strcmp(g_tex_bank[i].key, key) == 0)
            return i + 1;
    return 0;
}

/* P8/GLTF: riempie uno slot SENZA renderlo corrente: è la texture di un oggetto,
 * non il materiale di tutta la scena. Prende possesso di `buf`. La chiave (se c'è)
 * registra l'immagine per la condivisione fra caricamenti. */
int gmb_3d_scene_set_slot_texture_key(int slot, unsigned char* buf, int w, int h, const char* key)
{
    if (slot < 1 || slot > GMB_3D_SCENE_TEXTURE_SLOTS || buf == NULL || w <= 0 || h <= 0)
        return GMB_3D_E_ARG;
    scene_tex_slot_clear(slot - 1);
    g_tex_bank[slot - 1].px = buf;
    g_tex_bank[slot - 1].w = w;
    g_tex_bank[slot - 1].h = h;
    if (key != NULL && *key != '\0') g_tex_bank[slot - 1].key = scene_dup(key);
    return GMB_3D_OK;
}

int gmb_3d_scene_set_slot_texture(int slot, unsigned char* buf, int w, int h)
{
    return gmb_3d_scene_set_slot_texture_key(slot, buf, w, h, NULL);
}

/* P8/TEX-SHARE: libera uno slot. Lo usa il caricatore per annullare gli slot
 * installati da un LOAD che poi fallisce (rollback), così un errore non lascia
 * il banco più pieno di prima. */
void gmb_3d_scene_release_texture_slot(int slot)
{
    if (slot < 1 || slot > GMB_3D_SCENE_TEXTURE_SLOTS) return;
    scene_tex_slot_clear(slot - 1);
}

/* P8/GLTF: assegna una texture (0 = corrente) a un oggetto 0-based. */
int gmb_3d_scene_obj_texture(int oi, int slot)
{
    if (oi < 0 || oi >= g_scene.nobj) return GMB_3D_E_ARG;
    if (slot < 0 || slot > GMB_3D_SCENE_TEXTURE_SLOTS) return GMB_3D_E_ARG;
    g_scene.obj[oi].tex = (unsigned char)slot;
    return GMB_3D_OK;
}

/* P11.1b — un PNG in uno slot del banco SENZA renderlo corrente: è la texture
 * del terreno, materiale di un suo oggetto e non della scena. La chiave è il
 * file, come per `SCENE TEXTURE`, quindi il banco la riconosce. */
int64_t gmb_3d_scene_load_texture_slot(int slot, const char* path, const char* who)
{
    if (slot < 1 || slot > GMB_3D_SCENE_TEXTURE_SLOTS) return GMB_3D_E_ARG;
    unsigned char* buf = NULL;
    int w = 0, h = 0;
    const int64_t rc = scene_load_png(who ? who : "SCENE TERRAIN IMAGE", path, &buf, &w, &h);
    if (rc != GMB_3D_OK) return rc;
    char key[1024];
    gmb_3d_tex_key_path(path, key, sizeof(key));
    const int64_t srv = gmb_3d_scene_set_slot_texture_key(slot, buf, w, h, key);
    if (srv != GMB_3D_OK) free(buf);
    return srv;
}

/* P11.4 — direzione (vettore VERSO la luce) della direzionale corrente, in
 * coordinate di SCENA: la legge l'ombra del terreno per lanciare i raggi. */
int gmb_3d_scene_light_dir_get(float dir[3])
{
    if (!g_scene_lit || g_scene_light_level <= 0) return 0;
    dir[0] = (float)g_scene_light_dir[0];
    dir[1] = (float)g_scene_light_dir[1];
    dir[2] = (float)g_scene_light_dir[2];
    return 1;
}

/* Mette la direzionale: valida e normalizza la direzione, riserva la banda RGB
 * (se il colore non è bianco) e solo dopo cambia lo stato, così un comando che
 * fallisce non lascia effetti. Una direzione nulla è un errore esplicito (non un
 * "luce da nessuna parte" che spegnerebbe la scena in silenzio). */
static int64_t scene_light_set(double dx, double dy, double dz, int64_t level,
                               int cr, int cg, int cb)
{
    int frc = g_scene_finite("SCENE LIGHT: direzione non finita", dx);
    if (frc == GMB_3D_OK) frc = g_scene_finite("SCENE LIGHT: direzione non finita", dy);
    if (frc == GMB_3D_OK) frc = g_scene_finite("SCENE LIGHT: direzione non finita", dz);
    if (frc != GMB_3D_OK) return frc;
    double len = sqrt(dx * dx + dy * dy + dz * dz);
    if (!(len > 1e-9)) return g_scene_err("SCENE LIGHT: direzione nulla");
    if (cr != 255 || cg != 255 || cb != 255)
    {
        int64_t trc = gmb_3d_scene_litrgb_touch();
        if (trc != GMB_3D_OK) return trc;
    }
    g_scene_light_dir[0] = dx / len; g_scene_light_dir[1] = dy / len; g_scene_light_dir[2] = dz / len;
    g_scene_light_level = g_scene_clampi(level);
    g_scene_light_r = cr;
    g_scene_light_g = cg;
    g_scene_light_b = cb;
    g_scene_lit = 1;
    /* P11.4: l'ombra del rilievo dipende dalla direzione della luce: se è
     * accesa, il prossimo UPDATE/RENDER ricostruisce la banda. */
    gmb_3d_terrain_shadow_light_changed();
    return GMB_3D_OK;
}

/* SCENE LIGHT dx, dy, dz, livello: direzione unitaria verso la luce + livello 0..255. */
int64_t gmb_scene_light(double dx, double dy, double dz, int64_t level)
{
    return scene_light_set(dx, dy, dz, level, 255, 255, 255);   /* forma neutra */
}

/* SCENE LIGHT dx, dy, dz, livello, r, g, b: la stessa direzionale con il colore
 * della luce (0..255 per canale, clampato). Il colore pesa solo sulla parte
 * direzionale: le lampade restano additive neutre. La banda RGB dei triangoli
 * si riserva QUI, alla dichiarazione, non nel frame (R4). */
int64_t gmb_scene_light_color(double dx, double dy, double dz, int64_t level,
                              double r, double g, double b)
{
    int frc = g_scene_finite("SCENE LIGHT: colore non finito", r);
    if (frc == GMB_3D_OK) frc = g_scene_finite("SCENE LIGHT: colore non finito", g);
    if (frc == GMB_3D_OK) frc = g_scene_finite("SCENE LIGHT: colore non finito", b);
    if (frc != GMB_3D_OK) return frc;
    return scene_light_set(dx, dy, dz, level,
                           g_scene_clampi((int64_t)(r + 0.5)),
                           g_scene_clampi((int64_t)(g + 0.5)),
                           g_scene_clampi((int64_t)(b + 0.5)));
}


/* SCENE SMOOTH|ALPHA|TWOSIDED on|off: i tre flag del materiale del kernel. ON = 1.
 * Nessuna logica qui: il rasterizzatore legge già `gmb_3d_material_t`. */
int64_t gmb_scene_smooth(int64_t on)
{
    g_scene_smooth = (on != 0);
    return GMB_3D_OK;
}

int64_t gmb_scene_alpha(int64_t on)
{
    g_scene_alpha = (on != 0);
    return GMB_3D_OK;
}

int64_t gmb_scene_twosided(int64_t on)
{
    g_scene_two_sided = (on != 0);
    return GMB_3D_OK;
}

/* SCENE AA on|off: il flag e' l'unica cosa che si tocca qui. Il render sceglie il
 * target doppio e lo risolve; la superficie (PIXEL/SAVE/PRESENT) resta sul target
 * logico. Spento di default: nessun byte cambia nelle scene esistenti. */
int64_t gmb_scene_aa(int64_t on)
{
    g_scene_aa = (on != 0);
    return GMB_3D_OK;
}

/* --- P4: lampade, fog, FAR, colormap, cielo, thing (specifica M-*) -------- */

/* SCENE LAMP n, x, y, z, raggio, quantità: lampada puntiforme 0..7 (M-LIGHT).
 * Raggio <= 0 o quantità 0 la spengono; `amount` si clampa 0..255. Il falloff e
 * l'eventuale cono si applicano nel kernel (`gmb_3d_light_eval`), non qui. */
int64_t gmb_scene_lamp(int64_t n, double x, double y, double z, double radius, double amount)
{
    if (n < 0 || n >= GMB_3D_MAX_LAMPS)
        return g_scene_err("SCENE LAMP: lo slot deve essere tra 0 e 7");
    if (!isfinite(x) || !isfinite(y) || !isfinite(z))
        return g_scene_err("SCENE LAMP: posizione non finita");
    if (!isfinite(radius) || !(radius >= 0.0))
        return g_scene_err("SCENE LAMP: raggio non negativo e finito");
    if (!isfinite(amount))
        return g_scene_err("SCENE LAMP: quantita' non finita");
    gmb_3d_lamp_t* L = &g_scene_env.lamps[n];
    memset(L, 0, sizeof(*L));
    L->x = (float)x;
    L->y = (float)y;
    L->z = (float)z;
    L->radius = (float)radius;
    L->amount = (unsigned char)g_scene_clampi((int64_t)(amount + 0.5));
    if (g_scene_env.nlamps < (int)n + 1) g_scene_env.nlamps = (int)n + 1;
    gmb_3d_env_prepare(&g_scene_env);   /* |dir| e cos(half_angle), una volta qui */
    return GMB_3D_OK;
}

/* SCENE LAMP n, x, y, z, raggio, quantità, dx, dy, dz, angolo: spot. La
 * direzione punta VERSO l'illuminato (si normalizza qui), `angolo` è il
 * semiangolo del cono in gradi (0 < angolo < 90): pieno sull'asse, zero al bordo
 * (M-LIGHT). Una direzione nulla è un errore esplicito, non un cono ignorato. */
int64_t gmb_scene_lamp_spot(int64_t n, double x, double y, double z, double radius,
                            double amount, double dx, double dy, double dz, double angle_deg)
{
    int frc = g_scene_finite("SCENE LAMP SPOT: direzione non finita", dx);
    if (frc == GMB_3D_OK) frc = g_scene_finite("SCENE LAMP SPOT: direzione non finita", dy);
    if (frc == GMB_3D_OK) frc = g_scene_finite("SCENE LAMP SPOT: direzione non finita", dz);
    if (frc == GMB_3D_OK) frc = g_scene_finite("SCENE LAMP SPOT: angolo non finito", angle_deg);
    if (frc != GMB_3D_OK) return frc;
    double len = sqrt(dx * dx + dy * dy + dz * dz);
    if (!(len > 1e-9)) return g_scene_err("SCENE LAMP SPOT: direzione nulla");
    if (!(angle_deg > 0.0) || !(angle_deg < 90.0))
        return g_scene_err("SCENE LAMP SPOT: angolo tra 0 e 90 gradi");
    int64_t rc = gmb_scene_lamp(n, x, y, z, radius, amount);
    if (rc != GMB_3D_OK) return rc;
    gmb_3d_lamp_t* L = &g_scene_env.lamps[n];
    L->dir[0] = (float)(dx / len);
    L->dir[1] = (float)(dy / len);
    L->dir[2] = (float)(dz / len);
    L->half_angle = (float)(angle_deg * (GMB_SCENE_PI / 180.0));
    gmb_3d_env_prepare(&g_scene_env);   /* dir/half_angle cambiati: ricalcola */
    return GMB_3D_OK;
}

/* SCENE FOG d: buio alla distanza d (0 = spento). SCENE FAR d: oltre d il
 * triangolo si salta (0 = spento). Distanze negative = errore esplicito.
 * M-FOG-COLOR: con 4 argomenti la nebbia si fonde verso il colore (r,g,b).
 * Un comando fallito non cambia lo stato: si valida prima di scrivere. */
static int64_t scene_fog_set(double d, int colored, int cr, int cg, int cb)
{
    if (!isfinite(d) || !(d >= 0.0))
        return g_scene_err("SCENE FOG: distanza non negativa e finita");
    g_scene_env.fog = (float)d;
    g_scene_env.fog_colored = (unsigned char)colored;
    g_scene_env.fog_r = (unsigned char)cr;
    g_scene_env.fog_g = (unsigned char)cg;
    g_scene_env.fog_b = (unsigned char)cb;
    gmb_3d_env_prepare(&g_scene_env);   /* inv_fog: fog cambiata, ricalcola */
    return GMB_3D_OK;
}

int64_t gmb_scene_fog(double d)
{
    return scene_fog_set(d, 0, 0, 0, 0);   /* forma di sempre: nebbia nera */
}

int64_t gmb_scene_fog_color(double d, double r, double g, double b)
{
    int frc = g_scene_finite("SCENE FOG: colore non finito", r);
    if (frc == GMB_3D_OK) frc = g_scene_finite("SCENE FOG: colore non finito", g);
    if (frc == GMB_3D_OK) frc = g_scene_finite("SCENE FOG: colore non finito", b);
    if (frc != GMB_3D_OK) return frc;
    return scene_fog_set(d, 1,
                         g_scene_color_byte(r),
                         g_scene_color_byte(g),
                         g_scene_color_byte(b));
}

int64_t gmb_scene_far(double d)
{
    if (!isfinite(d) || !(d >= 0.0))
        return g_scene_err("SCENE FAR: distanza non negativa e finita");
    g_scene_env.far = (float)d;
    return GMB_3D_OK;
}

/* SCENE COLORMAP: la luce si quantizza a 32 livelli (C-SAME-COLORMAP). Senza,
 * la miscela resta continua: le scene che non la chiamano non cambiano byte. */
int64_t gmb_scene_colormap(void)
{
    g_scene_colormap = 1;
    g_scene_env.colormap = 1;
    return GMB_3D_OK;
}

/* SCENE SKY [repeat [, shift]]: il cielo per angolo (M-SKY) con la texture
 * corrente, copiata qui perché TEXTURE può cambiare dopo. Senza texture è un
 * errore esplicito: un cielo nero silenzioso sembrerebbe un bug di rendering. */
int64_t gmb_scene_sky(double repeat, double shift)
{
    if (!isfinite(repeat) || !isfinite(shift))
        return g_scene_err("SCENE SKY: repeat e shift devono essere finiti");
    if (g_scene_tex == NULL || g_scene_tex_w <= 0 || g_scene_tex_h <= 0)
        return g_scene_err("SCENE SKY: nessuna texture (SCENE TEXTURE prima di SKY)");
    size_t np = (size_t)g_scene_tex_w * (size_t)g_scene_tex_h * 4u;
    unsigned char* buf = (unsigned char*)malloc(np);
    if (buf == NULL) return GMB_3D_E_NOMEM;
    memcpy(buf, g_scene_tex, np);
    free(g_scene_sky);
    g_scene_sky = buf;
    g_scene_sky_w = g_scene_tex_w;
    g_scene_sky_h = g_scene_tex_h;
    g_scene_sky_repeat = (repeat > 0.0) ? (float)repeat : 1.0f;
    g_scene_sky_shift = (float)shift;
    gmb_3d_set_error("");
    return GMB_3D_OK;
}

/* SCENE THING n, x, y, z, w, h: billboard 0..255 con la texture corrente, base
 * in (x,y,z) con y = altezza (la convenzione della superficie SCENE), luce piena
 * salvo THINGLIGHT (M-THINGS). Il disegno lo fa il kernel, con depth test e
 * ordinamento da lontano a vicino deciso da RENDER. */
int64_t gmb_scene_thing(int64_t n, double x, double y, double z, double w, double h)
{
    if (n < 0 || n >= GMB_SCENE_MAX_THINGS)
        return g_scene_err("SCENE THING: indice tra 0 e 255");
    if (!isfinite(x) || !isfinite(y) || !isfinite(z))
        return g_scene_err("SCENE THING: posizione non finita");
    if (!isfinite(w) || !isfinite(h) || !(w > 0.0) || !(h > 0.0))
        return g_scene_err("SCENE THING: w e h positivi e finiti");
    gmb_scene_thing_t* th = &g_scene_thing[n];
    th->used = 1;
    th->x = (float)x;
    th->y = (float)y;
    th->z = (float)z;
    th->w = (float)w;
    th->h = (float)h;
    th->light = 255u;
    return GMB_3D_OK;
}

int64_t gmb_scene_thing_light(int64_t n, int64_t level)
{
    if (n < 0 || n >= GMB_SCENE_MAX_THINGS || !g_scene_thing[n].used) return GMB_3D_E_ARG;
    g_scene_thing[n].light = (unsigned char)g_scene_clampi(level);
    return GMB_3D_OK;
}

int64_t gmb_scene_object(int64_t r, int64_t g, int64_t b)
{
    if (gmb_3d_scene_reserve_objs(g_scene.nobj + 1) != GMB_3D_OK) return GMB_3D_E_ARG;
    gmb_scene_obj_t* o = &g_scene.obj[g_scene.nobj];    o->first_vert = g_scene.nv;
    o->nvert = 0;
    o->first_tri = g_scene.nt;
    o->ntri = 0;
    o->first_line = -1;   /* P8/M-LINE: catena di segmenti, vuota (testa/coda) */
    o->last_line = -1;
    o->nline = 0;
    o->x = o->y = o->z = 0.0f;
    o->yaw = 0.0f;
    o->pitch = o->roll = 0.0f;
    o->lod_mesh = 0;               /* M-LOD: nessun livello di dettaglio */
    o->lod_dist = 0.0f; o->inst_src = 0;   /* M-LOD / M-INST: nessuna sorgente */
    o->r = (unsigned char)g_scene_clampi(r);
    o->g = (unsigned char)g_scene_clampi(g);
    o->b = (unsigned char)g_scene_clampi(b);
    o->flags = 0;
    o->light = 255u;
    o->hidden = 0;
    o->tex = 0;                    /* P8/GLTF: nessuna texture per oggetto (usa la corrente) */
    o->detail = 0;                 /* P11.6: nessuna normal map di dettaglio */
    o->has_nrm = 0; o->has_skin = 0;   /* M-SKIN: nessun peso finché non arriva WEIGHT */
    g_scene.cur = g_scene.nobj++;
    return GMB_3D_OK;
}

/* SCENE OBJECT r, g, b, flags, luce: come OBJECT, con i flag M-FLAGS (1 masked,
 * 2 traslucido, 16 due lati; gli altri bit si ignorano) e la luce base
 * dell'oggetto, a cui le lampade si sommano. */
int64_t gmb_scene_object_flags(int64_t r, int64_t g, int64_t b, int64_t flags, int64_t light)
{
    int64_t rc = gmb_scene_object(r, g, b);
    if (rc != GMB_3D_OK) return rc;
    /* 1 masked, 2 traslucido, 4 passabile, 8 see-through, 16 due lati. */
    g_scene.obj[g_scene.cur].flags = (unsigned char)(flags & 0x1F);
    g_scene.obj[g_scene.cur].light = (unsigned char)g_scene_clampi(light);
    return GMB_3D_OK;
}

/* --- SCENE v2: indirizzamento per oggetto (piano §4.2) -------------------
 * `o` è 1..nobj, l'ordine di dichiarazione — lo STESSO indice di KEY/LOD/
 * INSTANCE/WEIGHT e degli id di SCENE.PICK. La validazione sta qui, una volta
 * sola, così ogni verbo nuovo risponde con lo stesso messaggio. */
gmb_scene_obj_t* gmb_3d_scene_obj_at(int64_t o)
{
    if (o < 1 || o > (int64_t)g_scene.nobj) return NULL;
    return &g_scene.obj[o - 1];
}

int64_t gmb_scene_clear(void)
{
    gmb_3d_scene_geom_clear();          /* contatori a zero, capacità conservata */
    memset(g_scene_thing, 0, sizeof(g_scene_thing));
    memset(&g_scene_stats, 0, sizeof(g_scene_stats));
    g_scene_hash = 0;
    gmb_3d_ray_reset();                 /* il colpo non può puntare a geometria sparita */
    gmb_3d_key_reset();                 /* le piste nominano oggetti che non ci sono più */
    gmb_3d_skin_reset();                /* pesi e ossa appartengono alla geometria */
    gmb_3d_particle_reset();            /* M-PARTICLE: particelle della scena */
    gmb_3d_terrain_scene_cleared();     /* P10: i tile erano geometria della scena */
    gmb_3d_set_error("");
    return GMB_3D_OK;
}

int64_t gmb_scene_face(int64_t o, int64_t a, int64_t b, int64_t c)
{
    gmb_scene_obj_t* ob = gmb_3d_scene_obj_at(o);
    if (!ob) return g_scene_err("SCENE FACE: oggetto inesistente (1..nobj)");
    if (gmb_3d_scene_reserve_tris(g_scene.nt + 1) != GMB_3D_OK) return GMB_3D_E_ARG;
    if (a < 0 || b < 0 || c < 0
        || a >= (int64_t)ob->nvert || b >= (int64_t)ob->nvert || c >= (int64_t)ob->nvert)
        return g_scene_err("SCENE FACE: indice di vertice fuori range");
    g_scene.idx[g_scene.nt * 3 + 0] = (int)a;
    g_scene.idx[g_scene.nt * 3 + 1] = (int)b;
    g_scene.idx[g_scene.nt * 3 + 2] = (int)c;
    g_scene.light[g_scene.nt] = 255u;
    g_scene.nt++;
    ob->ntri++;
    return GMB_3D_OK;
}

int64_t gmb_scene_objpos_o(int64_t o, double x, double y, double z, double yaw_deg)
{
    gmb_scene_obj_t* ob = gmb_3d_scene_obj_at(o);
    if (!ob) return g_scene_err("SCENE OBJPOS: oggetto inesistente (1..nobj)");
    if (!isfinite(x) || !isfinite(y) || !isfinite(z) || !isfinite(yaw_deg))
        return g_scene_err("SCENE OBJPOS: coordinate non finite");
    ob->x = (float)x;
    ob->y = (float)y;
    ob->z = (float)z;
    ob->yaw = (float)yaw_deg;
    return GMB_3D_OK;
}

int64_t gmb_scene_obj_show(int64_t o, int64_t on)
{
    gmb_scene_obj_t* ob = gmb_3d_scene_obj_at(o);
    if (!ob) return g_scene_err("SCENE OBJSHOW: oggetto inesistente (1..nobj)");
    ob->hidden = on ? 0u : 1u;
    return GMB_3D_OK;
}

int64_t gmb_scene_obj_light(int64_t o, int64_t level)
{
    gmb_scene_obj_t* ob = gmb_3d_scene_obj_at(o);
    if (!ob) return g_scene_err("SCENE OBJLIGHT: oggetto inesistente (1..nobj)");
    ob->light = (unsigned char)g_scene_clampi(level);
    return GMB_3D_OK;
}

int64_t gmb_scene_vertex(double x, double y, double z, double u, double v)
{
    return g_scene_push_vert((float)x, (float)y, (float)z, (float)u, (float)v);
}

int64_t gmb_scene_vertex_n(double x, double y, double z, double u, double v,
                           double nx, double ny, double nz)
{
    float n[3] = { (float)nx, (float)ny, (float)nz };
    return g_scene_push_vert_ex((float)x, (float)y, (float)z, (float)u, (float)v, n);
}

int64_t gmb_scene_tri(int64_t a, int64_t b, int64_t c)
{
    return g_scene_push_tri((int)a, (int)b, (int)c, 255u);
}

int64_t gmb_scene_quad(int64_t a, int64_t b, int64_t c, int64_t d)
{
    int rc = g_scene_push_tri((int)a, (int)b, (int)c, 255u);
    if (rc != GMB_3D_OK) return rc;
    return g_scene_push_tri((int)a, (int)c, (int)d, 255u);
}

/* P8/M-LINE — `SCENE LINE`: accoda un segmento all'oggetto `oi` (0-based).
 * Nessun vertice e nessun triangolo: i segmenti hanno il loro run, così un
 * wireframe non sporca i contatori di VERTEX/TRIS né la geometria della mesh.
 * Coordinate finite e riserva PRIMA di scrivere: o entra il segmento o la scena
 * non cambia. */
static int g_scene_push_line(int oi, double x1, double y1, double z1,
                             double x2, double y2, double z2)
{
    int fc = g_scene_finite("SCENE LINE: coordinate non finite", x1);
    if (fc == GMB_3D_OK) fc = g_scene_finite("SCENE LINE: coordinate non finite", y1);
    if (fc == GMB_3D_OK) fc = g_scene_finite("SCENE LINE: coordinate non finite", z1);
    if (fc == GMB_3D_OK) fc = g_scene_finite("SCENE LINE: coordinate non finite", x2);
    if (fc == GMB_3D_OK) fc = g_scene_finite("SCENE LINE: coordinate non finite", y2);
    if (fc == GMB_3D_OK) fc = g_scene_finite("SCENE LINE: coordinate non finite", z2);
    if (fc != GMB_3D_OK) return fc;
    if (gmb_3d_scene_reserve_lines(g_scene.nl + 1) != GMB_3D_OK) return GMB_3D_E_ARG;
    const int idx = g_scene.nl;
    float* s = g_scene.line + (size_t)idx * 6u;
    s[0] = (float)x1; s[1] = (float)y1; s[2] = (float)z1;
    s[3] = (float)x2; s[4] = (float)y2; s[5] = (float)z2;
    /* Il segmento appartiene all'oggetto `oi` anche quando l'ultimo scrittore è un
     * altro: il buffer è unico e append-only, quindi il run non è un intervallo
     * contiguo. Si aggancia alla CATENA dell'oggetto (testa first_line, coda
     * last_line): nessun segmento finisce nel run di un altro oggetto e nessuno
     * resta fuori dal proprio. */
    g_scene.line_next[idx] = -1;
    if (g_scene.obj[oi].nline == 0) g_scene.obj[oi].first_line = idx;
    else g_scene.line_next[g_scene.obj[oi].last_line] = idx;
    g_scene.obj[oi].last_line = idx;
    g_scene.obj[oi].nline++;
    g_scene.nl++;
    return GMB_3D_OK;
}

int64_t gmb_scene_line(double x1, double y1, double z1, double x2, double y2, double z2)
{
    if (g_scene.cur < 0)
        return g_scene_err("SCENE LINE: serve un oggetto corrente (SCENE OBJECT prima)");
    return g_scene_push_line(g_scene.cur, x1, y1, z1, x2, y2, z2);
}

int64_t gmb_scene_line_o(int64_t o, double x1, double y1, double z1,
                         double x2, double y2, double z2)
{
    gmb_scene_obj_t* ob = gmb_3d_scene_obj_at(o);
    if (!ob) return g_scene_err("SCENE LINE: oggetto inesistente (1..nobj)");
    return g_scene_push_line((int)(o - 1), x1, y1, z1, x2, y2, z2);
}

/* P8 (`SCENE LOAD`, gmb_3d_mesh_io.c): il caricatore accoda per gli STESSI passi
 * di VERTEX/TRI — riserva dinamica, range degli indici e AABB restano qui, in una
 * sola sede. Il triangolo di un modello ha la luce piena, come TRI/QUAD. */
int gmb_3d_scene_push_vertex(float x, float y, float z, float u, float v)
{
    return g_scene_push_vert(x, y, z, u, v);
}

/* P8/GLTF: vertice con la normale del file (glTF). La normalizzazione la fa il
 * nucleo della luce; qui si accoda per la stessa strada di VERTEX. */
int gmb_3d_scene_push_vertex_n(float x, float y, float z, float u, float v,
                               float nx, float ny, float nz)
{
    float n[3] = { nx, ny, nz };
    return g_scene_push_vert_ex(x, y, z, u, v, n);
}

int gmb_3d_scene_push_triangle(int a, int b, int c)
{
    return g_scene_push_tri(a, b, c, 255u);
}

/* P8/GLTF-MULTI: triangolo di un modello che ha più immagini — lo slot entra nel
 * triangolo e il disegno raggruppa i run per (slot, luce). */
int gmb_3d_scene_push_triangle_tex(int a, int b, int c, int slot)
{
    if (slot < 0 || slot > GMB_3D_SCENE_TEXTURE_SLOTS)
        return g_scene_err("SCENE LOAD: slot texture fuori range (1..8)");
    return g_scene_push_tri_tex(a, b, c, 255u, (unsigned char)slot);
}

int64_t gmb_scene_box(double x0, double y0, double z0,
                      double x1, double y1, double z1)
{
    if (g_scene.cur < 0)
        return g_scene_err("SCENE BOX: serve un oggetto corrente (SCENE OBJECT prima)");
    if (g_scene.nv > GMB_SCENE_VERTS_MAX - 24 || g_scene.nt > GMB_SCENE_TRIS_MAX - 12)
        return g_scene_err("SCENE BOX: limite di geometria della scena");
    /* Riserva PRIMA di emettere: o entra il box intero o la scena non cambia. */
    if (gmb_3d_scene_reserve_verts(g_scene.nv + 24) != GMB_3D_OK) return GMB_3D_E_ARG;
    if (gmb_3d_scene_reserve_tris(g_scene.nt + 12) != GMB_3D_OK) return GMB_3D_E_ARG;
    int fc = g_scene_finite("SCENE BOX: coordinate non finite", x0);
    if (fc == GMB_3D_OK) fc = g_scene_finite("SCENE BOX: coordinate non finite", y0);
    if (fc == GMB_3D_OK) fc = g_scene_finite("SCENE BOX: coordinate non finite", z0);
    if (fc == GMB_3D_OK) fc = g_scene_finite("SCENE BOX: coordinate non finite", x1);
    if (fc == GMB_3D_OK) fc = g_scene_finite("SCENE BOX: coordinate non finite", y1);
    if (fc == GMB_3D_OK) fc = g_scene_finite("SCENE BOX: coordinate non finite", z1);
    if (fc != GMB_3D_OK) return fc;
    float cx = (float)((x0 + x1) * 0.5), hx = (float)((x1 - x0) * 0.5);
    float cy = (float)((y0 + y1) * 0.5), hy = (float)((y1 - y0) * 0.5);
    float cz = (float)((z0 + z1) * 0.5), hz = (float)((z1 - z0) * 0.5);
    int base = g_scene.obj[g_scene.cur].nvert;
    for (int i = 0; i < 24; i++)
    {
        int rc = g_scene_push_vert(cx + g_scene_unit_pos[i * 3 + 0] * hx,
                                   cy + g_scene_unit_pos[i * 3 + 1] * hy,
                                   cz + g_scene_unit_pos[i * 3 + 2] * hz,
                                   g_scene_unit_uv[(i & 3) * 2 + 0],
                                   g_scene_unit_uv[(i & 3) * 2 + 1]);
        if (rc != GMB_3D_OK) return rc;
    }
    for (int t = 0; t < 12; t++)
    {
        int rc = g_scene_push_tri(base + g_scene_unit_idx[t * 3 + 0],
                                  base + g_scene_unit_idx[t * 3 + 1],
                                  base + g_scene_unit_idx[t * 3 + 2],
                                  g_scene_face_light[t / 2]);
        if (rc != GMB_3D_OK) return rc;
    }
    return GMB_3D_OK;
}

int64_t gmb_scene_objpos(double x, double y, double z, double yaw_deg)
{
    if (g_scene.cur < 0)
        return g_scene_err("SCENE OBJPOS: serve un oggetto corrente (SCENE OBJECT prima)");
    if (!isfinite(x) || !isfinite(y) || !isfinite(z) || !isfinite(yaw_deg))
        return g_scene_err("SCENE OBJPOS: coordinate non finite");
    g_scene.obj[g_scene.cur].x = (float)x;
    g_scene.obj[g_scene.cur].y = (float)y;
    g_scene.obj[g_scene.cur].z = (float)z;
    g_scene.obj[g_scene.cur].yaw = (float)yaw_deg;
    return GMB_3D_OK;
}

int64_t gmb_scene_camera_roll(double x, double y, double z, double yaw_deg, double pitch_deg,
                              double roll_deg)
{
    if (!isfinite(x) || !isfinite(y) || !isfinite(z) || !isfinite(yaw_deg) || !isfinite(pitch_deg)
        || !isfinite(roll_deg))
        return g_scene_err("SCENE CAMERA: coordinate non finite");
    if (pitch_deg <= -89.0 || pitch_deg >= 89.0)
        return g_scene_err("SCENE CAMERA: pitch tra -89 e 89 gradi");
    gmb_3d_scene_camera_set((float)x, (float)y, (float)z, (float)yaw_deg, (float)pitch_deg);
    g_scene_roll = (float)roll_deg;
    return GMB_3D_OK;
}

int64_t gmb_scene_camera(double x, double y, double z, double yaw_deg, double pitch_deg)
{
    return gmb_scene_camera_roll(x, y, z, yaw_deg, pitch_deg, 0.0);
}
/* --- camera condivisa con la superficie interattiva ----------------------
 * UNA sola camera (P3): l'actor la legge per MOVE/TURN/LIFT e le letture
 * SCENE.X/Y/Z/EYE/YAW/PITCH; `set` riallinea i piedi del corpo all'occhio. */
void gmb_3d_scene_camera_get(float eye[3], float* yaw, float* pitch)
{
    eye[0] = g_scene_eye[0]; eye[1] = g_scene_eye[1]; eye[2] = g_scene_eye[2];
    *yaw = g_scene_yaw; *pitch = g_scene_pitch;
}
void gmb_3d_scene_camera_set(float x, float y, float z, float yaw, float pitch)
{
    g_scene_eye[0] = x; g_scene_eye[1] = y; g_scene_eye[2] = z;
    g_scene_yaw = yaw; g_scene_pitch = pitch;
    gmb_3d_actor_sync_feet((double)y);
}

/* Camera + vista in una lettura sola: la selezione del terreno ricostruisce il
 * tronco dalle STESSE grandezze con cui RENDER lo costruisce (fov, dimensioni del
 * target e far dichiarato da SCENE VIEW), quindi non esistono due tronchi. */
void gmb_3d_scene_view_params(float eye[3], float* yaw, float* pitch, float* roll,
                              double* fov_deg, int* w, int* h, double* far_plane)
{
    if (eye) { eye[0] = g_scene_eye[0]; eye[1] = g_scene_eye[1]; eye[2] = g_scene_eye[2]; }
    if (yaw) *yaw = g_scene_yaw;
    if (pitch) *pitch = g_scene_pitch;
    if (roll) *roll = g_scene_roll;
    if (fov_deg) *fov_deg = g_scene_fov;
    if (w) *w = g_scene_target.w;
    if (h) *h = g_scene_target.h;
    if (far_plane) *far_plane = g_scene_proj_far;
}

/* AABB MONDO degli oggetti con geometria, per la superficie interattiva: il
 * modello è traslazione + rotazione su y, si ruotano gli otto angoli dell'AABB
 * locale e si ricava quello che li contiene. Buffer in gmb_3d_scene_buf.c. */

/* --- disegno -------------------------------------------------------------- */

/* I tre byte di luce del triangolo `t` del run: RGB per faccia (M-LIGHT-COLOR),
 * scalare per faccia (M-LIGHT), o luce dell'oggetto. */
static void scene_tri_light(const unsigned char* lit, const unsigned char* lrgb,
                            unsigned char objlight, int t, unsigned char out[3])
{
    if (lrgb != NULL)
    {
        out[0] = lrgb[(size_t)t * 3u + 0u];
        out[1] = lrgb[(size_t)t * 3u + 1u];
        out[2] = lrgb[(size_t)t * 3u + 2u];
        return;
    }
    const unsigned char l = (lit != NULL) ? lit[t] : objlight;
    out[0] = out[1] = out[2] = l;
}

/* Disegna UN oggetto con il suo modello, la sua luce base e i suoi flag
 * (M-FLAGS). Estratto da gmb_scene_render perché i pass sono due — opachi e
 * traslucidi — e devono usare la stessa strada: una sola implementazione. */
static int scene_draw_object(int oi, const float* vp, const float planes[6][4],
                             const gmb_3d_env_t* env)
{
    const gmb_scene_obj_t* o = &g_scene.obj[oi];
    /* M-LOD/M-INST: geometria e materiale possono venire da altri oggetti. */
    const int gidx = gmb_3d_inst_geom(oi, g_scene_eye);
    const gmb_scene_obj_t* g = &g_scene.obj[gidx];
    const gmb_scene_obj_t* mo = &g_scene.obj[gmb_3d_inst_mat(oi)];
    /* P8/M-LINE: un oggetto può essere fatto di SOLI segmenti (wireframe puro): la
     * mesh resta vuota e i suoi contatori non si muovono. */
    const int have_tris = (g->ntri > 0 && g->nvert > 0);
    const int have_lines = (o->nline > 0);
    if (!have_tris && !have_lines) return GMB_3D_OK;
    const float* pos = gmb_3d_skin_pos(gidx);   /* M-SKIN: dichiarate o skinnate */

    float model[16], mvp[16];
    gmb_3d_m4_model_trs(model, o->x, o->y, o->z, o->yaw, o->pitch, o->roll);

    /* P5 — culling per oggetto (M-CULL): interamente fuori dal frustum non entra nel
     * rasterizzatore. I suoi triangoli finiscono in CULLED esattamente come li avrebbe
     * contati il clip per triangolo, quindi DRAWN, PIXELS e l'hash del frame non
     * cambiano: si risparmia solo il lavoro di preparazione. */
    /* Il culling per AABB vale per la mesh; un oggetto con segmenti non entra
     * nell'AABB (i segmenti non sono vertici), quindi si salta e si lascia al clip
     * per segmento la decisione. */
    if (have_tris && !have_lines && gmb_3d_object_outside(planes, model, g->bmin, g->bmax))
    {
        g_scene_stats.tris_culled += (unsigned long)g->ntri;
        return GMB_3D_OK;
    }

    gmb_3d_m4_mul(mvp, vp, model);

    /* Luce per faccia: una luce per triangolo, dalle posizioni MONDO. Un piano
     * orizzontale illuminato dall'alto dà tutti i triangoli uguali (un run solo),
     * un cubo dà 6 run: il batching sotto resta quello di prima.
     * M-LIGHT-D: se l'oggetto ha le NORMALI DI VERTICE la direzionale la applica
     * il kernel per pixel (normale interpolata: nessun gradino di faccia), quindi
     * qui non si calcola — una seconda ombreggiatura per faccia la sommerebbe. */
    /* M-LIGHT-COLOR: la direzionale colorata viaggia per canale anche sulle facce
     * senza normali; il colore si applica qui (dentro la luce per faccia), mentre
     * le mesh con normali lo ricevono dal nucleo RGB nel rasterizzatore. */
    const int colored = (g_scene_lit && g_scene_env.dir_colored) ? 1 : 0;
    if (g_scene_lit && !g->has_nrm)
        gmb_3d_light_faces(model, pos, g_scene.idx, g->ntri, g->first_vert, g->first_tri,
                           g_scene_light_dir, g_scene_light_level, colored,
                           g_scene_light_r, g_scene_light_g, g_scene_light_b,
                           g_scene_env.shadow, g_scene.lit_tri, g_scene.lit_rgb);

    gmb_3d_mesh_t m;
    m.pos = pos + (size_t)g->first_vert * 3;
    m.uv = g_scene.uv + (size_t)g->first_vert * 2;
    m.nv = g->nvert;
    /* P11.4: la banda d'ombra del terreno segue i vertici come le normali. NULL
     * (nessuna scena con SHADOW) = percorso di sempre. */
    m.shade = g_scene.shade ? g_scene.shade + (size_t)g->first_vert : NULL;
    m.uv2 = NULL;   /* P11.6: riempito sotto se l'oggetto porta la normal map */
    /* La geometria e' nello spazio dell'OGGETTO: la luce per pixel la porta nel
     * mondo con lo stesso modello che ha composto mvp, altrimenti un oggetto
     * spostato con OBJPOS verrebbe illuminato all'origine del suo mesh. */
    m.xform = model;
    /* Normali: dichiarate nello spazio dell'oggetto, quindi girano con lui. Il
     * modello e' traslazione + rotazione su y, quindi basta la sua 3x3 (niente
     * traslazione, niente scala); la normalizzazione la fa il nucleo della luce. */
    if (g->has_nrm)
    {
        const float* src = g_scene.nrm + (size_t)g->first_vert * 3;
        float* dst = g_scene.nrm_w + (size_t)g->first_vert * 3;
        for (int i = 0; i < g->nvert; i++)
        {
            float x = src[i * 3 + 0], y = src[i * 3 + 1], z = src[i * 3 + 2];
            dst[i * 3 + 0] = model[0] * x + model[4] * y + model[8]  * z;
            dst[i * 3 + 1] = model[1] * x + model[5] * y + model[9]  * z;
            dst[i * 3 + 2] = model[2] * x + model[6] * y + model[10] * z;
        }
        m.nrm = dst;
    }
    else
        m.nrm = NULL;

    gmb_3d_material_t mat;
    memset(&mat, 0, sizeof(mat));
    /* P8/GLTF: un oggetto può portare la PROPRIA texture (slot 1..8); 0 = quella
     * corrente della scena, quindi le scene di prima non cambiano byte. */
    const unsigned char* obj_tex = g_scene_tex;
    int obj_tex_w = g_scene_tex_w, obj_tex_h = g_scene_tex_h;
    if (o->tex != 0)
    {
        int sw = 0, sh = 0;
        const unsigned char* sp = gmb_3d_scene_tex_slot_px(o->tex, &sw, &sh);
        if (sp != NULL) { obj_tex = sp; obj_tex_w = sw; obj_tex_h = sh; }
    }
    /* La texture si assegna DENTRO il ciclo dei run (sotto): ognuno parte da quella
     * dell'oggetto e, se il triangolo ha uno slot, la sostituisce. Assegnarla anche
     * qui sarebbe una seconda copia della stessa scelta. */
    /* Flag del materiale: il kernel li consuma, qui si passano soltanto. */
    const unsigned char mflags = mo->flags;
    const unsigned char mlight = mo->light;
    mat.bilinear = g_scene_smooth;
    mat.masked = g_scene_alpha || ((mflags & 1) != 0);
    mat.two_sided = g_scene_two_sided || ((mflags & 16) != 0);
    mat.translucent = (mflags & 2) != 0;
    mat.aa = g_scene_aa;   /* SSAA 2x per draw: spento = nessun target doppio, byte di P4 */
    mat.id = (unsigned)(oi + 1);   /* SCENE PICK: 1..256, ordine di dichiarazione */
    mat.light = mlight;
    mat.tint_r = o->r;
    mat.tint_g = o->g;
    mat.tint_b = o->b;
    /* P11.6 — normal map del terreno: l'immagine vive in uno slot del banco e
     * l'UV2 (in metri) viaggia con i vertici del tile. */
    if (g->detail && g_scene.uv2 != NULL)
    {
        const unsigned char* dp = NULL;
        int dw = 0, dh = 0;
        if (gmb_3d_terrain_detail_tex(&dp, &dw, &dh))
        {
            mat.detail = dp;
            mat.detail_w = dw;
            mat.detail_h = dh;
            m.uv2 = g_scene.uv2 + (size_t)g->first_vert * 2u;
        }
    }

    /* Un draw per RUN di triangoli con la stessa luce: le 6 facce del cubo hanno
     * luci diverse, il resto è un run solo. Con LIGHT attiva la luce è quella
     * calcolata per faccia (g_scene.lit_tri); senza, vale la luce dell'oggetto
     * (default 255, così le scene P3 che non usano OBJECT a 5 argomenti non
     * cambiano byte). */
    /* M-LIGHT-D: con le normali di vertice la tabella per faccia NON si usa (non
     * è nemmeno calcolata): la direzionale la applica il kernel per pixel. Se la
     * si desse comunque al batching, i run leggerebbero valori vecchi. */
    const unsigned char* lights = (g_scene_lit && !g->has_nrm && !colored) ? g_scene.lit_tri : NULL;
    const unsigned char* lights_rgb = (g_scene_lit && !g->has_nrm && colored) ? g_scene.lit_rgb : NULL;
    /* P8/GLTF-MULTI: la texture può cambiare DENTRO l'oggetto. `tri_tex[t]` è lo
     * slot del triangolo (0 = texture dell'oggetto), quindi il run si spezza
     * anche quando cambia la texture: un modello con più materiali testurizzati
     * resta UN oggetto — OBJPOS, tinta e flag valgono per tutto. */
    const unsigned char* ttex = g_scene.tri_tex;
    int start = 0;
    while (start < g->ntri)
    {
        unsigned char l3[3], o3[3];
        scene_tri_light(lights, lights_rgb, mlight, start, l3);
        int tex = ttex ? ttex[g->first_tri + start] : 0;
        int n = 1;
        while (start + n < g->ntri)
        {
            scene_tri_light(lights, lights_rgb, mlight, start + n, o3);
            if (o3[0] != l3[0] || o3[1] != l3[1] || o3[2] != l3[2]) break;
            if ((ttex ? ttex[g->first_tri + start + n] : 0) != tex) break;
            n++;
        }

        mat.light = l3[0];
        mat.light_rgb = (unsigned char)colored;
        mat.light_r = l3[0];
        mat.light_g = l3[1];
        mat.light_b = l3[2];
        mat.rgba = obj_tex;
        mat.tw = obj_tex_w;
        mat.th = obj_tex_h;
        if (tex != 0)
        {
            int sw = 0, sh = 0;
            const unsigned char* sp = gmb_3d_scene_tex_slot_px(tex, &sw, &sh);
            if (sp != NULL) { mat.rgba = sp; mat.tw = sw; mat.th = sh; }
        }
        m.idx = g_scene.idx + (size_t)(g->first_tri + start) * 3;
        m.nt = n;

        gmb_3d_draw_stats_t s;
        int rc = gmb_3d_mesh_draw_env(&g_scene_target, mvp, &m, &mat, env, &s);
        if (rc != GMB_3D_OK) return rc;
        g_scene_stats.tris_drawn += s.tris_drawn;
        g_scene_stats.tris_culled += s.tris_culled;
        g_scene_stats.pixels += s.pixels;
        start += n;
    }

    /* P8/M-LINE: i segmenti dell'oggetto, con la sua stessa MVP. Dopo i triangoli,
     * così il depth test decide chi sta davanti (il bias della linea evita lo
     * z-fight su un bordo coplanare a una faccia). Tinta e luce dell'oggetto. */
    for (int i = o->first_line; i >= 0 && i < g_scene.nl; i = g_scene.line_next[i])
    {
        const float* sg = g_scene.line + (size_t)i * 6u;
        gmb_3d_draw_stats_t ls;
        int lrc = gmb_3d_line_draw(&g_scene_target, mvp, sg, sg + 3,
                                   o->r, o->g, o->b, o->light, (unsigned)(oi + 1), &ls);
        if (lrc != GMB_3D_OK) return lrc;
        g_scene_stats.pixels += ls.pixels;
    }
    return GMB_3D_OK;
}

int64_t gmb_scene_render(void)
{
    if (g_scene_target.argb == NULL)
        return g_scene_err("SCENE RENDER: nessun target (SCENE VIEW prima)");
    /* PH: un frame hardware lasciato aperto da un errore precedente si chiude
     * qui, cosi' il renderer scelto vale per QUESTO frame. */
    if (gmb_3d_hw_frame_active()) gmb_3d_hw_abort();
    int hw_on = 0;
    /* P10.3: la selezione del terreno si ricalcola sulla camera di QUESTO frame,
     * PRIMA del controllo «scena vuota»: un terreno è geometria come le altre, e
     * un frame che non disegna niente d'altro deve poter disegnare il suo campo. */
    {
        const int64_t trc = gmb_scene_terrain_update();
        if (trc != GMB_3D_OK) return (int)trc;
    }
    /* M-KEY: le piste si campionano qui, al tempo di scena (SCENE TIME), e
     * scrivono la trasformazione negli oggetti: il resto del frame legge quella,
     * come se fosse stata data con OBJPOS. Nessuna allocazione. */
    gmb_3d_key_sample(); gmb_3d_skin_pose_all(); gmb_3d_sound_update();   /* M-SKIN/M-SND: 1/frame */
    gmb_3d_terrain_water_tick();   /* P11.5: onda dell'acqua al tempo di scena */
    /* Una scena può essere fatta di solo cielo o di soli thing: il render non
     * deve pretendere una mesh (M-ORDER/M-SKY/M-THINGS). */
    if (g_scene.nobj <= 0 && g_scene.nt <= 0 && g_scene.nl <= 0 && g_scene_sky == NULL
        && !gmb_3d_particle_any())
    {
        int have_thing = 0;
        for (int i = 0; i < GMB_SCENE_MAX_THINGS; i++)
            if (g_scene_thing[i].used) { have_thing = 1; break; }
        if (!have_thing) return g_scene_err("SCENE RENDER: scena vuota (nessuna geometria, cielo o thing)");
    }

    int rc = gmb_3d_target_clear(&g_scene_target, GMB_SCENE_BG, 0.0f);
    if (rc != GMB_3D_OK) return rc;
    if (gmb_scene_pick_active())
    {
        rc = gmb_scene_pick_attach(&g_scene_target);
        if (rc != GMB_3D_OK) return rc;
    }

    float view[16], proj[16], vp[16];
    gmb_3d_m4_view_roll(view, g_scene_eye, g_scene_yaw, g_scene_pitch, g_scene_roll);
    gmb_3d_m4_perspective(proj, (float)(g_scene_fov * (GMB_SCENE_PI / 180.0)),
                          (float)g_scene_target.w / (float)g_scene_target.h, 0.1f,
                          (float)g_scene_proj_far);
    gmb_3d_m4_mul(vp, proj, view);

    /* P5: i sei piani una volta per frame, condivisi da tutti gli oggetti. */
    float planes[6][4];
    gmb_3d_frustum_planes(vp, planes);

    memset(&g_scene_stats, 0, sizeof(g_scene_stats));
    g_scene_env.colormap = g_scene_colormap;
    /* M-LIGHT-D: la direzionale viaggia nell'ambiente (come le lampade) e il
     * kernel la applica per pixel dove la mesh porta le normali di vertice. */
    g_scene_env.dir_level = g_scene_lit ? g_scene_light_level : 0;
    g_scene_env.dir[0] = (float)g_scene_light_dir[0];
    g_scene_env.dir[1] = (float)g_scene_light_dir[1];
    g_scene_env.dir[2] = (float)g_scene_light_dir[2];
    /* M-LIGHT-COLOR: il colore della direzionale entra nell'ambiente solo se non
     * e' bianco; a 0 il percorso scalare resta quello di sempre. */
    g_scene_env.dir_colored = (g_scene_lit && (g_scene_light_r != 255
        || g_scene_light_g != 255 || g_scene_light_b != 255)) ? 1u : 0u;
    g_scene_env.dir_r = (unsigned char)g_scene_light_r;
    g_scene_env.dir_g = (unsigned char)g_scene_light_g;
    g_scene_env.dir_b = (unsigned char)g_scene_light_b;
    /* M-SHADOWS: se accese, la mappa si ricostruisce qui (geometria già
     * campionata da KEY/skinning/terreno) e viaggia in env->shadow; spenta o
     * senzaluce -> NULL e il percorso resta byte per byte quello di prima. */
    g_scene_env.shadow = gmb_3d_shadow_prepare(g_scene_env.dir, g_scene_env.dir_level);

    /* M-ORDER: cielo -> opachi/masked -> thing da lontano a vicino ->
     * traslucidi da lontano a vicino. */
    if (g_scene_sky != NULL)
    {
        rc = gmb_3d_sky_fill_roll(&g_scene_target, g_scene_sky, g_scene_sky_w, g_scene_sky_h,
                                  g_scene_yaw, g_scene_pitch, (float)g_scene_fov,
                                  g_scene_sky_repeat, g_scene_sky_shift, g_scene_roll);
        if (rc != GMB_3D_OK) return rc;
    }

    /* PH: fondo e cielo sono gia' nel target; il renderer hardware li prende
     * come texture di fondo e disegna sopra la geometria con pipeline depth. */
    hw_on = gmb_3d_hw_effective();
    if (hw_on)
    {
        rc = gmb_3d_hw_begin(&g_scene_target, proj);
        if (rc != GMB_3D_OK) return rc;
    }

    for (int oi = 0; oi < g_scene.nobj; oi++)
    {
        if (g_scene.obj[oi].hidden) continue;   /* SCENE OBJSHOW o, 0 */
        if ((g_scene.obj[gmb_3d_inst_mat(oi)].flags & 2) != 0) continue;   /* traslucido: dopo i thing */
        rc = scene_draw_object(oi, vp, planes, &g_scene_env);
        if (rc != GMB_3D_OK) return rc;
    }

    /* M-PARTICLE: particelle billboard opache, dopo gli oggetti opachi e prima
     * di thing/traslucidi (così chi è traslucido si fonde sopra di loro). */
    rc = gmb_3d_particles_draw(&g_scene_target, view, proj, &g_scene_env, &g_scene_stats);
    if (rc != GMB_3D_OK) return rc;

    /* Thing: da lontano a vicino, con depth test (M-THINGS). Ognuno usa la sua
     * texture (THING TEX) oppure la corrente; senza picture si salta. */
    {
        int order[GMB_SCENE_MAX_THINGS];
        float dist[GMB_SCENE_MAX_THINGS];
        int cnt = 0;
        for (int i = 0; i < GMB_SCENE_MAX_THINGS; i++)
        {
            if (!g_scene_thing[i].used) continue;
            float dx = g_scene_thing[i].x - g_scene_eye[0];
            float dy = g_scene_thing[i].y - g_scene_eye[1];
            float dz = g_scene_thing[i].z - g_scene_eye[2];
            dist[cnt] = dx * dx + dy * dy + dz * dz;
            order[cnt] = i;
            cnt++;
        }
        for (int i = 1; i < cnt; i++)                     /* decrescente */
        {
            int oi = order[i];
            float di = dist[i];
            int j = i - 1;
            while (j >= 0 && dist[j] < di) { dist[j + 1] = dist[j]; order[j + 1] = order[j]; j--; }
            dist[j + 1] = di;
            order[j + 1] = oi;
        }
        for (int k = 0; k < cnt; k++)
        {
            const gmb_scene_thing_t* th = &g_scene_thing[order[k]];
            /* SCENE THING TEX n, tex: 1..8 = slot del banco, 0 = texture corrente. */
            const unsigned char* tpx = g_scene_tex;
            int tw = g_scene_tex_w, thh = g_scene_tex_h;
            if (th->tex >= 1 && th->tex <= GMB_3D_SCENE_TEXTURE_SLOTS)
            {
                tpx = gmb_3d_scene_tex_slot_px(th->tex, &tw, &thh);
            }
            if (tpx == NULL || tw <= 0 || thh <= 0) continue;   /* slot vuoto: niente picture */
            gmb_3d_thing_t gt;
            memset(&gt, 0, sizeof(gt));
            gt.x = th->x; gt.y = th->y; gt.z = th->z;
            gt.w = th->w; gt.h = th->h;
            gt.rgba = tpx;
            gt.tw = tw;
            gt.th = thh;
            gt.light = th->light;
            gt.uo = th->uo; gt.vo = th->vo;          /* SCENE THING OFF */
            gt.translucent = th->translucent;        /* SCENE THING TRANS */
            gmb_3d_draw_stats_t s;
            rc = gmb_3d_thing_draw(&g_scene_target, view, proj, &gt, g_scene_eye, &g_scene_env, &s);
            if (rc != GMB_3D_OK) return rc;
            g_scene_stats.tris_drawn += s.tris_drawn;
            g_scene_stats.tris_culled += s.tris_culled;
            g_scene_stats.pixels += s.pixels;
        }
    }

    /* Traslucidi: da lontano a vicino, con fusione (M-PALALPHA). Ordine e
     * distanza usano gli scratch PERSISTENTI (capacità = oggetti riservati):
     * il frame non alloca nemmeno con migliaia di oggetti. */
    {
        int* order = g_scene.order;
        float* dist = g_scene.dist;
        int cnt = 0;
        for (int oi = 0; oi < g_scene.nobj; oi++)
        {
            if (g_scene.obj[oi].hidden) continue;   /* SCENE OBJSHOW o, 0 */
            if ((g_scene.obj[gmb_3d_inst_mat(oi)].flags & 2) == 0) continue;
            float dx = g_scene.obj[oi].x - g_scene_eye[0];
            float dy = g_scene.obj[oi].y - g_scene_eye[1];
            float dz = g_scene.obj[oi].z - g_scene_eye[2];
            dist[cnt] = dx * dx + dy * dy + dz * dz;
            order[cnt] = oi;
            cnt++;
        }
        for (int i = 1; i < cnt; i++)
        {
            int oi = order[i];
            float di = dist[i];
            int j = i - 1;
            while (j >= 0 && dist[j] < di) { dist[j + 1] = dist[j]; order[j + 1] = order[j]; j--; }
            dist[j + 1] = di;
            order[j + 1] = oi;
        }
        for (int k = 0; k < cnt; k++)
        {
            rc = scene_draw_object(order[k], vp, planes, &g_scene_env);
            if (rc != GMB_3D_OK) return rc;
        }
    }

    /* PH: readback del frame hardware nel target ARGB prima dell'overlay e
     * dell'hash: da qui in poi il frame e' lo stesso del renderer software. */
    if (hw_on)
    {
        rc = gmb_3d_hw_end(&g_scene_target);
        if (rc != GMB_3D_OK) return rc;
    }

    /* M-TONE: tonemap Reinhard con esposizione 2 sul frame intero (dopo il
     * readback cosi' software e hardware danno gli stessi byte; l'overlay DEBUG
     * resta fuori). La formula e il flag stanno in gmb_3d_light.c. */
    if (gmb_3d_tone_active())
        gmb_3d_tone_apply(g_scene_target.argb, g_scene_target.w, g_scene_target.h);

    /* M-FX: post-effect (vignette/FXAA) sul frame finito, prima di DEBUG/hash. */
    gmb_3d_fx_apply(g_scene_target.argb, g_scene_target.w, g_scene_target.h);

    /* SCENE DEBUG 2+: spigoli del tronco di vista, disegnati DOPO la scena (overlay
     * sempre visibile: niente depth test). L'hash qui sotto li include, così un test
     * può provare che il modo è cambiato senza guardare i pixel a mano. */
    if (gmb_3d_debug_mode() >= 2)
    {
        float yr = g_scene_yaw * (float)(GMB_SCENE_PI / 180.0);
        float pr = g_scene_pitch * (float)(GMB_SCENE_PI / 180.0);
        float cp = cosf(pr);
        float fwd[3] = { sinf(yr) * cp, sinf(pr), cosf(yr) * cp };
        gmb_3d_debug_frustum(&g_scene_target, g_scene_eye, fwd, g_scene_fov,
                             (float)g_scene_target.w / (float)g_scene_target.h);
    }

    /* FNV-1a del frame: due render identici devono dare lo stesso numero. */
    uint64_t h = 1469598103934665603ull;
    const size_t np = (size_t)g_scene_target.w * (size_t)g_scene_target.h;
    for (size_t i = 0; i < np; i++)
    {
        h ^= g_scene_target.argb[i];
        h *= 1099511628211ull;
    }
    g_scene_hash = h;
    gmb_3d_stats_note_render();   /* RENDER nel frame aperto (M-STATS) */
    gmb_3d_set_error("");
    return GMB_3D_OK;
}

int64_t gmb_scene_save(const char* path)
{
    if (g_scene_target.argb == NULL)
        return g_scene_err("SCENE SAVE: nessun frame (manca VIEW o RENDER)");
    if (path == NULL || *path == '\0')
        return g_scene_err("SCENE SAVE: manca il percorso del PNG");
    int rc = gmb_3d_target_capture_png(&g_scene_target, path);
    return (int64_t)rc;
}

/* --- letture -------------------------------------------------------------- */

int64_t gmb_scene_verts(void)  { return (int64_t)g_scene.nv; }
/* SCENE.TEXSLOTS(): quanti slot del banco sono ancora liberi (P8/TEX-SHARE).
 * Lettura, non comando: la scena non cambia. */
int64_t gmb_scene_texslots(void) { return (int64_t)gmb_3d_scene_texture_slots_free(); }
int64_t gmb_scene_tris(void)   { return (int64_t)g_scene.nt; }
int64_t gmb_scene_lines(void)  { return (int64_t)g_scene.nl; }
int64_t gmb_scene_drawn(void)  { return (int64_t)g_scene_stats.tris_drawn; }
int64_t gmb_scene_culled(void) { return (int64_t)g_scene_stats.tris_culled; }
int64_t gmb_scene_pixels(void) { return (int64_t)g_scene_stats.pixels; }
int64_t gmb_scene_hash(void)   { return (int64_t)(g_scene_hash & 0xFFFFFFFFull); }

/* PH — renderer hardware: disponibilita', scelta (sopravvive a RESET) e
 * lettura del renderer effettivo (0 software, 1 hardware). */
int64_t gmb_scene_hw_avail(void) { return gmb_3d_hw_available() ? 1 : 0; }
int64_t gmb_scene_renderer(void) { return gmb_3d_hw_effective() ? 1 : 0; }

int64_t gmb_scene_hardware(void)
{
    if (!gmb_3d_hw_available())
        return g_scene_err("SCENE HARDWARE: renderer hardware non disponibile");
    gmb_3d_hw_set_mode(1);
    gmb_3d_set_error("");
    return GMB_3D_OK;
}

int64_t gmb_scene_software(void)
{
    gmb_3d_hw_set_mode(0);
    gmb_3d_set_error("");
    return GMB_3D_OK;
}

/* SCENE PRESENT: copia il TARGET 3D nella pagina 2D corrente (il canvas attivo, se
 * c'è; altrimenti la pagina dello schermo). È il ponte che rende il 3D usabile
 * interattivamente: RENDER disegna nel target, PRESENT lo porta nella pagina, e il
 * pump SDL sul MAIN thread mostra la pagina nella finestra. Qui NON si tocca SDL:
 * SDL/Cocoa si chiamano solo dal thread main (gmb_gfx_present.h), mentre questo
 * comando gira dentro un task GPM sul worker.
 *
 * GPM (regola inderogabile): con lo scheduler attivo, fuori da un task è un errore
 * esplicito (E_NO_TASK), come gmb_3d_render_begin. Senza scheduler (tool, oracolo,
 * selfcheck — T3) la stessa API è usabile sincronamente.
 *
 * Copia 1:1 dall'angolo in alto a sinistra, ritagliata alle due dimensioni: nessuna
 * scalatura implicita (stessa regola di gmb_3d_target_blit_argb). Il target contiene
 * 0x00RRGGBB, lo stesso formato delle pagine: nessuna conversione. */
int64_t gmb_scene_present_check(void)
{
    if (gmb_c99gpm_active() && gmb_cur() == NULL)
    {
        gmb_3d_set_error("SCENE PRESENT: fuori dal task GPM");
        return GMB_3D_E_NO_TASK;
    }
    if (g_scene_target.argb == NULL)
    {
        gmb_3d_set_error("SCENE PRESENT: nessun frame (manca VIEW o RENDER)");
        return GMB_3D_E_ARG;
    }
    gmb_3d_set_error("");
    return GMB_3D_OK;
}

const uint32_t* gmb_scene_frame(int* w, int* h)
{
    if (g_scene_target.argb == NULL) return NULL;
    if (w) *w = g_scene_target.w;
    if (h) *h = g_scene_target.h;
    return g_scene_target.argb;
}

void gmb_scene_present_done(void) { gmb_3d_stats_note_present(); }

int64_t gmb_scene_present(void)
{
    int64_t rc = gmb_scene_present_check();
    if (rc != GMB_3D_OK) return rc;
    /* La copia nella pagina vive UNA volta sola, nel modulo grafico che possiede le
     * pagine (`gmb_gfx_present_argb`). Qui si sceglie solo il frame: il ritaglio, il
     * formato e la pagina attiva sono affare di quella funzione. */
    int w = 0, h = 0;
    const uint32_t* px = gmb_scene_frame(&w, &h);
    if (px == NULL) return GMB_3D_E_ARG;
    if (gmb_gfx_present_argb_at(px, w, h, g_scene_view_dx, g_scene_view_dy) < 0)
    {
        gmb_3d_set_error("SCENE PRESENT: nessuna pagina 2D attiva (SCREEN o CANVAS USE prima)");
        return GMB_3D_E_ARG;
    }
    gmb_scene_present_done();   /* il frame si chiude qui (M-STATS) */
    return GMB_3D_OK;
}

/* Chiamata CONTROLLATA delle superfici SCENE (una per tutte le gambe): se la
 * facciata fallisce, il messaggio canonico diventa un errore BASIC catturabile
 * (ON ERROR / TRY) invece di un no-op silenzioso. `line` e' la riga BASIC che
 * C99Native passa al raise; le altre gambe usano i propri raise con lo stesso
 * testo. */
void gmb_scene_clear_error(void)
{
    gmb_3d_set_error("");
}

int64_t gmb_scene_checked(int64_t rc, int64_t line)
{
    if (rc != GMB_3D_OK)
    {
        const char* msg = gmb_3d_last_error();
        gmb_raise_error(5, (msg != NULL && *msg != '\0') ? msg : "SCENE: comando fallito",
                        (long)line);
    }
    return rc;
}

gmb_3d_target_t* gmb_scene_target_ref(void) { return &g_scene_target; }

int64_t gmb_scene_pixel(int64_t x, int64_t y)
{
    if (g_scene_target.argb == NULL || x < 0 || y < 0
        || x >= g_scene_target.w || y >= g_scene_target.h) return -1;
    return (int64_t)(g_scene_target.argb[(size_t)y * (size_t)g_scene_target.w + (size_t)x] & 0xFFFFFFu);
}

/* Taglio della CODA della scena: la usano i moduli che possiedono un blocco di
 * geometria in fondo (il terreno di P10, che ricostruisce un tile). Non è una
 * cancellazione arbitraria: si accettano solo conteggi minori degli attuali e
 * nessun segmento, perché la catena `line_next` dei segmenti lega oggetti che
 * non sono contigui e accorciarla da qui lascerebbe riferimenti pendenti. */
void gmb_3d_scene_truncate(int nv, int nt, int nobj)
{
    if (nv < 0 || nt < 0 || nobj < 0) return;
    if (nv > g_scene.nv || nt > g_scene.nt || nobj > g_scene.nobj) return;
    if (g_scene.nl > 0) return;
    g_scene.nv = nv;
    g_scene.nt = nt;
    g_scene.nobj = nobj;
    if (g_scene.cur >= nobj) g_scene.cur = nobj > 0 ? nobj - 1 : -1;
}
