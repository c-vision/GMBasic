// FILE: Interpreter.IlBackendRuntime.IlRuntime.Scene.cs
// Dominio SCENE (motore 3D, renderer mesh) sulla gamba IL: qui non c'è stato né logica, solo
// l'inoltro alla facciata `gmb_scene_*` del runtime C. I comandi sono void (§1: un comando non
// ritorna un valore); le letture ritornano double (il tipo del BASIC).

namespace Basic.IlBackend;

public static partial class IlRuntime
{
    // --- comandi ---------------------------------------------------------------------------
    public static void SceneReset() => CommonLib.Scene3DNative.Reset();
    public static void SceneView(long w, long h, double fovDeg) => CommonLib.Scene3DNative.View(w, h, fovDeg);
    public static void SceneViewFar(long w, long h, double fovDeg, double farPlane)
        => CommonLib.Scene3DNative.ViewFar(w, h, fovDeg, farPlane);
    // SCENE DEBUG 0..3: overlay diagnostico (wireframe, frustum, normali).
    public static void SceneDebug(long mode) => CommonLib.Scene3DNative.Debug(mode);
    // SCENE SHADOWS 0..2: ombre della direzionale (0 spento, 1 dura, 2 PCF 2×2).
    public static void SceneShadows(long mode) => CommonLib.Scene3DNative.Shadows(mode);
    // SCENE FX 0..3: post-effect sul frame (vignette, FXAA-lite).
    public static void SceneFx(long mode) => CommonLib.Scene3DNative.Fx(mode);
    // SCENE PARTICLE n, x, y, z, size, r, g, b: particella billboard.
    public static void SceneParticle(long n, double x, double y, double z, double size,
                                     double r, double g, double b)
        => CommonLib.Scene3DNative.Particle(n, x, y, z, size, r, g, b);

    // P10 — terreno georeferenziato: campo in memoria, ancora ENU, tile (sotto-verbi di SCENE).
    public static void SceneTerrainReset() => CommonLib.Scene3DNative.TerrainReset();
    public static void SceneTerrainGrid(long n, double minLon, double minLat, double maxLon, double maxLat)
        => CommonLib.Scene3DNative.TerrainGrid(n, minLon, minLat, maxLon, maxLat);
    public static void SceneTerrainNode(long i, long j, double z)
        => CommonLib.Scene3DNative.TerrainNode(i, j, z);
    public static void SceneTerrainOrigin(double lon, double lat, double h)
        => CommonLib.Scene3DNative.TerrainOrigin(lon, lat, h);
    public static void SceneTerrainTile(long lod, long x, long y)
        => CommonLib.Scene3DNative.TerrainTile(lod, x, y);
    // P10.3 — selezione e residenza automatica dei tile.
    public static void SceneTerrainSse(double pixels) => CommonLib.Scene3DNative.TerrainSse(pixels);
    public static void SceneTerrainResident(long n) => CommonLib.Scene3DNative.TerrainResident(n);
    public static void SceneTerrainUpdate() => CommonLib.Scene3DNative.TerrainUpdate();
    // P10.4 — morphing quantizzato e skirts.
    public static void SceneTerrainMorph(long on) => CommonLib.Scene3DNative.TerrainMorph(on);
    public static void SceneTerrainMorphFactor(double t) => CommonLib.Scene3DNative.TerrainMorphFactor(t);
    public static void SceneTerrainSkirt(double meters) => CommonLib.Scene3DNative.TerrainSkirt(meters);
    // P10.5/P10.6 — lettori MBTiles/TMS/XYZ e cache su disco (unica implementazione in C).
    public static void SceneTerrainSource(string kind, string path)
        => CommonLib.Scene3DNative.TerrainSource(kind, path);
    public static void SceneTerrainEncoding(long k, double scale)
        => CommonLib.Scene3DNative.TerrainEncoding(k, scale);
    public static void SceneTerrainCache(string dir, double megabytes)
        => CommonLib.Scene3DNative.TerrainCache(dir, megabytes);
    public static void SceneTerrainOffline(long on) => CommonLib.Scene3DNative.TerrainOffline(on);
    // Resti di P10 — griglia della piramide e campo in blocco (le quote arrivano come
    // vettore DOUBLE; il C le copia: da lì il campo è uno solo, quello del runtime).
    public static void SceneTerrainProfile(long mode, long maxLod)
        => CommonLib.Scene3DNative.TerrainProfile(mode, maxLod);
    public static void SceneTerrainHeightfield(long n, double[] z)
        => CommonLib.Scene3DNative.TerrainHeightfield(n, z);
    // P11.1b — immagine del terreno: dialogo con lo slot riservato + box facoltativo
    // (haveBox = 0 → extent del campo).
    public static void SceneTerrainImage(string path, long haveBox, double west, double south,
                                         double east, double north)
        => CommonLib.Scene3DNative.TerrainImage(path, haveBox, west, south, east, north);
    // P11.2 — finestra della riancoratura dell'origine ENU (km, 0 = spenta).
    public static void SceneTerrainReanchor(double km) => CommonLib.Scene3DNative.TerrainReanchor(km);
    // P11.4 — ombra del rilievo: flag on|off.
    public static void SceneTerrainShadow(long on) => CommonLib.Scene3DNative.TerrainShadow(on);
    // P11.5 — acqua: quota z e colore facoltativo (-1 = default).
    public static void SceneTerrainWater(double z, long color) => CommonLib.Scene3DNative.TerrainWater(z, color);
    // P11.6 — normal map / dettaglio: PNG e periodo facoltativo (-1 = 64 m).
    public static void SceneTerrainDetail(string path, double metres) => CommonLib.Scene3DNative.TerrainDetail(path, metres);
    // P11.7 — scrittura del rilievo in un tile XYZ/TMS: path vuoto = sorgente.
    public static void SceneTerrainBaketile(long lod, long x, long y, string path) => CommonLib.Scene3DNative.TerrainBakeTile(lod, x, y, path);
    // P11.8 — ondulazione del geoide: flag on|off.
    public static void SceneTerrainGeoid(long on) => CommonLib.Scene3DNative.TerrainGeoid(on);
    // P11.9 — tile vettoriali: GeoJSON proiettato sul rilievo.
    public static void SceneTerrainVector(string path) => CommonLib.Scene3DNative.TerrainVector(path);
    // PH — renderer hardware: scelta esplicita (default auto).
    public static void SceneHardware() => CommonLib.Scene3DNative.Hardware();
    public static void SceneSoftware() => CommonLib.Scene3DNative.Software();

