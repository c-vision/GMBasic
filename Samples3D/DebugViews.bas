' DebugViews.bas — `SCENE DEBUG 0..3`: la stessa scena in quattro fotogrammi.
'
' L'overlay è diagnostico e cumulativo:
'   0 = spento            → DebugOff.png
'   1 = wireframe         → DebugWire.png    (bordi dei triangoli DISEGNATI)
'   2 = + frustum         → DebugFrustum.png (spigoli del tronco di vista)
'   3 = + normali         → DebugNormals.png (un segmento per vertice)
'
' Il valore pratico: un difetto del rasterizzatore (buco, winding sbagliato, clip,
' back-face scartata) si VEDE nel wireframe — il bordo di un triangolo che manca o
' che attraversa una faccia — invece di dedurlo dal confronto fra golden.
'
' I quattro PNG si possono confrontare a occhio o con gmbimgdiff: cambia solo
' l'overlay, la scena sotto è la stessa e lo dicono gli hash.
IMPORT SCENE

SUB Main()
  DIM h AS LONG

  SCENE RESET
  SCENE VIEW 320, 150, 60
  SCENE TEXTURE 8

  ' ── scena: cubo, piano con normali, colonnine ──────────────────────────
  SCENE OBJECT 220, 90, 60
  SCENE BOX -1, 0, -1, 1, 2, 1

  SCENE OBJECT 90, 150, 220
  SCENE VERTEX -12, 0, -12, 0, 0, 0, 1, 0
  SCENE VERTEX -12, 0,  12, 0, 8, 0, 1, 0
  SCENE VERTEX  12, 0,  12, 8, 8, 0, 1, 0
  SCENE VERTEX  12, 0, -12, 8, 0, 0, 1, 0
  SCENE QUAD 0, 1, 2, 3

  FOR gx = 0 TO 4
    SCENE OBJECT 120 + gx * 20, 160, 90
    SCENE BOX -0.3, 0, -0.3, 0.3, 1.2, 0.3
    SCENE OBJPOS gx * 3 - 6, 0, 2, 0
  NEXT gx

  SCENE CAMERA 9, 6, 14, 205, -14

  ' ── i quattro fotogrammi ──────────────────────────────────────────────
  SCENE DEBUG 0
  SCENE RENDER
  h = SCENE.HASH()
  PRINT "DEBUG 0 (spento):    hash="; h; " drawn="; SCENE.DRAWN()
  SCENE SAVE "DebugOff.png"

  SCENE DEBUG 1
  SCENE RENDER
  h = SCENE.HASH()
  PRINT "DEBUG 1 (wireframe): hash="; h; " drawn="; SCENE.DRAWN()
  SCENE SAVE "DebugWire.png"

  SCENE DEBUG 2
  SCENE RENDER
  h = SCENE.HASH()
  PRINT "DEBUG 2 (+frustum):  hash="; h; " drawn="; SCENE.DRAWN()
  SCENE SAVE "DebugFrustum.png"

  SCENE DEBUG 3
  SCENE RENDER
  h = SCENE.HASH()
  PRINT "DEBUG 3 (+normali):  hash="; h; " drawn="; SCENE.DRAWN()
  SCENE SAVE "DebugNormals.png"

  ' Il modo 0 torna al frame di partenza: nessun residuo dell'overlay.
  SCENE DEBUG 0
  SCENE RENDER
  PRINT "di nuovo 0:          hash="; SCENE.HASH()
  PRINT "quattro PNG: DebugOff.png, DebugWire.png, DebugFrustum.png, DebugNormals.png"
END SUB
