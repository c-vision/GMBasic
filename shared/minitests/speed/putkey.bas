' MiniTest SPEED — PUT con record LETTERALE {campo: valore}: la chiave e' il campo
' INDEXED BY, non il primo valore scritto nel letterale. Qui la PK (ID) e' il SECONDO
' campo del TYPE e del letterale: se l'emitter prendesse il primo valore ("alfa") la
' riga sarebbe irraggiungibile da SEEK 7 e dal DELETE.
' EXPECT: righe=  1|seek=  7 alfa|dopo delete=  0|seek cancellato=  9
IMPORT IO
IMPORT SPEED

TYPE Cli
  Nome AS STRING * 16
  ID AS LONG
END TYPE

SUB Main()
  DIM W AS STRING = PROJECTFOLDER() + "/work"
  ON ERROR RESUME NEXT
  RMDIR W + "/putkey_db", TRUE
  ON ERROR GOTO 0
  MKDIR W
  SPEED OPEN W + "/putkey_db" ALIAS D
  SPEED USE "T" FROM D OF Cli ALIAS T INDEXED BY ID

  ' ID e' la chiave (INDEXED BY) ma NON e' il primo campo ne' del TYPE ne' del
  ' letterale: l'ordine delle coppie non deve decidere la chiave.
  SPEED PUT T, {Nome: "alfa", ID: 7}

  DIM out() AS Cli
  DIM n AS LONG
  SPEED SELECT T.ID INTO out() OF Cli FROM T
  n = 0 : IF UBOUND(out) >= 0 THEN n = UBOUND(out) + 1
  PRINT "righe= " + CONVERSIONS.CSTR(n)

  DIM r AS Cli
  r.ID = 0
  r.Nome = ""
  SPEED SEEK T, 7
  SPEED GET T, r
  PRINT "seek= " + CONVERSIONS.CSTR(r.ID) + " " + r.Nome

  ' DELETE per UDT: la chiave e' ID (INDEXED BY), non il primo campo.
  r.ID = 7 : r.Nome = "alfa"
  SPEED DELETE T, r
  SPEED SELECT T.ID INTO out() OF Cli FROM T
  n = 0 : IF UBOUND(out) >= 0 THEN n = UBOUND(out) + 1
  PRINT "dopo delete= " + CONVERSIONS.CSTR(n)

  ' SEEK della chiave cancellata: la GET non tocca la destinazione (ID resta 9).
  r.ID = 9
  SPEED SEEK T, 7
  SPEED GET T, r
  PRINT "seek cancellato= " + CONVERSIONS.CSTR(r.ID)
  SPEED CLOSE DATABASES
END SUB