    // SCENE VIEW x, y, w, h, fov: stessa vista, la copia di PRESENT atterra in (x, y).
    public static void SceneViewAt(long x, long y, long w, long h, double fovDeg)
        => CommonLib.Scene3DNative.ViewAt(x, y, w, h, fovDeg);

    public static void SceneTexture(long cells) => CommonLib.Scene3DNative.Texture(cells);

    // SCENE TEXTURE "file.png" (argomento stringa): stesso verbo, texture da PNG.
    public static void SceneTextureFile(string path) => CommonLib.Scene3DNative.TextureFile(path);

    // SCENE LOAD "file" [, o] (P8/M-MESH): geometria di un modello (OBJ, documento
    // gmb-3d kind:"mesh" o GLB) accodata all'oggetto corrente o a quello indicato.
    public static void SceneLoad(string path) => CommonLib.Scene3DNative.LoadModel(path);
    public static void SceneLoadObj(string path, long o) => CommonLib.Scene3DNative.LoadModelObj(path, o);

    public static void SceneObject(long r, long g, long b) => CommonLib.Scene3DNative.Object(r, g, b);

    public static void SceneVertex(double x, double y, double z, double u, double v)
        => CommonLib.Scene3DNative.Vertex(x, y, z, u, v);
    public static void SceneVertexN(double x, double y, double z, double u, double v,
                                    double nx, double ny, double nz)
        => CommonLib.Scene3DNative.VertexN(x, y, z, u, v, nx, ny, nz);

    public static void SceneQuad(long a, long b, long c, long d) => CommonLib.Scene3DNative.Quad(a, b, c, d);

    // P8/M-LINE: segmento 3D con profondità (geometria dell'oggetto, non l'overlay
    // di SCENE DEBUG). Forma con l'oggetto esplicito come BOX.
    public static void SceneLine(double x1, double y1, double z1, double x2, double y2, double z2)
        => CommonLib.Scene3DNative.Line(x1, y1, z1, x2, y2, z2);
    public static void SceneLineO(long o, double x1, double y1, double z1, double x2, double y2, double z2)
        => CommonLib.Scene3DNative.LineO(o, x1, y1, z1, x2, y2, z2);

