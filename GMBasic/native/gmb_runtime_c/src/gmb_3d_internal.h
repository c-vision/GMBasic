/* gmb_3d_internal.h — quanto i moduli 3D si dicono fra loro, mai fuori.
 *
 * gmb_3d.h espone il mondo come handle opaco: chi lo usa non vede né gm_* né
 * la forma dell'array di settori. Qui stanno la definizione, lo stato di tempo
 * per settore (T-*) e il setter dell'errore (l'ultimo errore vive in
 * gmb_3d_frame.c, una sola copia).
 */
#ifndef GMB_3D_INTERNAL_H
#define GMB_3D_INTERNAL_H

#include "gmb_3d.h"
#include "gm_gfx_sector.h"

/* Passo fisso di simulazione (T-FIXED): un'unità sola, uguale per il load e
 * per chi chiama TICK. */
#define GMB_3D_DEFAULT_STEP (1.0 / 60.0)

/* Stato di animazione di un settore: mover (SECMOVE), animazione (ANIM),
 * scroll (SCROLL) e luce dinamica (LIGHTFX). Il documento non lo contiene —
 * lo avvia il programma — quindi vive solo qui e si azzera al load. La luce
 * corrente invece sta nel settore (`light`): una sola copia, letta dal
 * renderer e da LIGHTNOW. */
typedef struct gmb_3d_sector_rt {
    int     moving;                  /* mover attivo */
    gm_real floor_to, ceil_to, speed;
    int     has_ceil;
    int     anim_first, anim_count, anim_ceil;   /* anim_ceil: il settore aveva un soffitto */
    gm_real anim_fps, anim_phase;
    int     scroll_planes, scroll_walls;
    gm_real scroll_u, scroll_v;
    int     fx_mode;                 /* 0 spento, 1 flicker, 2 pulse, 3 strobe */
    gm_real fx_amount, fx_rate, fx_phase, fx_value;
    unsigned int fx_rng;
} gmb_3d_sector_rt;

struct gmb_3d_world {
    gm_sector_world sw;   /* geometria, texture e lampade (`sw.tex`, `sw.ntex`) */
    gm_tex* tex;          /* buffer delle texture, posseduto dal mondo */
    gmb_3d_sector_rt* rt; /* uno per settore, posseduto dal mondo */
    gm_real step;         /* passo fisso (T-FIXED), default GMB_3D_DEFAULT_STEP */
    gm_real accum, time;
    unsigned long ticks;
};

/* Imposta gmb_3d_last_error(). Vuoto = errore azzerato. */
void gmb_3d_set_error(const char* msg);

/* Contatore delle allocazioni del 3D (definito in gmb_3d_frame.c, letto da
 * gmb_3d_alloc_count): serve a DIMOSTRARE che il frame non alloca. */
void gmb_3d_note_alloc(unsigned long n);

/* gmb_3d_raster.c — riempimento dei triangoli in screen space (P3), estratto da
 * gmb_3d_frame.c senza cambiare una sola operazione: il frame decide clip, far,
 * cull e winding, il raster riempie e traccia il wireframe di DEBUG. */
/* L'edge sta QUI, inline, e non in un .c: è chiamato tre volte per pixel, e da
 * funzione esterna costava il 7% del frame (misurato: 18.2 → 19.6 ms sul banco
 * 200k). Inline in entrambe le unità: il flusso resta uno solo. */
static inline float gmb3d_edge(float ax, float ay, float bx, float by, float px, float py)
{
    return (px - ax) * (by - ay) - (py - ay) * (bx - ax);
}
void gmb3d_tri(gmb_3d_target_t* t, const gmb_3d_material_t* mat,
               const gmb_3d_env_t* env,
               const float s[3][2], const float iw[3], const float uv[3][2],
               const float uv2[3][2], int has_uv2,
               const float wp[3][3], const float nm[3][3], int has_nm,
               const float shade[3], int has_shade,
               gmb_3d_draw_stats_t* st);

/* P11.6 — come `gmb_3d_light_eval_n_shadow`, con la normal map di dettaglio
 * campionata in (du, dv): la normale viene ruotata nel piano tangente
 * (T = est, B = nord, N = normale del vertice) prima del nucleo luce. Senza
 * texture il risultato è quello di `..._shadow`. */
