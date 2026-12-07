' shared/samples/3d/SceneObjects.bas — SCENE v2: indirizzamento per oggetto.
'
' Il sample usa TUTTI i verbi del blocco su una scena reale: due casse e una faccia
' singola dichiarata con `FACE` (indici relativi al suo oggetto), collocate con
' `OBJPOS` che nomina l'oggetto, una cassa spenta e riaccesa con `OBJSHOW`, la luce
' base dell'altra abbassata con `OBJLIGHT` e infine `CLEAR` che azzera il contenuto
' lasciando camera, target e impostazioni — poi la scena si ricostruisce da capo.
'
' TWOSIDED è acceso perché qui interessano i CONTEGGI (quante facce entrano nel
' frame), non l'ordine dei vertici: con il back-face cull il numero dipenderebbe
' dall'orientamento e il sample direbbe meno di quello che vuole dire.
' Deterministico e headless: stesso output su C99Native, IL, PCode e VM/C.
IMPORT SCENE

SUB Main()
  SCENE RESET
  SCENE VIEW 96, 48, 60
  SCENE CAMERA 0, 6, -12, 0, -12
  SCENE TWOSIDED on
  SCENE TEXTURE 4

  ' Due casse ai lati e una faccia singola al centro.
  SCENE OBJECT 230, 90, 70
  SCENE BOX -4, 0, 0, -2, 2, 2
  SCENE OBJECT 90, 200, 120
  SCENE BOX 2, 0, 0, 4, 2, 2
  SCENE OBJECT 220, 220, 120
  SCENE VERTEX -1, 0, 0, 0, 1
  SCENE VERTEX 1, 0, 0, 1, 1
  SCENE VERTEX 0, 3, 0, 0.5, 0
  SCENE FACE 3, 0, 1, 2

  ' OBJPOS nomina l'oggetto (1..nobj): 12+12 triangoli delle casse più la faccia.
  SCENE OBJPOS 1, -5, 0, 0, 0
  SCENE OBJPOS 2, 5, 0, 0, 0
  PRINT "tris="; SCENE.TRIS()
  PRINT "objs="; SCENE.STATS("objs")
  SCENE RENDER
  PRINT "drawn="; SCENE.DRAWN()

  ' Una cassa fuori dal disegno: la geometria resta, il frame no.
  SCENE OBJSHOW 2, off
  SCENE RENDER
  PRINT "hide2="; SCENE.DRAWN()
  SCENE OBJSHOW 2, on

  ' Luce base dell'oggetto 1 abbassata: il disegno non cambia, il colore sì.
  SCENE OBJLIGHT 1, 60
  SCENE RENDER
  PRINT "dim1="; SCENE.DRAWN()

  ' La faccia sale: spostare un oggetto non tocca gli altri.
  SCENE OBJPOS 3, 0, 4, 0, 0
  SCENE RENDER
  PRINT "moved="; SCENE.DRAWN()

  ' CLEAR azzera il contenuto, non le impostazioni: si ricomincia a costruire.
  SCENE CLEAR
  PRINT "cleared="; SCENE.TRIS()
  SCENE OBJECT 40, 40, 200
  SCENE BOX -1, 0, 0, 1, 2, 2
  SCENE OBJPOS 1, 0, 0, 0, 0
  SCENE RENDER
  PRINT "rebuilt="; SCENE.DRAWN()
  PRINT "objs2="; SCENE.STATS("objs")
END SUB
