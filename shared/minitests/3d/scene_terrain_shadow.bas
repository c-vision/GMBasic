' EXPECT: offsame= 1|diff= 1|litkeep= 1|dark= 1|litgt= 1|on= 7503195|dark= 1776917|back= 1|off= 7503195|offdark= 7503195
' P11.4 — `SCENE TERRAIN SHADOW on|off`: il rilievo fa ombra a se stesso.
'
' Il campo 33×33 copre esattamente il tile lod 14 (8704, 4608): una cresta
' lungo il meridiano centrale (colonna i = 16) alta 300 m, terreno piatto altrove.
' Luce a 45° da EST (vettore verso la luce 0.7071, 0.7071, 0): i raggi scendono
' verso ovest e la cresta proietta ~300 m di ombra sul piano a ovest. La camera
' guarda quasi dall'alto (y = 1500, pitch −88, fov 30): la cresta divide il
' frame in due piani uguali.
'
'   * offsame = 1: con SHADOW spenta i due piani (est e ovest) hanno lo stesso
'     pixel — stessa quota e stessa normale piatta, la differenza non è la luce;
'   * diff = 1: accesa l'ombra l'hash del frame cambia;
'   * litkeep = 1: il lato EST (davanti alla luce) resta com'era — l'ombra non
'     tocca chi è in luce;
'   * dark = 1: il lato OVEST (dietro la cresta) si scurisce;
'   * litgt = 1: il pixel in luce è più luminoso di quello in ombra;
'   * back = 1: `SHADOW off` riporta il frame all'hash di prima, identico;
'   * on/off = i due pixel misurati (luce | ombra) prima e dopo.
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
  DIM lit0 AS LONG
  DIM dark0 AS LONG
  DIM lit1 AS LONG
  DIM dark1 AS LONG

  SCENE RESET
  SCENE VIEW 96, 64, 30, 8000
  SCENE TERRAIN RESET
  SCENE TERRAIN GRID 33, LON_W, LAT_N - DLAT, LON_W + DLON, LAT_N
  FOR j = 0 TO 32
    FOR i = 0 TO 32
      IF i = 16 THEN
        SCENE TERRAIN NODE i, j, 300
      ELSE
        SCENE TERRAIN NODE i, j, 0
      END IF
    NEXT i
  NEXT j
  SCENE TERRAIN ORIGIN LON_W + DLON / 2, LAT_N - DLAT / 2, 0
  SCENE TERRAIN SKIRT 0
  SCENE LIGHT 0.7071067811865476, 0.7071067811865476, 0, 255
  SCENE TERRAIN SHADOW off
  SCENE TERRAIN TILE 14, 8704, 4608
  SCENE CAMERA 0, 1500, 0, 0, -88
  SCENE RENDER
  h0 = SCENE.HASH()
  lit0 = SCENE.PIXEL(30, 32)
  dark0 = SCENE.PIXEL(58, 32)

  ' Ombra accesa: il lato ovest si scurisce, quello est resta in luce.
  SCENE TERRAIN SHADOW on
  SCENE RENDER
  h1 = SCENE.HASH()
  lit1 = SCENE.PIXEL(30, 32)
  dark1 = SCENE.PIXEL(58, 32)
  PRINT "offsame="; ABS(lit0 = dark0)
  PRINT "diff="; ABS(h1 <> h0)
  PRINT "litkeep="; ABS(lit1 = lit0)
  PRINT "dark="; ABS(dark1 < dark0)
  PRINT "litgt="; ABS(lit1 > dark1)
  PRINT "on="; lit1
  PRINT "dark="; dark1

  ' Ombra spenta: il frame torna identico a prima.
  SCENE TERRAIN SHADOW off
  SCENE RENDER
  h2 = SCENE.HASH()
  PRINT "back="; ABS(h2 = h0)
  PRINT "off="; SCENE.PIXEL(30, 32)
  PRINT "offdark="; SCENE.PIXEL(58, 32)
END SUB