unsigned char gmb_3d_light_eval_n_detail(const gmb_3d_env_t* env, float x, float y, float z,
                                         const float n[3], unsigned char base, float dist,
                                         float shade, const unsigned char* dtex,
                                         int dw, int dh, int bilinear, float du, float dv);

/* P11.4 — come `gmb_3d_light_eval_n`, con l'OMBRA del rilievo in `shade`
 * (0 = in ombra, 1 = in luce): riduce il solo termine direzionale. `shade = 1`
 * dà esattamente la formula di prima, byte per byte. */
unsigned char gmb_3d_light_eval_n_shadow(const gmb_3d_env_t* env, float x, float y, float z,
                                         const float n[3], unsigned char base, float dist,
                                         float shade);

/* M-LIGHT-COLOR — nucleo RGB: stessa sequenza del nucleo scalare (lampade,
 * direzionale per pixel con colore per canale, fog, color map). `base` e' la
 * luce base a tre canali; `shade` 1 = nessuna ombra. */
void gmb_3d_light_eval_rgb(const gmb_3d_env_t* env, float x, float y, float z,
                           const float n[3], const unsigned char base[3], float dist,
                           float shade, unsigned char out[3]);
void gmb_3d_light_eval_rgb_detail(const gmb_3d_env_t* env, float x, float y, float z,
                                  const float n[3], const unsigned char base[3], float dist,
                                  float shade, const unsigned char* dtex,
                                  int dw, int dh, int bilinear, float du, float dv,
                                  unsigned char out[3]);
/* M-LIGHT-COLOR — luce per faccia (oggetti senza normali) e tonemap del frame.
 * `shadow` = mappa d'ombra della direzionale (M-SHADOWS): NULL = spente. */
void gmb_3d_light_faces(const float* model, const float* pos, const int* idx,
                        int ntri, int first_vert, int first_tri,
                        const double dir[3], int level,
                        int colored, int lr, int lg, int lb,
                        const gmb_3d_shadow_t* shadow,
                        unsigned char* lit_tri, unsigned char* lit_rgb);
int  gmb_3d_tone_active(void);
void gmb_3d_tone_apply(uint32_t* px, int w, int h);

/* ── SCENE SHADOWS — mappa d'ombra della direzionale (gmb_3d_shadow.c) ─────
 * La mappa vive in un solo stato del modulo (64×64, nessuna allocazione): si
 * ricostruisce a ogni RENDER quando il modo > 0 e la direzionale è accesa. Il
 * nucleo luce legge `env->shadow` e attenua il solo termine direzionale. */
#define GMB3D_SHADOW_RES 64
struct gmb_3d_shadow {
    int   mode;                        /* 0 spento, 1 dura, 2 PCF 2×2 */
    float light_vp[16];                /* mondo -> clip della luce (ortografica) */
    float depth[GMB3D_SHADOW_RES * GMB3D_SHADOW_RES];   /* 0..1, 1 = vuoto */
};
void  gmb_3d_shadow_set(int mode);
int   gmb_3d_shadow_get(void);
const gmb_3d_shadow_t* gmb_3d_shadow_prepare(const float dir[3], int level);
float gmb_3d_shadow_factor(const gmb_3d_shadow_t* s, float x, float y, float z);

/* SCENE FX 0..3 — post-effect a stampo sul frame (gmb_3d_fx.c): vignette e
 * FXAA-lite. Lo stato vive nel modulo; APPLY non fa nulla a modo 0. */
void gmb_3d_fx_apply(uint32_t* px, int w, int h);

/* SCENE PARTICLE — particelle billboard (gmb_3d_particle.c): 64 slot, stato
 * della scena azzerato da RESET/CLEAR; il disegno passa da gmb_3d_mesh_draw_env. */
void gmb_3d_particle_reset(void);
int  gmb_3d_particle_any(void);
int  gmb_3d_particles_draw(gmb_3d_target_t* t, const float* view, const float* proj,
                           const gmb_3d_env_t* env, gmb_3d_draw_stats_t* stats);

/* Overlay SCENE DEBUG 0..3: il modo lo scrive la facciata (gmb_3d_frame.c), il
 * raster lo legge per i bordi dei triangoli disegnati; la penna sta nel frame. */
