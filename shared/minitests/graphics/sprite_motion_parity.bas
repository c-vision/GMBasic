' MiniTest: SPRITE SIZE, SPRITE PATH e SPRITE MOVETO a tick (P7 blocco 3).
' Un blocco 2x2 di sprite 4x4 e' UN oggetto solo: i membri seguono la testa a una cella
' di distanza, il MOVETO interpola un passo per frame e il PATH scorre X+n (n px per frame).
' Le letture si fanno con lo schermo grafico attivo e si stampano dopo SCREEN 0.
' EXPECT: cols= 2|rows= 2|m2= 14 , 10|m3= 10 , 14|m4= 14 , 14|mov0= 0|mv= 1|p1= 12 , 10|p2= 14 , 10|fine= 18 , 10|stop= 0|pa=-1|pa2= 0
IMPORT GRAPHICS

SUB Main()
  DIM dir AS STRING
  dir = PROJECTFOLDER() + "/../../samples/Fixtures"

  SCREEN 12
  DIM a AS LONG
  DIM b AS LONG
  DIM c AS LONG
  DIM d AS LONG
  SPRITE LOAD dir + "/sprite_half_l.png", a
  SPRITE LOAD dir + "/sprite_half_l.png", b
  SPRITE LOAD dir + "/sprite_half_l.png", c
  SPRITE LOAD dir + "/sprite_half_l.png", d

  DIM cols AS INTEGER
  DIM rows AS INTEGER
  DIM m2x AS INTEGER
  DIM m2y AS INTEGER
  DIM m3x AS INTEGER
  DIM m3y AS INTEGER
  DIM m4x AS INTEGER
  DIM m4y AS INTEGER
  DIM mov0 AS INTEGER
  DIM mv AS INTEGER
  DIM p1x AS INTEGER
  DIM p1y AS INTEGER
  DIM p2x AS INTEGER
  DIM p2y AS INTEGER
  DIM finx AS INTEGER
  DIM finy AS INTEGER
  DIM stopv AS INTEGER
  DIM pa AS INTEGER
  DIM pa2 AS INTEGER

  ' 1) gruppo 2x2: la testa e' l'angolo, i membri stanno a una cella (4 px)
  SPRITE SET POSITION a, 10, 10
  SPRITE SIZE a, 2, 2
  cols = SPRITEGROUPCOLS(a)
  rows = SPRITEGROUPROWS(a)
  m2x = SPRITEX(b) : m2y = SPRITEY(b)
  m3x = SPRITEX(c) : m3y = SPRITEY(c)
  m4x = SPRITEX(d) : m4y = SPRITEY(d)

  ' 2) MOVETO a tick: 8 px in 4 frame, 2 px per frame, arrivo esatto
  mov0 = SPRITEMOVING(a)
  SPRITE MOVETO a, 18, 10, 4
  mv = SPRITEMOVING(a)
  SYNC
  p1x = SPRITEX(a) : p1y = SPRITEY(a)
  SYNC
  p2x = SPRITEX(a) : p2y = SPRITEY(a)
  SYNC
  SYNC
  finx = SPRITEX(a) : finy = SPRITEY(a)
  stopv = SPRITEMOVING(a)

  ' 3) path: X+2*3 = 2 px per frame per 3 frame; "" lo ferma lasciando lo sprite dov'e'
  SPRITE PATH a, "X+2*3"
  pa = SPRITEPATHACTIVE(a)
  SPRITE PATH a, ""
  pa2 = SPRITEPATHACTIVE(a)

  SCREEN 0
  PRINT "cols="; cols
  PRINT "rows="; rows
  PRINT "m2="; m2x; ","; m2y
  PRINT "m3="; m3x; ","; m3y
  PRINT "m4="; m4x; ","; m4y
  PRINT "mov0="; mov0
  PRINT "mv="; mv
  PRINT "p1="; p1x; ","; p1y
  PRINT "p2="; p2x; ","; p2y
  PRINT "fine="; finx; ","; finy
  PRINT "stop="; stopv
  PRINT "pa="; pa
  PRINT "pa2="; pa2
END SUB
