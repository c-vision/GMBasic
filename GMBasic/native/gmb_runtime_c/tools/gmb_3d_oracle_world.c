/* gmb_3d_oracle_world.c — oracolo P2: settori, portali e load che parca.
 *
 * Le scene usano gm_sector_render direttamente (la suite è la sorgente della
 * rasterizzazione): il target e la cattura sono quelli di P1, quindi le golden
 * passano per la stessa pipeline verificata.
 *
 * Le prove R11 usano `gmb_3d_world_load` (loader vero, JSON v1): dentro un task
 * il file viene letto da un thread esterno e il task parca; il conteggio dei
 * park lo dimostra senza dipendere dai tempi. Fuori da un task la lettura è
 * sincrona e il conteggio non cresce.
 */
#include "gmb_3d_oracle_world.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "gmb_c99gpm.h"
#include "gmb_3d_internal.h"   /* oracolo white-box: le T-* leggono le picture */

#define W_ROOM 128.0

static gm_tex g_tex[2];
static gm_sector_wall g_walls[16];
static int g_awalls[8], g_bwalls[8];
static gm_sector g_sectors[2];
static gm_sector_world g_world;

static void mk_tex(gm_tex* t, unsigned int a, unsigned int b, int checker)
{
    gm_tex_alloc(t, 32, 32);
    for (int y = 0; y < 32; y++)
        for (int x = 0; x < 32; x++)
        {
            unsigned int c = (((x / checker) + (y / checker)) & 1) ? b : a;
            gm_tex_set(t, x, y, (unsigned char)(c >> 16), (unsigned char)(c >> 8),
                       (unsigned char)c, 255);
        }
}

/* Una parete del mondo di scena: g_walls è l'unico elenco, condiviso dalle due
 * stanze come nel formato (ogni settore ne indica gli indici). */
static void wall(int i, double x0, double y0, double x1, double y1, int to, int tex,
                 double bottom, double top)
{
    g_walls[i].x0 = (gm_real)x0; g_walls[i].y0 = (gm_real)y0;
    g_walls[i].x1 = (gm_real)x1; g_walls[i].y1 = (gm_real)y1;
    g_walls[i].to = to;
    g_walls[i].tex = tex;
    g_walls[i].bottom = (gm_real)bottom; g_walls[i].top = (gm_real)top;
}

/* Una stanza chiusa (door = 0) o due stanze con una porta nella parete x=128
 * (door = 1). Pareti in senso antiorario visto dall'alto. */
static int g_tex_ready = 0;

static void ensure_textures(void)
{
    if (g_tex_ready) return;
    mk_tex(&g_tex[0], 0x204060u, 0xE0C020u, 8);
    mk_tex(&g_tex[1], 0x1E4A28u, 0x2E6A38u, 16);
    g_tex_ready = 1;
}

static void build_world(int door)
{
    ensure_textures();   /* idempotente: le texture si allocano una volta */

    int nw = 0;
    int* a = g_awalls;
    wall(nw, 0, 0, W_ROOM, 0, -1, 0, 0, 64);            a[0] = nw++;
    wall(nw, W_ROOM, 0, W_ROOM, 32, -1, 0, 0, 64);      a[1] = nw++;
    if (door) wall(nw, W_ROOM, 32, W_ROOM, 96, 1, 0, 0, 48);
    else      wall(nw, W_ROOM, 32, W_ROOM, 96, -1, 0, 0, 64);
    a[2] = nw++;
    wall(nw, W_ROOM, 96, W_ROOM, W_ROOM, -1, 0, 0, 64); a[3] = nw++;
    wall(nw, W_ROOM, W_ROOM, 0, W_ROOM, -1, 0, 0, 64);  a[4] = nw++;
    wall(nw, 0, W_ROOM, 0, 0, -1, 0, 0, 64);            a[5] = nw++;

    g_sectors[0].floor_z = 0; g_sectors[0].ceil_z = 64;
    g_sectors[0].tex_floor = 1; g_sectors[0].tex_ceil = 0;
    g_sectors[0].flags = 0; g_sectors[0].light = 1;
    g_sectors[0].walls = a; g_sectors[0].nwalls = 6;

    int ns = 1;
    if (door)
    {
        int* b = g_bwalls;
        wall(nw, W_ROOM, 0, 256, 0, -1, 0, 0, 64);       b[0] = nw++;
        wall(nw, 256, 0, 256, W_ROOM, -1, 0, 0, 64);     b[1] = nw++;
        wall(nw, 256, W_ROOM, W_ROOM, W_ROOM, -1, 0, 0, 64); b[2] = nw++;
        wall(nw, W_ROOM, W_ROOM, W_ROOM, 96, -1, 0, 0, 64);  b[3] = nw++;
        wall(nw, W_ROOM, 96, W_ROOM, 32, 0, 0, 0, 48);   b[4] = nw++;   /* portale: lato B */
        wall(nw, W_ROOM, 32, W_ROOM, 0, -1, 0, 0, 64);   b[5] = nw++;

        g_sectors[1].floor_z = 0; g_sectors[1].ceil_z = 64;
        g_sectors[1].tex_floor = 1; g_sectors[1].tex_ceil = 1;
        g_sectors[1].flags = 0; g_sectors[1].light = 1;
        g_sectors[1].walls = b; g_sectors[1].nwalls = 6;
        ns = 2;
    }

    g_world.sectors = g_sectors; g_world.nsectors = ns;
    g_world.walls = g_walls; g_world.nwalls = nw;
    g_world.tex = g_tex; g_world.ntex = 2;
    g_world.tex_sky = -1;
    g_world.fog = 0; g_world.fog_rgb = 0x101418u;
}

static int shoot_world(gmb_3d_target_t* t, int door, double x, double y, double angle, double pitch)
{
    build_world(door);
    gm_sector_camera cam;
    cam.x = (gm_real)x; cam.y = (gm_real)y; cam.z = 46;
    cam.angle = (gm_real)angle; cam.pitch = (gm_real)pitch;
    cam.fov = (gm_real)1.5707963;
    return gm_sector_render(&g_world, &cam, t->argb, t->depth, t->w, t->h) == GM_OK ? 0 : -1;
}

int w_scene_room(gmb_3d_target_t* t)  { return shoot_world(t, 0, 64, 64, 0.0, 0.0); }
int w_scene_door(gmb_3d_target_t* t)  { return shoot_world(t, 1, 32, 64, 0.0, 0.0); }
/* Pitch NEGATIVO: porta in vista il pavimento (texture diversa dalle pareti), così
 * la scena prova lo shear e l'ancoraggio dei piani con più di due colori. */
int w_scene_pitch(gmb_3d_target_t* t) { return shoot_world(t, 0, 64, 64, 0.0, -0.35); }

/* --- documenti di prova per il load -------------------------------------- */

static char g_good[1024], g_bad[1024], g_stack[1024];
/* Mondi di collisione (W-MOVE): due stanze affacciate sul portale x=128. Le
 * sei varianti cambiano solo quota/soffitto/apertura, cioè i parametri che il
 * movimento deve rispettare. */
