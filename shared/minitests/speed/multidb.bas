' MiniTest SPEED — DUE DATABASE con la STESSA tabella "T": isolamento e routing per alias.
' Le tabelle si chiamano uguale ma vivono in database diversi: SELECT e SEEK devono
' leggere ciascuno il proprio (prima esisteva UN solo handle "corrente" e i comandi
' finivano sull'ultimo database aperto).
' EXPECT: A righe=  2|B righe=  1|A seek=  2|B seek=  10|A dopo B righe=  2
IMPORT IO
IMPORT SPEED

TYPE Riga
  ID AS LONG
  Nome AS STRING * 16
END TYPE

SUB Main()
  DIM W AS STRING = PROJECTFOLDER() + "/work"
  ON ERROR RESUME NEXT
  RMDIR W + "/multi_a", TRUE
  RMDIR W + "/multi_b", TRUE
  ON ERROR GOTO 0
  MKDIR W

  SPEED OPEN W + "/multi_a" ALIAS DA
  SPEED USE "T" FROM DA OF Riga ALIAS TA INDEXED BY ID
  DIM r AS Riga
  r.ID = 1 : r.Nome = "A1" : SPEED PUT TA, r
  r.ID = 2 : r.Nome = "A2" : SPEED PUT TA, r

  SPEED OPEN W + "/multi_b" ALIAS DB
  SPEED USE "T" FROM DB OF Riga ALIAS TB INDEXED BY ID
  r.ID = 10 : r.Nome = "B10" : SPEED PUT TB, r

  DIM out() AS Riga
  DIM n AS LONG
  SPEED SELECT TA.ID INTO out() OF Riga FROM TA
  n = 0 : IF UBOUND(out) >= 0 THEN n = UBOUND(out) + 1
  PRINT "A righe= " + CONVERSIONS.CSTR(n)
  SPEED SELECT TB.ID INTO out() OF Riga FROM TB
  n = 0 : IF UBOUND(out) >= 0 THEN n = UBOUND(out) + 1
  PRINT "B righe= " + CONVERSIONS.CSTR(n)

  r.ID = 0 : r.Nome = ""
  SPEED SEEK TA, 2
  SPEED GET TA, r
  PRINT "A seek= " + CONVERSIONS.CSTR(r.ID)
  r.ID = 0
  SPEED SEEK TB, 10
  SPEED GET TB, r
  PRINT "B seek= " + CONVERSIONS.CSTR(r.ID)

  ' Dopo aver lavorato su B, A resta il suo (nessun handle "corrente" condiviso).
  SPEED SELECT TA.ID INTO out() OF Riga FROM TA
  n = 0 : IF UBOUND(out) >= 0 THEN n = UBOUND(out) + 1
  PRINT "A dopo B righe= " + CONVERSIONS.CSTR(n)

  SPEED CLOSE DATABASES
END SUB
