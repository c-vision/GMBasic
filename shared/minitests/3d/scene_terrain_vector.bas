' EXPECT: base= 1|lines0= 0|lines= 2|grow= 2|hash= 1|pick= 1|vkeep= 1|poly= 5|bad= 2|bad2= 2|keep= 5|stats= 5
' P11.9 — `SCENE TERRAIN VECTOR "file.json"`: tile vettoriali sul rilievo.
'
' Il campo 33×33 copre il tile lod 14 (8704, 4608), piano a quota 100. Il file
' `terrain_vector.geojson` ha due feature: un Point (segmento nullo) e una
' LineString di 2 punti (un segmento), quindi `SCENE.LINES()` cresce di 2.
' La linea passa per il centro del campo (lon 11.260986328125): la camera la
' guarda dall'alto e `SCENE.PICK` al centro vede l'oggetto vettoriale appena
' creato (o0+1), non il terreno (id 1): i vertici stanno a quota TERRAINZ=100,
' non a 0 (a quota 0 la linea sarebbe sotto il terreno e coperta dallo z-buffer).
'
'   * base = 1: prima del vettoriale il centro del frame è il terreno (tile);
'   * lines0 = 0: nessun segmento all'inizio;
'   * lines = 2: due feature → due segmenti (Point + LineString);
'   * grow = 2: crescita di `SCENE.LINES()`;
'   * hash = 1: il frame cambia;
'   * pick = 1: al centro vince l'oggetto vettoriale (o0+1), quindi quota = TERRAINZ;
'   * vkeep = 1: VERTS e TRIS non cambiano (i segmenti sono geometria a parte);
'   * poly = 5: un Polygon chiuso di 3 punti aggiunge 3 segmenti (2+3=5);
'   * bad = 2: GeoJSON malformato → errore BASIC catturabile;
'   * bad2 = 2: file inesistente → errore BASIC catturabile;
'   * keep = 5: gli errori non cambiano la scena;
'   * stats = 5: `SCENE.STATS("lines")` legge lo stesso contatore di LINES().
' Gli stessi valori su C99Native, IL, PCode e VM/C.
IMPORT SCENE

CONST LON_W = 11.25
CONST LAT_N = 39.375
CONST DLON = 0.02197265625
CONST DLAT = 0.010986328125
CONST CENTER_LON = 11.260986328125
CONST CENTER_LAT = 39.3695068359375

SUB Field()
  DIM i AS LONG
  DIM j AS LONG
  SCENE TERRAIN GRID 33, LON_W, LAT_N - DLAT, LON_W + DLON, LAT_N
  FOR j = 0 TO 32
    FOR i = 0 TO 32
      SCENE TERRAIN NODE i, j, 100
    NEXT i
  NEXT j
  SCENE TERRAIN ORIGIN CENTER_LON, CENTER_LAT, 0
END SUB

SUB Main()
  DIM h0 AS LONG
  DIM v0 AS LONG
  DIM t0 AS LONG
  DIM l0 AS LONG
  DIM l1 AS LONG
  DIM o0 AS LONG

  SCENE RESET
  SCENE VIEW 96, 64, 30, 8000
  SCENE TERRAIN RESET
  SCENE TERRAIN MORPH off
  Field()
  SCENE TERRAIN SKIRT 0
  SCENE TERRAIN TILE 14, 8704, 4608
  SCENE TERRAIN UPDATE
  SCENE CAMERA 0, 1500, 0, 0, -88
  SCENE PICK on
  SCENE RENDER

  h0 = SCENE.HASH()
  v0 = SCENE.VERTS()
  t0 = SCENE.TRIS()
  l0 = SCENE.LINES()
  o0 = SCENE.STATS("objs")
  PRINT "base="; SCENE.PICK(48, 32)
  PRINT "lines0="; l0

  ' Due feature (Point + LineString): due segmenti, tutti a quota TERRAINZ.
  SCENE TERRAIN VECTOR "terrain_vector.geojson"
  l1 = SCENE.LINES()
  PRINT "lines="; l1
  PRINT "grow="; l1 - l0
  SCENE RENDER
  PRINT "hash="; ABS(SCENE.HASH() <> h0)
  PRINT "pick="; ABS(SCENE.PICK(48, 32) = o0 + 1)
  PRINT "vkeep="; ABS(SCENE.VERTS() = v0 AND SCENE.TRIS() = t0)

  ' Polygon standard (anello chiuso di 3 vertici): 3 segmenti in più.
  SCENE TERRAIN VECTOR "terrain_vector_polygon.geojson"
  PRINT "poly="; SCENE.LINES()

  ' File sbagliato: JSON malformato e file inesistente sono errori catturabili.
  TRY
    SCENE TERRAIN VECTOR "terrain_vector_bad.geojson"
    PRINT "bad= 1"
  CATCH
    PRINT "bad= 2"
  END TRY
  TRY
    SCENE TERRAIN VECTOR "terrain_vector_missing.geojson"
    PRINT "bad2= 1"
  CATCH
    PRINT "bad2= 2"
  END TRY
  PRINT "keep="; SCENE.LINES()
  PRINT "stats="; SCENE.STATS("lines")
END SUB