static char g_rooms[6][1024];

/* Mondo buono: le due stanze della scena door, portale elencato da entrambi i
 * lati (W-INV-CCW) con apertura dentro le quote di entrambi (W-INV-HEIGHT). */
static const char* GOOD_JSON =
"{ \"format\": \"gmb-3d\", \"version\": 1, \"kind\": \"sectors\",\n"
"  \"environment\": { \"fog\": 0, \"fogColor\": \"#101418\" },\n"
"  \"textures\": [ { \"w\": 32, \"h\": 32, \"a\": \"#204060\", \"b\": \"#e0c020\", \"checker\": 8 } ],\n"
"  \"sectors\": [\n"
"    { \"floor\": 0, \"ceil\": 64, \"floorTex\": 0, \"ceilTex\": 0, \"flags\": 0, \"walls\": [\n"
"      { \"x0\": 0, \"y0\": 0, \"x1\": 128, \"y1\": 0, \"to\": -1, \"tex\": 0, \"bottom\": 0, \"top\": 64 },\n"
"      { \"x0\": 128, \"y0\": 0, \"x1\": 128, \"y1\": 32, \"to\": -1, \"tex\": 0, \"bottom\": 0, \"top\": 64 },\n"
"      { \"x0\": 128, \"y0\": 32, \"x1\": 128, \"y1\": 96, \"to\": 1, \"tex\": 0, \"bottom\": 0, \"top\": 48 },\n"
"      { \"x0\": 128, \"y0\": 96, \"x1\": 128, \"y1\": 128, \"to\": -1, \"tex\": 0, \"bottom\": 0, \"top\": 64 },\n"
"      { \"x0\": 128, \"y0\": 128, \"x1\": 0, \"y1\": 128, \"to\": -1, \"tex\": 0, \"bottom\": 0, \"top\": 64 },\n"
"      { \"x0\": 0, \"y0\": 128, \"x1\": 0, \"y1\": 0, \"to\": -1, \"tex\": 0, \"bottom\": 0, \"top\": 64 } ] },\n"
"    { \"floor\": 0, \"ceil\": 64, \"floorTex\": 0, \"ceilTex\": 0, \"flags\": 0, \"walls\": [\n"
"      { \"x0\": 128, \"y0\": 0, \"x1\": 256, \"y1\": 0, \"to\": -1, \"tex\": 0, \"bottom\": 0, \"top\": 64 },\n"
"      { \"x0\": 256, \"y0\": 0, \"x1\": 256, \"y1\": 128, \"to\": -1, \"tex\": 0, \"bottom\": 0, \"top\": 64 },\n"
"      { \"x0\": 256, \"y0\": 128, \"x1\": 128, \"y1\": 128, \"to\": -1, \"tex\": 0, \"bottom\": 0, \"top\": 64 },\n"
"      { \"x0\": 128, \"y0\": 128, \"x1\": 128, \"y1\": 96, \"to\": -1, \"tex\": 0, \"bottom\": 0, \"top\": 64 },\n"
"      { \"x0\": 128, \"y0\": 96, \"x1\": 128, \"y1\": 32, \"to\": 0, \"tex\": 0, \"bottom\": 0, \"top\": 48 },\n"
"      { \"x0\": 128, \"y0\": 32, \"x1\": 128, \"y1\": 0, \"to\": -1, \"tex\": 0, \"bottom\": 0, \"top\": 64 } ] } ] }\n";

/* Mondo a due piani sovrapposti (W-PORTALHOLE): stessa pianta 0..128 × 0..128,
 * stanza 0 con pavimento 0 e soffitto 64, stanza 1 con pavimento 64 e soffitto
 * 128. Il buco si apre a runtime con gmb_3d_portalhole. */
static const char* STACK_JSON =
"{ \"format\": \"gmb-3d\", \"version\": 1, \"kind\": \"sectors\",\n"
"  \"textures\": [\n"
"    { \"w\": 32, \"h\": 32, \"a\": \"#2a5a2a\", \"b\": \"#3a7a3a\", \"checker\": 8 },\n"
"    { \"w\": 32, \"h\": 32, \"a\": \"#202028\", \"b\": \"#2e2e3a\", \"checker\": 8 },\n"
"    { \"w\": 32, \"h\": 32, \"a\": \"#2a3a6a\", \"b\": \"#3a4e8a\", \"checker\": 8 },\n"
"    { \"w\": 32, \"h\": 32, \"a\": \"#8a8a9a\", \"b\": \"#b0b0c0\", \"checker\": 8 } ],\n"
"  \"sectors\": [\n"
"    { \"floor\": 0, \"ceil\": 64, \"floorTex\": 0, \"ceilTex\": 1, \"walls\": [\n"
"      { \"x0\": 0, \"y0\": 0, \"x1\": 128, \"y1\": 0, \"to\": -1, \"tex\": 0, \"bottom\": 0, \"top\": 64 },\n"
"      { \"x0\": 128, \"y0\": 0, \"x1\": 128, \"y1\": 128, \"to\": -1, \"tex\": 0, \"bottom\": 0, \"top\": 64 },\n"
"      { \"x0\": 128, \"y0\": 128, \"x1\": 0, \"y1\": 128, \"to\": -1, \"tex\": 0, \"bottom\": 0, \"top\": 64 },\n"
"      { \"x0\": 0, \"y0\": 128, \"x1\": 0, \"y1\": 0, \"to\": -1, \"tex\": 0, \"bottom\": 0, \"top\": 64 } ] },\n"
"    { \"floor\": 64, \"ceil\": 128, \"floorTex\": 2, \"ceilTex\": 3, \"walls\": [\n"
"      { \"x0\": 0, \"y0\": 0, \"x1\": 128, \"y1\": 0, \"to\": -1, \"tex\": 2, \"bottom\": 64, \"top\": 128 },\n"
"      { \"x0\": 128, \"y0\": 0, \"x1\": 128, \"y1\": 128, \"to\": -1, \"tex\": 2, \"bottom\": 64, \"top\": 128 },\n"
"      { \"x0\": 128, \"y0\": 128, \"x1\": 0, \"y1\": 128, \"to\": -1, \"tex\": 2, \"bottom\": 64, \"top\": 128 },\n"
"      { \"x0\": 0, \"y0\": 128, \"x1\": 0, \"y1\": 0, \"to\": -1, \"tex\": 2, \"bottom\": 64, \"top\": 128 } ] }\n"
"  ] }\n";

/* Mondo invalido: soffitto (0) <= pavimento (0) → W-INV-FLOOR, nominando
 * sectors[0]. */
static const char* BAD_JSON =
"{ \"format\": \"gmb-3d\", \"version\": 1, \"kind\": \"sectors\",\n"
"  \"sectors\": [ { \"floor\": 0, \"ceil\": 0, \"walls\": [\n"
"    { \"x0\": 0, \"y0\": 0, \"x1\": 64, \"y1\": 0 },\n"
"    { \"x0\": 64, \"y0\": 0, \"x1\": 0, \"y1\": 64 },\n"
"    { \"x0\": 0, \"y0\": 64, \"x1\": 0, \"y1\": 0 } ] } ] }\n";

