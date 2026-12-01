' EXPECT: clr_v= 0|clr_t= 0|f_t= 2|f_v= 6|o_n= 2|rend= 2|hide= 1|show= 2|pos= 1|back= 2|lit= 1|badface= 2|badshow= 2
' SCENE v2 — indirizzamento per oggetto (piano §4.2): `SCENE CLEAR`, `SCENE FACE o, a, b, c`,
' `SCENE OBJPOS o, x, y, z, yaw`, `SCENE OBJSHOW o, on|off`, `SCENE OBJLIGHT o, livello`.
'
' Due triangoli, uno per oggetto, davanti alla camera (yaw 0 = sguardo verso +z, camera a z=-6)
' e TWOSIDED acceso: così il conteggio DRAWN dice quanti oggetti sono entrati nel frame e non
' dipende dall'ordine dei vertici. Le verifiche sono di STATO, non di pixel:
'   * CLEAR azzera vertici e triangoli (camera, target e impostazioni restano);
'   * FACE aggiunge la faccia all'oggetto nominato (indici relativi a quell'oggetto);
'   * OBJSHOW spegne/riaccende il disegno di UN oggetto (DRAWN, non la geometria);
'   * OBJPOS con l'oggetto sposta quello e non l'oggetto corrente;
'   * OBJLIGHT cambia la luce base (l'hash del frame cambia, il disegno no);
'   * un id inesistente è un errore BASIC catturabile (TRY/CATCH), mai un no-op.
' Gli stessi valori su C99Native, IL, PCode e VM/C.
IMPORT SCENE

SUB Main()
  DIM h0 AS DOUBLE
  DIM h1 AS DOUBLE
  DIM r AS LONG

  SCENE RESET
  SCENE VIEW 64, 32, 60
  SCENE CAMERA 0, 0, -6, 0, 0
  SCENE TWOSIDED on

  ' Un primo giro costruito e poi azzerato: CLEAR toglie il CONTENUTO, non la camera.
  SCENE OBJECT 255, 80, 80
  SCENE VERTEX -2, -1, 0, 0, 1
  SCENE VERTEX -1, -1, 0, 1, 1
  SCENE VERTEX -1.5, 1, 0, 0.5, 0
  SCENE FACE 1, 0, 1, 2
  SCENE CLEAR
  PRINT "clr_v="; SCENE.VERTS()
  PRINT "clr_t="; SCENE.TRIS()

  ' Due oggetti con un triangolo ciascuno: la faccia nomina l'oggetto, non il corrente.
  SCENE OBJECT 255, 80, 80
  SCENE VERTEX -2, -1, 0, 0, 1
  SCENE VERTEX -1, -1, 0, 1, 1
  SCENE VERTEX -1.5, 1, 0, 0.5, 0
  SCENE FACE 1, 0, 1, 2
  SCENE OBJECT 80, 255, 80
  SCENE VERTEX 1, -1, 0, 0, 1
  SCENE VERTEX 2, -1, 0, 1, 1
  SCENE VERTEX 1.5, 1, 0, 0.5, 0
  SCENE FACE 2, 0, 1, 2
  PRINT "f_t="; SCENE.TRIS()
  PRINT "f_v="; SCENE.VERTS()
  PRINT "o_n="; SCENE.STATS("objs")

  SCENE RENDER
  PRINT "rend="; SCENE.DRAWN()

  SCENE OBJSHOW 1, off
  SCENE RENDER
  PRINT "hide="; SCENE.DRAWN()
  SCENE OBJSHOW 1, on
  SCENE RENDER
  PRINT "show="; SCENE.DRAWN()

  ' OBJPOS con l'oggetto sposta QUELLO: l'oggetto 2 esce dal campo, l'1 resta.
  SCENE OBJPOS 2, 100, 0, 0, 0
  SCENE RENDER
  PRINT "pos="; SCENE.DRAWN()
  SCENE OBJPOS 2, 0, 0, 0, 0
  SCENE RENDER
  PRINT "back="; SCENE.DRAWN()

  h0 = SCENE.HASH()
  SCENE OBJLIGHT 1, 0
  SCENE RENDER
  h1 = SCENE.HASH()
  r = 0
  IF h1 <> h0 THEN r = 1
  PRINT "lit="; r

  ' Id inesistente: E_ARG della facciata C diventa un errore BASIC catturabile.
  r = 0
  TRY
    SCENE FACE 9, 0, 1, 2
    r = 1
  CATCH
    r = 2
  END TRY
  PRINT "badface="; r

  r = 0
  TRY
    SCENE OBJSHOW 9, off
    r = 1
  CATCH
    r = 2
  END TRY
  PRINT "badshow="; r
END SUB
