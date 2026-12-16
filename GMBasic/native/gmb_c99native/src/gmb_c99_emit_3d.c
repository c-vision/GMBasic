/* gmb_c99_emit_3d.c — emissione del dominio `WORLD` (motore 3D, P2).
 *
 * Sintassi (specifica §2.4, comandi legacy a spazio):
 *   WORLD LOAD "mappa"                 ' mondo corrente (load atomico)
 *   WORLD CLOSE                        ' libera il mondo corrente
 *   WORLD TICK secondi
 *   WORLD SECMOVE settore, velocità, pavimento[, soffitto]
 *   WORLD HEIGHT settore               ' ferma il mover
 *   WORLD ANIM settore, prima, quante, fps
 *   WORLD SCROLL settore, what, u/s, v/s
 *   WORLD LIGHTFX settore, modo, amount, rate
 *   WORLD LAMP x, y, z, raggio, livello
 *   WORLD PORTALHOLE settore, x0, y0, x1, y1, to
 *
 * Letture (funzioni, §1: leggono e basta):
 *   WORLD.MOVING(settore) -1 in moto / 0 fermo, WORLD.LIGHTNOW(settore),
 *   WORLD.TIME(), WORLD.FLOORZ(settore), WORLD.CEILZ(settore), WORLD.HOLES(settore)
 *
 * Ogni emissione è UNA chiamata alla facciata `gmb_world_*` del runtime
 * (gmb_3d_cmd.c): qui non c'è logica, solo la traduzione dei termini.
 * Nessuno stub: un verbo sconosciuto è un errore esplicito (c99_fail).
 */
#include "gmb_c99_emit_internal.h"

#include <string.h>

/* `(void)fn(a, b, …);` — il valore di ritorno dei comandi non si usa. */
static void wcall(ctx_t* c, const char* fn, gmb_expr_t** a, int n)
{
    ind(c);
    sb_printf(&c->out, "(void)%s(", fn);
    for (int i = 0; i < n; i++)
    {
        if (i) sb_put(&c->out, ", ");
        emit_expr(c, a[i]);
    }
    sb_put(&c->out, ");\n");
}

/* `gmb_scene_checked(fn(a, b, …), riga);` — le superfici SCENE riportano il
 * fallimento (argomento fuori range, NaN/Inf, stato mancante) come errore BASIC
 * con il messaggio canonico del runtime, non come no-op silenzioso. Una sola
 * forma per tutte le gambe. */
static void wscene(ctx_t* c, const char* fn, gmb_expr_t** a, int n, int line)
{
    ind(c);
    sb_printf(&c->out, "gmb_scene_checked(%s(", fn);
    for (int i = 0; i < n; i++)
    {
        if (i) sb_put(&c->out, ", ");
        emit_expr(c, a[i]);
    }
    sb_printf(&c->out, "), %d);\n", line);
}

void emit_world_domain(ctx_t* c, gmb_stmt_t* s)
{
    int tk = s->act_tk;
    gmb_expr_t** a = s->go_args;
    int n = s->n_go_args;

    if (tk == GMB_TOK_Load)
    {
        if (n < 1) { c99_fail(c, s->line, "WORLD LOAD: manca il percorso della mappa"); return; }
        ind(c);
        sb_put(&c->out, "(void)gmb_world_load((");
        emit_str_operand(c, a[0]);
        sb_put(&c->out, ").data);\n");   /* gmb_string_t -> const char* (come gli altri domini) */
        return;
    }
    if (tk == GMB_TOK_Close) { ind(c); sb_put(&c->out, "gmb_world_free();\n"); return; }
    if (tk == GMB_TOK_Tick)
    {
        if (n < 1) { c99_fail(c, s->line, "WORLD TICK: mancano i secondi"); return; }
        wcall(c, "gmb_world_tick", a, 1);
        return;
    }
    if (tk == GMB_TOK_SecMove)
    {
        if (n < 3) { c99_fail(c, s->line, "WORLD SECMOVE settore, velocità, pavimento[, soffitto]"); return; }
        if (n >= 4) wcall(c, "gmb_world_secmove_ceil", a, 4);
        else        wcall(c, "gmb_world_secmove", a, 3);
        return;
    }
    if (tk == GMB_TOK_Height)
    {
        if (n < 1) { c99_fail(c, s->line, "WORLD HEIGHT: manca il settore"); return; }
        wcall(c, "gmb_world_height", a, 1);
        return;
    }
    if (tk == GMB_TOK_Anim)
    {
        if (n < 4) { c99_fail(c, s->line, "WORLD ANIM settore, prima, quante, fps"); return; }
        wcall(c, "gmb_world_anim", a, 4);
        return;
    }
    if (tk == GMB_TOK_Scroll)
    {
        if (n < 4) { c99_fail(c, s->line, "WORLD SCROLL settore, what, u/s, v/s"); return; }
        wcall(c, "gmb_world_scroll", a, 4);
        return;
    }
    if (tk == GMB_TOK_LightFx)
    {
        if (n < 4) { c99_fail(c, s->line, "WORLD LIGHTFX settore, modo, amount, rate"); return; }
        wcall(c, "gmb_world_lightfx", a, 4);
        return;
    }
    if (tk == GMB_TOK_Lamp)
    {
        if (n < 5) { c99_fail(c, s->line, "WORLD LAMP x, y, z, raggio, livello"); return; }
        wcall(c, "gmb_world_lamp", a, 5);
        return;
    }
    if (tk == GMB_TOK_PortalHole)
    {
        if (n < 6) { c99_fail(c, s->line, "WORLD PORTALHOLE settore, x0, y0, x1, y1, to"); return; }
        wcall(c, "gmb_world_portalhole", a, 6);
        return;
    }
    c99_fail(c, s->line, "WORLD: verbo non supportato dall'emitter nativo");
}

/* Namespace della call: il parser a volte conserva `ns` a parte, altre fonde il nome
 * (`var = "WORLD.MOVING"` con `ns` vuoto). Entrambe le forme sono legittime: si
 * ricava il namespace dal prefisso quando `ns` non c'è. */
static int wns_is_world(const char* name, const char* ns)
{
    if (ns && ns[0]) return strcasecmp(ns, "WORLD") == 0;
    if (!name) return 0;
    const char* dot = strrchr(name, '.');
    if (!dot || dot == name) return 0;
    size_t n = (size_t)(dot - name);
    return n == 5 && strncasecmp(name, "WORLD", 5) == 0;
}