extern int g_debug_mode;
#define DBG_WIRE 0x00FF00u   /* verde: bordi dei triangoli disegnati */
#define DBG_FRUST 0x00FFFFu  /* ciano: spigoli del tronco di vista */
#define DBG_NORM 0xFF00FFu   /* magenta: normali per vertice */
void dbg_line(gmb_3d_target_t* t, float x0, float y0, float d0,
              float x1, float y1, float d1, uint32_t rgb);

/* gmb_3d_scene.c — matrici del renderer e culling per oggetto (P5, M-CULL).
 * La matematica sta UNA volta sola fuori dalla facciata dei comandi, che resta
 * sotto le 1200 righe (§0quater). 
 */
void gmb_3d_m4_mul(float* out, const float* a, const float* b);            /* out = a*b */
void gmb_3d_m4_perspective(float* m, float fovy, float aspect, float zn, float zf);
void gmb_3d_m4_look_at(float* m, const float eye[3], const float at[3], const float up[3]);
void gmb_3d_m4_view_roll(float* m, const float eye[3], float yaw_deg, float pitch_deg,
                         float roll_deg);
void gmb_3d_m4_model(float* m, float x, float y, float z, float yaw_deg);
/* Come sopra, più pitch e roll (gradi, ordine Y→X→Z). Con pitch = roll = 0
 * chiama gmb_3d_m4_model: le scene senza chiavi restano bit-identiche. */
void gmb_3d_m4_model_trs(float* m, float x, float y, float z,
                         float yaw_deg, float pitch_deg, float roll_deg);
/* Sei piani del frustum in coordinate MONDO dalla view-projection (column-major). */
void gmb_3d_frustum_planes(const float* vp, float planes[6][4]);
/* 1 = l'oggetto (AABB nello spazio oggetto + modello) è interamente fuori da almeno
 * un piano: il chiamante conta i suoi triangoli in CULLED e salta il draw. */
int  gmb_3d_object_outside(const float planes[6][4], const float* model,
                           const float bmin[3], const float bmax[3]);

/* Superficie interattiva (gmb_3d_scene_actor.c, P5): AABB MONDO degli oggetti,
 * camera condivisa con la facciata, corpo e zone. Il corpo e le zone vivono nel
 * modulo actor; la camera resta UNA sola, in gmb_3d_cmd.c, e si legge/scrive da
 * qui (nessuna seconda copia). */
typedef struct gmb_3d_aabb {
    float min[3], max[3];   /* y = altezza (convenzione SCENE) */
    int   flags;            /* M-FLAGS: 4 = passabile, 8 = see-through */
    int   id;               /* id dell'oggetto (1..n), come SCENE.PICK: i raggi lo riportano */
} gmb_3d_aabb_t;

/* Thing della scena (M-THINGS): billboard verticale di base (x, y, z), largo w e
 * alto h. Vive in gmb_3d_cmd.c; i raggi (gmb_3d_ray.c) lo leggono per SHOOT/SEES. */
#define GMB_SCENE_MAX_THINGS 256

typedef struct gmb_3d_scene_thing_rt {
    int used;
    float x, y, z, w, h;
    float uo, vo;               /* SCENE THING OFF: scostamento delle UV (0 = intera) */
    int   tex;                  /* 0 = texture corrente, 1..8 = slot del banco */
    unsigned char light;
    unsigned char translucent;  /* SCENE THING TRANS: fusione col già disegnato */
} gmb_3d_scene_thing_rt;

/* Array dei thing (capacità GMB_SCENE_MAX_THINGS), sola lettura per i raggi. */
const gmb_3d_scene_thing_rt* gmb_3d_scene_things(int* count);

/* Raggi della superficie SCENE (gmb_3d_ray.c, P5/M-RAYS): azzera l'ultimo colpo.
 * Chiamata da SCENE RESET. */
void gmb_3d_ray_reset(void);

/* Statistiche della scena (gmb_3d_stats.c, P5/M-STATS) — `SCENE.STATS(name$)`.
 * RESET azzera i contatori di frame; RENDER ne conta uno; PRESENT chiude il
 * frame azzerandolo. Le allocazioni NON si azzerano: sono la prova di R4. */
