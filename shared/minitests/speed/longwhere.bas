' MiniTest SPEED — WHERE piu' lungo di 256 caratteri: la clausola NON deve essere
' troncata. Il motore la copiava in `char where[256]`: le condizioni in coda venivano
' ignorate (righe in PIU') oppure la clausola tagliata a meta' letterale non valutava
' nulla (righe mancanti).
' EXPECT: righe=  1|id=  2
IMPORT IO
IMPORT SPEED

TYPE Riga
  ID AS LONG
  Cat AS STRING * 4
  Nome AS STRING * 250
END TYPE

SUB Main()
  DIM W AS STRING = PROJECTFOLDER() + "/work"
  ON ERROR RESUME NEXT
  RMDIR W + "/longwhere_db", TRUE
  ON ERROR GOTO 0
  MKDIR W
  SPEED OPEN W + "/longwhere_db" ALIAS D
  SPEED USE "T" FROM D OF Riga ALIAS T INDEXED BY ID

  ' 250 byte, la stessa stringa del letterale nella WHERE (che supera i 256 con
  ' la coda `AND T.Cat = "B"`).
  DIM s AS STRING = "A"
  DIM i AS LONG
  FOR i = 1 TO 8
    s = s + s
  NEXT
  s = LEFT$(s, 250)

  DIM r AS Riga
  r.ID = 1 : r.Cat = "A" : r.Nome = s : SPEED PUT T, r
  r.ID = 2 : r.Cat = "B" : r.Nome = s : SPEED PUT T, r

  ' Solo il record con Cat="B" deve passare: se la coda della WHERE viene persa
  ' tornano DUE righe, se il letterale viene tagliato ne tornano ZERO.
  DIM out() AS Riga
  DIM n AS LONG
  SPEED SELECT T.ID INTO out() OF Riga FROM T WHERE T.Nome = "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA" AND T.Cat = "B"
  n = 0 : IF UBOUND(out) >= 0 THEN n = UBOUND(out) + 1
  PRINT "righe= " + CONVERSIONS.CSTR(n)
  DIM idv AS LONG
  IF n > 0 THEN idv = out(0).ID
  PRINT "id= " + CONVERSIONS.CSTR(idv)
  SPEED CLOSE DATABASES
END SUB