static void write_text(const char* path, const char* text)
{
    FILE* f = fopen(path, "wb");
    if (!f) return;
    fputs(text, f);
    fclose(f);
}

/* Documento di due stanze: A 0..128 × 0..128 con pavimento 0, B 128..256 ×
 * 0..128 con pavimento `raise`; il portale sta nel muro x=128 fra py0 e py1,
 * con apertura [bottom=raise, top=ptop] (W-INV-HEIGHT: top ≤ ceil di B,
 * bottom ≥ pavimento di B). */
static void room_doc(char* out, size_t cap, double a_ceil, double raise, double bceil,
                     double py0, double py1, double ptop)
{
    snprintf(out, cap,
        "{ \"format\": \"gmb-3d\", \"version\": 1, \"kind\": \"sectors\",\n"
        "  \"sectors\": [\n"
        "    { \"floor\": 0, \"ceil\": %.1f, \"walls\": [\n"
        "      { \"x0\": 0, \"y0\": 0, \"x1\": 128, \"y1\": 0, \"to\": -1 },\n"
        "      { \"x0\": 128, \"y0\": 0, \"x1\": 128, \"y1\": %.1f, \"to\": -1 },\n"
        "      { \"x0\": 128, \"y0\": %.1f, \"x1\": 128, \"y1\": %.1f, \"to\": 1, \"bottom\": %.1f, \"top\": %.1f },\n"
        "      { \"x0\": 128, \"y0\": %.1f, \"x1\": 128, \"y1\": 128, \"to\": -1 },\n"
        "      { \"x0\": 128, \"y0\": 128, \"x1\": 0, \"y1\": 128, \"to\": -1 },\n"
        "      { \"x0\": 0, \"y0\": 128, \"x1\": 0, \"y1\": 0, \"to\": -1 } ] },\n"
        "    { \"floor\": %.1f, \"ceil\": %.1f, \"walls\": [\n"
        "      { \"x0\": 128, \"y0\": 0, \"x1\": 256, \"y1\": 0, \"to\": -1 },\n"
        "      { \"x0\": 256, \"y0\": 0, \"x1\": 256, \"y1\": 128, \"to\": -1 },\n"
        "      { \"x0\": 256, \"y0\": 128, \"x1\": 128, \"y1\": 128, \"to\": -1 },\n"
        "      { \"x0\": 128, \"y0\": 128, \"x1\": 128, \"y1\": %.1f, \"to\": -1 },\n"
        "      { \"x0\": 128, \"y0\": %.1f, \"x1\": 128, \"y1\": %.1f, \"to\": 0, \"bottom\": %.1f, \"top\": %.1f },\n"
        "      { \"x0\": 128, \"y0\": %.1f, \"x1\": 128, \"y1\": 0, \"to\": -1 } ] } ] }\n",
        a_ceil, py0, py0, py1, raise, ptop, py1,
        raise, bceil, py1, py1, py0, raise, ptop, py0);
}

void w_prepare(const char* dir)
{
    snprintf(g_good, sizeof(g_good), "%s/world_good.gmbscene", dir);
    snprintf(g_bad, sizeof(g_bad), "%s/world_bad_floor.gmbscene", dir);
    snprintf(g_stack, sizeof(g_stack), "%s/world_stacked.gmbscene", dir);
    write_text(g_good, GOOD_JSON);
    write_text(g_bad, BAD_JSON);
    write_text(g_stack, STACK_JSON);

    /* a_ceil, raise, bceil, py0, py1, ptop */
    static const struct { const char* name; double a_ceil, raise, bceil, py0, py1, ptop; }
    docs[6] = {
        { "rooms_base.gmbscene",    128,  0, 128, 32, 96, 96 },   /* porta alta */
        { "rooms_step24.gmbscene",  128, 24, 128, 32, 96, 96 },   /* gradino 24 */
        { "rooms_step40.gmbscene",  128, 40, 128, 32, 96, 96 },   /* gradino 40 */
        { "rooms_low.gmbscene",     128,  0, 128, 32, 96, 48 },   /* apertura 48 < 56 */
        { "rooms_narrow.gmbscene",  128,  0, 128, 56, 80, 96 },   /* larga 24 < 2×14 */
        { "rooms_ceil40.gmbscene",   40,  0,  40, 32, 96, 40 }    /* W-EYE-CLAMP */
    };
    char text[2048];
    for (int i = 0; i < 6; i++)
    {
        snprintf(g_rooms[i], sizeof(g_rooms[i]), "%s/%s", dir, docs[i].name);
        room_doc(text, sizeof(text), docs[i].a_ceil, docs[i].raise, docs[i].bceil,
                 docs[i].py0, docs[i].py1, docs[i].ptop);
        write_text(g_rooms[i], text);
    }
}

#define WCHECK(cond, what) do { \
    if (cond) { (*ok)++; } else { (*fail)++; printf("FAIL %s\n", (what)); } } while (0)

/* Dentro un task GPM (chiamata da sched_main, dopo la prova R3). */
void w_world_checks(int* ok, int* fail)
{
    gmb_3d_target_t t;
    memset(&t, 0, sizeof(t));
    WCHECK(gmb_3d_target_alloc(&t, 160, 120) == GMB_3D_OK, "world: target del test");

    unsigned long p0 = gmb_3d_load_park_count();
    gmb_3d_world_t* w = NULL;
    int rc = gmb_3d_world_load(g_good, &w);
    WCHECK(rc == GMB_3D_OK && w != NULL, "R11: load del mondo dentro un task");
    WCHECK(gmb_3d_load_park_count() == p0 + 1, "R11: il load ha parcheggiato il task (non sincrono)");

    gmb_3d_camera_t cam;
    cam.x = 32.0f; cam.y = 64.0f; cam.z = 46.0f;
    cam.angle = 0.0f; cam.pitch = 0.0f; cam.fov = 1.5707963f; cam.far = 4096.0f;
    WCHECK(gmb_3d_world_render(w, &cam, &t) == GMB_3D_OK, "world: render del mondo caricato");

    gmb_3d_world_t* keep = w;
    gmb_3d_world_t* w2 = NULL;
    rc = gmb_3d_world_load(g_bad, &w2);
    WCHECK(rc == GMB_3D_E_INVARIANT, "R11: mondo invalido rifiutato");
    WCHECK(strstr(gmb_3d_last_error(), "sectors[0]") != NULL,
           "F-ERRORS: l'errore nomina l'elemento (sectors[0])");
    WCHECK(w2 == NULL, "R11: load atomico, *out non viene toccato");
    WCHECK(keep != NULL && gmb_3d_world_render(keep, &cam, &t) == GMB_3D_OK,
           "R11: dopo il load fallito il mondo precedente resta valido");

    gmb_3d_world_free(w);
    gmb_3d_target_free(&t);
}

