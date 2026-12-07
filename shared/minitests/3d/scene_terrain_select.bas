' EXPECT: t0= 16|l0= 17|lo=-1|tr= 36864|st= 1|same= 1|cap= 4|g= 1|lg= 14|back= 1|hyst=  16 / 12 / 4 / 4 / 4 / 1 / 1 / 4 / 16|band= 1|pin= 17|lp= 17|draw= 1|bad= 2|bad= 4|zero= 0 / 0
' P10.3 — selezione LOD e residenza automatica dei tile (piano §P10.3):
' `SCENE TERRAIN SSE | RESIDENT | UPDATE` e le letture SCENE.TERRAINLOD / TERRAINTRIS.
'
' Il campo 3×3 copre ESATTAMENTE un tile lod 14 del profilo geodetico (lo stesso di
' `3d/scene_terrain.bas`), con la cima a 300 m al centro. La camera sta 400 m sopra la
' cima: la discesa parte dai tile che coprono il CAMPO (lod 14) e si spezza finché una
' cella di 33×33 nodi occupa più di 8 pixel di schermo.
'   * l'insieme non dipende dall'ordine di arrivo: due UPDATE con la stessa camera danno
'     lo stesso numero di tile e gli stessi vertici (la geometria è la coda della scena,
'     non si accumula);
'   * `RESIDENT 4` limita le foglie, `SSE 64` (più grossolano) ne chiede meno e a un lod
'     più basso sul centro;
'   * la camera che si allontana a passi di 20-40 m attraversa le due soglie: tra
'     target/2 e target l'insieme NON torna foglia (isteresi), e la stessa camera a
'     720 m dà 4 tile salendo e 1 scendendo;
'   * `TILE 14, 8704, 4608` PINNA il padre: un tile in più, il lod del centro resta il
'     più fine della selezione;
'   * TERRAINTRIS = 2304 per tile (2048 della griglia + 256 dell'anello di skirt), e
'     STATS("terrain_tiles"/"terrain_tris") sono alias;
'   * RENDER ricalcola la selezione da sé (non serve UPDATE) e disegna il terreno.
' Gli stessi valori su C99Native, IL, PCode e VM/C.
IMPORT SCENE

CONST LON0 = 11.25
CONST LAT0 = 39.364013671875
CONST DLON = 0.02197265625
CONST DLAT = 0.010986328125
CONST CLON = 11.260986328125
CONST CLAT = 39.3695068359375