/* ═══ SCENE — renderer mesh (P3) ══════════════════════════════════════════════
 *
 * Sintassi (piano §4.2, ridotta a ciò che il kernel P3 espone):
 *   SCENE RESET                              ' azzera geometria e camera
 *   SCENE VIEW w, h, fov                     ' target + campo visivo VERTICALE in gradi
 *   SCENE TEXTURE celle                      ' texture a scacchi procedurale (1..64)
 *   SCENE TEXTURE "file.png"                 ' texture da PNG (stesso verbo, argomento stringa)
 *   SCENE OBJECT r, g, b                     ' apre un oggetto con la sua tinta
 *   SCENE VERTEX x, y, z, u, v               ' vertice dell'oggetto corrente
 *   SCENE QUAD a, b, c, d                    ' due triangoli sui vertici dichiarati
 *   SCENE BOX x0, y0, z0, x1, y1, z1         ' 24 vertici, 12 triangoli, UV per faccia
 *   SCENE OBJPOS x, y, z, yaw                ' posizione/rotazione dell'oggetto corrente
 *   SCENE CAMERA x, y, z, yaw, pitch [, roll] ' yaw 0 = +z, pitch < 0 = in basso; roll = tilt
 *   SCENE LIGHT dx, dy, dz, livello           ' luce direzionale, normale di faccia (idea #4)
 *   SCENE SMOOTH|ALPHA|TWOSIDED on|off        ' flag di materiale del kernel (idea #5)
 *   SCENE PRESENT                             ' target 3D → pagina 2D corrente (idea #2)
 *   SCENE RENDER                             ' rasterizza nel target
 *   SCENE SAVE path$                         ' PNG del frame corrente
 *
 * Due forme di TEXTURE: `celle` (numero) è la scacchiera procedurale, `"file.png"`
 * (stringa) carica un PNG con l'unico decoder del runtime (`png_decode`, §0bis).
 *
 * Letture: SCENE.VERTS/TRIS/DRAWN/CULLED/PIXELS/HASH/PIXEL(x,y)/PICK(x,y).
 *
 * `SCENE PICK on|off` accende il buffer di id per pixel usato da SCENE.PICK:
 * additivo e spento di default, quindi le scene che non lo chiamano restano
 * byte per byte quelle di prima.
 *
 * Anche qui nessuna logica: ogni verbo è UNA chiamata alla facciata `gmb_scene_*` di
 * gmb_3d_cmd.c, che a sua volta chiama il kernel `gmb_3d_mesh_draw` (§0bis).
 */