void gmb_3d_stats_reset(void);
void gmb_3d_stats_note_render(void);
void gmb_3d_stats_note_present(void);

/* Piste keyframe TRS (gmb_3d_key.c, M-KEY) — `SCENE KEY` e `SCENE TIME`.
 * Le chiavi sono ordinate per (oggetto, tempo); RENDER le campiona al tempo di
 * scena e scrive la trasformazione negli oggetti. RESET azzera piste e tempo. */
void gmb_3d_key_reset(void);
void gmb_3d_key_sample(void);
int  gmb_3d_key_count(int obj);            /* chiavi dichiarate per un oggetto */
double gmb_scene_time_now(void);           /* tempo di scena corrente */

/* Livello di dettaglio per oggetto (gmb_3d_lod.c, M-LOD) — `SCENE LOD o, dist, mesh`.
 * `gmb_3d_lod_source` restituisce l'indice (0-based) della GEOMETRIA da disegnare
 * per l'oggetto `oi`: lui stesso, oppure la mesh sostitutiva quando l'occhio è
 * oltre la distanza dichiarata. Un livello solo; trasformazione e tinta restano
 * quelle dell'oggetto.
 */
int  gmb_3d_lod_source(int oi, const float eye[3]);

/* Instancing per materiale (gmb_3d_inst.c, M-INST) — `SCENE INSTANCE o, src`:
 * `o` disegna la geometria e il materiale (flag, luce base) di `src`, con la
 * propria trasformazione e tinta. Due indici 0-based e basta:
 * `gmb_3d_inst_geom` = geometria da disegnare (istanza, altrimenti LOD,
 * altrimenti sé stesso); `gmb_3d_inst_mat` = oggetto da cui prendere flag e
 * luce base (la sorgente per un'istanza, altrimenti sé stesso). Il disegno
 * legge i due campi dall'oggetto indicato: nessuna copia del materiale.
 */
int  gmb_3d_inst_geom(int oi, const float eye[3]);
int  gmb_3d_inst_mat(int oi);

/* Skinning a 64 ossa (gmb_3d_skin.c, M-SKIN) — `SCENE BONES`/`POSEBONE`/`WEIGHT`.
 * Un osso è una TRS nello spazio dell'oggetto (posa di default = identità); un
 * vertice porta al massimo DUE influenze, ognuna con il suo osso e il suo peso
 * 0..255 (la fusione normalizza alla somma). `gmb_3d_skin_pos` restituisce le
 * posizioni da disegnare (NULL = geometria dichiarata) nello scratch riservato.
 */
#define GMB_SCENE_MAX_BONES 64
typedef struct gmb_3d_skin {
    unsigned char b0, b1;   /* osso 1..64; GMB_SKIN_NONE = influenza assente */
    unsigned char w0, w1;   /* peso 0..255 */
} gmb_3d_skin_t;
#define GMB_SKIN_NONE 255u
typedef struct gmb_3d_bone { float x, y, z, yaw, pitch, roll; } gmb_3d_bone_t;
void gmb_3d_skin_reset(void);            /* RESET: ossa, pose e pesi */
void gmb_3d_skin_pose_all(void);         /* matrici degli ossi, una volta per RENDER */
const float* gmb_3d_skin_pos(int oi);    /* posizioni da disegnare, NULL = dichiarate */

/* --- buffer della scena a capacità dinamica (gmb_3d_scene_buf.c, P5) -------
 * Il primo blocco di P5 aveva tetti statici (32768 vertici, 16384 triangoli,
 * 512 oggetti) che rendevano irraggiungibile l'accettazione dei 200k triangoli.
 * I buffer partono da quei valori e CRESCONO per raddoppio alla dichiarazione
 * della geometria; il frame legge solo capacità già riservata (nessuna
 * allocazione per frame). I tetti restano come guardia di memoria. */
#define GMB_SCENE_VERTS_INIT 32768
#define GMB_SCENE_TRIS_INIT  16384
#define GMB_SCENE_OBJS_INIT  512
#define GMB_SCENE_LINES_INIT 4096
#define GMB_SCENE_VERTS_MAX  (1 << 22)   /* 4.194.304 vertici */
#define GMB_SCENE_TRIS_MAX   (1 << 21)   /* 2.097.152 triangoli */
#define GMB_SCENE_OBJS_MAX   (1 << 16)   /* 65.536 oggetti */
#define GMB_SCENE_LINES_MAX  (1 << 21)   /* 2.097.152 segmenti (SCENE LINE) */

