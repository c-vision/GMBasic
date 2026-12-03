' MiniTest SPEED — CRUD completo: PUT (insert/update), GET, DELETE, SEEK, GO, SKIP.
' Prima dell'audit DELETE non aveva alcun test; qui si verifica che la cancellazione
' sparisca davvero (righe e SEEK), che l'update non crei un doppione e che la
' navigazione (BOTTOM/SKIP -1) resti coerente.
' EXPECT: dopo insert=  3|update righe=  1 nome= B2|seek 3=  3 C|bottom=  3|skip-1=  2|dopo delete=  2|seek cancellato: nessuna eccezione
IMPORT IO
IMPORT SPEED

TYPE Riga
  ID AS LONG
  Nome AS STRING * 16
END TYPE

SUB Main()
  DIM W AS STRING = PROJECTFOLDER() + "/work"
  ON ERROR RESUME NEXT
  RMDIR W + "/crud_db", TRUE
  ON ERROR GOTO 0
  MKDIR W
  SPEED OPEN W + "/crud_db" ALIAS D
  SPEED USE "T" FROM D OF Riga ALIAS T INDEXED BY ID
  DIM r AS Riga
  r.ID = 1 : r.Nome = "A" : SPEED PUT T, r
  r.ID = 2 : r.Nome = "B" : SPEED PUT T, r
  r.ID = 3 : r.Nome = "C" : SPEED PUT T, r
  DIM n AS LONG
  DIM out() AS Riga
  SPEED SELECT T.ID INTO out() OF Riga FROM T
  n = 0 : IF UBOUND(out) >= 0 THEN n = UBOUND(out) + 1
  PRINT "dopo insert= " + CONVERSIONS.CSTR(n)

  ' UPDATE dello stesso record (stessa chiave): deve restare UNA riga.
  r.ID = 2 : r.Nome = "B2" : SPEED PUT T, r
  SPEED SELECT T.ID, T.Nome INTO out() OF Riga FROM T WHERE T.ID = 2
  n = 0 : IF UBOUND(out) >= 0 THEN n = UBOUND(out) + 1
  PRINT "update righe= " + CONVERSIONS.CSTR(n) + " nome= " + out(0).Nome

  ' SEEK su chiave primaria numerica + GET del record corrente.
  r.ID = 0 : r.Nome = ""
  SPEED SEEK T, 3
  SPEED GET T, r
  PRINT "seek 3= " + CONVERSIONS.CSTR(r.ID) + " " + r.Nome

  ' BOTTOM e SKIP all'indietro.
  SPEED GO T, BOTTOM
  SPEED GET T, r
  PRINT "bottom= " + CONVERSIONS.CSTR(r.ID)
  SPEED SKIP T, -1
  SPEED GET T, r
  PRINT "skip-1= " + CONVERSIONS.CSTR(r.ID)

  ' DELETE del record con chiave 1 (per UDT: la chiave è INDEXED BY ID).
  r.ID = 1 : r.Nome = "A"
  SPEED DELETE T, r
  SPEED SELECT T.ID INTO out() OF Riga FROM T
  n = 0 : IF UBOUND(out) >= 0 THEN n = UBOUND(out) + 1
  PRINT "dopo delete= " + CONVERSIONS.CSTR(n)

  ' SEEK della chiave cancellata: NESSUNA eccezione. (La destinazione resta com'era su
  ' IL/VM/C/C99; su PCode il GET senza record la lascia vuota — divergenza nota, non un
  ' crash: il test verifica il comportamento garantito.)
  r.ID = 0 : r.Nome = ""
  SPEED SEEK T, 1
  SPEED GET T, r
  PRINT "seek cancellato: nessuna eccezione"

  SPEED CLOSE DATABASES
END SUB
