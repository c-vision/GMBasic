/* gmb_3d_scene_obj.c — SCENE v2, seconda parte: i verbi per-thing, le forme a
 * oggetto ESPLICITO della geometria e le letture degli oggetti.
 *
 * Perché un file a parte: `gmb_3d_cmd.c` è già la facciata dei comandi e questo
 * blocco aggiunge una dozzina di superfici; qui la semantica è UNA e i dati
 * restano quelli della facciata (thing e geometria), raggiunti dagli accessori
 * interni `gmb_3d_scene_thing_mut` / `gmb_3d_scene_obj_at` / `gmb_3d_scene_geom`
 * e dai push di gmb_3d_cmd.c. Nessuna seconda copia della scena (§0bis).
 *
 * Regole comuni a tutto il file:
 *  - `o` è 1..nobj, l'ordine di dichiarazione (come FACE/OBJPOS/LOD/KEY e gli id
 *    di SCENE.PICK); `n` dei thing è 0..255, lo slot di SCENE THING;
 *  - un id inesistente è un ERRORE esplicito con il messaggio canonico, mai un
 *    no-op; le letture invece non alzano errori (sono letture) e usano le
 *    sentinelle documentate;
 *  - nessuna forma a oggetto esplicito cambia l'oggetto CORRENTE, tranne
 *    OBJECT o [, flags], che serve proprio a sceglierlo.
 */
#include "gmb_3d_internal.h"

#include <math.h>

#define OBJ_NO_VALUE (-1000000.0)   /* C-SENTINEL: come le quote di SCENE */

static int64_t obj_err(const char* msg)
{
    gmb_3d_set_error(msg);
    return GMB_3D_E_ARG;
}

static int obj_finite(const char* msg, double v)
{
    return isfinite(v) ? GMB_3D_OK : obj_err(msg);
}

/* ═══ thing: SCENE THING POS|TEX|OFF|LIGHT|TRANS|MOVE ═══════════════════════ */

#define THING_MSG "SCENE THING: thing non dichiarato (SCENE THING n, x, y, z, w, h prima)"

static gmb_3d_scene_thing_rt* thing_at(int64_t n)
{
    gmb_3d_scene_thing_rt* th = gmb_3d_scene_thing_mut(n);
    if (th == NULL) { gmb_3d_set_error(THING_MSG); }
    return th;
}

/* THING POS n, x, y, z: sposta la base del billboard; w, h, luce, texture e UV
 * restano quelli dichiarati (sono verbi diversi apposta). */
int64_t gmb_scene_thing_pos(int64_t n, double x, double y, double z)
{
    gmb_3d_scene_thing_rt* th = thing_at(n);
    if (th == NULL) return GMB_3D_E_ARG;
    int rc = obj_finite("SCENE THING POS: posizione non finita", x);
    if (rc == GMB_3D_OK) rc = obj_finite("SCENE THING POS: posizione non finita", y);
    if (rc == GMB_3D_OK) rc = obj_finite("SCENE THING POS: posizione non finita", z);
    if (rc != GMB_3D_OK) return rc;
    th->x = (float)x;
    th->y = (float)y;
    th->z = (float)z;
    return GMB_3D_OK;
}

/* THING MOVE n, dx, dy, dz: spostamento RELATIVO della base (come `SCENE MOVE`
 * per il corpo, ma su un thing). */
int64_t gmb_scene_thing_move(int64_t n, double dx, double dy, double dz)
{
    gmb_3d_scene_thing_rt* th = thing_at(n);
    if (th == NULL) return GMB_3D_E_ARG;
    int rc = obj_finite("SCENE THING MOVE: spostamento non finito", dx);
    if (rc == GMB_3D_OK) rc = obj_finite("SCENE THING MOVE: spostamento non finito", dy);
    if (rc == GMB_3D_OK) rc = obj_finite("SCENE THING MOVE: spostamento non finito", dz);
    if (rc != GMB_3D_OK) return rc;
    th->x += (float)dx;
    th->y += (float)dy;
    th->z += (float)dz;
    return GMB_3D_OK;
}

/* THING TEX n, tex: 0 = texture corrente della scena, 1..8 = slot del banco
 * (SCENE TEXTURE n, …). Il numero di slot li valida la facciata delle texture;
 * qui 0..8, perché 0 è la forma «segui la corrente». */
int64_t gmb_scene_thing_tex(int64_t n, int64_t tex)
{
    if (tex < 0 || tex > 8)
        return obj_err("SCENE THING TEX: slot tra 0 e 8 (0 = texture corrente)");
    gmb_3d_scene_thing_rt* th = thing_at(n);
    if (th == NULL) return GMB_3D_E_ARG;
    th->tex = (int)tex;
    return GMB_3D_OK;
}

/* THING OFF n, uo, vo: scostamento delle UV in unità di texture. Serve a
 * ritagliare un fotogramma da una picture più grande (le UV restano ripetute). */
int64_t gmb_scene_thing_off(int64_t n, double uo, double vo)
{
    gmb_3d_scene_thing_rt* th = thing_at(n);
    if (th == NULL) return GMB_3D_E_ARG;
    int rc = obj_finite("SCENE THING OFF: offset non finito", uo);
    if (rc == GMB_3D_OK) rc = obj_finite("SCENE THING OFF: offset non finito", vo);
    if (rc != GMB_3D_OK) return rc;
    th->uo = (float)uo;
    th->vo = (float)vo;
    return GMB_3D_OK;
}

