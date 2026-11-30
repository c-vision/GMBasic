' Sample: COLLIDE  (AABB)  contro  COLLIDEPIXELS  (PIXEL OPACHI).
' Due sprite 4x4 con la meta' OPACA complementare: scorrendo la seconda da destra verso
' sinistra si vede il tratto in cui i RETTANGOLI si sovrappongono (COLLIDE = -1) mentre i
' pixel opachi sono ancora disgiunti (COLLIDEPIXELS = 0); da 10 in giu' collidono davvero.
' I valori si raccolgono a schermo grafico e si stampano dopo SCREEN 0 (con SCREEN attivo
' PRINT scrive sulla console grafica, non su stdout, e le gambe sembrerebbero mute).
IMPORT GRAPHICS

SUB Main()
  DIM dir AS STRING
  dir = PROJECTFOLDER() + "/../../samples/Fixtures"

  SCREEN 12
  DIM sinistra AS LONG
  DIM destra AS LONG
  SPRITE LOAD dir + "/sprite_half_l.png", sinistra
  SPRITE LOAD dir + "/sprite_half_r.png", destra
  SPRITE SET POSITION sinistra, 10, 10

  DIM xs(7)
  DIM aa(7)
  DIM px(7)
  DIM i AS INTEGER
  DIM x AS INTEGER
  i = 0
  FOR x = 14 TO 8 STEP -1
    SPRITE SET POSITION destra, x, 10
    SYNC
    xs(i) = x
    aa(i) = COLLIDE(sinistra, destra)
    px(i) = COLLIDEPIXELS(sinistra, destra)
    i = i + 1
  NEXT x
  SCREEN 0

  PRINT " x   aabb  pixel"
  FOR i = 0 TO 6
    PRINT xs(i); aa(i); px(i)
  NEXT i
END SUB