/* Un oggetto della scena: run di vertici/triangoli, trasformazione TRS
 * (traslazione + yaw, più pitch/roll che solo le piste KEY muovono), tinta,
 * flag di materiale e AABB nello spazio oggetto. */
typedef struct gmb_scene_obj {
    int first_vert, nvert, first_tri, ntri;
    /* P8/M-LINE: i segmenti dell'oggetto sono una CATENA nel buffer globale —
     * indice del primo, numero e indice dell'ultimo (vedi `line_next` in
     * gmb_3d_scene_geom_t). Un `SCENE LINE o, ...` può arrivare a un oggetto che
     * NON è l'ultimo scrittore, quindi il run non è un intervallo contiguo:
     * `first_line` è la testa della catena, `last_line` la coda per l'append O(1). */
    int first_line, nline, last_line;
    float x, y, z, yaw;
    float pitch, roll;     /* M-KEY: 0 = solo yaw (percorso di sempre, bit-identico) */
    int   lod_mesh;        /* M-LOD: 0 = nessun LOD, altrimenti 1..nobj (geometria sostitutiva) */
    float lod_dist;        /* M-LOD: oltre questa distanza si disegna la mesh */
    int   inst_src;        /* M-INST: 0 = nessuna istanza, altrimenti 1..nobj (geometria+materiale) */
    unsigned char r, g, b;
    unsigned char flags;   /* M-FLAGS: 1 masked, 2 traslucido, 4 passabile, 8 see-through, 16 due lati */
    unsigned char light;   /* luce base dell'oggetto 0..255 */
    unsigned char has_nrm; /* 1 = i vertici dichiarano la normale (M-LIGHT-N) */
    unsigned char hidden;  /* SCENE OBJSHOW 0: oggetto non disegnato (geometria e collisione invariate) */
    unsigned char tex;     /* P8/GLTF: 0 = texture corrente, 1..8 = slot del banco (modello testurizzato) */
    unsigned char detail;  /* P11.6: 1 = normal map di dettaglio (oggetti del terreno) */
    int   has_skin;        /* M-SKIN: almeno un vertice ha un peso */
    float bmin[3], bmax[3];
} gmb_scene_obj_t;

/* Stato della geometria: contatori, buffer e capacità. `cur` = oggetto corrente
 * (-1 = nessuno). Gli scratch `order`/`dist` (traslucidi) e `bounds` (AABB
 * mondo) sono dimensionati sulla capacità degli oggetti, quindi il RENDER e le
 * quote non allocano. */
typedef struct gmb_3d_scene_geom {
    int nv, nt, nl, nobj, cur;
    int cap_v, cap_t, cap_l, cap_o;
    float *pos, *uv, *nrm, *nrm_w;
    float* line;            /* P8/M-LINE: 6 float per segmento (x1,y1,z1,x2,y2,z2) */
    int* line_next;         /* P8/M-LINE: catena dei segmenti PER OGGETTO (-1 = fine) */
    float* sk_pos;          /* M-SKIN: posizioni skinnate (scratch), NULL se nessun peso */
    /* P11.4: banda d'OMBRA del terreno per vertice (un byte, 255 = in luce,
     * 0 = in ombra del rilievo). Nasce al primo uso (come i buffer M-SKIN): le
     * scene che non accendono `SCENE TERRAIN SHADOW` non la pagano. */
    unsigned char* shade;
    /* P11.6: UV2 per la normal map di dettaglio (due float per vertice). Nasce
     * al primo DETAIL come la banda d'ombra; NULL = nessun dettaglio. */
    float* uv2;
    gmb_3d_skin_t* skin;    /* M-SKIN: due influenze per vertice, NULL se nessun peso */
    int* idx;
    unsigned char* light;
    unsigned char* lit_tri;
    /* M-LIGHT-COLOR: luce RGB per triangolo (3 byte), pigra come shade/uv2: le
     * scene senza colore non la allocano e `STATS("bytes")` non cambia. */
    unsigned char* lit_rgb;
    /* P8/GLTF-MULTI: slot della texture di OGNI triangolo (0 = la texture
     * dell'oggetto). Un modello glTF con più materiali testurizzati è UN oggetto
     * che disegna run di triangoli con texture diverse: trasformazione, tinta e
     * flag restano dell'oggetto, quindi una sola OBJPOS vale per tutto il modello.
     * Allocato con i triangoli (un byte l'uno) e azzerato dai push normali, così
     * le scene senza modelli multi-texture restano identiche. */
    unsigned char* tri_tex;
    gmb_scene_obj_t* obj;
    int* order;
    float* dist;
    gmb_3d_aabb_t* bounds;
} gmb_3d_scene_geom_t;