    public static void SceneBox(double x0, double y0, double z0, double x1, double y1, double z1)
        => CommonLib.Scene3DNative.Box(x0, y0, z0, x1, y1, z1);

    public static void SceneObjPos(double x, double y, double z, double yawDeg)
        => CommonLib.Scene3DNative.ObjPos(x, y, z, yawDeg);

    // SCENE v2 — indirizzamento per oggetto (piano §4.2). `o` è 1..nobj, l'ordine di
    // dichiarazione (lo stesso di KEY/LOD/INSTANCE/WEIGHT e di SCENE.PICK).
    public static void SceneClear() => CommonLib.Scene3DNative.ClearGeometry();
    public static void SceneFace(long o, long a, long b, long c)
        => CommonLib.Scene3DNative.Face(o, a, b, c);
    public static void SceneObjPosO(long o, double x, double y, double z, double yawDeg)
        => CommonLib.Scene3DNative.ObjPosO(o, x, y, z, yawDeg);
    public static void SceneObjShow(long o, long on) => CommonLib.Scene3DNative.ObjShow(o, on);
    public static void SceneObjLight(long o, long level) => CommonLib.Scene3DNative.ObjLight(o, level);

    // SCENE v2, superficie residua (2026-12-01): texture con handle, forme a oggetto
    // esplicito e verbi per-thing. Stesse facciate C delle altre gambe.
    public static void SceneTextureSlot(long n, long cells) => CommonLib.Scene3DNative.TextureSlot(n, cells);
    public static void SceneTextureSlotFile(long n, string path) => CommonLib.Scene3DNative.TextureSlotFile(n, path);
    public static void SceneObjectSel(long o) => CommonLib.Scene3DNative.ObjectSel(o);
    public static void SceneObjectFlagsSel(long o, long flags) => CommonLib.Scene3DNative.ObjectFlagsSel(o, flags);
    public static void SceneVertexO(long o, double x, double y, double z, double u, double v)
        => CommonLib.Scene3DNative.VertexO(o, x, y, z, u, v);
    public static void SceneVertexNO(long o, double x, double y, double z, double u, double v,
                                     double nx, double ny, double nz)
        => CommonLib.Scene3DNative.VertexNO(o, x, y, z, u, v, nx, ny, nz);
    public static void SceneBoxO(long o, double x0, double y0, double z0, double x1, double y1, double z1)
        => CommonLib.Scene3DNative.BoxO(o, x0, y0, z0, x1, y1, z1);
    public static void SceneThingPos(long n, double x, double y, double z)
        => CommonLib.Scene3DNative.ThingPos(n, x, y, z);
    public static void SceneThingTex(long n, long tex) => CommonLib.Scene3DNative.ThingTex(n, tex);
    public static void SceneThingOff(long n, double uo, double vo) => CommonLib.Scene3DNative.ThingOff(n, uo, vo);
    public static void SceneThingLight(long n, long level) => CommonLib.Scene3DNative.ThingLight(n, level);
    public static void SceneThingTrans(long n, long on) => CommonLib.Scene3DNative.ThingTrans(n, on);
    public static void SceneThingMove(long n, double dx, double dy, double dz)
        => CommonLib.Scene3DNative.ThingMove(n, dx, dy, dz);

    public static void SceneCamera(double x, double y, double z, double yawDeg, double pitchDeg)
        => CommonLib.Scene3DNative.Camera(x, y, z, yawDeg, pitchDeg);

    // SCENE CAMERA x, y, z, yaw, pitch, roll: tilt vero (M-TILT).
    public static void SceneCameraRoll(double x, double y, double z, double yawDeg, double pitchDeg,
                                       double rollDeg)
        => CommonLib.Scene3DNative.CameraRoll(x, y, z, yawDeg, pitchDeg, rollDeg);

    // SCENE LIGHT dx, dy, dz, livello: luce direzionale per faccia.
    public static void SceneLight(double dx, double dy, double dz, long level)
        => CommonLib.Scene3DNative.Light(dx, dy, dz, level);

    // SCENE LIGHT dx, dy, dz, livello, r, g, b: direzionale con il colore della luce.
    public static void SceneLightColor(double dx, double dy, double dz, long level,
                                       double r, double g, double b)
        => CommonLib.Scene3DNative.LightColor(dx, dy, dz, level, r, g, b);

    // Flag di materiale (idea #5).
    public static void SceneSmooth(long on) => CommonLib.Scene3DNative.Smooth(on);
    public static void SceneAa(long on) => CommonLib.Scene3DNative.Aa(on);