/* --- W-MOVE: 10 casi headless di collisione ------------------------------ */

static int nearf(float a, float b, float tol) { return fabsf(a - b) <= tol; }

static gmb_3d_world_t* load_rooms(const char* path)
{
    gmb_3d_world_t* w = NULL;
    if (gmb_3d_world_load(path, &w) != GMB_3D_OK) return NULL;
    return w;
}

/* Una variante dei due mondi: MOVE in avanti dal centro della stanza A, sul
 * loader vero. Il mondo si libera subito e lo stato che serve ai controlli
 * resta in *p; 0 = documenti o MOVE falliti. */
static int forward_into(const char* path, gmb_3d_player_t* p)
{
    gmb_3d_world_t* w = load_rooms(path);
    if (!w) return 0;
    gmb_3d_player_defaults(p);
    int ok = gmb_3d_player_place(w, p, 64, 64) == GMB_3D_OK &&
             gmb_3d_player_move(w, p, 100, 0) == GMB_3D_OK;
    gmb_3d_world_free(w);
    return ok;
}

/* Tutti i casi partono dai documenti scritti da w_prepare e passano dal loader
 * vero: se il movimento e il formato divergessero, si vedrebbe qui. */
void w_collision_checks(int* ok, int* fail)
{
    gmb_3d_player_t p;
    gmb_3d_world_t* base = load_rooms(g_rooms[0]);
    WCHECK(base != NULL, "W-MOVE: mondo a due stanze caricato");
    if (!base) return;

    /* (1) muro frontale: si ferma a un raggio dalla parete. Il punto è fuori
     *     dall'apertura del portale (y 32..96), altrimenti attraverserebbe. */
    gmb_3d_player_defaults(&p);
    WCHECK(gmb_3d_player_place(base, &p, 64, 112) == GMB_3D_OK, "W-MOVE: collocazione in stanza A");
    WCHECK(gmb_3d_player_move(base, &p, 200, 0) == GMB_3D_OK, "W-MOVE: frontale eseguito");
    WCHECK(!(p.hit & GMB_3D_HIT_SECTOR) && nearf(p.x, 114, 0.2f) && nearf(p.y, 112, 0.2f),
           "W-MOVE: muro frontale, fermata a un raggio");
    WCHECK((p.hit & GMB_3D_HIT_WALL) != 0, "W-MOVE: HIT bit 1 sul muro frontale");

    /* (2) addosso al muro: la richiesta di moto non sposta nulla (HIT bit 2). */
    gmb_3d_player_defaults(&p);
    WCHECK(gmb_3d_player_place(base, &p, 114, 112) == GMB_3D_OK, "W-MOVE: collocazione addosso");
    WCHECK(gmb_3d_player_move(base, &p, 5, 0) == GMB_3D_OK, "W-MOVE: spinta contro il muro");
    WCHECK(nearf(p.x, 114, 0.01f) && (p.hit & GMB_3D_HIT_STUCK) != 0,
           "W-MOVE: HIT bit 2 quando non ci si muove");

    /* (3) muro obliquo: scivola lungo il muro y=128, la componente
     *     tangenziale resta (forward 40, right -40 → +x,+y). */
    gmb_3d_player_defaults(&p);
    WCHECK(gmb_3d_player_place(base, &p, 64, 100) == GMB_3D_OK, "W-MOVE: collocazione obliqua");
    WCHECK(gmb_3d_player_move(base, &p, 40, -40) == GMB_3D_OK, "W-MOVE: diagonale eseguita");
    WCHECK(nearf(p.x, 104, 0.3f) && nearf(p.y, 114, 0.2f) && !(p.hit & GMB_3D_HIT_STUCK) &&
           (p.hit & GMB_3D_HIT_WALL) != 0, "W-MOVE: scivolamento lungo la parete");

    /* (4) portale alto: cambio di settore (HIT bit 4). */
    gmb_3d_player_defaults(&p);
    WCHECK(gmb_3d_player_place(base, &p, 64, 64) == GMB_3D_OK, "W-MOVE: collocazione davanti al portale");
    WCHECK(gmb_3d_player_move(base, &p, 100, 0) == GMB_3D_OK, "W-MOVE: attraversamento eseguito");
    WCHECK(p.sector == 1 && (p.hit & GMB_3D_HIT_SECTOR) != 0 && nearf(p.z, 0, 0.01f),
           "W-MOVE: portale alto, cambio di settore");
    WCHECK(nearf(p.x, 164, 0.5f) && nearf(p.y, 64, 0.3f), "W-MOVE: posizione oltre il portale");

    /* (5) gradino 24: si sale (pavimento del settore dietro = 24). */
    WCHECK(forward_into(g_rooms[1], &p), "W-MOVE: mondo con gradino 24 caricato");
    WCHECK(p.sector == 1 && nearf(p.z, 24, 0.01f) && (p.hit & GMB_3D_HIT_SECTOR) != 0,
           "W-MOVE: gradino 24 salito");

    /* (6) gradino 40: più alto dello step, il corpo resta di qua. */
    WCHECK(forward_into(g_rooms[2], &p), "W-MOVE: mondo con gradino 40 caricato");
    WCHECK(p.sector == 0 && nearf(p.x, 114, 0.2f) && nearf(p.z, 0, 0.01f) &&
           !(p.hit & GMB_3D_HIT_SECTOR), "W-MOVE: gradino 40 rifiutato");

    /* (7) apertura bassa (48 < altezza 56): il portale è un muro. */
    WCHECK(forward_into(g_rooms[3], &p), "W-MOVE: mondo con apertura bassa caricato");
    WCHECK(p.sector == 0 && nearf(p.x, 114, 0.2f) && !(p.hit & GMB_3D_HIT_SECTOR),
           "W-MOVE: portale basso non attraversato");

    /* (8) apertura stretta (24 < 2×raggio 28): non ci passa il corpo. */
    WCHECK(forward_into(g_rooms[4], &p), "W-MOVE: mondo con apertura stretta caricato");
    WCHECK(p.sector == 0 && nearf(p.x, 114, 0.2f) && !(p.hit & GMB_3D_HIT_SECTOR),
           "W-MOVE: portale più stretto del corpo non attraversato");

    /* (9) angolo: due pareti insieme, nessuno spostamento (bit 1 e 2). */
    gmb_3d_player_defaults(&p);
    WCHECK(gmb_3d_player_place(base, &p, 114, 114) == GMB_3D_OK, "W-MOVE: collocazione nell'angolo");
    WCHECK(gmb_3d_player_move(base, &p, 20, -20) == GMB_3D_OK, "W-MOVE: spinta nell'angolo");
    WCHECK(nearf(p.x, 114, 0.01f) && nearf(p.y, 114, 0.01f) &&
           (p.hit & GMB_3D_HIT_STUCK) != 0 && (p.hit & GMB_3D_HIT_WALL) != 0,
           "W-MOVE: angolo blocca su entrambi gli assi");

    /* (10) W-EYE-CLAMP: soffitto a 40, occhio non oltre 38. */
    gmb_3d_world_t* wceil = load_rooms(g_rooms[5]);
    WCHECK(wceil != NULL, "W-EYE-CLAMP: mondo col soffitto basso caricato");
    if (wceil)
    {
        gmb_3d_camera_t cam;
        gmb_3d_player_defaults(&p);
        gmb_3d_player_place(wceil, &p, 64, 64);
        WCHECK(gmb_3d_player_view(wceil, &p, &cam) == GMB_3D_OK && nearf(cam.z, 38, 0.01f),
               "W-EYE-CLAMP: occhio fermo a 2 unità dal soffitto");
        gmb_3d_world_free(wceil);
    }

    /* Integrazione: dopo un MOVE la vista del giocatore rende il mondo vero
     * (nessun colore inventato, profondità scritta su quasi tutto il target). */
    {
        gmb_3d_target_t t;
        gmb_3d_camera_t cam;
        memset(&t, 0, sizeof(t));
        WCHECK(gmb_3d_target_alloc(&t, 160, 120) == GMB_3D_OK, "W-MOVE: target per la vista");
        gmb_3d_player_defaults(&p);
        gmb_3d_player_place(base, &p, 48, 64);
        gmb_3d_player_move(base, &p, 120, 0);
        p.angle = 3.1415927f;                 /* di là dal portale, si guarda indietro */
        gmb_3d_present_mode_set(GMB_3D_MODE_TARGET);
        WCHECK(gmb_3d_player_view(base, &p, &cam) == GMB_3D_OK,
               "W-MOVE: camera dal giocatore dopo il movimento");
        WCHECK(gmb_3d_world_render(base, &cam, &t) == GMB_3D_OK,
               "W-MOVE: render dalla vista del giocatore");
        int lit = 0;
        for (int i = 0; i < t.w * t.h; i++) if (t.depth[i] > 0.0f) lit++;
        WCHECK(lit > (t.w * t.h) / 2, "W-MOVE: il mondo è coperto dalla vista (depth)");
        gmb_3d_target_free(&t);
    }

    gmb_3d_world_free(base);
}