gmb_3d_scene_geom_t* gmb_3d_scene_geom(void);
void gmb_3d_scene_geom_clear(void);          /* contatori a zero, capacità conservata */
/* Riporta la geometria ai conteggi dati (vertici, triangoli, oggetti), cioè taglia
 * la CODA della scena: serve al terreno (`gmb_3d_terrain.c`) per ricostruire un
 * tile senza accumulare i suoi vertici. Rifiuta un taglio che non sia la coda
 * (conteggi maggiori degli attuali) o che lascerebbe segmenti orfani: con
 * `nl > 0` non fa nulla, perché la catena dei segmenti per oggetto non si
 * accorcia da qui. `cur` torna all'ultimo oggetto rimasto. */
void gmb_3d_scene_truncate(int nv, int nt, int nobj);
int  gmb_3d_scene_reserve_verts(int need);
/* P11.4: la banda d'ombra per vertice. `touch` la alloca (255 = in luce) se
 * manca; `buf` la alloca e la ritorna (NULL = memoria esaurita). Cresce con i
 * vertici come gli altri buffer, quindi il frame non alloca. */
int  gmb_3d_scene_shade_touch(void);
unsigned char* gmb_3d_scene_shade_buf(void);
/* P11.6: la banda UV2 del dettaglio, allocata al primo DETAIL e cresciuta con i
 * vertici. `buf` la alloca e la ritorna (NULL = memoria esaurita). */
int  gmb_3d_scene_uv2_touch(void);
float* gmb_3d_scene_uv2_buf(void);
/* M-SKIN: i buffer dei pesi nascono al PRIMO WEIGHT (le scene senza skinning non
 * li pagano) e crescono con i vertici; azzerare le prime `nvert` voci le riporta a
 * «nessuna influenza» senza liberare niente. */
int  gmb_3d_scene_skin_touch(void);
void gmb_3d_scene_skin_clear(int nvert);
int  gmb_3d_scene_litrgb_touch(void);
int  gmb_3d_scene_reserve_tris(int need);
int  gmb_3d_scene_reserve_lines(int need);
int  gmb_3d_scene_reserve_objs(int need);
/* Oggetto per id 1..nobj (NULL = inesistente). Unica sede della validazione,
 * condivisa dai verbi per oggetto e dalle letture SCENE.OBJ*. */
gmb_scene_obj_t* gmb_3d_scene_obj_at(int64_t o);
/* AABB mondo di tutti gli oggetti con geometria, buffer persistente. */const gmb_3d_aabb_t* gmb_3d_scene_bounds_all(int* count);
/* Memoria RISERVATA dalla geometria (capacità, non uso), in byte: la sa il file
 * che possiede i buffer e i loro passi, così `SCENE.STATS("bytes")` non ripete
 * la formula in un secondo posto. RESET conserva la capacità: il numero non cala. */
double gmb_3d_scene_bytes(void);
void gmb_3d_scene_set_texture(unsigned char* buf, int w, int h);
void gmb_3d_scene_camera_get(float eye[3], float* yaw, float* pitch);
void gmb_3d_scene_camera_set(float x, float y, float z, float yaw, float pitch);
/* Camera E vista in una lettura sola, per chi deve ricostruire il tronco fuori da
 * questa facciata (la selezione del terreno, gmb_3d_terrain.c): eye/yaw/pitch sono
 * gli stessi di `gmb_3d_scene_camera_get`, fov/w/h/far quelli di SCENE VIEW.
 * `w`/`h` sono 0 finché VIEW non ha allocato il target. Unica copia (§0bis). */
