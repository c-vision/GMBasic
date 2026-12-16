' scene.inc — namespace SCENE (motore 3D, letture) via FFI.
'
' Lo stato della scena vive SOLO nella dylib `libgmb_3d` (istanza unica dal 2026-11-29:
' comandi e letture FFI condividono la stessa immagine, niente più copia statica).
' I COMANDI `SCENE ...` (RESET/VIEW/TEXTURE/OBJECT/VERTEX/QUAD/BOX/OBJPOS/CAMERA/RENDER/SAVE)
' restano builtin con dispatcher nel parser: cambia solo la superficie delle letture.
'
' Ritorni: AS LONG per i contatori/id (int64_t in C), AS DOUBLE per misure/camera,
' AS STRING per ZONETAG. Uso: IMPORT SCENE (obbligatorio).
'
' Nomi e arità storici:
'   VERTS TRIS DRAWN CULLED PIXELS HASH TEXSLOTS
'   HWAVAIL RENDERER (PH: disponibilita' hardware e renderer effettivo 0/1)
'   PIXEL(x,y) PICK(x,y)
'   X Y Z EYE YAW PITCH HIT
'   FLOORAT(x,y,z) CEILAT(x,y,z) ZONE(x,y,z) ZONETAG(id)
'   SHOOT(range) SHOTKIND SHOTOBJ SHOTDIST SHOTX SHOTY SHOTZ
'   SEES(n) USE(reach) SOUNDGAIN(n) SOUNDPAN(n) STATS(name)
'   OBJON(o) OBJX(o) OBJY(o) OBJZ(o) OBJYAW(o)   — SCENE v2, oggetti 1..nobj

NAMESPACE SCENE