/* --- W-PORTALHOLE: buchi fra piani sovrapposti --------------------------- */

void w_hole_checks(int* ok, int* fail)
{
    gmb_3d_world_t* w = load_rooms(g_stack);
    WCHECK(w != NULL, "W-PORTALHOLE: mondo a due piani caricato");
    if (!w) return;

    WCHECK(gmb_3d_holes(w, 0) == 0 && gmb_3d_holes(w, 1) == 0,
           "W-PORTALHOLE: nessun buco prima di dichiararlo");
    WCHECK(gmb_3d_portalhole(w, 0, 1, 48, 48, 80, 80) == GMB_3D_OK,
           "W-PORTALHOLE: buco valido fra i due settori");
    WCHECK(gmb_3d_holes(w, 0) == 1 && gmb_3d_holes(w, 1) == 1 && gmb_3d_holes(w, 2) == 0,
           "W-PORTALHOLE: HOLES conta i settori toccati");

    WCHECK(gmb_3d_portalhole(w, 0, 0, 48, 48, 80, 80) == GMB_3D_E_ARG,
           "W-PORTALHOLE: settori uguali rifiutati");
    WCHECK(gmb_3d_portalhole(w, 0, 1, 48, 48, 80, 80) == GMB_3D_E_ARG,
           "W-PORTALHOLE: buco sovrapposto rifiutato");
    WCHECK(gmb_3d_portalhole(w, 0, 1, 80, 48, 48, 80) == GMB_3D_E_ARG,
           "W-PORTALHOLE: rettangolo invertito rifiutato");
    WCHECK(gmb_3d_portalhole(w, 0, 1, 120, 48, 140, 80) == GMB_3D_E_ARG,
           "W-PORTALHOLE: rettangolo fuori dai settori rifiutato");
    WCHECK(gmb_3d_portalhole(w, 0, 1, 0.0f / 0.0f, 48, 80, 80) == GMB_3D_E_ARG,
           "W-PORTALHOLE: coordinata non finita rifiutata");
    WCHECK(gmb_3d_holes(w, 0) == 1, "W-PORTALHOLE: i rifiuti non cambiano il conteggio");

    /* Settori non sovrapposti in quota: le due stanze affiancate di g_rooms[0]. */
    gmb_3d_world_t* flat = load_rooms(g_rooms[0]);
    if (flat)
    {
        WCHECK(gmb_3d_portalhole(flat, 0, 1, 48, 48, 80, 80) == GMB_3D_E_ARG &&
               strstr(gmb_3d_last_error(), "sovrapposti") != NULL,
               "W-PORTALHOLE: settori non sovrapposti in quota rifiutati");
        gmb_3d_world_free(flat);
    }
    else WCHECK(0, "W-PORTALHOLE: mondo affiancato di prova");

    /* Il buco cambia il disegno: dal basso si vede il piano di sopra, dall'alto
     * si vede il piano di sotto; fuori dal buco i pixel restano quelli di prima. */
    gmb_3d_target_t t0, t1;
    memset(&t0, 0, sizeof(t0));
    memset(&t1, 0, sizeof(t1));
    if (gmb_3d_target_alloc(&t0, 160, 120) == GMB_3D_OK &&
        gmb_3d_target_alloc(&t1, 160, 120) == GMB_3D_OK)
    {
        gmb_3d_world_t* w0 = load_rooms(g_stack);
        if (w0)
        {
            gmb_3d_camera_t cam;
            gmb_3d_present_mode_set(GMB_3D_MODE_TARGET);
            cam.x = 64.0f; cam.y = 64.0f; cam.z = 32.0f;
            cam.angle = 0.0f; cam.pitch = 1.0f; cam.fov = 1.5707963f; cam.far = 4096.0f;
            int r0 = gmb_3d_world_render(w0, &cam, &t0);
            int r1 = gmb_3d_world_render(w, &cam, &t1);
            int changed = 0, deeper = 0, outside_same = 1;
            for (int y = 0; y < t0.h; y++)
                for (int x = 0; x < t0.w; x++)
                {
                    size_t i = (size_t)y * (size_t)t0.w + (size_t)x;
                    if (t0.argb[i] != t1.argb[i]) changed++;
                    if (t1.depth[i] > t0.depth[i] + 1.0f) deeper++;
                    if (y > 80 && t0.argb[i] != t1.argb[i]) outside_same = 0;
                }
            WCHECK(r0 == GMB_3D_OK && r1 == GMB_3D_OK && changed > 0 && deeper > 0,
                   "W-PORTALHOLE: dal basso il buco mostra il piano di sopra");
            WCHECK(outside_same, "W-PORTALHOLE: dal basso, fuori dal buco il disegno è uguale");

            cam.z = 96.0f; cam.pitch = -1.0f;
            r0 = gmb_3d_world_render(w0, &cam, &t0);
            r1 = gmb_3d_world_render(w, &cam, &t1);
            changed = 0; deeper = 0; outside_same = 1;
            for (int y = 0; y < t0.h; y++)
                for (int x = 0; x < t0.w; x++)
                {
                    size_t i = (size_t)y * (size_t)t0.w + (size_t)x;
                    if (t0.argb[i] != t1.argb[i]) changed++;
                    if (t1.depth[i] > t0.depth[i] + 1.0f) deeper++;
                    if (y < 40 && t0.argb[i] != t1.argb[i]) outside_same = 0;
                }
            WCHECK(r0 == GMB_3D_OK && r1 == GMB_3D_OK && changed > 0 && deeper > 0,
                   "W-PORTALHOLE: dall'alto il buco mostra il piano di sotto");
            WCHECK(outside_same, "W-PORTALHOLE: dall'alto, fuori dal buco il disegno è uguale");
            gmb_3d_world_free(w0);
        }
        else WCHECK(0, "W-PORTALHOLE: secondo esemplare del mondo a due piani");
        gmb_3d_target_free(&t0);
        gmb_3d_target_free(&t1);
    }
    else WCHECK(0, "W-PORTALHOLE: target del test");

    /* Parete con portale parziale colpita FUORI dall'apertura: il raggio 3D che
     * esce dal buco non deve saltarla, ma disegnare la fascia solida. */
    {
        gm_sector hs[3];
        gm_sector_wall hw[12];
        int hs0[4] = { 0, 1, 2, 3 }, hs1[4] = { 4, 5, 6, 7 }, hs2[4] = { 8, 9, 10, 11 };
        memset(hs, 0, sizeof(hs));
        memset(hw, 0, sizeof(hw));
        for (int i = 0; i < 12; i++) { hw[i].to = -1; hw[i].tex = -1; }
        for (int i = 0; i < 3; i++)
        {
            hs[i].light = 1.0f;
            hs[i].tex_floor = -1; hs[i].tex_ceil = -1;
        }
        hs[0].floor_z = 0; hs[0].ceil_z = 64; hs[0].walls = hs0; hs[0].nwalls = 4;
        hs[1].floor_z = 64; hs[1].ceil_z = 128; hs[1].walls = hs1; hs[1].nwalls = 4;
        hs[2].floor_z = 64; hs[2].ceil_z = 128; hs[2].walls = hs2; hs[2].nwalls = 4;
        hs[2].light = 0.5f;
        /* Stanze: 0 e 1 sovrapposte su 0..128, 2 affiancata a destra (128..256). */
        struct { double x0, y0, x1, y1; } sq0[4] = {
            { 0, 0, 128, 0 }, { 128, 0, 128, 128 }, { 128, 128, 0, 128 }, { 0, 128, 0, 0 } };
        for (int i = 0; i < 4; i++)
        {
            hw[i].x0 = (gm_real)sq0[i].x0; hw[i].y0 = (gm_real)sq0[i].y0;
            hw[i].x1 = (gm_real)sq0[i].x1; hw[i].y1 = (gm_real)sq0[i].y1;
            hw[i].bottom = 0; hw[i].top = 64;
        }
        for (int i = 0; i < 4; i++)
        {
            hw[4 + i].x0 = (gm_real)sq0[i].x0; hw[4 + i].y0 = (gm_real)sq0[i].y0;
            hw[4 + i].x1 = (gm_real)sq0[i].x1; hw[4 + i].y1 = (gm_real)sq0[i].y1;
            hw[4 + i].bottom = 64; hw[4 + i].top = 128;
            hw[8 + i].x0 = (gm_real)(sq0[i].x0 + 128.0); hw[8 + i].y0 = (gm_real)sq0[i].y0;
            hw[8 + i].x1 = (gm_real)(sq0[i].x1 + 128.0); hw[8 + i].y1 = (gm_real)sq0[i].y1;
            hw[8 + i].bottom = 64; hw[8 + i].top = 128;
        }
        /* Portale parziale nella parete x=128: apertura 80..110. */
        hw[5].to = 2; hw[5].bottom = 80; hw[5].top = 110;
        hw[11].to = 1; hw[11].bottom = 80; hw[11].top = 110;
        gm_sector_world hworld;
        memset(&hworld, 0, sizeof(hworld));
        hworld.sectors = hs; hworld.nsectors = 3;
        hworld.walls = hw; hworld.nwalls = 12;
        hworld.tex_sky = -1;
        hworld.nholes = 1;
        hworld.holes[0].a = 0; hworld.holes[0].b = 1;
        hworld.holes[0].x0 = 48; hworld.holes[0].y0 = 48;
        hworld.holes[0].x1 = 110; hworld.holes[0].y1 = 80;

        static unsigned int hargb[64 * 64];
        static float hdepth[64 * 64];
        gm_sector_camera hcam;
        hcam.x = 8; hcam.y = 64; hcam.z = 32;
        hcam.angle = 0; hcam.pitch = 0; hcam.fov = 1.5707963f;
        int hrc = gm_sector_render(&hworld, &hcam, hargb, hdepth, 64, 64);
        size_t i_below = (size_t)20 * 64 + 32, i_above = (size_t)10 * 64 + 32;
        WCHECK(hrc == GM_OK && hargb[i_below] == 0x606068u &&
               hdepth[i_below] > 119.0f && hdepth[i_below] < 121.0f,
               "W-PORTALHOLE: portale parziale, sotto l'apertura fascia solida");
        WCHECK(hrc == GM_OK && hargb[i_above] == 0x606068u &&
               hdepth[i_above] > 119.0f && hdepth[i_above] < 121.0f,
               "W-PORTALHOLE: portale parziale, sopra l'apertura fascia solida");
    }

    /* Un nuovo load azzera i buchi (nuovo mondo). */
    gmb_3d_world_t* w2 = load_rooms(g_stack);
    WCHECK(w2 != NULL && gmb_3d_holes(w2, 0) == 0 && gmb_3d_holes(w2, 1) == 0,
           "W-PORTALHOLE: il load di un nuovo mondo azzera i buchi");
    if (w2) gmb_3d_world_free(w2);

    gmb_3d_world_free(w);
}

