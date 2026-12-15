' EXPECT: t2= 2|v2= 2434|tr2= 4608|t3= 3|v3= 3585|t4= 4|v4= 4769|tr4= 9216|s0= 4|sv0= 4257|str= 8192|draw= 1
' P11.3 — stitching a indici condivisi: i vertici di bordo fra tile pinnati
' adiacenti dello stesso passo non si duplicano (un solo oggetto per gruppo).
'
' Il campo 3×3 copre quattro tile lod 14 in fila sulla stessa riga (8704..8707,
' 4608); quote costanti a 100, camera che guarda in su (nessun tile automatico,
' solo i PINNATI). Ogni tile ha 1089 nodi + 128 vertici di skirt = 1217:
'   * t2/v2/tr2 = 2/2434/4608: due tile NON adiacenti (8704 e 8706) non
'     condividono niente: 2 × 1217 = 2434 vertici, 2 × 2304 triangoli;
'   * t3/v3 = 3/3585: aggiungendo il tile in mezzo (8705) i due lati condivisi
'     tolgono 2 × 33 nodi di bordo: 3 × 1217 − 66 = 3585;
'   * t4/v4/tr4 = 4/4769/9216: il quarto tile (8707) toglie un altro lato:
'     4 × 1217 − 3 × 33 = 4769 vertici, i triangoli restano 4 × 2304 = 9216;
'   * s0/sv0/str = 4/4257/8192: con `SKIRT 0` spariscono i 4 × 128 vertici
'     dell'anello (e 4 × 256 triangoli): restano 4 × 1089 − 3 × 33 = 4257
'     vertici e 4 × 2048 = 8192 triangoli;
'   * draw = 1: il frame con i quattro tile stitched disegna davvero.
' Gli stessi valori su C99Native, IL, PCode e VM/C.
IMPORT SCENE

CONST LON_W = 11.25
CONST LAT_N = 39.375
CONST DLON = 0.02197265625
CONST DLAT = 0.010986328125

SUB Main()
  DIM i AS LONG
  DIM j AS LONG
  DIM r AS LONG

  SCENE RESET
  SCENE VIEW 96, 64, 60, 8000
  SCENE CAMERA 0, 5000, 0, 0, 85

  SCENE TERRAIN RESET
  SCENE TERRAIN GRID 3, LON_W, LAT_N - DLAT, LON_W + DLON * 4, LAT_N
  FOR j = 0 TO 2
    FOR i = 0 TO 2
      SCENE TERRAIN NODE i, j, 100
    NEXT i
  NEXT j
  SCENE TERRAIN ORIGIN LON_W + DLON * 2, LAT_N - DLAT / 2, 0

  ' Due tile non adiacenti: nessun vertice condiviso.
  SCENE TERRAIN TILE 14, 8704, 4608
  SCENE TERRAIN TILE 14, 8706, 4608
  PRINT "t2="; SCENE.TERRAINTILES()
  PRINT "v2="; SCENE.VERTS()
  PRINT "tr2="; SCENE.TERRAINTRIS()

  ' Aggiunto il tile in mezzo: due lati condivisi (66 vertici in meno).
  SCENE TERRAIN TILE 14, 8705, 4608
  PRINT "t3="; SCENE.TERRAINTILES()
  PRINT "v3="; SCENE.VERTS()

  ' Il quarto tile: tre lati condivisi (99 vertici in meno), triangoli invariati.
  SCENE TERRAIN TILE 14, 8707, 4608
  PRINT "t4="; SCENE.TERRAINTILES()
  PRINT "v4="; SCENE.VERTS()
  PRINT "tr4="; SCENE.TERRAINTRIS()

  ' Skirt spenta: restano i soli nodi (condivisi) e i triangoli della griglia.
  SCENE TERRAIN SKIRT 0
  SCENE TERRAIN UPDATE
  PRINT "s0="; SCENE.TERRAINTILES()
  PRINT "sv0="; SCENE.VERTS()
  PRINT "str="; SCENE.TERRAINTRIS()

  ' Il gruppo condiviso è un oggetto mesh normale: disegna.
  SCENE CAMERA 0, 1000, -2000, 0, -30
  SCENE RENDER
  r = 0
  IF SCENE.DRAWN() > 0 THEN r = 1
  PRINT "draw="; r
END SUB