' ── contatori del frame ──────────────────────────────────────────────────────
PUBLIC DECLARE FUNCTION VERTS LIB "gmb_3d" ALIAS "gmb_scene_verts" () AS LONG
PUBLIC DECLARE FUNCTION TRIS LIB "gmb_3d" ALIAS "gmb_scene_tris" () AS LONG
' Segmenti della scena (P11.9): `SCENE LINE` e tile vettoriali; non contano in
' VERTS/TRIS.
PUBLIC DECLARE FUNCTION LINES LIB "gmb_3d" ALIAS "gmb_scene_lines" () AS LONG
PUBLIC DECLARE FUNCTION DRAWN LIB "gmb_3d" ALIAS "gmb_scene_drawn" () AS LONG
PUBLIC DECLARE FUNCTION CULLED LIB "gmb_3d" ALIAS "gmb_scene_culled" () AS LONG
PUBLIC DECLARE FUNCTION PIXELS LIB "gmb_3d" ALIAS "gmb_scene_pixels" () AS LONG
PUBLIC DECLARE FUNCTION HASH LIB "gmb_3d" ALIAS "gmb_scene_hash" () AS LONG
' Slot del banco texture ancora liberi (0..8): due LOAD della stessa immagine ne
' occupano una sola, quindi il programma vede il banco pieno molto più tardi.
PUBLIC DECLARE FUNCTION TEXSLOTS LIB "gmb_3d" ALIAS "gmb_scene_texslots" () AS LONG
' PH — renderer hardware: HWAVAIL() = 1 se GPU/OpenGL e' caricabile a runtime;
' RENDERER() = 1 se il frame corrente usa l'hardware, 0 se software (auto:
' hardware solo con video reale; SCENE HARDWARE|SOFTWARE sceglie esplicitamente e
' sopravvive a RESET).
PUBLIC DECLARE FUNCTION HWAVAIL LIB "gmb_3d" ALIAS "gmb_scene_hw_avail" () AS LONG
PUBLIC DECLARE FUNCTION RENDERER LIB "gmb_3d" ALIAS "gmb_scene_renderer" () AS LONG

' ── terreno georeferenziato (P10) ───────────────────────────────────────────
' Quota bilineare sul campo in memoria (0 fuori dall'extent, come GEO.TERRAINZ),
' se un punto cade dentro un tile RESIDENTE (1/0) e quanti tile sono residenti.
PUBLIC DECLARE FUNCTION TERRAINZ LIB "gmb_3d" ALIAS "gmb_scene_terrain_z" (lon AS DOUBLE, lat AS DOUBLE) AS DOUBLE
PUBLIC DECLARE FUNCTION TERRAINVALID LIB "gmb_3d" ALIAS "gmb_scene_terrain_valid" (lon AS DOUBLE, lat AS DOUBLE) AS LONG
PUBLIC DECLARE FUNCTION TERRAINTILES LIB "gmb_3d" ALIAS "gmb_scene_terrain_tiles" () AS LONG
' Lod del tile residente più FINE che copre il punto (−1 se nessuno): la stessa
' domanda di TERRAINVALID con la risposta in più, la usa chi verifica la selezione.
PUBLIC DECLARE FUNCTION TERRAINLOD LIB "gmb_3d" ALIAS "gmb_scene_terrain_lod" (lon AS DOUBLE, lat AS DOUBLE) AS DOUBLE
' Triangoli del terreno nella scena (2048 per tile: 32×32 celle, due triangoli
' l'una, più l'anello delle skirts quando è accesa).
PUBLIC DECLARE FUNCTION TERRAINTRIS LIB "gmb_3d" ALIAS "gmb_scene_terrain_tris" () AS LONG
' Quota della superficie MORFATA che la scena disegna nel punto (P10.4): t=0 dà la
' quota del genitore, t=1 la propria. 0 se nessun tile copre il punto.
PUBLIC DECLARE FUNCTION TERRAINMORPHZ LIB "gmb_3d" ALIAS "gmb_scene_terrain_morphz" (lon AS DOUBLE, lat AS DOUBLE) AS DOUBLE
' Quota del campo nel punto ENU della scena (est, nord in metri dall'ancora):
' l'inversa della proiezione che posiziona i vertici. 0 fuori dall'extent, senza
' ancora o senza campo — la stessa sentinella di TERRAINZ.
PUBLIC DECLARE FUNCTION TERRAINZENU LIB "gmb_3d" ALIAS "gmb_scene_terrain_zenu" (east AS DOUBLE, north AS DOUBLE) AS DOUBLE
' Slot del banco che porta l'immagine del terreno (0 = nessuna): lo riempie
' `SCENE TERRAIN IMAGE`, che sceglie uno slot FUORI da quello corrente.
PUBLIC DECLARE FUNCTION TERRAINTEX LIB "gmb_3d" ALIAS "gmb_scene_terrain_tex" () AS LONG
' Ri-ancoraggi dell'origine ENU fatti dalla camera (P11.2): conta gli spostamenti
' automatici dall'ultimo campo (`TERRAIN RESET` o `TERRAIN GRID`). Un `TERRAIN
' ORIGIN` esplicito non è un ri-ancoraggio e non si conta.
PUBLIC DECLARE FUNCTION TERRAINANCHORS LIB "gmb_3d" ALIAS "gmb_scene_terrain_anchors" () AS LONG

' ── target e picking ─────────────────────────────────────────────────────────
PUBLIC DECLARE FUNCTION PIXEL LIB "gmb_3d" ALIAS "gmb_scene_pixel" (x AS LONG, y AS LONG) AS LONG
PUBLIC DECLARE FUNCTION PICK LIB "gmb_3d" ALIAS "gmb_scene_pick" (x AS LONG, y AS LONG) AS LONG

' ── camera e corpo (P5) ──────────────────────────────────────────────────────
PUBLIC DECLARE FUNCTION X LIB "gmb_3d" ALIAS "gmb_scene_x" () AS DOUBLE
PUBLIC DECLARE FUNCTION Y LIB "gmb_3d" ALIAS "gmb_scene_y" () AS DOUBLE
PUBLIC DECLARE FUNCTION Z LIB "gmb_3d" ALIAS "gmb_scene_z" () AS DOUBLE
PUBLIC DECLARE FUNCTION EYE LIB "gmb_3d" ALIAS "gmb_scene_eye" () AS DOUBLE
PUBLIC DECLARE FUNCTION YAW LIB "gmb_3d" ALIAS "gmb_scene_yaw" () AS DOUBLE
PUBLIC DECLARE FUNCTION PITCH LIB "gmb_3d" ALIAS "gmb_scene_pitch" () AS DOUBLE
PUBLIC DECLARE FUNCTION HIT LIB "gmb_3d" ALIAS "gmb_scene_hit" () AS DOUBLE