/* THING TRANS n, on|off: il billboard si miscela col già disegnato (la stessa
 * regola di `translucent` nel materiale). OFF riporta il thing a opaco. */
int64_t gmb_scene_thing_trans(int64_t n, int64_t on)
{
    gmb_3d_scene_thing_rt* th = thing_at(n);
    if (th == NULL) return GMB_3D_E_ARG;
    th->translucent = on ? 1u : 0u;
    return GMB_3D_OK;
}

/* ═══ geometria a oggetto esplicito ════════════════════════════════════════ */

/* VERTEX/BOX scrivono nell'oggetto `o` passando dagli STESSI push del comando
 * corrente: si sposta `cur` per la durata della chiamata e lo si rimette a
 * posto SEMPRE (anche su errore), così l'oggetto corrente non cambia. */
int64_t gmb_scene_vertex_o(int64_t o, double x, double y, double z, double u, double v)
{
    if (gmb_3d_scene_obj_at(o) == NULL)
        return obj_err("SCENE VERTEX: oggetto inesistente (1..nobj)");
    gmb_3d_scene_geom_t* geom = gmb_3d_scene_geom();
    const int save = geom->cur;
    geom->cur = (int)o - 1;
    int64_t rc = gmb_scene_vertex(x, y, z, u, v);
    geom->cur = save;
    return rc;
}

int64_t gmb_scene_vertex_no(int64_t o, double x, double y, double z, double u, double v,
                            double nx, double ny, double nz)
{
    if (gmb_3d_scene_obj_at(o) == NULL)
        return obj_err("SCENE VERTEX: oggetto inesistente (1..nobj)");
    gmb_3d_scene_geom_t* geom = gmb_3d_scene_geom();
    const int save = geom->cur;
    geom->cur = (int)o - 1;
    int64_t rc = gmb_scene_vertex_n(x, y, z, u, v, nx, ny, nz);
    geom->cur = save;
    return rc;
}

int64_t gmb_scene_box_o(int64_t o, double x0, double y0, double z0,
                        double x1, double y1, double z1)
{
    if (gmb_3d_scene_obj_at(o) == NULL)
        return obj_err("SCENE BOX: oggetto inesistente (1..nobj)");
    gmb_3d_scene_geom_t* geom = gmb_3d_scene_geom();
    const int save = geom->cur;
    geom->cur = (int)o - 1;
    int64_t rc = gmb_scene_box(x0, y0, z0, x1, y1, z1);
    geom->cur = save;
    return rc;
}

/* OBJECT o: rende `o` l'oggetto corrente (i VERTEX/QUAD/BOX senza id tornano a
 * scrivere lì). È l'unica forma a id esplicito che cambia il corrente — serve
 * proprio a questo. OBJECT o, flags fa lo stesso e imposta i flag M-FLAGS
 * (1 masked, 2 traslucido, 4 passabile, 8 see-through, 16 due lati); la luce base
 * resta OBJLIGHT. La forma `OBJECT r, g, b` (tinta, nuovo oggetto) è un'altra
 * cosa e resta a sé: 3 argomenti non si confondono con 1 o 2. */
int64_t gmb_scene_object_sel(int64_t o)
{
    if (gmb_3d_scene_obj_at(o) == NULL)
        return obj_err("SCENE OBJECT: oggetto inesistente (1..nobj)");
    gmb_3d_scene_geom()->cur = (int)o - 1;
    return GMB_3D_OK;
}

int64_t gmb_scene_object_flags_sel(int64_t o, int64_t flags)
{
    gmb_scene_obj_t* ob = gmb_3d_scene_obj_at(o);
    if (ob == NULL) return obj_err("SCENE OBJECT: oggetto inesistente (1..nobj)");
    ob->flags = (unsigned char)(flags & 0x1F);
    gmb_3d_scene_geom()->cur = (int)o - 1;
    return GMB_3D_OK;
}

/* ═══ letture (FFI: shared/include/scene.inc) ══════════════════════════════ */

int64_t gmb_scene_obj_on(int64_t o)
{
    const gmb_scene_obj_t* ob = gmb_3d_scene_obj_at(o);
    if (ob == NULL) return -1;          /* inesistente: diverso da «spento» */
    return ob->hidden ? 0 : 1;
}

double gmb_scene_obj_x(int64_t o)
{
    const gmb_scene_obj_t* ob = gmb_3d_scene_obj_at(o);
    return ob ? (double)ob->x : OBJ_NO_VALUE;
}

double gmb_scene_obj_y(int64_t o)
{
    const gmb_scene_obj_t* ob = gmb_3d_scene_obj_at(o);
    return ob ? (double)ob->y : OBJ_NO_VALUE;
}

double gmb_scene_obj_z(int64_t o)
{
    const gmb_scene_obj_t* ob = gmb_3d_scene_obj_at(o);
    return ob ? (double)ob->z : OBJ_NO_VALUE;
}

double gmb_scene_obj_yaw(int64_t o)
{
    const gmb_scene_obj_t* ob = gmb_3d_scene_obj_at(o);
    return ob ? (double)ob->yaw : OBJ_NO_VALUE;
}
