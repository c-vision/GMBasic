' shared/samples/3d/SceneThings.bas — SCENE v2: banco texture, verbi per-thing, forme a oggetto
' esplicito e letture degli oggetti.
'
' Il sample usa TUTTI i verbi del blocco su una scena reale:
'   * `SCENE TEXTURE n, celle` carica gli slot 1..8 e rende corrente l'ultimo;
'   * `SCENE THING TEX` sceglie lo slot per UN billboard, `OFF` ne scosta le UV,
'     `LIGHT` ne abbassa la luce base, `TRANS` lo rende traslucido, `POS` e `MOVE`
'     lo spostano in modo assoluto e relativo;
'   * `SCENE VERTEX o, …` e `SCENE BOX o, …` scrivono nell'oggetto nominato senza
'     cambiare l'oggetto corrente, `SCENE OBJECT o [, flags]` lo cambia;
'   * `SCENE.OBJON/OBJX/OBJY/OBJZ/OBJYAW` leggono lo stato degli oggetti.
' Deterministico e headless: stesso output su C99Native, IL, PCode e VM/C.
IMPORT SCENE

SUB Main()
  SCENE RESET
  SCENE VIEW 96, 48, 60
  SCENE CAMERA 0, 2, -10, 0, 0
  SCENE TWOSIDED on

  ' Banco di texture: slot 1 = scacchiera 4x4, slot 2 = 16x16 (resa corrente).
  SCENE TEXTURE 1, 4
  SCENE TEXTURE 2, 16

  ' Due oggetti di geometria: la tinta li apre, poi si lavora a id esplicito.
  SCENE OBJECT 200, 90, 70
  SCENE OBJECT 90, 200, 120
  SCENE BOX 1, -4, 0, -1, -3, 1, -0.5
  SCENE BOX 2, 4, 0, -1, 3, 1, -0.5
  PRINT "verts="; SCENE.VERTS()
  PRINT "tris="; SCENE.TRIS()

  ' Tre billboard: il primo su un altro slot, il terzo più scuro e traslucido.
  SCENE THING 1, -3, 0, 0, 2, 2
  SCENE THING 2, 0, 0, 0, 2, 2
  SCENE THING 3, 3, 0, 0, 2, 2
  SCENE THING TEX 1, 1
  SCENE THING OFF 2, 0.1, 0
  SCENE THING LIGHT 3, 80
  SCENE THING TRANS 3, on
  SCENE RENDER
  PRINT "drawn="; SCENE.DRAWN()

  ' POS è assoluta, MOVE è relativa: i billboard salgono di uno.
  SCENE THING POS 1, -3, 1, 0
  SCENE THING MOVE 2, 0, 1, 1
  SCENE RENDER
  PRINT "moved="; SCENE.DRAWN()

  ' Forme a id esplicito: aggiungono geometria all'oggetto nominato senza
  ' spostare l'oggetto corrente (che resta il 2, l'ultimo aperto).
  SCENE VERTEX 2, 0, 0, 0, 0, 1
  SCENE VERTEX 2, 1, 0, 0, 1, 1
  SCENE VERTEX 2, 0.5, 1, 0, 0.5, 0
  SCENE FACE 2, 0, 1, 2
  PRINT "verts2="; SCENE.VERTS()
  PRINT "tris2="; SCENE.TRIS()

  ' Letture: posizione e rotazione dell'oggetto 1 dopo OBJPOS, visibilità dopo
  ' OBJSHOW; un id inesistente ha le sentinelle documentate (−1 e −1000000).
  SCENE OBJPOS 1, -4, 0, 0, 45
  PRINT "x1="; SCENE.OBJX(1)
  PRINT "y1="; SCENE.OBJY(1)
  PRINT "z1="; SCENE.OBJZ(1)
  PRINT "yaw1="; SCENE.OBJYAW(1)
  SCENE OBJSHOW 2, off
  PRINT "on2="; SCENE.OBJON(2)
  PRINT "on9="; SCENE.OBJON(9)
  PRINT "x9="; SCENE.OBJX(9)

  ' OBJECT o, flags: rende corrente l'oggetto e ne imposta i flag di materiale
  ' (2 = traslucido). Il BOX che segue finisce nell'oggetto 1.
  SCENE OBJECT 1, 2
  SCENE BOX 0, 0, 0, 1, 1, 1
  PRINT "verts3="; SCENE.VERTS()
  PRINT "objs="; SCENE.STATS("objs")
  SCENE RENDER
  PRINT "drawn2="; SCENE.DRAWN()
END SUB
