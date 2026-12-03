' MiniTest SPEED — round-trip dei TIPI: LONG, INTEGER, DOUBLE, CURRENCY, BIT, STRING*N.
' Verifica PUT → (close/reopen implicito nel DB) → SEEK/GET e SELECT del campo: i valori
' devono tornare con lo stesso tipo e valore su tutte le gambe (il record è JSON).
' EXPECT: long=  7 int=  42 dbl=  3.5 str= abc|cur=  1234.56|bit= si|sel=  7  42  3.5 abc
IMPORT IO
IMPORT SPEED

TYPE Rec
  ID AS LONG
  Q AS INTEGER
  D AS DOUBLE
  M AS CURRENCY
  B AS BIT
  S AS STRING * 12
END TYPE

SUB Main()
  DIM W AS STRING = PROJECTFOLDER() + "/work"
  ON ERROR RESUME NEXT
  RMDIR W + "/types_db", TRUE
  ON ERROR GOTO 0
  MKDIR W
  SPEED OPEN W + "/types_db" ALIAS D
  SPEED USE "T" FROM D OF Rec ALIAS T INDEXED BY ID

  DIM r AS Rec
  r.ID = 7 : r.Q = 42 : r.D = 3.5 : r.M = 1234.56 : r.B = TRUE : r.S = "abc"
  SPEED PUT T, r

  DIM g AS Rec
  g.ID = 0 : g.S = ""
  SPEED SEEK T, 7
  SPEED GET T, g
  PRINT "long= " + CONVERSIONS.CSTR(g.ID) + " int= " + CONVERSIONS.CSTR(g.Q) + " dbl= " + CONVERSIONS.CSTR(g.D) + " str= " + g.S
  PRINT "cur= " + CONVERSIONS.CSTR(g.M)
  IF g.B THEN PRINT "bit= si" ELSE PRINT "bit= no"

  ' Gli stessi campi passano dal motore di query (proiezione + INTO).
  DIM o() AS Rec
  SPEED SELECT T.ID, T.Q, T.D, T.S INTO o() OF Rec FROM T
  PRINT "sel= " + CONVERSIONS.CSTR(o(0).ID) + " " + CONVERSIONS.CSTR(o(0).Q) + " " + CONVERSIONS.CSTR(o(0).D) + " " + o(0).S

  SPEED CLOSE DATABASES
END SUB
