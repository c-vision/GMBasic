' Sample: GRUPPI DI SPRITE, PATH e MOVETO a tick (P7 blocco 3).
'
' - `SPRITE SIZE testa, 2, 2` rende la testa il blocco 2x2: posizione, MOVETO e PATH si
'   impostano sulla testa e i membri la seguono come un corpo rigido.
' - `SPRITE MOVETO testa, x, y, ticks` interpola un passo per frame e arriva esatto.
' - `SPRITE PATH inseguitore, "X+4*3Y+4*3"` = 4 px per frame per 3 frame in orizzontale,
'   poi 4 px per frame per 3 frame in verticale.
' - Le letture `SPRITEX/SPRITEY`, `SPRITEGROUPCOLS/ROWS`, `SPRITEMOVING` e
'   `SPRITEPATHACTIVE` mostrano lo stato del motore: nessun valore inventato dal programma.
' Le letture si fanno con lo schermo grafico attivo e si stampano dopo SCREEN 0, cosi' il
' sample resta confrontabile sulle quattro gambe.
IMPORT GRAPHICS

SUB Main()
  DIM dir AS STRING
  dir = PROJECTFOLDER() + "/../../samples/Fixtures"

  SCREEN 12
  DIM testa AS LONG
  DIM m2 AS LONG
  DIM m3 AS LONG
  DIM m4 AS LONG
  DIM inseguitore AS LONG
  SPRITE LOAD dir + "/sprite_half_l.png", testa
  SPRITE LOAD dir + "/sprite_half_l.png", m2
  SPRITE LOAD dir + "/sprite_half_l.png", m3
  SPRITE LOAD dir + "/sprite_half_l.png", m4
  SPRITE LOAD dir + "/sprite_half_l.png", inseguitore

  SPRITE SET POSITION testa, 20, 20
  SPRITE SIZE testa, 2, 2

  ' Pattugliamento: un waypoint a destra, 4 frame di movimento
  SPRITE MOVETO testa, 40, 20, 4
  DIM inMoto AS INTEGER
  inMoto = SPRITEMOVING(testa)
  DIM i AS INTEGER
  FOR i = 1 TO 4
    SYNC
  NEXT i
  DIM testaX AS INTEGER
  DIM testaY AS INTEGER
  DIM membroX AS INTEGER
  DIM membroY AS INTEGER
  DIM fermo AS INTEGER
  testaX = SPRITEX(testa) : testaY = SPRITEY(testa)
  membroX = SPRITEX(m3) : membroY = SPRITEY(m3)
  fermo = SPRITEMOVING(testa)

  ' L'inseguitore percorre una L con il path, un passo per frame
  SPRITE PATH inseguitore, "X+4*3Y+4*3"
  DIM pathAttivo AS INTEGER
  pathAttivo = SPRITEPATHACTIVE(inseguitore)
  FOR i = 1 TO 6
    SYNC
  NEXT i
  DIM insegX AS INTEGER
  DIM insegY AS INTEGER
  DIM pathFinito AS INTEGER
  insegX = SPRITEX(inseguitore) : insegY = SPRITEY(inseguitore)
  pathFinito = SPRITEPATHACTIVE(inseguitore)

  SCREEN 0
  PRINT "blocco "; SPRITEGROUPCOLS(testa); "x"; SPRITEGROUPROWS(testa)
  PRINT "in moto "; inMoto
  PRINT "testa "; testaX; ","; testaY
  PRINT "membro "; membroX; ","; membroY
  PRINT "fermo "; fermo
  PRINT "path "; pathAttivo
  PRINT "inseguitore "; insegX; ","; insegY
  PRINT "path fine "; pathFinito
END SUB
