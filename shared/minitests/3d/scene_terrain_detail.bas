' EXPECT: base= 1776917|flatkeep= 1|diff= 1|bright= 1|slope= 7503195|expected= 1|perioddiff= 1|bad= 2|offhash= 1|offpix= 1|ondiff= 1|gridkeep= 1
' P11.6 — `SCENE TERRAIN DETAIL "file.png" [, metri]`: normal map ripetuta.
'
' Il campo 33×33 copre il tile lod 14 (8704, 4608), piano a quota 100. Luce
' orizzontale da EST (1, 0, 0) a livello 255: con la normale piatta (0, 1, 0)
' il versante non guarda la luce e il pixel è quello dell'ambiente (1776917).
' Camera quasi dall'alto (y = 1500, pitch −88, fov 30).
'
'   * base = 1776917: senza dettaglio, normale piatta e luce da est;
'   * flatkeep = 1: una normal map piatta (128,128,255) lascia la normale
'     identica, quindi il frame è bit-identico a prima del dettaglio;
'   * diff = 1: la mappa con pendice a est (255,128,255) cambia il frame;
'   * bright = 1: la pendice guarda la luce, il pixel è più luminoso;
'   * slope / expected = 1: il fattore di luce atteso per una normale a 45°
'     verso la luce (N·L = 0.7071, 0.18 + 0.82·0.7071 → livello 194) dà
'     esattamente il pixel 7503195 con la tinta del terreno (150,165,120);
'   * perioddiff = 1: cambiando il periodo in metri cambia la ripetizione della
'     texture campionata (stessa immagine, 5000 m contro 200 m);
'   * bad = 2: un periodo non valido (0) è un errore BASIC catturabile;
'   * offhash / offpix = 1: `DETAIL ""` riporta hash e pixel identici a prima;
'   * gridkeep = 1: `SCENE TERRAIN GRID` conserva il dettaglio come l'immagine,
'     quindi il rilievo ricostruito è ancora vestito dalla normal map.
' Gli stessi valori su C99Native, IL, PCode e VM/C.
IMPORT SCENE

CONST LON_W = 11.25
CONST LAT_N = 39.375
CONST DLON = 0.02197265625
CONST DLAT = 0.010986328125

SUB Main()
  DIM i AS LONG
  DIM j AS LONG
  DIM h0 AS LONG
  DIM h1 AS LONG
  DIM h2 AS LONG
  DIM h3 AS LONG
  DIM p0 AS LONG
  DIM p1 AS LONG

  SCENE RESET
  SCENE VIEW 96, 64, 30, 8000
  SCENE TERRAIN RESET
  SCENE TERRAIN GRID 33, LON_W, LAT_N - DLAT, LON_W + DLON, LAT_N
  FOR j = 0 TO 32
    FOR i = 0 TO 32
      SCENE TERRAIN NODE i, j, 100
    NEXT i
  NEXT j
  SCENE TERRAIN ORIGIN LON_W + DLON / 2, LAT_N - DLAT / 2, 0
  SCENE TERRAIN SKIRT 0
  SCENE LIGHT 1, 0, 0, 255
  SCENE TERRAIN TILE 14, 8704, 4608
  SCENE CAMERA 0, 1500, 0, 0, -88

  ' Frame di riferimento: nessun dettaglio, normale piatta.
  SCENE RENDER
  h0 = SCENE.HASH()
  p0 = SCENE.PIXEL(48, 32)
  PRINT "base="; p0

  ' Normal map piatta (128,128,255): la normale non cambia, frame identico.
  SCENE TERRAIN DETAIL "terrain_normal_flat.png"
  SCENE RENDER
  PRINT "flatkeep="; ABS(SCENE.HASH() = h0)

  ' Normal map con pendice a est a 45° (255,128,255): il fattore di luce
  ' cambia del valore atteso dal N·L = 0.7071.
  SCENE TERRAIN DETAIL "terrain_normal_east.png", 64
  SCENE RENDER
  h1 = SCENE.HASH()
  p1 = SCENE.PIXEL(48, 32)
  PRINT "diff="; ABS(h1 <> h0)
  PRINT "bright="; ABS(p1 > p0)
  PRINT "slope="; p1
  PRINT "expected="; ABS(p1 = 7503195)

  ' La texture è ripetuta con il periodo dichiarato: due periodi diversi
  ' campionano la stessa immagine a scala diversa.
  SCENE TERRAIN DETAIL "terrain_drape_halves.png", 5000
  SCENE RENDER
  h2 = SCENE.HASH()
  SCENE TERRAIN DETAIL "terrain_drape_halves.png", 200
  SCENE RENDER
  h3 = SCENE.HASH()
  PRINT "perioddiff="; ABS(h2 <> h3)

  ' Periodo non valido: errore BASIC catturabile, stato di prima.
  TRY
    SCENE TERRAIN DETAIL "terrain_normal_east.png", 0
    PRINT "bad= 1"
  CATCH
    PRINT "bad= 2"
  END TRY

  ' `DETAIL ""` toglie la normal map: hash e pixel di prima, identici.
  SCENE TERRAIN DETAIL ""
  SCENE RENDER
  PRINT "offhash="; ABS(SCENE.HASH() = h0)
  PRINT "offpix="; ABS(SCENE.PIXEL(48, 32) = p0)

  ' Un campo nuovo (GRID) conserva il dettaglio come conserva l'immagine.
  SCENE TERRAIN DETAIL "terrain_normal_east.png", 64
  SCENE RENDER
  PRINT "ondiff="; ABS(SCENE.HASH() <> h0)
  SCENE TERRAIN GRID 33, LON_W, LAT_N - DLAT, LON_W + DLON, LAT_N
  FOR j = 0 TO 32
    FOR i = 0 TO 32
      SCENE TERRAIN NODE i, j, 100
    NEXT i
  NEXT j
  SCENE TERRAIN ORIGIN LON_W + DLON / 2, LAT_N - DLAT / 2, 0
  SCENE TERRAIN SKIRT 0
  SCENE TERRAIN TILE 14, 8704, 4608
  SCENE RENDER
  PRINT "gridkeep="; ABS(SCENE.HASH() <> h0)
  SCENE TERRAIN DETAIL ""
END SUB