' ── quote e zone (M-FLOOR / M-ZONE) ──────────────────────────────────────────
PUBLIC DECLARE FUNCTION FLOORAT LIB "gmb_3d" ALIAS "gmb_scene_floor_at" (x AS DOUBLE, y AS DOUBLE, z AS DOUBLE) AS DOUBLE
PUBLIC DECLARE FUNCTION CEILAT LIB "gmb_3d" ALIAS "gmb_scene_ceil_at" (x AS DOUBLE, y AS DOUBLE, z AS DOUBLE) AS DOUBLE
PUBLIC DECLARE FUNCTION ZONE LIB "gmb_3d" ALIAS "gmb_scene_zone_at" (x AS DOUBLE, y AS DOUBLE, z AS DOUBLE) AS LONG
PUBLIC DECLARE FUNCTION ZONETAG LIB "gmb_3d" ALIAS "gmb_scene_zonetag_text" (id AS LONG) AS STRING

' ── raggi (M-RAYS) ───────────────────────────────────────────────────────────
PUBLIC DECLARE FUNCTION SHOOT LIB "gmb_3d" ALIAS "gmb_scene_shoot" (range AS DOUBLE) AS LONG
PUBLIC DECLARE FUNCTION SHOTKIND LIB "gmb_3d" ALIAS "gmb_scene_shotkind" () AS DOUBLE
PUBLIC DECLARE FUNCTION SHOTOBJ LIB "gmb_3d" ALIAS "gmb_scene_shotobj" () AS DOUBLE
PUBLIC DECLARE FUNCTION SHOTDIST LIB "gmb_3d" ALIAS "gmb_scene_shotdist" () AS DOUBLE
PUBLIC DECLARE FUNCTION SHOTX LIB "gmb_3d" ALIAS "gmb_scene_shotx" () AS DOUBLE
PUBLIC DECLARE FUNCTION SHOTY LIB "gmb_3d" ALIAS "gmb_scene_shoty" () AS DOUBLE
PUBLIC DECLARE FUNCTION SHOTZ LIB "gmb_3d" ALIAS "gmb_scene_shotz" () AS DOUBLE

' ── interazione ──────────────────────────────────────────────────────────────
PUBLIC DECLARE FUNCTION SEES LIB "gmb_3d" ALIAS "gmb_scene_sees" (n AS LONG) AS LONG
PUBLIC DECLARE FUNCTION USE LIB "gmb_3d" ALIAS "gmb_scene_use" (reach AS DOUBLE) AS LONG
PUBLIC DECLARE FUNCTION SOUNDGAIN LIB "gmb_3d" ALIAS "gmb_scene_sound_gain" (n AS LONG) AS DOUBLE
PUBLIC DECLARE FUNCTION SOUNDPAN LIB "gmb_3d" ALIAS "gmb_scene_sound_pan" (n AS LONG) AS DOUBLE
PUBLIC DECLARE FUNCTION STATS LIB "gmb_3d" ALIAS "gmb_scene_stats" (name AS STRING) AS DOUBLE

' ── oggetti (SCENE v2, piano §4.2) ───────────────────────────────────────────
' `o` è 1..nobj, l'ordine di dichiarazione: lo STESSO indice di FACE/OBJPOS/
' LOD/KEY e degli id di SCENE.PICK. OBJON: 1 visibile, 0 spento con OBJSHOW,
' −1 oggetto inesistente. OBJX/OBJY/OBJZ/OBJYAW: posizione e rotazione (gradi,
' come OBJPOS); oggetto inesistente = −1000000, la sentinella delle quote.
PUBLIC DECLARE FUNCTION OBJON LIB "gmb_3d" ALIAS "gmb_scene_obj_on" (o AS LONG) AS LONG
PUBLIC DECLARE FUNCTION OBJX LIB "gmb_3d" ALIAS "gmb_scene_obj_x" (o AS LONG) AS DOUBLE
PUBLIC DECLARE FUNCTION OBJY LIB "gmb_3d" ALIAS "gmb_scene_obj_y" (o AS LONG) AS DOUBLE
PUBLIC DECLARE FUNCTION OBJZ LIB "gmb_3d" ALIAS "gmb_scene_obj_z" (o AS LONG) AS DOUBLE
PUBLIC DECLARE FUNCTION OBJYAW LIB "gmb_3d" ALIAS "gmb_scene_obj_yaw" (o AS LONG) AS DOUBLE