/* Fuori da un task: stesso loader, strada sincrona (tool e oracolo, T3). */
void w_world_t3_checks(int* ok, int* fail)
{
    unsigned long p0 = gmb_3d_load_park_count();
    gmb_3d_world_t* w = NULL;
    int rc = gmb_3d_world_load(g_good, &w);
    WCHECK(rc == GMB_3D_OK && w != NULL, "R11/T3: load sincrono fuori da un task");
    WCHECK(gmb_3d_load_park_count() == p0, "R11/T3: nessun park senza scheduler");
    gmb_3d_world_free(w);
}

/* --- mappa demo e tempo (P2, specifica §2.4) ----------------------------- */

/* Ordine dei settori in demo.gmbscene: stanza A, porta, stanza B, ascensore,
 * stanza C (dietro la finestra). */
enum { DEMO_A = 0, DEMO_DOOR = 1, DEMO_B = 2, DEMO_LIFT = 3, DEMO_C = 4 };

static const char* g_demo_path = NULL;

void w_set_demo_path(const char* path)
{
    g_demo_path = path;
}

/* La mappa demo si comporta come un programma: porta che sale, ascensore che
 * parte, piani animati e in scroll, luce pulsante. `seconds` di simulazione a
 * passo fisso prima del fotogramma. */
