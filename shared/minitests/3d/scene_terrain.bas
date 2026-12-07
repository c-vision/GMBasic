' EXPECT: t0= 0|v0= 0|tz0= 300|tz1= 200|tz2= 0|t1= 1|v1= 1|v2= 0|tris= 2304|verts= 1217|t2= 1|verts2= 1217|draw= 1|bad= 2
' P10 — terreno georeferenziato (piano §P10.2): `SCENE TERRAIN RESET|GRID|NODE|ORIGIN|TILE`
' e le letture SCENE.TERRAINZ / TERRAINVALID / TERRAINTILES.
'
' Il campo di altezza è un 3×3 che copre ESATTAMENTE l'extent del tile 14/8704/4608 del profilo
' geodetico (lon 11.25..11.27197265625, lat 39.364013671875..39.375, ~1,9 km di lato): così la
' griglia del tile (33 nodi) campiona il campo e la quota del centro si legge senza
' approssimazioni di bordo. Nodi a 100 m, centro a 300 m:
'   * TERRAINZ sul nodo centrale     → 300 (il nodo si legge al bit);
'   * TERRAINZ a metà fra due righe  → 200 (media bilineare);
'   * TERRAINZ fuori dall'extent     → 0 (il campo non inventa una quota);
'   * TERRAINVALID prima del tile    → 0, dopo → 1;
'   * un secondo TILE dello stesso tile NON duplica i vertici (ricostruzione in coda);
'   * RENDER disegna i 2304 triangoli del tile (2048 della griglia + 256 dell'anello
'     di skirt di P10.4): il terreno è una scena mesh come le altre.
' Gli stessi valori su C99Native, IL, PCode e VM/C.
IMPORT SCENE

SUB Main()
  DIM i AS LONG
  DIM j AS LONG
  DIM r AS LONG

  SCENE RESET
  SCENE VIEW 96, 64, 60

  ' Campo 3×3 sull'extent del tile 14/8704/4608, poi il centro a 300 m.
  SCENE TERRAIN RESET
  PRINT "t0="; SCENE.TERRAINTILES()
  PRINT "v0="; SCENE.TERRAINVALID(11.260986328125, 39.3695068359375)

  SCENE TERRAIN GRID 3, 11.25, 39.364013671875, 11.27197265625, 39.375
  FOR j = 0 TO 2
    FOR i = 0 TO 2
      SCENE TERRAIN NODE i, j, 100
    NEXT i
  NEXT j
  SCENE TERRAIN NODE 1, 1, 300

  PRINT "tz0="; SCENE.TERRAINZ(11.260986328125, 39.3695068359375)
  PRINT "tz1="; SCENE.TERRAINZ(11.260986328125, 39.37225341796875)
  PRINT "tz2="; SCENE.TERRAINZ(0, 0)

  ' Ancora ENU al nodo centrale: il tile cade sull'origine della scena.
  SCENE TERRAIN ORIGIN 11.260986328125, 39.3695068359375, 0
  SCENE TERRAIN TILE 14, 8704, 4608
  PRINT "t1="; SCENE.TERRAINTILES()
  PRINT "v1="; SCENE.TERRAINVALID(11.260986328125, 39.3695068359375)
  PRINT "v2="; SCENE.TERRAINVALID(50, 10)
  PRINT "tris="; SCENE.TRIS()
  PRINT "verts="; SCENE.VERTS()

  ' Ricostruire lo stesso tile non accumula geometria: è la coda della scena.
  SCENE TERRAIN TILE 14, 8704, 4608
  PRINT "t2="; SCENE.TERRAINTILES()
  PRINT "verts2="; SCENE.VERTS()

  ' Camera dentro il tronco di vista della scena (`SCENE VIEW` a tre argomenti proietta
  ' con il far di default 300): 400 m sopra il livello del mare (sopra la cima a 300),
  ' 200 m a sud dell'ancora, inclinata sul terreno.
  SCENE CAMERA 0, 400, -200, 0, -60
  SCENE RENDER
  r = 0
  IF SCENE.DRAWN() > 0 THEN r = 1
  PRINT "draw="; r

  ' Senza campo il tile è un errore BASIC catturabile, non un no-op.
  SCENE TERRAIN RESET
  TRY
    SCENE TERRAIN TILE 14, 8704, 4608
    PRINT "bad= 1"
  CATCH
    PRINT "bad= 2"
  END TRY
END SUB