void emit_scene_domain(ctx_t* c, gmb_stmt_t* s)
{
    int tk = s->act_tk;
    gmb_expr_t** a = s->go_args;
    int n = s->n_go_args;

    if (tk == GMB_TOK_SceneReset)
    {
        if (n > 0) { c99_fail(c, s->line, "SCENE RESET non accetta argomenti"); return; }
        wscene(c, "gmb_scene_reset", a, 0, s->line);
        return;
    }
    if (tk == GMB_TOK_SceneClear)
    {
        /* Azzera geometria e thing: camera, target, texture e impostazioni restano. */
        if (n > 0) { c99_fail(c, s->line, "SCENE CLEAR non accetta argomenti"); return; }
        wscene(c, "gmb_scene_clear", a, 0, s->line);
        return;
    }
    if (tk == GMB_TOK_SceneHardware || tk == GMB_TOK_SceneSoftware)
    {
        /* PH: scelta del renderer (default auto); zero argomenti. */
        if (n > 0)
        {
            c99_fail(c, s->line, tk == GMB_TOK_SceneHardware
                     ? "SCENE HARDWARE non accetta argomenti"
                     : "SCENE SOFTWARE non accetta argomenti");
            return;
        }
        wscene(c, tk == GMB_TOK_SceneHardware ? "gmb_scene_hardware" : "gmb_scene_software",
               a, 0, s->line);
        return;
    }
    if (tk == GMB_TOK_SceneView)
    {
        /* Tre forme, un verbo (§4.2): 3 = target e fov; 4 = in più il far del tronco;
         * 5 = in più l'origine (x, y) della copia nella pagina 2D (scissor ai bordi). */
        if (n == 3) { wscene(c, "gmb_scene_view", a, 3, s->line); return; }
        if (n == 4) { wscene(c, "gmb_scene_view_far", a, 4, s->line); return; }
        if (n == 5) { wscene(c, "gmb_scene_view_at", a, 5, s->line); return; }
        c99_fail(c, s->line, "SCENE VIEW w, h, fov [, far] | x, y, w, h, fov");
        return;
    }
    if (tk == GMB_TOK_SceneTexture)
    {
        /* SCENE TEXTURE n, <sorgente>: dal 2026-12-01 il verbo ha anche la forma con lo
         * SLOT (1..8). La sorgente è la stessa delle forme a un argomento e si sceglie
         * dal TIPO dell'espressione: numero = scacchiera, stringa = PNG. */
        if (n == 2)
        {
            if (etype(c, a[1]) == TY_STR)
            {
                ind(c);
                sb_put(&c->out, "gmb_scene_checked(gmb_scene_texture_slot_file(");
                emit_expr(c, a[0]);
                sb_put(&c->out, ", (");
                emit_str_operand(c, a[1]);
                sb_printf(&c->out, ").data), %d);\n", s->line);
                return;
            }
            wscene(c, "gmb_scene_texture_slot", a, 2, s->line);
            return;
        }
        if (n != 1) { c99_fail(c, s->line, "SCENE TEXTURE celle | \"file.png\" | n, <sorgente>"); return; }
        /* Due forme, un verbo: numero = scacchiera procedurale, stringa = PNG su disco.
         * La scelta sta nel TIPO dell'espressione (etype), non nel lessema (§12): una
         * variabile stringa (`p$`) passa da `gmb_scene_texture_file`, un numero da
         * `gmb_scene_checker`. TY_VAL (dinamico) resta sul ramo numerico, il suo valore
         * a runtime non è una stringa in nessun programma del dominio. */
        if (etype(c, a[0]) == TY_STR)
        {
            ind(c);
            sb_printf(&c->out, "gmb_scene_checked(gmb_scene_texture_file((");
            emit_str_operand(c, a[0]);
            sb_printf(&c->out, ").data), %d);\n", s->line);
            return;
        }
        wscene(c, "gmb_scene_checker", a, 1, s->line);
        return;
    }
    if (tk == GMB_TOK_SceneObject)
    {
        /* 3 argomenti = tinta; 5 = tinta + flag M-FLAGS + luce base dell'oggetto.
         * Le forme intermedie non esistono nel kernel e non si accettano. */
        if (n == 5) { wscene(c, "gmb_scene_object_flags", a, 5, s->line); return; }
        /* SCENE v2: 1 argomento = rende corrente l'oggetto `o`; 2 = lo rende corrente e
         * imposta i flag M-FLAGS. La forma con la tinta (3 e 5 argomenti) è un'altra
         * cosa: apre un oggetto NUOVO. */
        if (n == 2) { wscene(c, "gmb_scene_object_flags_sel", a, 2, s->line); return; }
        if (n == 1) { wscene(c, "gmb_scene_object_sel", a, 1, s->line); return; }
        if (n != 3) { c99_fail(c, s->line, "SCENE OBJECT r, g, b [, flags [, luce]] | o [, flags]"); return; }
        wscene(c, "gmb_scene_object", a, 3, s->line);
        return;
    }
    if (tk == GMB_TOK_SceneVertex)
    {
        /* 5 argomenti = vertice senza normale; 8 = con la normale MONDO (M-LIGHT-N).
         * Le forme intermedie non esistono nel kernel. */
        /* SCENE v2: 6 e 9 argomenti = il primo è l'oggetto `o` (1..nobj); 9 porta anche
         * la normale MONDO. La forma è decisa dall'ARITÀ, non dal lessema (§12). */
        if (n == 9) { wscene(c, "gmb_scene_vertex_no", a, 9, s->line); return; }
        if (n == 8) { wscene(c, "gmb_scene_vertex_n", a, 8, s->line); return; }
        if (n == 6) { wscene(c, "gmb_scene_vertex_o", a, 6, s->line); return; }
        if (n != 5)
        {
            c99_fail(c, s->line, "SCENE VERTEX x, y, z, u, v [, nx, ny, nz] | o, x, y, z, u, v [, nx, ny, nz]");
            return;
        }
        wscene(c, "gmb_scene_vertex", a, 5, s->line);
        return;
    }
    if (tk == GMB_TOK_SceneQuad)
    {
        if (n != 4) { c99_fail(c, s->line, "SCENE QUAD a, b, c, d"); return; }
        wscene(c, "gmb_scene_quad", a, 4, s->line);
        return;
    }
    if (tk == GMB_TOK_SceneLine)
    {
        /* P8/M-LINE: 6 argomenti = oggetto corrente; 7 = oggetto esplicito (primo
         * argomento), come BOX. La forma si sceglie per ARITÀ, non per lessema (§12). */
        if (n == 7) { wscene(c, "gmb_scene_line_o", a, 7, s->line); return; }
        if (n != 6)
        {
            c99_fail(c, s->line, "SCENE LINE x1, y1, z1, x2, y2, z2 | o, x1, y1, z1, x2, y2, z2");
            return;
        }
        wscene(c, "gmb_scene_line", a, 6, s->line);
        return;
    }
    if (tk == GMB_TOK_SceneBox)
    {
        /* SCENE v2: 7 argomenti = il primo è l'oggetto `o` (1..nobj). */
        if (n == 7) { wscene(c, "gmb_scene_box_o", a, 7, s->line); return; }
        if (n != 6)
        {
            c99_fail(c, s->line, "SCENE BOX x0, y0, z0, x1, y1, z1 | o, x0, y0, z0, x1, y1, z1");
            return;
        }
        wscene(c, "gmb_scene_box", a, 6, s->line);
        return;
    }
    if (tk == GMB_TOK_SceneObjPos)
    {
        /* 4 argomenti = oggetto CORRENTE; 5 = oggetto esplicito (1..nobj, come
         * KEY/LOD/INSTANCE). La forma si scegle per ARITÀ, non per lessema (§12). */
        if (n == 5) { wscene(c, "gmb_scene_objpos_o", a, 5, s->line); return; }
        if (n != 4) { c99_fail(c, s->line, "SCENE OBJPOS x, y, z, yaw | o, x, y, z, yaw"); return; }
        wscene(c, "gmb_scene_objpos", a, 4, s->line);
        return;
    }
    if (tk == GMB_TOK_SceneFace)
    {
        /* Un triangolo dell'oggetto `o` sugli indici dei SUOI vertici: la faccia
         * singola non cambia l'oggetto corrente. */
        if (n != 4) { c99_fail(c, s->line, "SCENE FACE o, a, b, c"); return; }
        wscene(c, "gmb_scene_face", a, 4, s->line);
        return;
    }
    if (tk == GMB_TOK_SceneObjShow)
    {
        /* Spento nel disegno: geometria, quote, raggi e collisione non cambiano. */
        if (n != 2) { c99_fail(c, s->line, "SCENE OBJSHOW o, on|off"); return; }
        wscene(c, "gmb_scene_obj_show", a, 2, s->line);
        return;
    }
    if (tk == GMB_TOK_SceneObjLight)
    {
        /* Luce BASE dell'oggetto (0..255, clampata): quella a cui si sommano le lampade. */
        if (n != 2) { c99_fail(c, s->line, "SCENE OBJLIGHT o, livello"); return; }
        wscene(c, "gmb_scene_obj_light", a, 2, s->line);
        return;
    }
    if (tk == GMB_TOK_SceneKey)
    {
        /* M-KEY: oggetto, tempo e sei componenti TRS. L'indice è il primo argomento
         * (come SCENE THING/ZONE): la facciata C converte e valida. */
        if (n != 8) { c99_fail(c, s->line, "SCENE KEY o, t, x, y, z, yaw, pitch, roll"); return; }
        wscene(c, "gmb_scene_key", a, 8, s->line);
        return;
    }
    if (tk == GMB_TOK_SceneTime)
    {
        if (n != 1) { c99_fail(c, s->line, "SCENE TIME t"); return; }
        wscene(c, "gmb_scene_time", a, 1, s->line);
        return;
    }
    if (tk == GMB_TOK_SceneLod)
    {
        /* M-LOD: oggetto, distanza in unità mondo e mesh sostitutiva. Indici e
         * distanza li valida la facciata C (gmb_3d_lod.c): qui solo l'arità. */
        if (n != 3) { c99_fail(c, s->line, "SCENE LOD o, dist, mesh"); return; }
        wscene(c, "gmb_scene_lod", a, 3, s->line);
        return;
    }
    if (tk == GMB_TOK_SceneInstance)
    {
        /* M-INST: oggetto e sorgente (indici 1..nobj). La facciata C valida e
         * risolve geometria/materiale: qui solo l'arità. */
        if (n != 2) { c99_fail(c, s->line, "SCENE INSTANCE o, src"); return; }
        wscene(c, "gmb_scene_instance", a, 2, s->line);
        return;
    }
    if (tk == GMB_TOK_SceneBones)
    {
        /* M-SKIN: numero di ossa (0..64), validato dalla facciata C. */
        if (n != 1) { c99_fail(c, s->line, "SCENE BONES n"); return; }
        wscene(c, "gmb_scene_bones", a, 1, s->line);
        return;
    }
    if (tk == GMB_TOK_ScenePoseBone)
    {
        /* M-SKIN: osso + TRS nello spazio dell'oggetto; la forma corta non ha
         * pitch/roll (come OBJECT 3/5 e LAMP 6/10). */
        if (n != 5 && n != 7)
        {
            c99_fail(c, s->line, "SCENE POSEBONE b, x, y, z, yaw [, pitch, roll]");
            return;
        }
        wscene(c, n == 7 ? "gmb_scene_posebone_trs" : "gmb_scene_posebone", a, n, s->line);
        return;
    }
    if (tk == GMB_TOK_SceneWeight)
    {
        /* M-SKIN: oggetto, vertice (0-based, relativo all'oggetto), osso e peso.
         * Range e massimo due influenze li valida gmb_3d_skin.c. */
        if (n != 4) { c99_fail(c, s->line, "SCENE WEIGHT o, v, bone, w"); return; }
        wscene(c, "gmb_scene_weight", a, 4, s->line);
        return;
    }
    if (tk == GMB_TOK_SceneAnim)
    {
        /* M-SKIN-KEY: osso e tempo, poi la TRS; forma corta senza pitch/roll,
         * come POSEBONE. Le piste le campiona RENDER. */
        if (n != 6 && n != 8)
        {
            c99_fail(c, s->line, "SCENE ANIM b, t, x, y, z, yaw [, pitch, roll]");
            return;
        }
        wscene(c, n == 8 ? "gmb_scene_anim_trs" : "gmb_scene_anim", a, n, s->line);
        return;
    }
    if (tk == GMB_TOK_SceneSound)
    {
        /* M-SND: slot, tono (frequenza e durata), posizione, distanza udibile e
         * volume. Il listener è la camera e gain/pan li calcola gmb_3d_audio.c. */
        if (n != 8)
        {
            c99_fail(c, s->line, "SCENE SOUND n, freq, dur, x, y, z, dist, vol");
            return;
        }
        wscene(c, "gmb_scene_sound", a, 8, s->line);
        return;
    }
    if (tk == GMB_TOK_SceneLoad)
    {
        /* P8/M-MESH: percorso (stringa) e, facoltativo, l'oggetto 1..nobj. La forma
         * con l'oggetto ha la sua funzione: 0 non significa "oggetto corrente". */
        if (n != 1 && n != 2)
        {
            c99_fail(c, s->line, "SCENE LOAD \"file\" [, o]");
            return;
        }
        ind(c);
        sb_printf(&c->out, "gmb_scene_checked(%s((",
                  n == 2 ? "gmb_scene_load_obj" : "gmb_scene_load");
        emit_str_operand(c, a[0]);
        sb_put(&c->out, ").data");
        if (n == 2) { sb_put(&c->out, ", "); emit_expr(c, a[1]); }
        sb_printf(&c->out, "), %d);\n", s->line);
        return;
    }
    if (tk == GMB_TOK_SceneCamera)
    {
        if (n == 5) { wscene(c, "gmb_scene_camera", a, 5, s->line); return; }
        if (n == 6) { wscene(c, "gmb_scene_camera_roll", a, 6, s->line); return; }
        c99_fail(c, s->line, "SCENE CAMERA x, y, z, yaw, pitch [, roll]");
        return;
    }
    if (tk == GMB_TOK_SceneSmooth || tk == GMB_TOK_SceneAlpha || tk == GMB_TOK_SceneTwoSided
        || tk == GMB_TOK_SceneAa || tk == GMB_TOK_ScenePick)
    {
        /* Flag di scena/materiale: un argomento numerico 0/1, che il parser ha già
         * ricavato dalla parola ON/OFF. Stessa facciata C per tutte e quattro le gambe. */
        const char* fn = tk == GMB_TOK_SceneSmooth ? "gmb_scene_smooth"
                       : tk == GMB_TOK_SceneAlpha ? "gmb_scene_alpha"
                       : tk == GMB_TOK_SceneTwoSided ? "gmb_scene_twosided"
                       : tk == GMB_TOK_SceneAa ? "gmb_scene_aa" : "gmb_scene_pick_enable";
        const char* usage = tk == GMB_TOK_ScenePick ? "SCENE PICK on|off"
                                                    : "SCENE SMOOTH|ALPHA|TWOSIDED|AA on|off";
        if (n != 1) { c99_fail(c, s->line, usage); return; }
        wscene(c, fn, a, 1, s->line);
        return;
    }
    if (tk == GMB_TOK_SceneDebug)
    {
        /* Overlay diagnostico: 0 spento, 1 wireframe, 2 +frustum, 3 +normali. */
        if (n != 1) { c99_fail(c, s->line, "SCENE DEBUG 0..3"); return; }
        wscene(c, "gmb_scene_debug", a, 1, s->line);
        return;
    }
    if (tk == GMB_TOK_SceneShadows)
    {
        /* Ombre della direzionale: 0 spento, 1 mappa dura, 2 PCF 2×2. */
        if (n != 1) { c99_fail(c, s->line, "SCENE SHADOWS 0..2"); return; }
        wscene(c, "gmb_scene_shadows", a, 1, s->line);
        return;
    }
    if (tk == GMB_TOK_SceneFx)
    {
        /* Post-effect sul frame: 0 spento, 1 vignette, 2 FXAA-lite, 3 entrambi. */
        if (n != 1) { c99_fail(c, s->line, "SCENE FX 0..3"); return; }
        wscene(c, "gmb_scene_fx", a, 1, s->line);
        return;
    }
    if (tk == GMB_TOK_SceneParticle)
    {
        /* Particella billboard: slot, posizione, lato e colore. */
        if (n != 8) { c99_fail(c, s->line, "SCENE PARTICLE n, x, y, z, size, r, g, b"); return; }
        wscene(c, "gmb_scene_particle", a, 8, s->line);
        return;
    }
    if (tk == GMB_TOK_SceneTerrain)
    {
        /* `SCENE TERRAIN` senza un verbo riconosciuto: la forma non esiste (§P10.2). */
        c99_fail(c, s->line,
                 "SCENE TERRAIN RESET|GRID|NODE|ORIGIN|TILE|SSE|RESIDENT|UPDATE …");
        return;
    }
    if (tk == GMB_TOK_SceneTerrainReset)
    {
        if (n != 0) { c99_fail(c, s->line, "SCENE TERRAIN RESET"); return; }
        wscene(c, "gmb_scene_terrain_reset", a, 0, s->line);
        return;
    }
    if (tk == GMB_TOK_SceneTerrainGrid)
    {
        /* Campo n×n sull'extent geografico (gradi): le quote arrivano da NODE. */
        if (n != 5)
        {
            c99_fail(c, s->line, "SCENE TERRAIN GRID n, minlon, minlat, maxlon, maxlat");
            return;
        }
        wscene(c, "gmb_scene_terrain_grid", a, 5, s->line);
        return;
    }
    if (tk == GMB_TOK_SceneTerrainNode)
    {
        if (n != 3) { c99_fail(c, s->line, "SCENE TERRAIN NODE i, j, z"); return; }
        wscene(c, "gmb_scene_terrain_node", a, 3, s->line);
        return;
    }
    if (tk == GMB_TOK_SceneTerrainOrigin)
    {
        /* Ancora ENU della scena: (lon, lat, h) → ECEF → ENU con l'ellissoide WGS84. */
        if (n != 3) { c99_fail(c, s->line, "SCENE TERRAIN ORIGIN lon, lat, h"); return; }
        wscene(c, "gmb_scene_terrain_origin", a, 3, s->line);
        return;
    }
    if (tk == GMB_TOK_SceneTerrainTile)
    {
        /* Tile residente: campiona il campo 33×33 e accoda un oggetto mesh. */
        if (n != 3) { c99_fail(c, s->line, "SCENE TERRAIN TILE lod, x, y"); return; }
        wscene(c, "gmb_scene_terrain_tile", a, 3, s->line);
        return;
    }
    if (tk == GMB_TOK_SceneTerrainSse)
    {
        /* P10.3: errore a schermo in pixel (default 8). */
        if (n != 1) { c99_fail(c, s->line, "SCENE TERRAIN SSE pixels"); return; }
        wscene(c, "gmb_scene_terrain_sse", a, 1, s->line);
        return;
    }
    if (tk == GMB_TOK_SceneTerrainResident)
    {
        /* Tetto dei tile della selezione (default 64, massimo 256). */
        if (n != 1) { c99_fail(c, s->line, "SCENE TERRAIN RESIDENT n"); return; }
        wscene(c, "gmb_scene_terrain_resident", a, 1, s->line);
        return;
    }
    if (tk == GMB_TOK_SceneTerrainUpdate)
    {
        /* Ricalcola la selezione sulla camera corrente (RENDER lo fa da sé). */
        if (n != 0) { c99_fail(c, s->line, "SCENE TERRAIN UPDATE"); return; }
        wscene(c, "gmb_scene_terrain_update", a, 0, s->line);
        return;
    }
    if (tk == GMB_TOK_SceneTerrainMorph)
    {
        /* P10.4: flag ON/OFF (il parser C lo ha già ridotto a 1/0). */
        if (n != 1) { c99_fail(c, s->line, "SCENE TERRAIN MORPH on|off"); return; }
        wscene(c, "gmb_scene_terrain_morph", a, 1, s->line);
        return;
    }
    if (tk == GMB_TOK_SceneTerrainMorphFactor)
    {
        /* Fattore di morph 0..1 forzato per i test (−1 = automatico). */
        if (n != 1) { c99_fail(c, s->line, "SCENE TERRAIN MORPHFACTOR t"); return; }
        wscene(c, "gmb_scene_terrain_morphfactor", a, 1, s->line);
        return;
    }
    if (tk == GMB_TOK_SceneTerrainSkirt)
    {
        /* Fascia di bordo in metri (0 = spenta). */
        if (n != 1) { c99_fail(c, s->line, "SCENE TERRAIN SKIRT metri"); return; }
        wscene(c, "gmb_scene_terrain_skirt", a, 1, s->line);
        return;
    }
    if (tk == GMB_TOK_SceneTerrainReanchor)
    {
        /* P11.2: finestra della riancoratura in chilometri (0 = spenta). */
        if (n != 1) { c99_fail(c, s->line, "SCENE TERRAIN REANCHOR km"); return; }
        wscene(c, "gmb_scene_terrain_reanchor", a, 1, s->line);
        return;
    }
    if (tk == GMB_TOK_SceneTerrainShadow)
    {
        /* P11.4: ombra del rilievo (flag ON/OFF, il parser C lo ha già ridotto a 1/0). */
        if (n != 1) { c99_fail(c, s->line, "SCENE TERRAIN SHADOW on|off"); return; }
        wscene(c, "gmb_scene_terrain_shadow", a, 1, s->line);
        return;
    }
    if (tk == GMB_TOK_SceneTerrainGeoid)
    {
        /* P11.8: ondulazione del geoide (flag ON/OFF, il parser C lo ha già ridotto a 1/0). */
        if (n != 1) { c99_fail(c, s->line, "SCENE TERRAIN GEOID on|off"); return; }
        wscene(c, "gmb_scene_terrain_geoid", a, 1, s->line);
        return;
    }
    if (tk == GMB_TOK_SceneTerrainWater)
    {
        /* P11.5: acqua — quota z e colore facoltativo (-1 = default). */
        if (n != 1 && n != 2)
        {
            c99_fail(c, s->line, "SCENE TERRAIN WATER z [, colore]");
            return;
        }
        ind(c);
        sb_put(&c->out, "gmb_scene_checked(gmb_scene_terrain_water(");
        emit_expr(c, a[0]);
        if (n == 2) { sb_put(&c->out, ", "); emit_expr(c, a[1]); }
        else sb_put(&c->out, ", -1");
        sb_printf(&c->out, "), %d);\n", s->line);
        return;
    }
    if (tk == GMB_TOK_SceneTerrainDetail)
    {
        /* P11.6: normal map/dettaglio — percorso e periodo facoltativo (-1 = 64 m). */
        if (n != 1 && n != 2)
        {
            c99_fail(c, s->line, "SCENE TERRAIN DETAIL \"file.png\" [, metri]");
            return;
        }
        ind(c);
        sb_put(&c->out, "gmb_scene_checked(gmb_scene_terrain_detail((");
        emit_str_operand(c, a[0]);
        sb_put(&c->out, ").data, ");
        if (n == 2) emit_expr(c, a[1]); else sb_put(&c->out, "-1.0");
        sb_printf(&c->out, "), %d);\n", s->line);
        return;
    }
    if (tk == GMB_TOK_SceneTerrainVector)
    {
        /* P11.9: tile vettoriali — GeoJSON proiettato sul rilievo. */
        if (n != 1) { c99_fail(c, s->line, "SCENE TERRAIN VECTOR \"file.json\""); return; }
        ind(c);
        sb_put(&c->out, "gmb_scene_checked(gmb_scene_terrain_vector((");
        emit_str_operand(c, a[0]);
        sb_printf(&c->out, ").data), %d);\n", s->line);
        return;
    }
    if (tk == GMB_TOK_SceneTerrainBaketile)
    {
        /* P11.7: salva il rilievo del campo nel tile XYZ/TMS (path facoltativo). */
        if (n != 3 && n != 4)
        {
            c99_fail(c, s->line, "SCENE TERRAIN BAKETILE lod, x, y [, path$]");
            return;
        }
        ind(c);
        sb_put(&c->out, "gmb_scene_checked(gmb_scene_terrain_baketile(");
        emit_expr(c, a[0]);
        sb_put(&c->out, ", ");
        emit_expr(c, a[1]);
        sb_put(&c->out, ", ");
        emit_expr(c, a[2]);
        sb_put(&c->out, ", ");
        if (n == 4)
        {
            sb_put(&c->out, "(");
            emit_str_operand(c, a[3]);
            sb_put(&c->out, ").data");
        }
        else sb_put(&c->out, "NULL");
        sb_printf(&c->out, "), %d);\n", s->line);
        return;
    }
    /* P10.5/P10.6 — lettori MBTiles/TMS/XYZ, codifica, cache e offline. Le due
     * stringhe di SOURCE e la cartella di CACHE passano da `emit_str_operand`
     * (gmb_string_t → `.data`), come SCENE LOAD. */
    if (tk == GMB_TOK_SceneTerrainSource)
    {
        if (n != 2) { c99_fail(c, s->line, "SCENE TERRAIN SOURCE kind$, path$"); return; }
        ind(c);
        sb_put(&c->out, "gmb_scene_checked(gmb_scene_terrain_source((");
        emit_str_operand(c, a[0]);
        sb_put(&c->out, ").data, (");
        emit_str_operand(c, a[1]);
        sb_printf(&c->out, ").data), %d);\n", s->line);
        return;
    }
    if (tk == GMB_TOK_SceneTerrainEncoding)
    {
        /* 0 grigio×scale, 1 terrarium, 2 terrain-rgb; la scala (default 1) vale
         * per il solo grigio. */
        if (n != 1 && n != 2)
        {
            c99_fail(c, s->line, "SCENE TERRAIN ENCODING k [, scale]");
            return;
        }
        ind(c);
        sb_put(&c->out, "gmb_scene_checked(gmb_scene_terrain_encoding(");
        emit_expr(c, a[0]);
        if (n == 2) { sb_put(&c->out, ", "); emit_expr(c, a[1]); }
        else sb_put(&c->out, ", 1.0");
        sb_printf(&c->out, "), %d);\n", s->line);
        return;
    }
    if (tk == GMB_TOK_SceneTerrainCache)
    {
        /* Cartella e budget in MB (default: −1 = budget invariato, 256 al primo
         * uso). `MB 0` spegne la cache e la svuota. */
        if (n != 1 && n != 2)
        {
            c99_fail(c, s->line, "SCENE TERRAIN CACHE dir$ [, MB]");
            return;
        }
        ind(c);
        sb_put(&c->out, "gmb_scene_checked(gmb_scene_terrain_cache((");
        emit_str_operand(c, a[0]);
        if (n == 2) { sb_put(&c->out, ").data, "); emit_expr(c, a[1]); }
        else sb_put(&c->out, ").data, -1.0");
        sb_printf(&c->out, "), %d);\n", s->line);
        return;
    }
    if (tk == GMB_TOK_SceneTerrainOffline)
    {
        /* Flag ON/OFF (il parser C lo ha già ridotto a 1/0). */
        if (n != 1) { c99_fail(c, s->line, "SCENE TERRAIN OFFLINE on|off"); return; }
        wscene(c, "gmb_scene_terrain_offline", a, 1, s->line);
        return;
    }
    /* Resti di P10 — la griglia della piramide e il campo in blocco. `emit_arr_arg_len`
     * emette la COPPIA (vettore, lunghezza): è la stessa forma con cui il resto degli
     * emitter passa un array al runtime, quindi non c'è una copia da inventare qui. */
    if (tk == GMB_TOK_SceneTerrainProfile)
    {
        if (n != 1 && n != 2)
        {
            c99_fail(c, s->line, "SCENE TERRAIN PROFILE mode [, maxlod]");
            return;
        }
        ind(c);
        sb_put(&c->out, "gmb_scene_checked(gmb_scene_terrain_profile(");
        emit_expr(c, a[0]);
        if (n == 2) { sb_put(&c->out, ", "); emit_expr(c, a[1]); }
        else sb_put(&c->out, ", 18");
        sb_printf(&c->out, "), %d);\n", s->line);
        return;
    }
    if (tk == GMB_TOK_SceneTerrainHeightfield)
    {
        if (n != 2) { c99_fail(c, s->line, "SCENE TERRAIN HEIGHTFIELD n, z()"); return; }
        ind(c);
        sb_put(&c->out, "gmb_scene_checked(gmb_scene_terrain_heightfield(");
        emit_expr(c, a[0]);
        sb_put(&c->out, ", ");
        emit_arr_arg_len(c, a[1]);
        sb_printf(&c->out, "), %d);\n", s->line);
        return;
    }
    if (tk == GMB_TOK_SceneTerrainImage)
    {
        /* P11.1b: percorso e, facoltativi, i quattro lati del box geografico. Il
         * box si dichiara con `have_box` (0 = extent del campo). */
        if (n != 1 && n != 5)
        {
            c99_fail(c, s->line, "SCENE TERRAIN IMAGE \"file.png\" [, west, south, east, north]");
            return;
        }
        ind(c);
        sb_put(&c->out, "gmb_scene_checked(gmb_scene_terrain_image((");
        emit_str_operand(c, a[0]);
        sb_put(&c->out, ").data, ");
        if (n == 5)
        {
            sb_put(&c->out, "1, ");
            for (int k = 1; k < 5; k++)
            {
                emit_expr(c, a[k]);
                if (k < 4) sb_put(&c->out, ", ");
            }
        }
        else sb_put(&c->out, "0, 0.0, 0.0, 0.0, 0.0");
        sb_printf(&c->out, "), %d);\n", s->line);
        return;
    }
    if (tk == GMB_TOK_SceneLight)
    {
        /* 4 argomenti = direzionale neutra; 7 = con il colore (M-LIGHT-COLOR). */
        if (n == 7) { wscene(c, "gmb_scene_light_color", a, 7, s->line); return; }
        if (n != 4) { c99_fail(c, s->line, "SCENE LIGHT dx, dy, dz, livello [, r, g, b]"); return; }
        wscene(c, "gmb_scene_light", a, 4, s->line);
        return;
    }
    if (tk == GMB_TOK_SceneLamp)
    {
        /* 6 argomenti = lampada puntiforme; 10 = cono spot (direzione + semiangolo in
         * gradi). La scelta sta nel NUMERO di argomenti, non nel lessema (§12). */
        if (n == 10) { wscene(c, "gmb_scene_lamp_spot", a, 10, s->line); return; }
        if (n != 6)
        {
            c99_fail(c, s->line, "SCENE LAMP n, x, y, z, raggio, quantità [, dx, dy, dz, angolo]");
            return;
        }
        wscene(c, "gmb_scene_lamp", a, 6, s->line);
        return;
    }
    if (tk == GMB_TOK_SceneFog)
    {
        /* 1 argomento = nebbia nera; 4 = nebbia colorata (M-FOG-COLOR). */
        if (n == 4) { wscene(c, "gmb_scene_fog_color", a, 4, s->line); return; }
        if (n != 1) { c99_fail(c, s->line, "SCENE FOG distanza [, r, g, b]"); return; }
        wscene(c, "gmb_scene_fog", a, 1, s->line);
        return;
    }
    if (tk == GMB_TOK_SceneFar)
    {
        if (n != 1) { c99_fail(c, s->line, "SCENE FAR distanza"); return; }
        wscene(c, "gmb_scene_far", a, 1, s->line);
        return;
    }
    if (tk == GMB_TOK_SceneColormap)
    {
        if (n > 0) { c99_fail(c, s->line, "SCENE COLORMAP non accetta argomenti"); return; }
        wscene(c, "gmb_scene_colormap", a, 0, s->line);
        return;
    }
    if (tk == GMB_TOK_SceneSky)
    {
        /* Cielo per angolo con la texture corrente: repeat (giri della picture sui 360)
         * e shift (sfasamento in giri). Due argomenti, nessun indice di texture: SCENE ha
         * UNA texture alla volta (forma dichiarata in guida). */
        if (n != 2) { c99_fail(c, s->line, "SCENE SKY repeat, shift"); return; }
        wscene(c, "gmb_scene_sky", a, 2, s->line);
        return;
    }
    if (tk == GMB_TOK_SceneThing)
    {
        if (n != 6) { c99_fail(c, s->line, "SCENE THING n, x, y, z, w, h"); return; }
        wscene(c, "gmb_scene_thing", a, 6, s->line);
        return;
    }
    /* SCENE v2 — verbi per-thing: cambiano UN aspetto del billboard già dichiarato. */
    if (tk == GMB_TOK_SceneThingPos)
    {
        if (n != 4) { c99_fail(c, s->line, "SCENE THING POS n, x, y, z"); return; }
        wscene(c, "gmb_scene_thing_pos", a, 4, s->line);
        return;
    }
    if (tk == GMB_TOK_SceneThingTex)
    {
        if (n != 2) { c99_fail(c, s->line, "SCENE THING TEX n, tex"); return; }
        wscene(c, "gmb_scene_thing_tex", a, 2, s->line);
        return;
    }
    if (tk == GMB_TOK_SceneThingOff)
    {
        if (n != 3) { c99_fail(c, s->line, "SCENE THING OFF n, uo, vo"); return; }
        wscene(c, "gmb_scene_thing_off", a, 3, s->line);
        return;
    }
    if (tk == GMB_TOK_SceneThingLight)
    {
        if (n != 2) { c99_fail(c, s->line, "SCENE THING LIGHT n, livello"); return; }
        wscene(c, "gmb_scene_thing_light", a, 2, s->line);
        return;
    }
    if (tk == GMB_TOK_SceneThingTrans)
    {
        if (n != 2) { c99_fail(c, s->line, "SCENE THING TRANS n, on|off"); return; }
        wscene(c, "gmb_scene_thing_trans", a, 2, s->line);
        return;
    }
    if (tk == GMB_TOK_SceneThingMove)
    {
        if (n != 4) { c99_fail(c, s->line, "SCENE THING MOVE n, dx, dy, dz"); return; }
        wscene(c, "gmb_scene_thing_move", a, 4, s->line);
        return;
    }
    /* P5 — superficie interattiva (specifica §3.3). Cambia solo la forma degli
     * argomenti; la semantica è nella facciata gmb_scene_* del runtime. */
    if (tk == GMB_TOK_SceneZone)
    {
        if (n != 7 && n != 8)
        {
            c99_fail(c, s->line, "SCENE ZONE id, x1, y1, x2, y2, z1, z2 [, tag]");
            return;
        }
        ind(c);
        sb_put(&c->out, "gmb_scene_checked(gmb_scene_zone(");
        for (int i = 0; i < 7; i++)
        {
            if (i) sb_put(&c->out, ", ");
            emit_expr(c, a[i]);
        }
        sb_put(&c->out, ", ");
        if (n == 8)
        {
            sb_put(&c->out, "(");
            emit_str_operand(c, a[7]);
            sb_put(&c->out, ").data");
        }
        else sb_put(&c->out, "NULL");
        sb_printf(&c->out, "), %d);\n", s->line);
        return;
    }
    if (tk == GMB_TOK_ScenePlayer)
    {
        if (n != 4) { c99_fail(c, s->line, "SCENE PLAYER raggio, altezza, occhio, step"); return; }
        wscene(c, "gmb_scene_player", a, 4, s->line);
        return;
    }
    if (tk == GMB_TOK_SceneMove)
    {
        if (n != 2) { c99_fail(c, s->line, "SCENE MOVE avanti, destra"); return; }
        wscene(c, "gmb_scene_move", a, 2, s->line);
        return;
    }
    if (tk == GMB_TOK_SceneTurn)
    {
        if (n < 1 || n > 2) { c99_fail(c, s->line, "SCENE TURN dyaw [, dpitch]"); return; }
        if (n == 1)
        {
            /* `TURN dyaw` = `TURN dyaw, 0`: la facciata ha una sola forma. */
            ind(c);
            sb_printf(&c->out, "gmb_scene_checked(gmb_scene_turn(");
            emit_expr(c, a[0]);
            sb_printf(&c->out, ", 0.0), %d);\n", s->line);
            return;
        }
        wscene(c, "gmb_scene_turn", a, 2, s->line);
        return;
    }
    if (tk == GMB_TOK_SceneLift)
    {
        if (n != 1) { c99_fail(c, s->line, "SCENE LIFT dy"); return; }
        wscene(c, "gmb_scene_lift", a, 1, s->line);
        return;
    }
    if (tk == GMB_TOK_ScenePresent)
    {
        /* Ponte target 3D → pagina 2D: nessuna scalatura, nessun argomento. La guardia
         * GPM e il ritaglio stanno nella facciata C, unica sede per le quattro gambe. */
        if (n > 0) { c99_fail(c, s->line, "SCENE PRESENT non accetta argomenti"); return; }
        wscene(c, "gmb_scene_present", a, 0, s->line);
        return;
    }
    if (tk == GMB_TOK_SceneRender)
    {
        if (n > 0) { c99_fail(c, s->line, "SCENE RENDER non accetta argomenti"); return; }
        wscene(c, "gmb_scene_render", a, 0, s->line);
        return;
    }
    if (tk == GMB_TOK_SceneSave)
    {
        if (n != 1) { c99_fail(c, s->line, "SCENE SAVE: manca il percorso del PNG"); return; }
        ind(c);
        sb_put(&c->out, "gmb_scene_checked(gmb_scene_save((");
        emit_str_operand(c, a[0]);
        sb_printf(&c->out, ").data), %d);\n", s->line);
        return;
    }
    c99_fail(c, s->line, "SCENE: verbo non supportato dall'emitter nativo");
}