static gmb_3d_world_t* demo_setup(double seconds)
{
    if (!g_demo_path)
    {
        printf("FAIL demo: manca --demo <mappa>\n");
        return NULL;
    }
    gmb_3d_world_t* w = NULL;
    if (gmb_3d_world_load(g_demo_path, &w) != GMB_3D_OK)
    {
        printf("FAIL demo: %s (%s)\n", gmb_3d_last_error(), g_demo_path);
        return NULL;
    }
    gmb_3d_secmove(w, DEMO_DOOR, 56.0f, 28.0f);              /* porta socchiusa */
    gmb_3d_secmove_ceil(w, DEMO_LIFT, 16.0f, 16.0f, 80.0f);  /* ascensore in salita */
    gmb_3d_anim(w, DEMO_LIFT, 6, 2, 4.0f);                   /* piani dell'ascensore animati */
    gmb_3d_scroll(w, DEMO_C, 0, 4.0f, 0.0f);                 /* pavimento in scroll */
    gmb_3d_lightfx(w, DEMO_A, 2, 0.12f, 0.4f);               /* luce pulsante */
    if (seconds > 0.0) gmb_3d_tick(w, seconds);
    return w;
}

static void demo_camera(gmb_3d_camera_t* cam)
{
    cam->x = 20.0f; cam->y = 30.0f; cam->z = 46.0f;
    cam->angle = 0.6f; cam->pitch = 0.0f;
    cam->fov = 1.5707963f; cam->far = 4096.0f;
}

int w_scene_demo(gmb_3d_target_t* t)
{
    gmb_3d_world_t* w = demo_setup(0.5);
    if (!w) return -1;
    gmb_3d_camera_t cam;
    demo_camera(&cam);
    int rc = gmb_3d_world_render(w, &cam, t) == GMB_3D_OK ? 0 : -1;
    gmb_3d_world_free(w);
    return rc;
}

static double now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec / 1.0e6;
}

/* Misura del frame time sulla mappa demo: tick + render, come in un ciclo
 * vero. Riporta minimo, mediana e media; il gate è la mediana entro il limite
 * (accettazione P2: 4 ms a 640×300). */
int w_bench_demo(int w_px, int h_px, int frames, double limit_ms)
{
    enum { MAX_FRAMES = 600 };
    double ms[MAX_FRAMES], sorted[MAX_FRAMES];
    if (frames < 1) frames = 1;
    if (frames > MAX_FRAMES) frames = MAX_FRAMES;

    gmb_3d_world_t* w = demo_setup(0.0);
    if (!w) return 2;

    gmb_3d_target_t t;
    memset(&t, 0, sizeof(t));
    if (gmb_3d_target_alloc(&t, w_px, h_px) != GMB_3D_OK)
    {
        printf("FAIL bench: target %s\n", gmb_3d_last_error());
        gmb_3d_world_free(w);
        return 2;
    }
    gmb_3d_camera_t cam;
    demo_camera(&cam);
    gmb_3d_present_mode_set(GMB_3D_MODE_TARGET);

    for (int i = 0; i < 5; i++)   /* warm-up: buffer e cache già toccati */
    {
        gmb_3d_tick(w, 1.0 / 60.0);
        gmb_3d_world_render(w, &cam, &t);
    }
    for (int i = 0; i < frames; i++)
    {
        gmb_3d_tick(w, 1.0 / 60.0);   /* dinamica vera: porta, ascensore, luce */
        double t0 = now_ms();
        int rc = gmb_3d_world_render(w, &cam, &t);
        double t1 = now_ms();
        if (rc != GMB_3D_OK)
        {
            printf("FAIL bench: render\n");
            gmb_3d_target_free(&t);
            gmb_3d_world_free(w);
            return 2;
        }
        ms[i] = t1 - t0;
    }

    memcpy(sorted, ms, sizeof(double) * (size_t)frames);
    for (int i = 1; i < frames; i++)   /* insertion sort: N piccolo */
    {
        double v = sorted[i];
        int j = i - 1;
        while (j >= 0 && sorted[j] > v) { sorted[j + 1] = sorted[j]; j--; }
        sorted[j + 1] = v;
    }
    double med = sorted[frames / 2];
    int ok = med <= limit_ms;
    printf("BENCH %dx%d frames=%d min=%.2fms med=%.2fms limite=%.2fms %s\n",
           w_px, h_px, frames, sorted[0], med, limit_ms, ok ? "OK" : "LENTO");

    gmb_3d_target_free(&t);
    gmb_3d_world_free(w);
    return ok ? 0 : 1;
}

