' EXPECT: field= 100|off= 100|diff= 40.4|model= 1|known= 1|fieldkeep= 1|gridkeep= 1|resetoff= 1|back= 1|bad= 2
' P11.8 — `SCENE TERRAIN GEOID on|off`: quota ortometrica oltre l'ellissoide.
'
' Il campo 33×33 copre il tile lod 14 (8704, 4608), piano a quota 100. Al
' centro del tile (39.3695068359375 N, 11.260986328125 E) il modello EGM96 a
' griglia 15° dichiarato dà N = 40.404 m; il valore EGM96 di riferimento
' (GeographicLib) è 43.4167 m, entro la tolleranza dichiarata di ±15 m.
'
'   * field = 100: `TERRAINZ` resta la quota del campo (ortometrica);
'   * off = 100: con GEOID spento (default) la superficie disegnata è 100;
'   * diff = 40.4: acceso il geoide, `TERRAINMORPHZ` al centro somma N;
'   * model = 1: la differenza coincide con il valore del modello (40.404 m);
'   * known = 1: la differenza è entro ±15 m dal valore EGM96 noto (43.4167 m);
'   * fieldkeep = 1: `TERRAINZ` non cambia (il campo resta ortometrico);
'   * gridkeep = 1: `SCENE TERRAIN GRID` conserva il flag come le altre opzioni;
'   * resetoff = 1: `SCENE RESET` riporta il geoide a spento;
'   * back = 1: `GEOID off` riporta la superficie alla quota di prima;
'   * bad = 2: un argomento diverso da on/off è un errore BASIC catturabile.
' Gli stessi valori su C99Native, IL, PCode e VM/C.
IMPORT SCENE

CONST LON_W = 11.25
CONST LAT_N = 39.375
CONST DLON = 0.02197265625
CONST DLAT = 0.010986328125
CONST CENTER_LON = 11.260986328125
CONST CENTER_LAT = 39.3695068359375
CONST EGM96 = 43.4167
CONST TOL = 15.0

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
  DIM z0 AS DOUBLE
  DIM z1 AS DOUBLE
  DIM d AS DOUBLE
  DIM r AS LONG

  SCENE RESET
  SCENE VIEW 96, 64, 30, 8000
  SCENE CAMERA 0, 5000, 0, 0, 85
  SCENE TERRAIN RESET
  SCENE TERRAIN MORPH off
  Field()

  PRINT "field="; SCENE.TERRAINZ(CENTER_LON, CENTER_LAT)
  SCENE TERRAIN TILE 14, 8704, 4608
  SCENE TERRAIN UPDATE
  z0 = SCENE.TERRAINMORPHZ(CENTER_LON, CENTER_LAT)
  PRINT "off="; z0

  ' Geoide acceso: la superficie disegnata somma N(lon, lat).
  SCENE TERRAIN GEOID on
  SCENE TERRAIN UPDATE
  z1 = SCENE.TERRAINMORPHZ(CENTER_LON, CENTER_LAT)
  d = z1 - z0
  PRINT "diff="; INT(d * 100 + 0.5) / 100
  PRINT "model="; ABS(ABS(d - 40.404) < 0.01)
  PRINT "known="; ABS(ABS(d - EGM96) <= TOL)
  PRINT "fieldkeep="; ABS(SCENE.TERRAINZ(CENTER_LON, CENTER_LAT) = 100)

  ' Un campo nuovo conserva il flag; il tile ricostruito somma ancora N.
  SCENE TERRAIN GRID 33, LON_W, LAT_N - DLAT, LON_W + DLON, LAT_N
  FOR j = 0 TO 32
    FOR i = 0 TO 32
      SCENE TERRAIN NODE i, j, 100
    NEXT i
  NEXT j
  SCENE TERRAIN ORIGIN CENTER_LON, CENTER_LAT, 0
  SCENE TERRAIN TILE 14, 8704, 4608
  SCENE TERRAIN UPDATE
  PRINT "gridkeep="; ABS(SCENE.TERRAINMORPHZ(CENTER_LON, CENTER_LAT) > 140)

  ' SCENE RESET rimette il geoide a spento: la superficie torna a 100.
  SCENE RESET
  SCENE TERRAIN MORPH off
  SCENE TERRAIN TILE 14, 8704, 4608
  SCENE TERRAIN UPDATE
  PRINT "resetoff="; ABS(SCENE.TERRAINMORPHZ(CENTER_LON, CENTER_LAT) = 100)

  ' GEOID off riporta la superficie alla quota di prima.
  SCENE TERRAIN GEOID on
  SCENE TERRAIN UPDATE
  SCENE TERRAIN GEOID off
  SCENE TERRAIN UPDATE
  PRINT "back="; ABS(SCENE.TERRAINMORPHZ(CENTER_LON, CENTER_LAT) = 100)

  ' Argomento non valido: errore BASIC catturabile, stato di prima.
  r = 0
  TRY
    SCENE TERRAIN GEOID 2
    PRINT "bad= 1"
  CATCH
    PRINT "bad= 2"
  END TRY
END SUB
