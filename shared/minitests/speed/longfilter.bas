' MiniTest SPEED — SET FILTER piu' lungo di 1024 caratteri: la coda NON deve essere
' troncata. Prima il filtro era copiato in `char filter[1024]`: le ultime condizioni
' sparivano (righe in PIU') o l'espressione tagliata a meta' letterale non valutava
' nulla (righe mancanti).
' EXPECT: top= B
IMPORT IO
IMPORT SPEED

TYPE SRow
  ID AS LONG
  Name AS STRING * 8
END TYPE

SUB Main()
  DIM W AS STRING = PROJECTFOLDER() + "/work"
  ON ERROR RESUME NEXT
  RMDIR W + "/longfilter_db", TRUE
  ON ERROR GOTO 0
  MKDIR W
  SPEED OPEN W + "/longfilter_db" ALIAS D
  SPEED USE "T" FROM D OF SRow ALIAS T INDEXED BY ID

  DIM r AS SRow
  r.ID = 1 : r.Name = "A" : SPEED PUT T, r
  r.ID = 2 : r.Name = "B" : SPEED PUT T, r

  ' Filtro > 1024 caratteri: le quattro disuguaglianze lunghe sono VERE per
  ' entrambe le righe, la coda `AND ID = 2` e' l'unica che esclude la riga 1.
  DIM f AS STRING = "ID > 0"
  DIM i AS LONG
  FOR i = 1 TO 4
    f = f + " AND Name <> ""CCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCC"""
  NEXT
  f = f + " AND ID = 2"
  SPEED SET FILTER TO f ON T
  r.Name = ""
  SPEED GO T, TOP
  SPEED GET T, r
  PRINT "top= " + r.Name
  SPEED CLOSE DATABASES
END SUB
