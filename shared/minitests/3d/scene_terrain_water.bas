' EXPECT: abovekeep= 1|diff= 1|shallowdeep= 1|shallowgt= 1|deepdiff= 1|v= 2178|t= 4096|shallow= 7446469|deep= 1854329|same1= 1|timediff= 1|timeback= 1|tick= 1|bad= 2|offsame= 1|offhash= 1|offcount= 1
' P11.5 — `SCENE TERRAIN WATER z [, colore]`: un piano d'acqua sul rilievo.
'
' Il campo 33×33 copre esattamente il tile lod 14 (8704, 4608): tre fasce a
' colonne — ovest 0 m (fondo, profondità 50), centro 40 m (riva, profondità 10),
' est 100 m (sopra il pelo). Acqua a quota 50 m. La camera guarda quasi
' dall'alto (y = 1500, pitch −88, fov 30).
'
'   * abovekeep = 1: il lato EST (terreno a 100 m) resta identico a prima — il
'     pixel sopra il pelo è il terreno, non l'acqua;
'   * diff = 1: accesa l'acqua il frame cambia;
'   * shallowdeep = 1: il centro (profondità 10) e l'ovest (profondità 50) hanno
'     pixel diversi — il colore dipende dalla profondità;
'   * shallowgt = 1: la riva è più chiara del fondo;
'   * deepdiff = 1: il pixel ovest prima/acqua è quello del terreno, dopo è acqua;
'   * same1 = 1: due RENDER allo stesso `SCENE TIME` danno lo stesso hash;
'   * timediff = 1: a un istante diverso l'onda cambia il frame;
'   * timeback = 1: tornando all'istante di prima l'hash torna uguale;
'   * tick = 1: `WORLD TICK` non cambia i conteggi (vertici/triangoli);
'   * bad = 2: una quota fuori dal rilievo (500 m su 0..100) è un errore BASIC
'     catturabile;
'   * offsame/offhash = 1: `SCENE TERRAIN WATER 0` riporta pixel e hash identici
'     a prima dell'acqua;
'   * offcount = 1: toglie il piano dalla scena (vertici e triangoli tornano).
' Gli stessi valori su C99Native, IL, PCode e VM/C.
IMPORT SCENE
IMPORT WORLD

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
  DIM before AS LONG
  DIM above AS LONG
  DIM above0 AS LONG
  DIM ok AS LONG
  DIM mid AS LONG
  DIM deep AS LONG
  DIM v0 AS LONG
  DIM t0 AS LONG

  SCENE RESET
  SCENE VIEW 96, 64, 30, 8000
  SCENE TERRAIN RESET
  SCENE TERRAIN GRID 33, LON_W, LAT_N - DLAT, LON_W + DLON, LAT_N
  FOR j = 0 TO 32
    FOR i = 0 TO 32
      IF i <= 10 THEN
        SCENE TERRAIN NODE i, j, 0
      ELSEIF i <= 21 THEN
        SCENE TERRAIN NODE i, j, 40
      ELSE
        SCENE TERRAIN NODE i, j, 100
      END IF
    NEXT i
  NEXT j
  SCENE TERRAIN ORIGIN LON_W + DLON / 2, LAT_N - DLAT / 2, 0
  SCENE TERRAIN SKIRT 0
  SCENE TERRAIN TILE 14, 8704, 4608
  SCENE CAMERA 0, 1500, 0, 0, -88
  SCENE RENDER
  h0 = SCENE.HASH()
  above0 = SCENE.PIXEL(8, 32)
  before = SCENE.PIXEL(80, 32)
  v0 = SCENE.VERTS()
  t0 = SCENE.TRIS()

  ' Acqua a 50 m con il colore di default: tre fasce, il piano entra in coda.
  SCENE TERRAIN WATER 50
  SCENE RENDER
  above = SCENE.PIXEL(8, 32)
  mid = SCENE.PIXEL(48, 32)
  deep = SCENE.PIXEL(80, 32)
  PRINT "abovekeep="; ABS(above = above0)
  PRINT "diff="; ABS(SCENE.HASH() <> h0)
  PRINT "shallowdeep="; ABS(mid <> deep)
  PRINT "shallowgt="; ABS(mid > deep)
  PRINT "deepdiff="; ABS(deep <> before)
  PRINT "v="; SCENE.VERTS()
  PRINT "t="; SCENE.TRIS()
  PRINT "shallow="; mid
  PRINT "deep="; deep

  ' Onda deterministica: stesso istante = stesso frame, istante diverso = frame
  ' diverso, ritorno all'istante di prima = hash di prima.
  SCENE TIME 1
  SCENE RENDER
  h1 = SCENE.HASH()
  SCENE RENDER
  h2 = SCENE.HASH()
  SCENE TIME 2
  SCENE RENDER
  h3 = SCENE.HASH()
  PRINT "same1="; ABS(h1 = h2)
  PRINT "timediff="; ABS(h1 <> h3)
  SCENE TIME 1
  SCENE RENDER
  PRINT "timeback="; ABS(SCENE.HASH() = h1)

  ' WORLD TICK non tocca la geometria dell'acqua.
  WORLD TICK 0.5
  SCENE RENDER
  ok = 0
  IF SCENE.VERTS() = 2178 THEN
    IF SCENE.TRIS() = 4096 THEN ok = 1
  END IF
  PRINT "tick="; ok

  ' Quota fuori dal rilievo: errore BASIC catturabile.
  TRY
    SCENE TERRAIN WATER 500
    PRINT "bad= 1"
  CATCH
    PRINT "bad= 2"
  END TRY

  ' Spenta l'acqua: pixel, hash e conteggi tornano quelli di prima.
  SCENE TIME 0
  SCENE TERRAIN WATER 0
  SCENE RENDER
  PRINT "offsame="; ABS(SCENE.PIXEL(80, 32) = before)
  PRINT "offhash="; ABS(SCENE.HASH() = h0)
  ok = 0
  IF SCENE.VERTS() = v0 THEN
    IF SCENE.TRIS() = t0 THEN ok = 1
  END IF
  PRINT "offcount="; ok
END SUB