    // SCENE PICK on|off: buffer di id per pixel, additivo e spento di default.
    public static void ScenePickEnable(long on) => CommonLib.Scene3DNative.PickEnable(on);
    public static void SceneAlpha(long on) => CommonLib.Scene3DNative.Alpha(on);
    public static void SceneTwoSided(long on) => CommonLib.Scene3DNative.TwoSided(on);

    // P4: lampade point/spot, fog, FAR, cielo, colormap a 32 livelli, thing.
    public static void SceneLamp(long n, double x, double y, double z, double radius, double amount)
        => CommonLib.Scene3DNative.Lamp(n, x, y, z, radius, amount);
    public static void SceneLampSpot(long n, double x, double y, double z, double radius, double amount,
                                     double dx, double dy, double dz, double angle)
        => CommonLib.Scene3DNative.LampSpot(n, x, y, z, radius, amount, dx, dy, dz, angle);
    public static void SceneFog(double d) => CommonLib.Scene3DNative.Fog(d);
    public static void SceneFogColor(double d, double r, double g, double b)
        => CommonLib.Scene3DNative.FogColor(d, r, g, b);
    public static void SceneFar(double d) => CommonLib.Scene3DNative.Far(d);
    public static void SceneSky(double repeat, double shift) => CommonLib.Scene3DNative.Sky(repeat, shift);
    public static void SceneColorMap() => CommonLib.Scene3DNative.ColorMap();
    public static void SceneThing(long n, double x, double y, double z, double w, double h)
        => CommonLib.Scene3DNative.Thing(n, x, y, z, w, h);
    public static void SceneObjectFlags(long r, long g, long b, long flags, long light)
        => CommonLib.Scene3DNative.ObjectFlags(r, g, b, flags, light);

    // P5/M-KEY: chiave TRS dell'oggetto e tempo di scena (RENDER campiona le piste).
    public static void SceneKey(long o, double t, double x, double y, double z,
                                double yaw, double pitch, double roll)
        => CommonLib.Scene3DNative.Key(o, t, x, y, z, yaw, pitch, roll);
    public static void SceneTime(double t) => CommonLib.Scene3DNative.SceneTime(t);

    // P5/M-LOD: oltre `dist` l'oggetto `o` disegna la geometria dell'oggetto `mesh`.
    public static void SceneLod(long o, double dist, long mesh)
        => CommonLib.Scene3DNative.Lod(o, dist, mesh);

    // P5/M-INST: geometria e materiale dell'oggetto `src`, trasformazione e tinta di `o`.
    public static void SceneInstance(long o, long src)
        => CommonLib.Scene3DNative.Instance(o, src);

    // P5/M-SKIN: scheletro, posa di un osso (forma corta e con pitch/roll) e peso.
    public static void SceneBones(long n) => CommonLib.Scene3DNative.Bones(n);
    public static void ScenePoseBone(long b, double x, double y, double z, double yaw)
        => CommonLib.Scene3DNative.PoseBone(b, x, y, z, yaw);
    public static void ScenePoseBoneTrs(long b, double x, double y, double z,
                                        double yaw, double pitch, double roll)
        => CommonLib.Scene3DNative.PoseBoneTrs(b, x, y, z, yaw, pitch, roll);
    public static void SceneWeight(long o, long v, long bone, double w)
        => CommonLib.Scene3DNative.Weight(o, v, bone, w);

    // P5/M-SKIN-KEY: chiave dell'osso al tempo di scena (le piste le campiona RENDER).
    public static void SceneAnim(long b, double t, double x, double y, double z, double yaw)
        => CommonLib.Scene3DNative.Anim(b, t, x, y, z, yaw);
    public static void SceneAnimTrs(long b, double t, double x, double y, double z,
                                    double yaw, double pitch, double roll)
        => CommonLib.Scene3DNative.AnimTrs(b, t, x, y, z, yaw, pitch, roll);

    // P6/M-SND: sorgente audio posizionale (il listener è la camera).
    public static void SceneSound(long n, double freq, double dur, double x, double y,
                                  double z, double dist, double vol)
        => CommonLib.Scene3DNative.Sound(n, freq, dur, x, y, z, dist, vol);

    // SCENE PRESENT: target 3D → pagina 2D corrente (il present vero resta al main thread).
    public static void ScenePresent() => CommonLib.Scene3DNative.Present();

