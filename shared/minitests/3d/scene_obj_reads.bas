' EXPECT: objs= 2|verts= 6|on1= 1|on2= 1|x1= 0|y1= 0|z1= 0|yaw1= 0|x2= 3|y2= 4|z2= 5|yaw2= 30|x1b= 0|off2= 0|offv= 6|on2b= 1|v6= 8|t6= 3|vbox= 32|tbox= 15|drawn= 15|badon=-1|badx=-1000000|badv= 2|bado= 2
' SCENE v2 — letture per oggetto e forme a id esplicito (piano §4.2).
'
' `SCENE.OBJON/OBJX/OBJY/OBJZ/OBJYAW(o)` leggono lo stato dell'oggetto `o` (1..nobj,
' ordine di dichiarazione) dichiarato in shared/include/scene.inc e cablato sulla stessa
' facciata gmb_scene_* delle altre gambe:
'   * OBJON  → 1 visibile, 0 spento con OBJSHOW, −1 oggetto inesistente;
'   * OBJX/Y/Z/YAW → posizione e rotazione dell'oggetto, −1000000 se non esiste.
' Le forme a id esplicito di VERTEX/BOX scrivono in `o` SENZA cambiare l'oggetto corrente;
' solo `SCENE OBJECT o` lo cambia. Gli id inesistenti sono errori BASIC catturabili.
IMPORT SCENE

SUB Main()
  DIM r AS LONG

  SCENE RESET
  SCENE VIEW 64, 32, 60
  SCENE CAMERA 0, 0, -6, 0, 0
  SCENE TWOSIDED on

  ' Due oggetti: il primo dalla forma con la tinta (che apre un oggetto nuovo).
  SCENE OBJECT 255, 80, 80
  SCENE VERTEX -2, -1, 0, 0, 1
  SCENE VERTEX -1, -1, 0, 1, 1
  SCENE VERTEX -1.5, 1, 0, 0.5, 0
  SCENE FACE 1, 0, 1, 2

  ' Il secondo con la tinta + flag, poi si torna al primo con `SCENE OBJECT o`.
  SCENE OBJECT 80, 255, 80, 0, 255
  SCENE VERTEX 1, -1, 0, 0, 1
  SCENE VERTEX 2, -1, 0, 1, 1
  SCENE VERTEX 1.5, 1, 0, 0.5, 0
  SCENE FACE 2, 0, 1, 2

  PRINT "objs="; SCENE.STATS("objs")
  PRINT "verts="; SCENE.VERTS()
  PRINT "on1="; SCENE.OBJON(1)
  PRINT "on2="; SCENE.OBJON(2)
  PRINT "x1="; SCENE.OBJX(1)
  PRINT "y1="; SCENE.OBJY(1)
  PRINT "z1="; SCENE.OBJZ(1)
  PRINT "yaw1="; SCENE.OBJYAW(1)

  ' OBJPOS con oggetto: si legge dal secondo, il primo resta dov'è.
  SCENE OBJPOS 2, 3, 4, 5, 30
  PRINT "x2="; SCENE.OBJX(2)
  PRINT "y2="; SCENE.OBJY(2)
  PRINT "z2="; SCENE.OBJZ(2)
  PRINT "yaw2="; SCENE.OBJYAW(2)
  PRINT "x1b="; SCENE.OBJX(1)

  ' OBJSHOW: visibilità, non geometria (i vertici restano).
  SCENE OBJSHOW 2, off
  PRINT "off2="; SCENE.OBJON(2)
  PRINT "offv="; SCENE.VERTS()
  SCENE OBJSHOW 2, on
  PRINT "on2b="; SCENE.OBJON(2)

  ' Forme a id esplicito: aggiungono geometria all'oggetto indicato, e NON cambiano
  ' l'oggetto corrente (che è rimasto il 2 dopo `SCENE OBJECT 2` più sotto).
  SCENE OBJECT 1
  SCENE VERTEX 2, 4, -1, 0, 0, 1
  SCENE VERTEX 2, 5, -1, 0, 1, 1
  SCENE FACE 2, 0, 1, 2
  PRINT "v6="; SCENE.VERTS()
  PRINT "t6="; SCENE.TRIS()

  ' BOX a id esplicito: 7 argomenti, il primo è l'oggetto; 12 triangoli in più.
  SCENE BOX 2, -1, -1, -1, -1.5, -0.5, -0.5
  PRINT "vbox="; SCENE.VERTS()
  PRINT "tbox="; SCENE.TRIS()

  ' OBJECT o, flags: rende corrente l'oggetto e ne imposta i flag (2 = traslucido).
  ' Non c'è una lettura dei flag: il verbo si limita a non fallire e a lasciare la
  ' scena coerente (il render sotto disegna ancora i due oggetti).
  SCENE OBJECT 2, 2
  SCENE OBJLIGHT 1, 128
  SCENE RENDER
  PRINT "drawn="; SCENE.DRAWN()

  ' Oggetto inesistente: le letture hanno un valore sentinella, le forme sono errori.
  PRINT "badon="; SCENE.OBJON(9)
  PRINT "badx="; SCENE.OBJX(9)

  r = 0
  TRY
    SCENE VERTEX 9, 0, 0, 0, 0, 0
    r = 1
  CATCH
    r = 2
  END TRY
  PRINT "badv="; r

  r = 0
  TRY
    SCENE OBJECT 9
    r = 1
  CATCH
    r = 2
  END TRY
  PRINT "bado="; r
END SUB
