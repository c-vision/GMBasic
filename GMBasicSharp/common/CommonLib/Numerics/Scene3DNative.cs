// FILE: CommonLib.Numerics.Scene3DNative.cs
// Ponte C# → C della facciata `gmb_scene_*` (motore 3D, dominio SCENE — renderer mesh).
//
// PERCHÉ. Lo stato della scena vive SOLO nel runtime C (`gmb_3d_cmd.c`): geometria accumulata,
// camera, target, statistiche dell'ultimo RENDER. IL, PCodeVM e VM/C non ne hanno una copia e non
// devono averla — duplicare l'accumulo o il disegno significherebbe due scene divergenti
// (AGENTS §0bis: una sola sorgente). Le gambe gestite chiamano quindi le STESSE funzioni delle
// gambe C tramite la libreria condivisa `libgmb_3d` (target CMake `gmb_3d`, che compila
// `gmb_3d_cmd.c` e il kernel `gmb_3d_frame.c`).
//
// CONVENZIONE. I comandi sono COMANDI: non hanno valore di ritorno leggibile dal BASIC (§1), ma
// il CODICE di ritorno della facciata non si scarta più: `Check` lo converte in un errore BASIC
// di runtime con il messaggio canonico del C (`gmb_3d_last_error`). È la stessa regola delle
// gambe C (C99Native: `gmb_scene_checked`; VM/C: controllo attorno al dispatch SCENE), così la
// suite negativa `tools/sh/check_scene_negatives.sh` vede lo stesso testo e lo stesso exit code
// (6) su tutte e quattro le gambe. Prima un argomento fuori range era un no-op silenzioso.
//
// Le letture (SCENE.VERTS|TRIS|DRAWN|CULLED|PIXELS|HASH|PIXEL|PICK) sono funzioni e ritornano un
// numero: non hanno errori di superficie.
//
// NESSUNA LIB, NESSUN RISULTATO. Se `libgmb_3d` non è caricabile si propaga l'eccezione del
// loader (DllNotFoundException): un'alternativa gestita sarebbe uno stub, vietato (§0bis).

using System;
using System.Reflection;
using System.Runtime.InteropServices;

namespace CommonLib;

public static class Scene3DNative
{
    private const string Lib = "gmb_3d";
    private const string FallbackError = "SCENE: comando fallito";

    /// <summary>
    /// Resolver per-assembly registrato PRIMA del primo DllImport. Senza, il PRIMO entry point
    /// usato (una lettura, `SCENE.VERTS()`) veniva risolto dal probing .NET — dyld trovava la
    /// copia in `~/.gmbasic/libs` — mentre dal primo comando in poi entra il resolver di
    /// <see cref="GmbBoot"/>, che preferisce l'artefatto di build più nuovo: DUE immagini di
    /// `libgmb_3d` nello stesso processo, quindi due stati SCENE (scritture in una, letture
    /// nell'altra → `v= 0` su IL/PCode). Qui si registra subito la mappatura unica del C
    /// (`gmb_lib_path_any`), così l'immagine è una sola qualunque entry point arrivi prima.
    /// <c>SetDllImportResolver</c> vale una volta per assembly: se un'altra classe di CommonLib
    /// l'ha già impostato, è lo stesso resolver e non c'è nulla da sovrascrivere.
    /// </summary>
    static Scene3DNative()
    {
        try { NativeLibrary.SetDllImportResolver(typeof(Scene3DNative).Assembly, Resolve); }
        catch (InvalidOperationException) { /* resolver già registrato per l'assembly */ }
    }

    private static IntPtr Resolve(string name, Assembly assembly, DllImportSearchPath? paths)
        => GmbBoot.ResolveDllImport(name);

    /// <summary>
    /// Errore di superficie SCENE → eccezione BASIC di runtime. Il testo è quello del runtime C:
    /// è la stessa stringa che C99Native e VM/C mettono in `[GMBASIC] ERROR`/`[VM ERROR]`, quindi
    /// il confronto cross-leg è sul messaggio core (l'harness normalizza i prefissi).
    /// </summary>
    private static void Check(long rc)
    {
        if (rc == 0) return;
        string msg = Marshal.PtrToStringUTF8(LastError()) ?? "";
        if (msg.Length == 0) msg = FallbackError;
        Fail(msg);
    }

    /// <summary>
    /// Errore BASIC con il testo del runtime C. Si solleva <c>BasicException</c> e non
    /// un'eccezione .NET generica: è il tipo che IL e PCode convertono nel LORO meccanismo
    /// (TRY/CATCH, ON ERROR) con lo stesso testo; una generica sfuggiva al TRY di PCode.
    /// </summary>
    [System.Diagnostics.CodeAnalysis.DoesNotReturn]
    private static void Fail(string msg) =>
        throw new Basic.BasicException(Basic.ErrorCode.InvalidParameter,
                                       Basic.SourcePosition.Unknown, msg);