/* Namespace della call per SCENE, con la stessa doppia forma di WORLD: `ns` a parte oppure
 * fuso nel nome (`var = "SCENE.VERTS"`). */
static int sns_is_scene(const char* name, const char* ns)
{
    if (ns && ns[0]) return strcasecmp(ns, "SCENE") == 0;
    if (!name) return 0;
    const char* dot = strrchr(name, '.');
    if (!dot || dot == name) return 0;
    size_t n = (size_t)(dot - name);
    return n == 5 && strncasecmp(name, "SCENE", 5) == 0;
}

/* Letture qualificate della scena: SCENE.VERTS() ecc. */
int emit_bf_scene(ctx_t* c, const char* name, const char* ns, gmb_tokenkind_t tk,
                  gmb_expr_t** args, int nargs, int line)
{
    (void)line;
    if (!sns_is_scene(name, ns)) return 0;

    switch (tk)
    {
        case GMB_TOK_SceneVerts:  sb_put(&c->out, "gmb_scene_verts()");  return 1;
        case GMB_TOK_SceneTris:   sb_put(&c->out, "gmb_scene_tris()");   return 1;
        case GMB_TOK_SceneDrawn:  sb_put(&c->out, "gmb_scene_drawn()");  return 1;
        case GMB_TOK_SceneCulled: sb_put(&c->out, "gmb_scene_culled()"); return 1;
        case GMB_TOK_ScenePixels: sb_put(&c->out, "gmb_scene_pixels()"); return 1;
        case GMB_TOK_SceneHash:   sb_put(&c->out, "gmb_scene_hash()");   return 1;
        /* PICK(x, y): id dell'oggetto nel pixel (0 fondo, 1..256 oggetto,
         * -1 senza target/fuori target, -2 buffer spento). Stessa facciata C
         * delle altre gambe. */
        case GMB_TOK_ScenePick:
            if (nargs < 2) return 0;
            sb_put(&c->out, "gmb_scene_pick(");
            emit_expr(c, args[0]);
            sb_put(&c->out, ", ");
            emit_expr(c, args[1]);
            sb_put(&c->out, ")");
            return 1;
        case GMB_TOK_ScenePixel:
            if (nargs < 2) return 0;
            sb_put(&c->out, "gmb_scene_pixel(");
            emit_expr(c, args[0]);
            sb_put(&c->out, ", ");
            emit_expr(c, args[1]);
            sb_put(&c->out, ")");
            return 1;
        /* P5: camera, corpo, quote e zone. Le letture senza argomenti sono
         * chiamate dirette; FLOORAT/CEILAT/ZONE prendono (x, y, z). */
        case GMB_TOK_SceneX:   sb_put(&c->out, "gmb_scene_x()");   return 1;
        case GMB_TOK_SceneY:   sb_put(&c->out, "gmb_scene_y()");   return 1;
        case GMB_TOK_SceneZ:   sb_put(&c->out, "gmb_scene_z()");   return 1;
        case GMB_TOK_SceneEye: sb_put(&c->out, "gmb_scene_eye()"); return 1;
        case GMB_TOK_SceneYaw: sb_put(&c->out, "gmb_scene_yaw()"); return 1;
        case GMB_TOK_ScenePitch: sb_put(&c->out, "gmb_scene_pitch()"); return 1;
        case GMB_TOK_SceneHit: sb_put(&c->out, "gmb_scene_hit()"); return 1;
        case GMB_TOK_SceneFloorAt:
        case GMB_TOK_SceneCeilAt:
        case GMB_TOK_SceneZone:
            if (nargs < 3) return 0;
            sb_printf(&c->out, "%s(", tk == GMB_TOK_SceneFloorAt ? "gmb_scene_floor_at"
                                         : tk == GMB_TOK_SceneCeilAt ? "gmb_scene_ceil_at"
                                         : "gmb_scene_zone_at");
            for (int i = 0; i < 3; i++)
            {
                if (i) sb_put(&c->out, ", ");
                emit_expr(c, args[i]);
            }
            sb_put(&c->out, ")");
            return 1;
        /* ZONETAG(id): stringa BASIC costruita dal runtime (gmb_string_alloc
         * copia il puntatore, che vale fino alla prossima chiamata). */
        /* STATS(nome$): una misura della scena per nome (M-STATS); -1 = ignota. */
        case GMB_TOK_SceneStats:
            if (nargs < 1) return 0;
            sb_put(&c->out, "gmb_scene_stats((");
            emit_str_operand(c, args[0]);
            sb_put(&c->out, ").data)");
            return 1;
        case GMB_TOK_SceneZoneTag:
            if (nargs < 1) return 0;
            sb_put(&c->out, "gmb_string_alloc(gmb_scene_zonetag_text(");
            emit_expr(c, args[0]);
            sb_put(&c->out, "))");
            return 1;
        /* P5/M-RAYS: raggi. SHOOT(range) e USE(reach) prendono un double e
         * tornano l'id; SEES(n) torna 1/0/−1; SHOT* leggono l'ultimo colpo. */
        case GMB_TOK_SceneShoot:
            if (nargs < 1) return 0;
            sb_put(&c->out, "gmb_scene_shoot(");
            emit_expr(c, args[0]);
            sb_put(&c->out, ")");
            return 1;
        case GMB_TOK_SceneUse:
            if (nargs < 1) return 0;
            sb_put(&c->out, "gmb_scene_use(");
            emit_expr(c, args[0]);
            sb_put(&c->out, ")");
            return 1;
        case GMB_TOK_SceneSees:
            if (nargs < 1) return 0;
            sb_put(&c->out, "gmb_scene_sees(");
            emit_expr(c, args[0]);
            sb_put(&c->out, ")");
            return 1;
        /* P6/M-SND: gain e pan della sorgente posizionale (1 argomento: slot). */
        case GMB_TOK_SceneSoundGain:
            if (nargs < 1) return 0;
            sb_put(&c->out, "gmb_scene_sound_gain(");
            emit_expr(c, args[0]);
            sb_put(&c->out, ")");
            return 1;
        case GMB_TOK_SceneSoundPan:
            if (nargs < 1) return 0;
            sb_put(&c->out, "gmb_scene_sound_pan(");
            emit_expr(c, args[0]);
            sb_put(&c->out, ")");
            return 1;
        case GMB_TOK_SceneShotKind: sb_put(&c->out, "gmb_scene_shotkind()"); return 1;
        case GMB_TOK_SceneShotObj:  sb_put(&c->out, "gmb_scene_shotobj()");  return 1;
        case GMB_TOK_SceneShotDist: sb_put(&c->out, "gmb_scene_shotdist()"); return 1;
        case GMB_TOK_SceneShotX:    sb_put(&c->out, "gmb_scene_shotx()");    return 1;
        case GMB_TOK_SceneShotY:    sb_put(&c->out, "gmb_scene_shoty()");    return 1;
        case GMB_TOK_SceneShotZ:    sb_put(&c->out, "gmb_scene_shotz()");    return 1;
        default: return 0;
    }
}

/* Letture qualificate: WORLD.MOVING(…) ecc. Il filtro sul namespace serve a `TIME`,
 * che altrove è la funzione omonima: senza qualifica WORLD non è roba nostra. */
int emit_bf_world(ctx_t* c, const char* name, const char* ns, gmb_tokenkind_t tk,
                  gmb_expr_t** args, int nargs, int line)
{
    (void)line;
    if (!wns_is_world(name, ns)) return 0;

    const char* fn = NULL;
    switch (tk)
    {
        case GMB_TOK_Moving:   fn = "gmb_world_moving"; break;
        case GMB_TOK_LightNow: fn = "gmb_world_lightnow"; break;
        case GMB_TOK_FloorZ:   fn = "gmb_world_floor"; break;
        case GMB_TOK_CeilZ:    fn = "gmb_world_ceil"; break;
        case GMB_TOK_Holes:    fn = "gmb_world_holes"; break;
        case GMB_TOK_WorldTime: fn = "gmb_world_time"; break;
        default: return 0;
    }
    sb_printf(&c->out, "%s(", fn);
    if (tk != GMB_TOK_WorldTime)
    {
        if (nargs < 1) return 0;
        emit_expr(c, args[0]);
    }
    sb_put(&c->out, ")");
    return 1;
}