    public static void SceneRender() => CommonLib.Scene3DNative.Render();
    public static void SceneSave(string path) => CommonLib.Scene3DNative.Save(path);

    // --- P5: superficie interattiva (specifica §3.3) ----------------------------------------
    // Corpo, movimento, quote e zone vivono solo nel runtime C: qui si inoltra.
    public static void ScenePlayer(double radius, double height, double eye, double step)
        => CommonLib.Scene3DNative.Player(radius, height, eye, step);
    public static void SceneMove(double forward, double right)
        => CommonLib.Scene3DNative.Move(forward, right);
    public static void SceneTurn(double dYaw, double dPitch)
        => CommonLib.Scene3DNative.Turn(dYaw, dPitch);
    public static void SceneLift(double dy) => CommonLib.Scene3DNative.Lift(dy);
    public static void SceneZone(long id, double x1, double y1, double x2, double y2,
                                 double z1, double z2, string? tag)
        => CommonLib.Scene3DNative.Zone(id, x1, y1, x2, y2, z1, z2, tag);

    // --- letture (funzioni: ritornano un valore) --------------------------------------------
    public static double SceneVerts() => CommonLib.Scene3DNative.Verts();
    public static double SceneTris() => CommonLib.Scene3DNative.Tris();
    public static double SceneDrawn() => CommonLib.Scene3DNative.Drawn();
    public static double SceneCulled() => CommonLib.Scene3DNative.Culled();
    public static double ScenePixels() => CommonLib.Scene3DNative.Pixels();
    public static double SceneHash() => CommonLib.Scene3DNative.Hash();
    public static double ScenePixel(long x, long y) => CommonLib.Scene3DNative.Pixel(x, y);
    // PICK(x, y): id dell'oggetto nel pixel (0 fondo, 1..256 oggetto,
    // -1 senza target o fuori target, -2 buffer spento).
    public static double ScenePick(long x, long y) => CommonLib.Scene3DNative.Pick(x, y);

    // P5: camera, corpo, quote e zone. ZONETAG ritorna una stringa (il tag).
    public static double SceneX() => CommonLib.Scene3DNative.X();
    public static double SceneY() => CommonLib.Scene3DNative.Y();
    public static double SceneZ() => CommonLib.Scene3DNative.Z();
    public static double SceneEye() => CommonLib.Scene3DNative.Eye();
    public static double SceneYaw() => CommonLib.Scene3DNative.Yaw();
    public static double ScenePitch() => CommonLib.Scene3DNative.Pitch();
    public static double SceneHit() => CommonLib.Scene3DNative.Hit();
    public static double SceneFloorAt(double x, double y, double z) => CommonLib.Scene3DNative.FloorAt(x, y, z);
    public static double SceneCeilAt(double x, double y, double z) => CommonLib.Scene3DNative.CeilAt(x, y, z);
    public static double SceneZoneAt(double x, double y, double z) => CommonLib.Scene3DNative.ZoneAt(x, y, z);
    public static string SceneZoneTag(long id) => CommonLib.Scene3DNative.ZoneTag(id);

    // P5/M-RAYS: raggi. SHOOT/USE tornano l'id (−1 = niente); SHOT* l'ultimo colpo.
    public static double SceneShoot(double range) => CommonLib.Scene3DNative.Shoot(range);
    public static double SceneUse(double reach) => CommonLib.Scene3DNative.Use(reach);
    public static double SceneSees(long thing) => CommonLib.Scene3DNative.Sees(thing);
    public static double SceneShotKind() => CommonLib.Scene3DNative.ShotKind();
    public static double SceneShotObj() => CommonLib.Scene3DNative.ShotObj();
    public static double SceneShotDist() => CommonLib.Scene3DNative.ShotDist();
    public static double SceneShotX() => CommonLib.Scene3DNative.ShotX();
    public static double SceneShotY() => CommonLib.Scene3DNative.ShotY();
    public static double SceneShotZ() => CommonLib.Scene3DNative.ShotZ();

    // P5/M-STATS: una misura della scena per nome (−1 = chiave sconosciuta).
    public static double SceneStats(string name) => CommonLib.Scene3DNative.Stats(name);

    // P6/M-SND: gain 0..1 e pan −1..1 della sorgente (sentinelle −1 / −2 se vuota).
    public static double SceneSoundGain(long n) => CommonLib.Scene3DNative.SoundGain(n);
    public static double SceneSoundPan(long n) => CommonLib.Scene3DNative.SoundPan(n);
}