void gmb_3d_scene_view_params(float eye[3], float* yaw, float* pitch, float* roll,
                              double* fov_deg, int* w, int* h, double* far_plane);
/* P6/M-SND (gmb_3d_audio.c): sorgenti posizionali. RESET le azzera con il resto
 * della scena; RENDER ricalcola gain e pan dalla camera (listener) una volta per
 * frame. La superficie pubblica e' in gmb_3d.h. */
void gmb_3d_sound_reset(void);
void gmb_3d_sound_update(void);
void gmb_3d_actor_reset(void);
void gmb_3d_actor_sync_feet(double eye_y);

/* SCENE PICK (gmb_3d_pick.c). Lo stato della scena resta UNO, in gmb_3d_cmd.c:
 * qui si espone solo il riferimento al suo target e il flag additivo del buffer
 * di id, cosi' VIEW/RENDER possono agganciarlo senza duplicare la scena. */
gmb_3d_target_t* gmb_scene_target_ref(void);
int gmb_scene_pick_active(void);
int gmb_scene_pick_attach(gmb_3d_target_t* t);

/* SCENE LOAD (gmb_3d_mesh_io.c, P8): il caricatore parsa il file in una mesh
 * neutra e la accoda all'oggetto passando dalle STESSE funzioni dei comandi
 * VERTEX/QUAD — riserva, validazione e AABB restano in gmb_3d_cmd.c, in una
 * sola sede. `push_triangle` non prende la luce: i triangoli di un modello
 * hanno la luce piena, come quelli di `SCENE TRI`/`QUAD`. */
int gmb_3d_scene_push_vertex(float x, float y, float z, float u, float v);
int gmb_3d_scene_push_vertex_n(float x, float y, float z, float u, float v,
                               float nx, float ny, float nz);
int gmb_3d_scene_push_triangle(int a, int b, int c);
/* Come sopra, con lo slot della texture del triangolo (0 = texture dell'oggetto).
 * `SCENE LOAD` lo usa per i modelli con più immagini: il disegno raggruppa i run
 * per (slot, luce) e riaggancia la texture, senza cambiare gli 8 slot del banco. */
int gmb_3d_scene_push_triangle_tex(int a, int b, int c, int slot);
/* P8/GLTF: una texture per OGGETTO (0 = quella corrente). Il caricatore dei modelli
 * mette la texture del file in uno slot libero del banco e la assegna all'oggetto,
 * così il prato e i personaggi possono avere texture diverse nello stesso frame. */
int gmb_3d_scene_alloc_texture_slot(void);
/* Slot ancora liberi nel banco (0..8): il caricatore chiede TUTTI gli slot che
 * gli servono prima di accodare la geometria, così un modello che non ci sta è
 * un errore esplicito e la scena resta com'era (niente load a metà). */
int gmb_3d_scene_texture_slots_free(void);
int gmb_3d_scene_set_slot_texture(int slot, unsigned char* buf, int w, int h);
/* P8/TEX-SHARE: la chiave di un'immagine (percorso canonico del file) e lo slot che
 * la contiene già (0 = nessuno). Il caricatore dei modelli chiede lo slot PRIMA di
 * decodificare, così due LOAD sulla stessa immagine ne occupano una sola; `release`
 * annulla gli slot installati da un LOAD che poi fallisce. */
void gmb_3d_tex_key_path(const char* path, char* out, size_t cap);
int  gmb_3d_scene_tex_find(const char* key);
int  gmb_3d_scene_set_slot_texture_key(int slot, unsigned char* buf, int w, int h, const char* key);
void gmb_3d_scene_release_texture_slot(int slot);
int gmb_3d_scene_obj_texture(int oi, int slot);
/* P11.1b — immagine del terreno: il primo slot libero che NON è quello corrente
 * (0 = nessuno) e un PNG caricato in uno slot senza renderlo corrente. La
 * texture del terreno è materiale di un suo oggetto, non della scena: caricarla
 * non deve cambiare la texture corrente di `SCENE TEXTURE`. */
int gmb_3d_scene_alloc_texture_slot_other(void);
int64_t gmb_3d_scene_load_texture_slot(int slot, const char* path, const char* who);