    [DllImport(Lib, EntryPoint = "gmb_3d_last_error", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr LastError();

    // --- comandi (rc < 0 = errore del runtime: Check lo solleva) ------------------------------
    [DllImport(Lib, EntryPoint = "gmb_scene_reset", CallingConvention = CallingConvention.Cdecl)]
    private static extern long ResetRaw();
    public static long Reset() { var rc = ResetRaw(); Check(rc); return rc; }

    [DllImport(Lib, EntryPoint = "gmb_scene_view", CallingConvention = CallingConvention.Cdecl)]
    private static extern long ViewRaw(long w, long h, double fovDeg);
    public static long View(long w, long h, double fovDeg) { var rc = ViewRaw(w, h, fovDeg); Check(rc); return rc; }

    // SCENE VIEW x, y, w, h, fov: stesso target, ma PRESENT copia nel sotto-rettangolo
    // che parte da (x, y) della pagina 2D attiva (scissor ai bordi).
    // SCENE DEBUG 0..3: overlay diagnostico del rasterizzatore (wireframe, frustum,
    // normali). Stato nel modulo 3D, non nella gamba.
    [DllImport(Lib, EntryPoint = "gmb_scene_debug", CallingConvention = CallingConvention.Cdecl)]
    private static extern long DebugRaw(long mode);
    public static long Debug(long mode) { var rc = DebugRaw(mode); Check(rc); return rc; }

    // SCENE SHADOWS 0..2: ombre della luce direzionale (0 spento, 1 mappa dura,
    // 2 PCF 2×2). Stato nel modulo 3D, non nella gamba.
    [DllImport(Lib, EntryPoint = "gmb_scene_shadows", CallingConvention = CallingConvention.Cdecl)]
    private static extern long ShadowsRaw(long mode);
    public static long Shadows(long mode) { var rc = ShadowsRaw(mode); Check(rc); return rc; }

    // SCENE FX 0..3: post-effect sul frame (0 spento, 1 vignette, 2 FXAA-lite,
    // 3 entrambi). Stato nel modulo 3D, non nella gamba.
    [DllImport(Lib, EntryPoint = "gmb_scene_fx", CallingConvention = CallingConvention.Cdecl)]
    private static extern long FxRaw(long mode);
    public static long Fx(long mode) { var rc = FxRaw(mode); Check(rc); return rc; }

    // SCENE PARTICLE n, x, y, z, size, r, g, b: particella billboard nello slot
    // n (0..63). Stato della scena, azzerato da RESET/CLEAR.
    [DllImport(Lib, EntryPoint = "gmb_scene_particle", CallingConvention = CallingConvention.Cdecl)]
    private static extern long ParticleRaw(long n, double x, double y, double z, double size,
                                           double r, double g, double b);
    public static long Particle(long n, double x, double y, double z, double size,
                                double r, double g, double b)
    { var rc = ParticleRaw(n, x, y, z, size, r, g, b); Check(rc); return rc; }

    /// <summary>SCENE VIEW w, h, fov, far — far del tronco dichiarato (default 300).</summary>
    [DllImport(Lib, EntryPoint = "gmb_scene_view_far", CallingConvention = CallingConvention.Cdecl)]
    public static extern long ViewFar(long w, long h, double fovDeg, double farPlane);

    [DllImport(Lib, EntryPoint = "gmb_scene_view_at", CallingConvention = CallingConvention.Cdecl)]
    private static extern long ViewAtRaw(long x, long y, long w, long h, double fovDeg);
    public static long ViewAt(long x, long y, long w, long h, double fovDeg)
    { var rc = ViewAtRaw(x, y, w, h, fovDeg); Check(rc); return rc; }

    [DllImport(Lib, EntryPoint = "gmb_scene_target_close", CallingConvention = CallingConvention.Cdecl)]
    private static extern long CloseTargetRaw();
    /// <summary>Chiude il target di render (VIEW) senza toccare geometria/camera. Solo harness:
    /// riporta il processo allo stato di una gamba fresca.</summary>
    public static long CloseTarget() { var rc = CloseTargetRaw(); Check(rc); return rc; }

    [DllImport(Lib, EntryPoint = "gmb_scene_checker", CallingConvention = CallingConvention.Cdecl)]
    private static extern long TextureRaw(long cells);
    public static long Texture(long cells) { var rc = TextureRaw(cells); Check(rc); return rc; }

    // SCENE TEXTURE "file.png": texture da PNG (RGBA8, riga 0 in alto). Il decode e' quello
    // del runtime (`png_decode`), la texture si sostituisce solo se il file e' valido.
    [DllImport(Lib, EntryPoint = "gmb_scene_texture_file", CallingConvention = CallingConvention.Cdecl)]
    private static extern long TextureFileRaw([MarshalAs(UnmanagedType.LPUTF8Str)] string path);
    public static long TextureFile(string path) { var rc = TextureFileRaw(path); Check(rc); return rc; }

    // SCENE LOAD "file" [, o] (P8/M-MESH): modello OBJ / gmb-3d kind:"mesh" / GLB.
    // Il parsing, la validazione e l'accodamento (atomico) sono nel runtime C, uno solo
    // per le quattro gambe; qui c'e' solo l'ABI della facciata `gmb_scene_load*`.
    [DllImport(Lib, EntryPoint = "gmb_scene_load", CallingConvention = CallingConvention.Cdecl)]
    private static extern long LoadModelRaw([MarshalAs(UnmanagedType.LPUTF8Str)] string path);
    public static long LoadModel(string path) { var rc = LoadModelRaw(path); Check(rc); return rc; }

    [DllImport(Lib, EntryPoint = "gmb_scene_load_obj", CallingConvention = CallingConvention.Cdecl)]
    private static extern long LoadModelObjRaw([MarshalAs(UnmanagedType.LPUTF8Str)] string path, long o);
    public static long LoadModelObj(string path, long o) { var rc = LoadModelObjRaw(path, o); Check(rc); return rc; }

    [DllImport(Lib, EntryPoint = "gmb_scene_object", CallingConvention = CallingConvention.Cdecl)]
    private static extern long ObjectRaw(long r, long g, long b);
    public static long Object(long r, long g, long b) { var rc = ObjectRaw(r, g, b); Check(rc); return rc; }

    [DllImport(Lib, EntryPoint = "gmb_scene_vertex", CallingConvention = CallingConvention.Cdecl)]
    private static extern long VertexRaw(double x, double y, double z, double u, double v);
    public static long Vertex(double x, double y, double z, double u, double v)
    { var rc = VertexRaw(x, y, z, u, v); Check(rc); return rc; }

    [DllImport(Lib, EntryPoint = "gmb_scene_vertex_n", CallingConvention = CallingConvention.Cdecl)]
    private static extern long VertexNRaw(double x, double y, double z, double u, double v,
                                          double nx, double ny, double nz);
    public static long VertexN(double x, double y, double z, double u, double v,
                               double nx, double ny, double nz)
    { var rc = VertexNRaw(x, y, z, u, v, nx, ny, nz); Check(rc); return rc; }

    [DllImport(Lib, EntryPoint = "gmb_scene_quad", CallingConvention = CallingConvention.Cdecl)]
    private static extern long QuadRaw(long a, long b, long c, long d);
    public static long Quad(long a, long b, long c, long d) { var rc = QuadRaw(a, b, c, d); Check(rc); return rc; }

    // P8/M-LINE — SCENE LINE: segmento 3D con profondità, geometria dell'oggetto
    // (tinta e luce sue, trasformato dal suo OBJPOS). La forma con l'oggetto
    // esplicito non tocca l'oggetto corrente, come BOX a 7 argomenti.
    [DllImport(Lib, EntryPoint = "gmb_scene_line", CallingConvention = CallingConvention.Cdecl)]
    private static extern long LineRaw(double x1, double y1, double z1, double x2, double y2, double z2);
    public static long Line(double x1, double y1, double z1, double x2, double y2, double z2)
    { var rc = LineRaw(x1, y1, z1, x2, y2, z2); Check(rc); return rc; }

    [DllImport(Lib, EntryPoint = "gmb_scene_line_o", CallingConvention = CallingConvention.Cdecl)]
    private static extern long LineORaw(long o, double x1, double y1, double z1,
                                        double x2, double y2, double z2);
    public static long LineO(long o, double x1, double y1, double z1, double x2, double y2, double z2)
    { var rc = LineORaw(o, x1, y1, z1, x2, y2, z2); Check(rc); return rc; }

    [DllImport(Lib, EntryPoint = "gmb_scene_box", CallingConvention = CallingConvention.Cdecl)]
    private static extern long BoxRaw(double x0, double y0, double z0, double x1, double y1, double z1);
    public static long Box(double x0, double y0, double z0, double x1, double y1, double z1)
    { var rc = BoxRaw(x0, y0, z0, x1, y1, z1); Check(rc); return rc; }

    [DllImport(Lib, EntryPoint = "gmb_scene_objpos", CallingConvention = CallingConvention.Cdecl)]
    private static extern long ObjPosRaw(double x, double y, double z, double yawDeg);
    public static long ObjPos(double x, double y, double z, double yawDeg)
    { var rc = ObjPosRaw(x, y, z, yawDeg); Check(rc); return rc; }

    // SCENE v2 — indirizzamento per oggetto (piano §4.2). `o` è 1..nobj, l'ordine di
    // dichiarazione; un id inesistente è E_ARG col messaggio canonico del C (Check lo alza).
    [DllImport(Lib, EntryPoint = "gmb_scene_clear", CallingConvention = CallingConvention.Cdecl)]
    private static extern long ClearGeometryRaw();
    public static long ClearGeometry() { var rc = ClearGeometryRaw(); Check(rc); return rc; }

    [DllImport(Lib, EntryPoint = "gmb_scene_face", CallingConvention = CallingConvention.Cdecl)]
    private static extern long FaceRaw(long o, long a, long b, long c);
    public static long Face(long o, long a, long b, long c) { var rc = FaceRaw(o, a, b, c); Check(rc); return rc; }

    [DllImport(Lib, EntryPoint = "gmb_scene_objpos_o", CallingConvention = CallingConvention.Cdecl)]
    private static extern long ObjPosORaw(long o, double x, double y, double z, double yawDeg);
    public static long ObjPosO(long o, double x, double y, double z, double yawDeg)
    { var rc = ObjPosORaw(o, x, y, z, yawDeg); Check(rc); return rc; }

    [DllImport(Lib, EntryPoint = "gmb_scene_obj_show", CallingConvention = CallingConvention.Cdecl)]
    private static extern long ObjShowRaw(long o, long on);
    public static long ObjShow(long o, long on) { var rc = ObjShowRaw(o, on); Check(rc); return rc; }

    [DllImport(Lib, EntryPoint = "gmb_scene_obj_light", CallingConvention = CallingConvention.Cdecl)]
    private static extern long ObjLightRaw(long o, long level);
    public static long ObjLight(long o, long level) { var rc = ObjLightRaw(o, level); Check(rc); return rc; }

    // ── SCENE v2, superficie residua (2026-12-01) ───────────────────────────────────────
    // Texture con handle: slot 1..8, sorgente scacchiera o PNG (la decodifica è una sola,
    // nel runtime). Caricare uno slot lo rende corrente, perché la scena ne disegna una.
    [DllImport(Lib, EntryPoint = "gmb_scene_texture_slot", CallingConvention = CallingConvention.Cdecl)]
    private static extern long TextureSlotRaw(long n, long cells);
    public static long TextureSlot(long n, long cells) { var rc = TextureSlotRaw(n, cells); Check(rc); return rc; }

    [DllImport(Lib, EntryPoint = "gmb_scene_texture_slot_file", CallingConvention = CallingConvention.Cdecl)]
    private static extern long TextureSlotFileRaw(long n, [MarshalAs(UnmanagedType.LPUTF8Str)] string path);
    public static long TextureSlotFile(long n, string path) { var rc = TextureSlotFileRaw(n, path); Check(rc); return rc; }

    // Forme a oggetto esplicito della geometria: non cambiano l'oggetto corrente, tranne
    // OBJECT, che serve a sceglierlo.
    [DllImport(Lib, EntryPoint = "gmb_scene_object_sel", CallingConvention = CallingConvention.Cdecl)]
    private static extern long ObjectSelRaw(long o);
    public static long ObjectSel(long o) { var rc = ObjectSelRaw(o); Check(rc); return rc; }

    [DllImport(Lib, EntryPoint = "gmb_scene_object_flags_sel", CallingConvention = CallingConvention.Cdecl)]
    private static extern long ObjectFlagsSelRaw(long o, long flags);
    public static long ObjectFlagsSel(long o, long flags) { var rc = ObjectFlagsSelRaw(o, flags); Check(rc); return rc; }

    [DllImport(Lib, EntryPoint = "gmb_scene_vertex_o", CallingConvention = CallingConvention.Cdecl)]
    private static extern long VertexORaw(long o, double x, double y, double z, double u, double v);
    public static long VertexO(long o, double x, double y, double z, double u, double v)
    { var rc = VertexORaw(o, x, y, z, u, v); Check(rc); return rc; }

    [DllImport(Lib, EntryPoint = "gmb_scene_vertex_no", CallingConvention = CallingConvention.Cdecl)]
    private static extern long VertexNORaw(long o, double x, double y, double z, double u, double v,
                                           double nx, double ny, double nz);
    public static long VertexNO(long o, double x, double y, double z, double u, double v,
                                double nx, double ny, double nz)
    { var rc = VertexNORaw(o, x, y, z, u, v, nx, ny, nz); Check(rc); return rc; }

    [DllImport(Lib, EntryPoint = "gmb_scene_box_o", CallingConvention = CallingConvention.Cdecl)]
    private static extern long BoxORaw(long o, double x0, double y0, double z0,
                                       double x1, double y1, double z1);
    public static long BoxO(long o, double x0, double y0, double z0, double x1, double y1, double z1)
    { var rc = BoxORaw(o, x0, y0, z0, x1, y1, z1); Check(rc); return rc; }

    // Verbi per-thing: POS, TEX, OFF, LIGHT, TRANS, MOVE su un billboard dichiarato.
    [DllImport(Lib, EntryPoint = "gmb_scene_thing_pos", CallingConvention = CallingConvention.Cdecl)]
    private static extern long ThingPosRaw(long n, double x, double y, double z);
    public static long ThingPos(long n, double x, double y, double z)
    { var rc = ThingPosRaw(n, x, y, z); Check(rc); return rc; }

    [DllImport(Lib, EntryPoint = "gmb_scene_thing_tex", CallingConvention = CallingConvention.Cdecl)]
    private static extern long ThingTexRaw(long n, long tex);
    public static long ThingTex(long n, long tex) { var rc = ThingTexRaw(n, tex); Check(rc); return rc; }

    [DllImport(Lib, EntryPoint = "gmb_scene_thing_off", CallingConvention = CallingConvention.Cdecl)]
    private static extern long ThingOffRaw(long n, double uo, double vo);
    public static long ThingOff(long n, double uo, double vo) { var rc = ThingOffRaw(n, uo, vo); Check(rc); return rc; }

    [DllImport(Lib, EntryPoint = "gmb_scene_thing_light", CallingConvention = CallingConvention.Cdecl)]
    private static extern long ThingLightRaw(long n, long level);
    public static long ThingLight(long n, long level) { var rc = ThingLightRaw(n, level); Check(rc); return rc; }

    [DllImport(Lib, EntryPoint = "gmb_scene_thing_trans", CallingConvention = CallingConvention.Cdecl)]
    private static extern long ThingTransRaw(long n, long on);
    public static long ThingTrans(long n, long on) { var rc = ThingTransRaw(n, on); Check(rc); return rc; }

    [DllImport(Lib, EntryPoint = "gmb_scene_thing_move", CallingConvention = CallingConvention.Cdecl)]
    private static extern long ThingMoveRaw(long n, double dx, double dy, double dz);
    public static long ThingMove(long n, double dx, double dy, double dz)
    { var rc = ThingMoveRaw(n, dx, dy, dz); Check(rc); return rc; }

    [DllImport(Lib, EntryPoint = "gmb_scene_camera", CallingConvention = CallingConvention.Cdecl)]
    private static extern long CameraRaw(double x, double y, double z, double yawDeg, double pitchDeg);
    public static long Camera(double x, double y, double z, double yawDeg, double pitchDeg)
    { var rc = CameraRaw(x, y, z, yawDeg, pitchDeg); Check(rc); return rc; }

    // SCENE CAMERA x, y, z, yaw, pitch, roll: tilt vero (M-TILT).
    [DllImport(Lib, EntryPoint = "gmb_scene_camera_roll", CallingConvention = CallingConvention.Cdecl)]
    private static extern long CameraRollRaw(double x, double y, double z, double yawDeg, double pitchDeg,
                                             double rollDeg);
    public static long CameraRoll(double x, double y, double z, double yawDeg, double pitchDeg, double rollDeg)
    { var rc = CameraRollRaw(x, y, z, yawDeg, pitchDeg, rollDeg); Check(rc); return rc; }

    // SCENE LIGHT dx, dy, dz, livello: luce direzionale per faccia (normale calcolata nel
    // runtime C, in aritmetica intera dopo la quantizzazione del coseno).
    [DllImport(Lib, EntryPoint = "gmb_scene_light", CallingConvention = CallingConvention.Cdecl)]
    private static extern long LightRaw(double dx, double dy, double dz, long level);
    public static long Light(double dx, double dy, double dz, long level)
    { var rc = LightRaw(dx, dy, dz, level); Check(rc); return rc; }

    // SCENE LIGHT dx, dy, dz, livello, r, g, b: direzionale colorata (M-LIGHT-COLOR).
    [DllImport(Lib, EntryPoint = "gmb_scene_light_color", CallingConvention = CallingConvention.Cdecl)]
    private static extern long LightColorRaw(double dx, double dy, double dz, long level,
                                             double r, double g, double b);
    public static long LightColor(double dx, double dy, double dz, long level,
                                  double r, double g, double b)
    { var rc = LightColorRaw(dx, dy, dz, level, r, g, b); Check(rc); return rc; }

    // Flag di materiale: espongono bilinear/masked/two_sided già presenti nel kernel.
    [DllImport(Lib, EntryPoint = "gmb_scene_smooth", CallingConvention = CallingConvention.Cdecl)]
    private static extern long SmoothRaw(long on);
    public static long Smooth(long on) { var rc = SmoothRaw(on); Check(rc); return rc; }

    // SSAA 2x della scena (spento di default): il render disegna in un target doppio
    // e lo risolve; PIXEL/SAVE/PRESENT restano sul target logico.
    [DllImport(Lib, EntryPoint = "gmb_scene_aa", CallingConvention = CallingConvention.Cdecl)]
    private static extern long AaRaw(long on);
    public static long Aa(long on) { var rc = AaRaw(on); Check(rc); return rc; }

    // SCENE PICK on|off: buffer di id per pixel, additivo e spento di default. Con
    // il pick spento nessuna allocazione e nessuna scrittura: byte di sempre.
    [DllImport(Lib, EntryPoint = "gmb_scene_pick_enable", CallingConvention = CallingConvention.Cdecl)]
    private static extern long PickEnableRaw(long on);
    public static long PickEnable(long on) { var rc = PickEnableRaw(on); Check(rc); return rc; }

    [DllImport(Lib, EntryPoint = "gmb_scene_alpha", CallingConvention = CallingConvention.Cdecl)]
    private static extern long AlphaRaw(long on);
    public static long Alpha(long on) { var rc = AlphaRaw(on); Check(rc); return rc; }

    // ── P4: lampade, fog, FAR, cielo, colormap, thing ───────────────────────────────────────
    // Ogni voce è la facciata C omonima: il kernel resta l'unica implementazione (§0bis).
    [DllImport(Lib, EntryPoint = "gmb_scene_lamp", CallingConvention = CallingConvention.Cdecl)]
    private static extern long LampRaw(long n, double x, double y, double z, double radius, double amount);
    public static long Lamp(long n, double x, double y, double z, double radius, double amount)
    { var rc = LampRaw(n, x, y, z, radius, amount); Check(rc); return rc; }

    [DllImport(Lib, EntryPoint = "gmb_scene_lamp_spot", CallingConvention = CallingConvention.Cdecl)]
    private static extern long LampSpotRaw(long n, double x, double y, double z, double radius,
                                           double amount, double dx, double dy, double dz, double angle);
    public static long LampSpot(long n, double x, double y, double z, double radius,
                                double amount, double dx, double dy, double dz, double angle)
    { var rc = LampSpotRaw(n, x, y, z, radius, amount, dx, dy, dz, angle); Check(rc); return rc; }

    [DllImport(Lib, EntryPoint = "gmb_scene_fog", CallingConvention = CallingConvention.Cdecl)]
    private static extern long FogRaw(double d);
    public static long Fog(double d) { var rc = FogRaw(d); Check(rc); return rc; }

    [DllImport(Lib, EntryPoint = "gmb_scene_fog_color", CallingConvention = CallingConvention.Cdecl)]
    private static extern long FogColorRaw(double d, double r, double g, double b);
    public static long FogColor(double d, double r, double g, double b)
    { var rc = FogColorRaw(d, r, g, b); Check(rc); return rc; }

    [DllImport(Lib, EntryPoint = "gmb_scene_far", CallingConvention = CallingConvention.Cdecl)]
    private static extern long FarRaw(double d);
    public static long Far(double d) { var rc = FarRaw(d); Check(rc); return rc; }

    [DllImport(Lib, EntryPoint = "gmb_scene_sky", CallingConvention = CallingConvention.Cdecl)]
    private static extern long SkyRaw(double repeat, double shift);
    public static long Sky(double repeat, double shift) { var rc = SkyRaw(repeat, shift); Check(rc); return rc; }

    [DllImport(Lib, EntryPoint = "gmb_scene_colormap", CallingConvention = CallingConvention.Cdecl)]
    private static extern long ColorMapRaw();
    public static long ColorMap() { var rc = ColorMapRaw(); Check(rc); return rc; }

    [DllImport(Lib, EntryPoint = "gmb_scene_thing", CallingConvention = CallingConvention.Cdecl)]
    private static extern long ThingRaw(long n, double x, double y, double z, double w, double h);
    public static long Thing(long n, double x, double y, double z, double w, double h)
    { var rc = ThingRaw(n, x, y, z, w, h); Check(rc); return rc; }

    [DllImport(Lib, EntryPoint = "gmb_scene_object_flags", CallingConvention = CallingConvention.Cdecl)]
    private static extern long ObjectFlagsRaw(long r, long g, long b, long flags, long light);
    public static long ObjectFlags(long r, long g, long b, long flags, long light)
    { var rc = ObjectFlagsRaw(r, g, b, flags, light); Check(rc); return rc; }

    [DllImport(Lib, EntryPoint = "gmb_scene_twosided", CallingConvention = CallingConvention.Cdecl)]
    private static extern long TwoSidedRaw(long on);
    public static long TwoSided(long on) { var rc = TwoSidedRaw(on); Check(rc); return rc; }

    // SCENE KEY o, t, x, y, z, yaw, pitch, roll — chiave TRS dell'oggetto (P5/M-KEY).
    // RENDER campiona le piste al tempo di scena: la trasformazione finisce nell'oggetto.
    [DllImport(Lib, EntryPoint = "gmb_scene_key", CallingConvention = CallingConvention.Cdecl)]
    private static extern long KeyRaw(long o, double t, double x, double y, double z,
                                     double yaw, double pitch, double roll);
    public static long Key(long o, double t, double x, double y, double z,
                          double yaw, double pitch, double roll)
    { var rc = KeyRaw(o, t, x, y, z, yaw, pitch, roll); Check(rc); return rc; }

    [DllImport(Lib, EntryPoint = "gmb_scene_time", CallingConvention = CallingConvention.Cdecl)]
    private static extern long SceneTimeRaw(double t);
    public static long SceneTime(double t) { var rc = SceneTimeRaw(t); Check(rc); return rc; }

    // SCENE LOD o, dist, mesh — livello di dettaglio dell'oggetto (P5/M-LOD): oltre
    // `dist` RENDER disegna la geometria di `mesh` con trasformazione e tinta di `o`.
    [DllImport(Lib, EntryPoint = "gmb_scene_lod", CallingConvention = CallingConvention.Cdecl)]
    private static extern long LodRaw(long o, double dist, long mesh);
    public static long Lod(long o, double dist, long mesh)
    { var rc = LodRaw(o, dist, mesh); Check(rc); return rc; }

    // SCENE INSTANCE o, src — instancing per materiale (P5/M-INST): geometria e
    // materiale di `src`, trasformazione e tinta di `o`.
    [DllImport(Lib, EntryPoint = "gmb_scene_instance", CallingConvention = CallingConvention.Cdecl)]
    private static extern long InstanceRaw(long o, long src);
    public static long Instance(long o, long src)
    { var rc = InstanceRaw(o, src); Check(rc); return rc; }

    // SCENE BONES / POSEBONE / WEIGHT — skinning a 64 ossa (P5/M-SKIN): scheletro,
    // posa di un osso nello spazio dell'oggetto e legatura vertice-osso con peso.
    [DllImport(Lib, EntryPoint = "gmb_scene_bones", CallingConvention = CallingConvention.Cdecl)]
    private static extern long BonesRaw(long n);
    public static long Bones(long n) { var rc = BonesRaw(n); Check(rc); return rc; }

    [DllImport(Lib, EntryPoint = "gmb_scene_posebone", CallingConvention = CallingConvention.Cdecl)]
    private static extern long PoseBoneRaw(long b, double x, double y, double z, double yaw);
    public static long PoseBone(long b, double x, double y, double z, double yaw)
    { var rc = PoseBoneRaw(b, x, y, z, yaw); Check(rc); return rc; }

    [DllImport(Lib, EntryPoint = "gmb_scene_posebone_trs", CallingConvention = CallingConvention.Cdecl)]
    private static extern long PoseBoneTrsRaw(long b, double x, double y, double z,
                                             double yaw, double pitch, double roll);
    public static long PoseBoneTrs(long b, double x, double y, double z,
                                   double yaw, double pitch, double roll)
    { var rc = PoseBoneTrsRaw(b, x, y, z, yaw, pitch, roll); Check(rc); return rc; }

    [DllImport(Lib, EntryPoint = "gmb_scene_weight", CallingConvention = CallingConvention.Cdecl)]
    private static extern long WeightRaw(long o, long v, long bone, double w);
    public static long Weight(long o, long v, long bone, double w)
    { var rc = WeightRaw(o, v, bone, w); Check(rc); return rc; }

    // SCENE SOUND n, freq, dur, x, y, z, dist, vol — audio posizionale (P6/M-SND):
    // il listener è la camera, gain e pan si applicano al PCM sintetizzato.
    [DllImport(Lib, EntryPoint = "gmb_scene_sound", CallingConvention = CallingConvention.Cdecl)]
    private static extern long SoundRaw(long n, double freq, double dur, double x, double y,
                                        double z, double dist, double vol);
    public static long Sound(long n, double freq, double dur, double x, double y,
                             double z, double dist, double vol)
    { var rc = SoundRaw(n, freq, dur, x, y, z, dist, vol); Check(rc); return rc; }

    // SOUNDGAIN(n) / SOUNDPAN(n): gain 0..1 e pan −1..1 della sorgente, aggiornati
    // dall'ultimo RENDER. Sono letture con sentinelle (−1 / −2 per slot vuoto):
    // niente `Check`, che le trasformerebbe in errori di superficie.
    [DllImport(Lib, EntryPoint = "gmb_scene_sound_gain", CallingConvention = CallingConvention.Cdecl)]
    public static extern double SoundGain(long n);
    [DllImport(Lib, EntryPoint = "gmb_scene_sound_pan", CallingConvention = CallingConvention.Cdecl)]
    public static extern double SoundPan(long n);

    // SCENE ANIM — chiave dell'osso al tempo di scena (P5/M-SKIN-KEY): le piste si
    // ordinano da sole e RENDER le campiona su SCENE TIME.
    [DllImport(Lib, EntryPoint = "gmb_scene_anim", CallingConvention = CallingConvention.Cdecl)]
    private static extern long AnimRaw(long b, double t, double x, double y, double z, double yaw);
    public static long Anim(long b, double t, double x, double y, double z, double yaw)
    { var rc = AnimRaw(b, t, x, y, z, yaw); Check(rc); return rc; }

    [DllImport(Lib, EntryPoint = "gmb_scene_anim_trs", CallingConvention = CallingConvention.Cdecl)]
    private static extern long AnimTrsRaw(long b, double t, double x, double y, double z,
                                          double yaw, double pitch, double roll);
    public static long AnimTrs(long b, double t, double x, double y, double z,
                               double yaw, double pitch, double roll)
    { var rc = AnimTrsRaw(b, t, x, y, z, yaw, pitch, roll); Check(rc); return rc; }

    // SCENE PRESENT, lato 3D: guardia GPM e frame corrente. La COPIA nella pagina vive in
    // `gmb_gfx` (`gmb_gfx_present_argb`), perché le pagine 2D appartengono a quel modulo:
    // qui e lì c'è una copia ciascuno del runtime, quindi si passa il puntatore del frame.
    [DllImport(Lib, EntryPoint = "gmb_scene_present_check", CallingConvention = CallingConvention.Cdecl)]
    private static extern long PresentCheckRaw();

    // Seconda metà di PRESENT dopo la copia riuscita: chiude il frame per
    // `SCENE.STATS("renders")` (il modulo 3D non può saperlo da solo, la copia è qui).
    [DllImport(Lib, EntryPoint = "gmb_scene_present_done", CallingConvention = CallingConvention.Cdecl)]
    private static extern void PresentDoneRaw();

    [DllImport(Lib, EntryPoint = "gmb_scene_frame", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr SceneFrame(ref long w, ref long h);

    [DllImport("gmb_gfx", EntryPoint = "gmb_gfx_present_argb", CallingConvention = CallingConvention.Cdecl)]
    private static extern int GfxPresentArgb(IntPtr src, int w, int h);

    [DllImport("gmb_gfx", EntryPoint = "gmb_gfx_present_argb_at", CallingConvention = CallingConvention.Cdecl)]
    private static extern int GfxPresentArgbAt(IntPtr src, int w, int h, int dx, int dy);

    // L'origine (x, y) la possiede il modulo 3D: qui si legge, non si duplica.
    [DllImport(Lib, EntryPoint = "gmb_scene_view_origin", CallingConvention = CallingConvention.Cdecl)]
    private static extern void ViewOriginRaw(out int x, out int y);

    /// <summary>
    /// `SCENE PRESENT`: target 3D → pagina 2D corrente. Gira dentro il task GPM che esegue
    /// il comando (GPM = unico esecutore di BASIC, §0ter); non tocca SDL, che resta al pump
    /// del main thread. Ritorna 0 quando il frame è stato copiato, negativo altrimenti.
    /// </summary>
    public static long Present()
    {
        var rc = PresentCheckRaw();
        if (rc != 0) { Check(rc); return rc; }
        long w = 0, h = 0;
        IntPtr px = SceneFrame(ref w, ref h);
        if (px == IntPtr.Zero || w <= 0 || h <= 0) Fail("SCENE PRESENT: nessun frame (manca VIEW o RENDER)");
        ViewOriginRaw(out int dx, out int dy);
        if (GfxPresentArgbAt(px, (int)w, (int)h, dx, dy) < 0)
            Fail("SCENE PRESENT: nessuna pagina 2D attiva (SCREEN o CANVAS USE prima)");
        PresentDoneRaw();
        return 0;
    }

    [DllImport(Lib, EntryPoint = "gmb_scene_render", CallingConvention = CallingConvention.Cdecl)]
    private static extern long RenderRaw();
    public static long Render() { var rc = RenderRaw(); Check(rc); return rc; }

    [DllImport(Lib, EntryPoint = "gmb_scene_save", CallingConvention = CallingConvention.Cdecl)]
    private static extern long SaveRaw([MarshalAs(UnmanagedType.LPUTF8Str)] string path);
    public static long Save(string path) { var rc = SaveRaw(path); Check(rc); return rc; }

    // --- letture (funzioni: ritornano un valore) ------------------------------------------
    [DllImport(Lib, EntryPoint = "gmb_scene_verts", CallingConvention = CallingConvention.Cdecl)]
    public static extern long Verts();

    [DllImport(Lib, EntryPoint = "gmb_scene_tris", CallingConvention = CallingConvention.Cdecl)]
    public static extern long Tris();

    [DllImport(Lib, EntryPoint = "gmb_scene_drawn", CallingConvention = CallingConvention.Cdecl)]
    public static extern long Drawn();

    [DllImport(Lib, EntryPoint = "gmb_scene_culled", CallingConvention = CallingConvention.Cdecl)]
    public static extern long Culled();

    [DllImport(Lib, EntryPoint = "gmb_scene_pixels", CallingConvention = CallingConvention.Cdecl)]
    public static extern long Pixels();

    [DllImport(Lib, EntryPoint = "gmb_scene_hash", CallingConvention = CallingConvention.Cdecl)]
    public static extern long Hash();

    [DllImport(Lib, EntryPoint = "gmb_scene_pixel", CallingConvention = CallingConvention.Cdecl)]
    public static extern long Pixel(long x, long y);

    // SCENE.STATS(nome$): una misura della scena per nome (M-STATS).
    [DllImport(Lib, EntryPoint = "gmb_scene_stats", CallingConvention = CallingConvention.Cdecl)]
    public static extern double Stats([MarshalAs(UnmanagedType.LPUTF8Str)] string name);

    // ── P5: superficie interattiva (specifica §3.3) ─────────────────────────────────────────
    // Corpo, movimento, quote e zone vivono solo nel runtime C (gmb_3d_scene_actor.c):
    // qui si inoltra, come per gli altri verbi SCENE (§0bis).
    [DllImport(Lib, EntryPoint = "gmb_scene_player", CallingConvention = CallingConvention.Cdecl)]
    private static extern long PlayerRaw(double radius, double height, double eye, double step);
    public static long Player(double radius, double height, double eye, double step)
    { var rc = PlayerRaw(radius, height, eye, step); Check(rc); return rc; }

    [DllImport(Lib, EntryPoint = "gmb_scene_move", CallingConvention = CallingConvention.Cdecl)]
    private static extern long MoveRaw(double forward, double right);
    public static long Move(double forward, double right)
    { var rc = MoveRaw(forward, right); Check(rc); return rc; }

    [DllImport(Lib, EntryPoint = "gmb_scene_turn", CallingConvention = CallingConvention.Cdecl)]
    private static extern long TurnRaw(double dYaw, double dPitch);
    public static long Turn(double dYaw, double dPitch)
    { var rc = TurnRaw(dYaw, dPitch); Check(rc); return rc; }

    [DllImport(Lib, EntryPoint = "gmb_scene_lift", CallingConvention = CallingConvention.Cdecl)]
    private static extern long LiftRaw(double dy);
    public static long Lift(double dy) { var rc = LiftRaw(dy); Check(rc); return rc; }

    // SCENE ZONE id, x1, y1, x2, y2, z1, z2 [, tag]: tag NULL quando assente.
    [DllImport(Lib, EntryPoint = "gmb_scene_zone", CallingConvention = CallingConvention.Cdecl)]
    private static extern long ZoneRaw(long id, double x1, double y1, double x2, double y2,
                                       double z1, double z2, [MarshalAs(UnmanagedType.LPUTF8Str)] string? tag);
    public static long Zone(long id, double x1, double y1, double x2, double y2,
                            double z1, double z2, string? tag)
    { var rc = ZoneRaw(id, x1, y1, x2, y2, z1, z2, tag); Check(rc); return rc; }

    // Letture: camera (X/Y/Z = occhio), corpo (EYE, HIT), quote e zone.
    [DllImport(Lib, EntryPoint = "gmb_scene_x", CallingConvention = CallingConvention.Cdecl)]
    public static extern double X();
    [DllImport(Lib, EntryPoint = "gmb_scene_y", CallingConvention = CallingConvention.Cdecl)]
    public static extern double Y();
    [DllImport(Lib, EntryPoint = "gmb_scene_z", CallingConvention = CallingConvention.Cdecl)]
    public static extern double Z();
    [DllImport(Lib, EntryPoint = "gmb_scene_eye", CallingConvention = CallingConvention.Cdecl)]
    public static extern double Eye();
    [DllImport(Lib, EntryPoint = "gmb_scene_yaw", CallingConvention = CallingConvention.Cdecl)]
    public static extern double Yaw();
    [DllImport(Lib, EntryPoint = "gmb_scene_pitch", CallingConvention = CallingConvention.Cdecl)]
    public static extern double Pitch();
    [DllImport(Lib, EntryPoint = "gmb_scene_hit", CallingConvention = CallingConvention.Cdecl)]
    public static extern double Hit();

    [DllImport(Lib, EntryPoint = "gmb_scene_floor_at", CallingConvention = CallingConvention.Cdecl)]
    public static extern double FloorAt(double x, double y, double z);
    [DllImport(Lib, EntryPoint = "gmb_scene_ceil_at", CallingConvention = CallingConvention.Cdecl)]
    public static extern double CeilAt(double x, double y, double z);
    [DllImport(Lib, EntryPoint = "gmb_scene_zone_at", CallingConvention = CallingConvention.Cdecl)]
    public static extern long ZoneAt(double x, double y, double z);

    [DllImport(Lib, EntryPoint = "gmb_scene_zonetag_text", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr ZoneTagRaw(long id);
    public static string ZoneTag(long id)
    {
        var p = ZoneTagRaw(id);
        return p == IntPtr.Zero ? "" : (Marshal.PtrToStringUTF8(p) ?? "");
    }

    // PICK(x, y): id dell'oggetto nel pixel dal buffer di SCENE PICK.
    [DllImport(Lib, EntryPoint = "gmb_scene_pick", CallingConvention = CallingConvention.Cdecl)]
    public static extern long Pick(long x, long y);

    // ── P5/M-RAYS: raggi della scena (gmb_3d_ray.c) ──────────────────────────────────────
    // SHOOT/USE/SEES agiscono e tornano un numero; SHOT* leggono l'ultimo colpo.
    // SHOOT/USE tornano l'ID del colpo (−1 = niente), non un codice: `Check`
    // qui non si usa, altrimenti il −1 diventerebbe un errore di superficie.
    // Gli argomenti fuori scala restano errori e arrivano come eccezione C
    // (stessa semantica della gamba C, dove il rc si controlla in `gmb_scene_checked`).
    [DllImport(Lib, EntryPoint = "gmb_scene_shoot", CallingConvention = CallingConvention.Cdecl)]
    public static extern long Shoot(double range);

    [DllImport(Lib, EntryPoint = "gmb_scene_use", CallingConvention = CallingConvention.Cdecl)]
    public static extern long Use(double reach);

    [DllImport(Lib, EntryPoint = "gmb_scene_sees", CallingConvention = CallingConvention.Cdecl)]
    public static extern long Sees(long thing);

    [DllImport(Lib, EntryPoint = "gmb_scene_shotkind", CallingConvention = CallingConvention.Cdecl)]
    public static extern double ShotKind();
    [DllImport(Lib, EntryPoint = "gmb_scene_shotobj", CallingConvention = CallingConvention.Cdecl)]
    public static extern double ShotObj();
    [DllImport(Lib, EntryPoint = "gmb_scene_shotdist", CallingConvention = CallingConvention.Cdecl)]
    public static extern double ShotDist();
    [DllImport(Lib, EntryPoint = "gmb_scene_shotx", CallingConvention = CallingConvention.Cdecl)]
    public static extern double ShotX();
    [DllImport(Lib, EntryPoint = "gmb_scene_shoty", CallingConvention = CallingConvention.Cdecl)]
    public static extern double ShotY();
    [DllImport(Lib, EntryPoint = "gmb_scene_shotz", CallingConvention = CallingConvention.Cdecl)]
    public static extern double ShotZ();

    // ── P10: terreno georeferenziato (gmb_3d_terrain.c) ─────────────────────────────────
    // Il campo di altezza, l'ancora ENU e i tile: stessa facciata delle gambe C, quindi one
    // sola fonte di stato (§0bis). Le letture non hanno errori di superficie.
    [DllImport(Lib, EntryPoint = "gmb_scene_terrain_reset", CallingConvention = CallingConvention.Cdecl)]
    private static extern long TerrainResetRaw();
    public static long TerrainReset() { var rc = TerrainResetRaw(); Check(rc); return rc; }

    [DllImport(Lib, EntryPoint = "gmb_scene_terrain_grid", CallingConvention = CallingConvention.Cdecl)]
    private static extern long TerrainGridRaw(long n, double minLon, double minLat, double maxLon, double maxLat);
    public static long TerrainGrid(long n, double minLon, double minLat, double maxLon, double maxLat)
    { var rc = TerrainGridRaw(n, minLon, minLat, maxLon, maxLat); Check(rc); return rc; }

    [DllImport(Lib, EntryPoint = "gmb_scene_terrain_node", CallingConvention = CallingConvention.Cdecl)]
    private static extern long TerrainNodeRaw(long i, long j, double z);
    public static long TerrainNode(long i, long j, double z)
    { var rc = TerrainNodeRaw(i, j, z); Check(rc); return rc; }

    [DllImport(Lib, EntryPoint = "gmb_scene_terrain_origin", CallingConvention = CallingConvention.Cdecl)]
    private static extern long TerrainOriginRaw(double lon, double lat, double h);
    public static long TerrainOrigin(double lon, double lat, double h)
    { var rc = TerrainOriginRaw(lon, lat, h); Check(rc); return rc; }

    [DllImport(Lib, EntryPoint = "gmb_scene_terrain_tile", CallingConvention = CallingConvention.Cdecl)]
    private static extern long TerrainTileRaw(long lod, long x, long y);
    public static long TerrainTile(long lod, long x, long y)
    { var rc = TerrainTileRaw(lod, x, y); Check(rc); return rc; }

    // P10.3 — selezione LOD e residenza automatica: errore a schermo in pixel,
    // tetto dei tile e ricalcolo sulla camera corrente (RENDER lo fa da sé).
    [DllImport(Lib, EntryPoint = "gmb_scene_terrain_sse", CallingConvention = CallingConvention.Cdecl)]
    private static extern long TerrainSseRaw(double pixels);
    public static long TerrainSse(double pixels) { var rc = TerrainSseRaw(pixels); Check(rc); return rc; }

    [DllImport(Lib, EntryPoint = "gmb_scene_terrain_resident", CallingConvention = CallingConvention.Cdecl)]
    private static extern long TerrainResidentRaw(long n);
    public static long TerrainResident(long n) { var rc = TerrainResidentRaw(n); Check(rc); return rc; }

    [DllImport(Lib, EntryPoint = "gmb_scene_terrain_update", CallingConvention = CallingConvention.Cdecl)]
    private static extern long TerrainUpdateRaw();
    public static long TerrainUpdate() { var rc = TerrainUpdateRaw(); Check(rc); return rc; }

    // P10.4 — morphing quantizzato e skirts di bordo.
    [DllImport(Lib, EntryPoint = "gmb_scene_terrain_morph", CallingConvention = CallingConvention.Cdecl)]
    private static extern long TerrainMorphRaw(long on);
    public static long TerrainMorph(long on) { var rc = TerrainMorphRaw(on); Check(rc); return rc; }

    [DllImport(Lib, EntryPoint = "gmb_scene_terrain_morphfactor", CallingConvention = CallingConvention.Cdecl)]
    private static extern long TerrainMorphFactorRaw(double t);
    public static long TerrainMorphFactor(double t)
    { var rc = TerrainMorphFactorRaw(t); Check(rc); return rc; }

    [DllImport(Lib, EntryPoint = "gmb_scene_terrain_skirt", CallingConvention = CallingConvention.Cdecl)]
    private static extern long TerrainSkirtRaw(double meters);
    public static long TerrainSkirt(double meters) { var rc = TerrainSkirtRaw(meters); Check(rc); return rc; }

    // P10.5/P10.6 — sorgenti MBTiles/TMS/XYZ e cache su disco. Il lettore, la decodifica
    // e la cache stanno nel runtime C (una sola implementazione per le quattro gambe):
    // qui c'è solo l'ABI della facciata `gmb_scene_terrain_*`.
    [DllImport(Lib, EntryPoint = "gmb_scene_terrain_source", CallingConvention = CallingConvention.Cdecl)]
    private static extern long TerrainSourceRaw([MarshalAs(UnmanagedType.LPUTF8Str)] string kind,
                                               [MarshalAs(UnmanagedType.LPUTF8Str)] string path);
    public static long TerrainSource(string kind, string path)
    { var rc = TerrainSourceRaw(kind, path); Check(rc); return rc; }

    [DllImport(Lib, EntryPoint = "gmb_scene_terrain_encoding", CallingConvention = CallingConvention.Cdecl)]
    private static extern long TerrainEncodingRaw(long k, double scale);
    public static long TerrainEncoding(long k, double scale)
    { var rc = TerrainEncodingRaw(k, scale); Check(rc); return rc; }

    [DllImport(Lib, EntryPoint = "gmb_scene_terrain_cache", CallingConvention = CallingConvention.Cdecl)]
    private static extern long TerrainCacheRaw([MarshalAs(UnmanagedType.LPUTF8Str)] string dir,
                                               double megabytes);
    public static long TerrainCache(string dir, double megabytes)
    { var rc = TerrainCacheRaw(dir, megabytes); Check(rc); return rc; }

    [DllImport(Lib, EntryPoint = "gmb_scene_terrain_offline", CallingConvention = CallingConvention.Cdecl)]
    private static extern long TerrainOfflineRaw(long on);
    public static long TerrainOffline(long on) { var rc = TerrainOfflineRaw(on); Check(rc); return rc; }

    // Resti di P10 — griglia della piramide (`PROFILE`) e campo n×n in blocco
    // (`HEIGHTFIELD`): le quote viaggiano come vettore DOUBLE, il C le copia.
    [DllImport(Lib, EntryPoint = "gmb_scene_terrain_profile", CallingConvention = CallingConvention.Cdecl)]
    private static extern long TerrainProfileRaw(long mode, long maxLod);
    public static long TerrainProfile(long mode, long maxLod)
    { var rc = TerrainProfileRaw(mode, maxLod); Check(rc); return rc; }

    [DllImport(Lib, EntryPoint = "gmb_scene_terrain_heightfield", CallingConvention = CallingConvention.Cdecl)]
    private static extern long TerrainHeightfieldRaw(long n, double[]? z, long zn);
    public static long TerrainHeightfield(long n, double[] z)
    { var rc = TerrainHeightfieldRaw(n, z, z.LongLength); Check(rc); return rc; }

    // P11.1b — l'immagine del terreno: PNG in uno slot del banco scelto FUORI da quello
    // corrente, con il box geografico che copre (haveBox = 0 → extent del campo). La
    // lettura `SCENE.TERRAINTEX()` è lo slot in uso (0 = nessuna).
    [DllImport(Lib, EntryPoint = "gmb_scene_terrain_image", CallingConvention = CallingConvention.Cdecl)]
    private static extern long TerrainImageRaw([MarshalAs(UnmanagedType.LPUTF8Str)] string path,
                                              long haveBox, double west, double south,
                                              double east, double north);
    public static long TerrainImage(string path, long haveBox, double west, double south,
                                    double east, double north)
    { var rc = TerrainImageRaw(path, haveBox, west, south, east, north); Check(rc); return rc; }

    [DllImport(Lib, EntryPoint = "gmb_scene_terrain_tex", CallingConvention = CallingConvention.Cdecl)]
    public static extern long TerrainTex();

    // P11.2 — finestra della riancoratura dell'origine ENU (km, 0 = spenta) e
    // contatore dei riancoraggi dall'ultimo campo (`SCENE.TERRAINANCHORS`).
    [DllImport(Lib, EntryPoint = "gmb_scene_terrain_reanchor", CallingConvention = CallingConvention.Cdecl)]
    private static extern long TerrainReanchorRaw(double km);
    public static long TerrainReanchor(double km)
    { var rc = TerrainReanchorRaw(km); Check(rc); return rc; }

    [DllImport(Lib, EntryPoint = "gmb_scene_terrain_anchors", CallingConvention = CallingConvention.Cdecl)]
    public static extern long TerrainAnchors();

    // P11.4 — ombra del rilievo: il terreno fa ombra a sé stesso (raggi sul campo).
    [DllImport(Lib, EntryPoint = "gmb_scene_terrain_shadow", CallingConvention = CallingConvention.Cdecl)]
    private static extern long TerrainShadowRaw(long on);
    public static long TerrainShadow(long on)
    { var rc = TerrainShadowRaw(on); Check(rc); return rc; }

    // P11.5 — acqua: quota z e colore facoltativo (-1 = default).
    [DllImport(Lib, EntryPoint = "gmb_scene_terrain_water", CallingConvention = CallingConvention.Cdecl)]
    private static extern long TerrainWaterRaw(double z, long color);
    public static long TerrainWater(double z, long color)
    { var rc = TerrainWaterRaw(z, color); Check(rc); return rc; }

    // P11.6 — normal map / dettaglio: PNG e periodo facoltativo (-1 = 64 m).
    [DllImport(Lib, EntryPoint = "gmb_scene_terrain_detail", CallingConvention = CallingConvention.Cdecl)]
    private static extern long TerrainDetailRaw([MarshalAs(UnmanagedType.LPUTF8Str)] string path,
                                               double metres);
    public static long TerrainDetail(string path, double metres)
    { var rc = TerrainDetailRaw(path, metres); Check(rc); return rc; }

    // P11.7 — scrittura del rilievo in un tile XYZ/TMS: path vuoto = sorgente corrente.
    [DllImport(Lib, EntryPoint = "gmb_scene_terrain_baketile", CallingConvention = CallingConvention.Cdecl)]
    private static extern long TerrainBakeTileRaw(long lod, long x, long y,
                                                  [MarshalAs(UnmanagedType.LPUTF8Str)] string path);
    public static long TerrainBakeTile(long lod, long x, long y, string path)
    { var rc = TerrainBakeTileRaw(lod, x, y, path ?? ""); Check(rc); return rc; }

    // P11.8 — ondulazione del geoide: quota ortometrica oltre l'ellissoide.
    [DllImport(Lib, EntryPoint = "gmb_scene_terrain_geoid", CallingConvention = CallingConvention.Cdecl)]
    private static extern long TerrainGeoidRaw(long on);
    public static long TerrainGeoid(long on)
    { var rc = TerrainGeoidRaw(on); Check(rc); return rc; }

    // P11.9 — tile vettoriali: GeoJSON proiettato sul rilievo del campo.
    [DllImport(Lib, EntryPoint = "gmb_scene_terrain_vector", CallingConvention = CallingConvention.Cdecl)]
    private static extern long TerrainVectorRaw([MarshalAs(UnmanagedType.LPUTF8Str)] string path);
    public static long TerrainVector(string path)
    { var rc = TerrainVectorRaw(path ?? ""); Check(rc); return rc; }

    // PH — renderer hardware: SCENE HARDWARE|SOFTWARE (default auto), letture
    // HWAVAIL/RENDERER. HARDWARE senza GPU/OpenGL e' un errore BASIC catturabile.
    [DllImport(Lib, EntryPoint = "gmb_scene_hardware", CallingConvention = CallingConvention.Cdecl)]
    private static extern long HardwareRaw();
    public static long Hardware()
    { var rc = HardwareRaw(); Check(rc); return rc; }

    [DllImport(Lib, EntryPoint = "gmb_scene_software", CallingConvention = CallingConvention.Cdecl)]
    private static extern long SoftwareRaw();
    public static long Software()
    { var rc = SoftwareRaw(); Check(rc); return rc; }

    [DllImport(Lib, EntryPoint = "gmb_scene_hw_avail", CallingConvention = CallingConvention.Cdecl)]
    public static extern long HwAvail();

    [DllImport(Lib, EntryPoint = "gmb_scene_renderer", CallingConvention = CallingConvention.Cdecl)]
    public static extern long Renderer();

    [DllImport(Lib, EntryPoint = "gmb_scene_terrain_morphz", CallingConvention = CallingConvention.Cdecl)]
    public static extern double TerrainMorphZ(double lon, double lat);

    [DllImport(Lib, EntryPoint = "gmb_scene_terrain_zenu", CallingConvention = CallingConvention.Cdecl)]
    public static extern double TerrainZEnu(double east, double north);

    [DllImport(Lib, EntryPoint = "gmb_scene_terrain_z", CallingConvention = CallingConvention.Cdecl)]
    public static extern double TerrainZ(double lon, double lat);

    [DllImport(Lib, EntryPoint = "gmb_scene_terrain_valid", CallingConvention = CallingConvention.Cdecl)]
    public static extern long TerrainValid(double lon, double lat);

    [DllImport(Lib, EntryPoint = "gmb_scene_terrain_tiles", CallingConvention = CallingConvention.Cdecl)]
    public static extern long TerrainTiles();

    [DllImport(Lib, EntryPoint = "gmb_scene_terrain_lod", CallingConvention = CallingConvention.Cdecl)]
    public static extern double TerrainLod(double lon, double lat);

    [DllImport(Lib, EntryPoint = "gmb_scene_terrain_tris", CallingConvention = CallingConvention.Cdecl)]
    public static extern long TerrainTris();
}