void w_time_checks(int* ok, int* fail)
{
    gmb_3d_world_t* w = NULL;
    if (g_demo_path) gmb_3d_world_load(g_demo_path, &w);
    WCHECK(w != NULL, "mappa demo: 3 stanze + porta + ascensore + finestra caricate");
    if (!w) return;

    /* T-FIXED / T-CLOCK: un secondo sono 60 passi, il tempo è simulato */
    WCHECK(gmb_3d_tick(w, 1.0) == GMB_3D_OK && gmb_3d_ticks(w) == 60,
           "T-FIXED: 1 s vale 60 passi da 1/60");
    WCHECK(fabs(gmb_3d_time(w) - 1.0) < 1.0e-6, "T-FIXED: tempo simulato 1.000 s");

    /* catch-up: un TICK enorme non fa spirale (tetto 10 s) */
    unsigned long t0 = gmb_3d_ticks(w);
    gmb_3d_tick(w, 1000.0);
    unsigned long burst = gmb_3d_ticks(w) - t0;
    WCHECK(burst > 0 && burst <= 601, "T-FIXED: catch-up limitato a 10 s per TICK");

    /* T-SECMOVE: porta a metà altezza in mezzo secondo */
    gmb_3d_secmove(w, DEMO_DOOR, 56.0f, 28.0f);   /* porta: pavimento a 28, 56 u/s */
    WCHECK(gmb_3d_moving(w, DEMO_DOOR) == -1, "T-SECMOVE: MOVING -1 mentre si muove");
    gmb_3d_tick(w, 0.5);
    float f = 0.0f, c = 0.0f;
    gmb_3d_sector_height(w, DEMO_DOOR, &f, &c);
    WCHECK(fabsf(f - 28.0f) <= 0.01f && gmb_3d_moving(w, DEMO_DOOR) == 0,
           "T-SECMOVE: a 0.5 s il pavimento è a 28 e il mover è fermo");

    /* HEIGHT ferma un mover a metà corsa */
    gmb_3d_secmove(w, DEMO_DOOR, 10.0f, 56.0f);
    gmb_3d_tick(w, 0.1);
    gmb_3d_sector_height(w, DEMO_DOOR, &f, &c);
    float stopped = f;
    gmb_3d_tick(w, 0.5);
    gmb_3d_sector_height(w, DEMO_DOOR, &f, &c);
    WCHECK(fabsf(f - stopped) <= 0.001f && gmb_3d_moving(w, DEMO_DOOR) == 0,
           "T-SECMOVE: HEIGHT ferma il mover");

    /* ascensore: pavimento e soffitto salgono insieme */
    gmb_3d_secmove_ceil(w, DEMO_LIFT, 16.0f, 16.0f, 80.0f);   /* ascensore: 0->16, 64->80 */
    gmb_3d_tick(w, 0.5);
    gmb_3d_sector_height(w, DEMO_LIFT, &f, &c);
    WCHECK(fabsf(f - 8.0f) <= 0.01f && fabsf(c - 72.0f) <= 0.01f,
           "T-SECMOVE: l'ascensore sale con il soffitto");

    /* T-ANIM: 2 picture a 4 fps (cambio ogni 0.25 s) */
    gmb_3d_anim(w, DEMO_A, 6, 2, 4.0f);   /* 2 picture, cambio ogni 0.25 s */
    gmb_3d_tick(w, 0.3);
    WCHECK(w->sw.sectors[DEMO_A].tex_floor == 7, "T-ANIM: a 0.3 s la picture è la seconda");
    gmb_3d_tick(w, 0.25);
    WCHECK(w->sw.sectors[DEMO_A].tex_floor == 6, "T-ANIM: a 0.55 s è tornata alla prima");

    /* T-SCROLL: 4 u/s sui piani, 2 u/s sulle pareti */
    gmb_3d_scroll(w, DEMO_C, 0, 4.0f, 0.0f);   /* piani */
    gmb_3d_scroll(w, DEMO_B, 1, 0.0f, 2.0f);   /* pareti */
    double sx0 = w->sw.sectors[DEMO_C].scroll_x;
    int wb = w->sw.sectors[DEMO_B].walls[0];
    double su0 = w->sw.walls[wb].scroll_u, sv0 = w->sw.walls[wb].scroll_v;
    gmb_3d_tick(w, 0.5);
    WCHECK(fabs((w->sw.sectors[DEMO_C].scroll_x - sx0) - 2.0) < 0.01,
           "T-SCROLL: 4 u/s per 0.5 s = 2 unità sul pavimento");
    WCHECK(fabs(w->sw.walls[wb].scroll_u - su0) < 0.001 &&
           fabs((w->sw.walls[wb].scroll_v - sv0) - 1.0) < 0.01,
           "T-SCROLL: 2 u/s per 0.5 s = 1 unità sulle pareti");

    /* T-LIGHTFX strobe: acceso il primo mezzo periodo, spento il secondo */
    gmb_3d_lightfx(w, DEMO_A, 3, 0.5f, 1.0f);   /* strobe 1 Hz */
    gmb_3d_tick(w, 0.25);
    float l1 = gmb_3d_light_now(w, DEMO_A);
    gmb_3d_tick(w, 0.5);
    float l2 = gmb_3d_light_now(w, DEMO_A);
    WCHECK(fabsf(l1 - 1.0f) < 0.001f && fabsf(l2 - 0.5f) < 0.001f,
           "T-LIGHTFX: strobe (1.0 acceso, 0.5 spento)");

    /* flicker: casuale all'occhio, ripetibile al bit (stesso seed) */
    gmb_3d_world_t* w2 = NULL;
    if (gmb_3d_world_load(g_demo_path, &w2) == GMB_3D_OK && w2)
    {
        gmb_3d_lightfx(w, DEMO_B, 1, 0.6f, 20.0f);
        gmb_3d_lightfx(w2, DEMO_B, 1, 0.6f, 20.0f);
        gmb_3d_tick(w, 0.5);
        gmb_3d_tick(w2, 0.5);
        float fl1 = gmb_3d_light_now(w, DEMO_B), fl2 = gmb_3d_light_now(w2, DEMO_B);
        WCHECK(fabsf(fl1 - fl2) < 1.0e-6f && fl1 < 0.999f,
               "T-LIGHTFX: flicker ripetibile e non a luce piena");
        gmb_3d_world_free(w2);
    }
    else WCHECK(0, "T-LIGHTFX: secondo esemplare della mappa");

    /* W-LIGHT: la lampada schiarisce (stessa scena, prima e dopo) */
    {
        gmb_3d_target_t t;
        gmb_3d_camera_t cam;
        unsigned long before = 0, after = 0;
        memset(&t, 0, sizeof(t));
        if (gmb_3d_target_alloc(&t, 96, 72) == GMB_3D_OK)
        {
            gmb_3d_present_mode_set(GMB_3D_MODE_TARGET);
            gmb_3d_lightfx(w, DEMO_A, 0, 0.0f, 0.0f);   /* solo lampade */
            cam.x = 24.0f; cam.y = 24.0f; cam.z = 46.0f;
            cam.angle = 0.5f; cam.pitch = 0.0f; cam.fov = 1.5707963f; cam.far = 4096.0f;
            gmb_3d_world_render(w, &cam, &t);
            for (int i = 0; i < t.w * t.h; i++)
                before += (t.argb[i] & 0xFFu) + ((t.argb[i] >> 8) & 0xFFu) + ((t.argb[i] >> 16) & 0xFFu);
            gmb_3d_lamp(w, 40.0f, 40.0f, 50.0f, 90.0f, 0.6f);   /* sopra la stanza A */
            gmb_3d_world_render(w, &cam, &t);
            for (int i = 0; i < t.w * t.h; i++)
                after += (t.argb[i] & 0xFFu) + ((t.argb[i] >> 8) & 0xFFu) + ((t.argb[i] >> 16) & 0xFFu);
            WCHECK(after > before, "W-LIGHT: la lampada schiarisce la scena");
            gmb_3d_target_free(&t);
        }
        else WCHECK(0, "W-LIGHT: target del test");
    }

    /* la mappa demo si vede: quasi tutto il target ha geometria */
    {
        gmb_3d_target_t t;
        gmb_3d_camera_t cam;
        memset(&t, 0, sizeof(t));
        if (gmb_3d_target_alloc(&t, 160, 120) == GMB_3D_OK)
        {
            demo_camera(&cam);
            int rc = gmb_3d_world_render(w, &cam, &t);
            int lit = 0;
            for (int i = 0; i < t.w * t.h; i++) if (t.depth[i] > 0.0f) lit++;
            WCHECK(rc == GMB_3D_OK && lit > (t.w * t.h) / 2,
                   "mappa demo: il fotogramma è coperto dalla geometria");
            gmb_3d_target_free(&t);
        }
        else WCHECK(0, "mappa demo: target del test");
    }

    gmb_3d_world_free(w);
}
