' SplitHud.bas — `SCENE VIEW x, y, w, h, fov`: due regioni 3D nella STESSA pagina 2D.
'
' Il caso d'uso della forma a cinque argomenti: il frame del motore non finisce per forza
' nell'angolo in alto a sinistra della pagina, ma in un sotto-rettangolo dichiarato — con
' scissor ai bordi della pagina. Qui la pagina 320x180 ospita:
'
'   1. la vista principale a tutto schermo (0, 0, 320, 180);
'   2. un pannello HUD 3D di 96x54 in basso a destra (220, 122), con un'altra camera.
'
' I due frame convivono perché PRESENT scrive SOLO il rettangolo della vista corrente: la
' vista principale non viene cancellata dal pannello. È la stessa proprietà che rende
' possibile lo split-screen (due viste una accanto all'altra) e una minimappa 3D.
'
' 320x150 è la risoluzione dell'accettazione di P3; qui la pagina è 320x180 perché il
' pannello deve stare dentro senza sbordare.
IMPORT SCENE
IMPORT GRAPHICS

SUB Main()
  DIM v AS LONG
  DIM principale AS LONG
  DIM pannello_prima AS LONG

  CANVAS NEW 320, 180 INTO pg
  CANVAS USE pg
  CANVAS CLEAR pg, 1

  ' ── 1. vista principale: cubo e piano a tutto schermo ───────────────────
  SCENE RESET
  SCENE VIEW 0, 0, 320, 180, 60
  SCENE TEXTURE 8
  SCENE OBJECT 220, 90, 60
  SCENE BOX -1, 0, -1, 1, 2, 1
  SCENE OBJECT 90, 150, 220
  SCENE VERTEX -12, 0, -12, 0, 0
  SCENE VERTEX -12, 0,  12, 0, 8
  SCENE VERTEX  12, 0,  12, 8, 8
  SCENE VERTEX  12, 0, -12, 8, 0
  SCENE QUAD 0, 1, 2, 3
  SCENE CAMERA 9, 6, 14, 210, -14
  SCENE RENDER
  SCENE PRESENT
  PRINT "vista principale: "; SCENE.DRAWN(); " triangoli disegnati"
  ' Fotogrammi delle due zone PRIMA del pannello: servono al confronto del punto 3.
  CANVAS GET pg, 2, 2 INTO principale
  CANVAS GET pg, 250, 140 INTO pannello_prima

  ' ── 2. pannello HUD: la stessa scena da un'altra camera, 96x54 ──────────
  '    Il pannello si disegna DOPO: PRESENT sovrascrive solo il suo rettangolo.
  SCENE VIEW 220, 122, 96, 54, 75
  SCENE CAMERA 0, 3, 8, 180, -6
  SCENE RENDER
  SCENE PRESENT
  PRINT "pannello HUD:     "; SCENE.DRAWN(); " triangoli disegnati"

  ' ── 3. Che cosa è finito dove ───────────────────────────────────────────
  CANVAS GET pg, 2, 2 INTO v
  PRINT "angolo in alto a sinistra intatto (scissor): "; (v = principale)
  CANVAS GET pg, 250, 140 INTO v
  PRINT "dentro il pannello ridisegnato: "; (v <> pannello_prima)

  SCENE SAVE "SplitHud.png"
  PRINT "frame salvato in SplitHud.png (la pagina intera: le due viste insieme)"
END SUB