/* --- SCENE v2, seconda parte (gmb_3d_scene_obj.c) ---------------------------
 * I verbi per-thing, le forme a oggetto esplicito della geometria e le letture
 * degli oggetti lavorano sullo STESSO stato della facciata: il thing si muta in
 * place (accessore qui sotto), la geometria passa da `gmb_3d_scene_geom()` e dai
 * push di gmb_3d_cmd.c. Nessuna seconda copia della scena (§0bis). */
gmb_3d_scene_thing_rt* gmb_3d_scene_thing_mut(int64_t n);   /* NULL = non dichiarato */
const unsigned char* gmb_3d_scene_tex_slot_px(int slot, int* w, int* h);

/* Lettura di un file intero (gmb_3d_io.c): UNICA del dominio, con il park R11 verso lo
 * scheduler. La usano il loader dei mondi (`WORLD LOAD`) e quello dei mesh (`SCENE LOAD`),
 * così il protocollo extjob/yield esiste in un posto solo. `len_out` (opzionale) riceve i
 * byte letti: serve ai formati binari (GLB); il buffer è comunque terminato da NUL. */
char* gmb_3d_read_file_bytes(const char* path, size_t* len_out);

/* --- P10/P10.3: terreno nella scena (gmb_3d_terrain.c) -------------------
 * `scene_cleared` la chiamano SCENE RESET e SCENE CLEAR: la geometria dei tile è
 * stata tolta, quindi residenti, pin e base della coda non valgono più (il campo
 * e l'ancora restano: sono geografia, come la texture è materiale). */
void gmb_3d_terrain_scene_cleared(void);
/* P11.4 — direzione (vettore VERSO la luce, coordinate di SCENA) della luce
 * direzionale corrente; 1 = luce accesa con livello > 0, 0 = spenta. La ombra
 * del terreno si calcola da questa direzione. */
int  gmb_3d_scene_light_dir_get(float dir[3]);
/* P11.4 — una SCENE LIGHT nuova cambia le ombre: se `SHADOW` è acceso il
 * terreno si ricostruisce al prossimo UPDATE/RENDER. */
void gmb_3d_terrain_shadow_light_changed(void);
/* P11.5 — onda dell'acqua al tempo di scena corrente (in place, nessuna
 * allocazione). La chiama RENDER dopo il campionamento delle piste. */
void gmb_3d_terrain_water_tick(void);
/* P11.6 — la normal map di dettaglio corrente (1 = presente e caricata): il
 * raster la campiona con l'UV2 dei vertici del terreno. */
int gmb_3d_terrain_detail_tex(const unsigned char** px, int* w, int* h);

/* ── PH — renderer hardware (gmb_3d_hw.c) ───────────────────────────────────
 * Il vertice clippato del rasterizzatore vive qui perche' lo passano al
 * renderer hardware sia `gmb_3d_mesh_draw_env` (gmb_3d_frame.c) sia il
 * modulo GL: una sola forma, nessuna copia. */
typedef struct gmb_3d_vclip {
    float x, y, z, w, u, v, u2, v2, wx, wy, wz, nx, ny, nz, sh;
} gmb_3d_vclip;
#define GMB3D_CLIP_MAX 12

int  gmb_3d_hw_available(void);          /* 1 = GPU/OpenGL caricabile a runtime */
void gmb_3d_hw_set_mode(int mode);       /* 0 software, 1 hardware, -1 auto */
int  gmb_3d_hw_effective(void);          /* renderer scelto ora: 1 hardware, 0 software */
int  gmb_3d_hw_frame_active(void);
int  gmb_3d_hw_begin(gmb_3d_target_t* t, const float* proj);
int  gmb_3d_hw_end(gmb_3d_target_t* t);
void gmb_3d_hw_abort(void);
void gmb_3d_hw_tri(const gmb_3d_vclip* a, const gmb_3d_vclip* b, const gmb_3d_vclip* c,
                   const gmb_3d_material_t* mat, const gmb_3d_env_t* env,
                   int has_nm, int has_sh);
void gmb_3d_hw_line(const float a[4], const float b[4],
                    unsigned char r, unsigned char g, unsigned char bcol,
                    unsigned char light);

#endif /* GMB_3D_INTERNAL_H */