SUB Main()
  DIM i AS LONG
  DIM j AS LONG
  DIM t AS LONG
  DIM v AS LONG
  DIM r AS LONG
  DIM n0 AS LONG
  DIM n1 AS LONG
  DIM n2 AS LONG
  DIM n3 AS LONG
  DIM n4 AS LONG
  DIM n5 AS LONG
  DIM m1 AS LONG
  DIM m2 AS LONG
  DIM m3 AS LONG

  SCENE RESET
  ' Far 8000: il tronco copre il campo, la selezione non è tagliata dal far.
  SCENE VIEW 96, 64, 60, 8000

  SCENE TERRAIN RESET
  SCENE TERRAIN GRID 3, LON0, LAT0, LON0 + DLON, LAT0 + DLAT
  FOR j = 0 TO 2
    FOR i = 0 TO 2
      SCENE TERRAIN NODE i, j, 50
    NEXT i
  NEXT j
  SCENE TERRAIN NODE 1, 1, 300
  SCENE TERRAIN ORIGIN CLON, CLAT, 0

  ' Camera 400 m sopra la cima, inclinata sul campo: la discesa deve spezzare.
  SCENE CAMERA 0, 400, 0, 0, -60
  SCENE TERRAIN SSE 8
  SCENE TERRAIN RESIDENT 64
  SCENE TERRAIN UPDATE
  PRINT "t0="; SCENE.TERRAINTILES()
  PRINT "l0="; SCENE.TERRAINLOD(CLON, CLAT)
  PRINT "lo="; SCENE.TERRAINLOD(0, 0)
  PRINT "tr="; SCENE.TERRAINTRIS()
  r = 0
  IF SCENE.TERRAINTRIS() = SCENE.TERRAINTILES() * 2304 THEN r = 1
  PRINT "st="; r
  t = SCENE.TERRAINTILES()
  v = SCENE.VERTS()

  ' Secondo UPDATE con la stessa camera: stesso insieme, nessun vertice in più.
  SCENE TERRAIN UPDATE
  r = 0
  IF SCENE.TERRAINTILES() = t AND SCENE.VERTS() = v THEN r = 1
  PRINT "same="; r

  ' Il tetto dei residenti limita le foglie.
  SCENE TERRAIN RESIDENT 4
  SCENE TERRAIN UPDATE
  PRINT "cap="; SCENE.TERRAINTILES()

  ' Un errore a schermo più grosso chiede meno tile, e più grossolani sul centro.
  SCENE TERRAIN SSE 64
  SCENE TERRAIN UPDATE
  PRINT "g="; SCENE.TERRAINTILES()
  PRINT "lg="; SCENE.TERRAINLOD(CLON, CLAT)

  ' Tornando ai parametri di prima l'insieme è quello di prima, al vertice.
  SCENE TERRAIN SSE 8
  SCENE TERRAIN RESIDENT 64
  SCENE TERRAIN UPDATE
  r = 0
  IF SCENE.TERRAINTILES() = t AND SCENE.VERTS() = v THEN r = 1
  PRINT "back="; r

  ' ── isteresi del merge (§P10.3.4): la camera si allontana a piccoli passi
  ' attraverso la soglia dello split, poi torna. Con questo campo (un tile lod 14)
  ' e la vista 96×64 fov 60 l'SSE della radice vale 59,2·64/(1,1547·(h−301)):
  '   > 8  → h < ~711 (spezza),   < 4 → h > ~1121 (si richiude).
  ' Tra le due soglie l'insieme resta com'era: la stessa camera (720) dà 4 tile
  ' salendo e 1 scendendo, perché il 4 è la memoria dell'isteresi, non l'SSE.
  SCENE CAMERA 0, 400, 0, 0, -60
  SCENE TERRAIN UPDATE
  n0 = SCENE.TERRAINTILES()
  SCENE CAMERA 0, 700, 0, 0, -60
  SCENE TERRAIN UPDATE
  n1 = SCENE.TERRAINTILES()
  SCENE CAMERA 0, 720, 0, 0, -60
  SCENE TERRAIN UPDATE
  n2 = SCENE.TERRAINTILES()
  SCENE CAMERA 0, 760, 0, 0, -60
  SCENE TERRAIN UPDATE
  n3 = SCENE.TERRAINTILES()
  SCENE CAMERA 0, 1100, 0, 0, -60
  SCENE TERRAIN UPDATE
  n4 = SCENE.TERRAINTILES()
  SCENE CAMERA 0, 1140, 0, 0, -60
  SCENE TERRAIN UPDATE
  n5 = SCENE.TERRAINTILES()
  ' Scendendo, la stessa camera di prima dà l'insieme "fresco".
  SCENE CAMERA 0, 720, 0, 0, -60
  SCENE TERRAIN UPDATE
  m1 = SCENE.TERRAINTILES()
  ' Sotto la soglia dello split l'albero si riapre, e a 400 torna quello di partenza.
  SCENE CAMERA 0, 700, 0, 0, -60
  SCENE TERRAIN UPDATE
  m2 = SCENE.TERRAINTILES()
  SCENE CAMERA 0, 400, 0, 0, -60
  SCENE TERRAIN UPDATE
  m3 = SCENE.TERRAINTILES()
  PRINT "hyst= "; n0; "/"; n1; "/"; n2; "/"; n3; "/"; n4; "/"; n5; "/"; m1; "/"; m2; "/"; m3
  r = 0
  IF n2 > 1 AND n4 > 1 AND n5 = 1 AND m1 = 1 AND m2 > 1 AND m3 = t THEN r = 1
  PRINT "band="; r

  ' TILE PINNA il padre: un tile in più, il lod del centro resta quello fine.
  SCENE TERRAIN TILE 14, 8704, 4608
  PRINT "pin="; SCENE.TERRAINTILES()
  PRINT "lp="; SCENE.TERRAINLOD(CLON, CLAT)

  ' RENDER ricalcola da sé e disegna la scena del terreno.
  SCENE CAMERA 0, 400, 0, 0, -60
  SCENE RENDER
  r = 0
  IF SCENE.DRAWN() > 0 THEN r = 1
  PRINT "draw="; r

  ' Parametri fuori scala: errori BASIC catturabili, la scena resta.
  TRY
    SCENE TERRAIN SSE 0
    PRINT "bad= 1"
  CATCH
    PRINT "bad= 2"
  END TRY
  TRY
    SCENE TERRAIN RESIDENT 300
    PRINT "bad= 3"
  CATCH
    PRINT "bad= 4"
  END TRY

  SCENE TERRAIN RESET
  PRINT "zero="; SCENE.TERRAINTILES(); "/"; SCENE.TERRAINTRIS()
END SUB
