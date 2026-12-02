' MiniTest SPEED — SELECT con indice secondario su campo NON unico.
' `Cat` ha duplicati (3 "A", 2 "B", 4 "C"): la tabella-indice storica teneva UNA
' entry per valore (i duplicati si sovrascrivevano), quindi un WHERE indicizzato
' restituiva 1 riga invece di N. Ora la chiave è `valore + pk` (multi-entry) e il
' pianificatore sceglie l'indice sull'uguaglianza.
' Verifica anche il fallback: predicato composto (AND) → scansione completa, stesso esito.
' EXPECT: Cat=A righe=  3|Cat=B righe=  2|Cat=C righe=  4|Cat=ZZ righe=  0|ID=5 righe=  1|Val=7 righe=  3|AND righe=  3
IMPORT IO
IMPORT SPEED

TYPE Riga
  ID AS LONG
  Cat AS STRING * 8
  Val AS LONG
END TYPE

SUB Main()
  DIM W AS STRING = PROJECTFOLDER() + "/work"
  ON ERROR RESUME NEXT
  RMDIR W + "/idx_db", TRUE
  MKDIR W
  ON ERROR GOTO 0
  SPEED OPEN W + "/idx_db" ALIAS IdxDb
  SPEED USE "Righe" FROM IdxDb OF Riga ALIAS T INDEXED BY ID
  DIM r AS Riga
  r.ID = 1 : r.Cat = "A" : r.Val = 7 : SPEED PUT T, r
  r.ID = 2 : r.Cat = "A" : r.Val = 7 : SPEED PUT T, r
  r.ID = 3 : r.Cat = "A" : r.Val = 7 : SPEED PUT T, r
  r.ID = 4 : r.Cat = "B" : r.Val = 8 : SPEED PUT T, r
  r.ID = 5 : r.Cat = "B" : r.Val = 8 : SPEED PUT T, r
  r.ID = 6 : r.Cat = "C" : r.Val = 9 : SPEED PUT T, r
  r.ID = 7 : r.Cat = "C" : r.Val = 9 : SPEED PUT T, r
  r.ID = 8 : r.Cat = "C" : r.Val = 9 : SPEED PUT T, r
  r.ID = 9 : r.Cat = "C" : r.Val = 9 : SPEED PUT T, r
  DIM n AS LONG
  SPEED CREATE INDEX "Icat" ON T KEY (Cat)
  SPEED CREATE INDEX "Ival" ON T KEY (Val)
  DIM out() AS Riga
  SPEED SELECT T.ID INTO out() OF Riga FROM T WHERE T.Cat = "A"
  n = 0 : IF UBOUND(out) >= 0 THEN n = UBOUND(out) + 1
  PRINT "Cat=A righe= " + CONVERSIONS.CSTR(n)
  SPEED SELECT T.ID INTO out() OF Riga FROM T WHERE T.Cat = "B"
  n = 0 : IF UBOUND(out) >= 0 THEN n = UBOUND(out) + 1
  PRINT "Cat=B righe= " + CONVERSIONS.CSTR(n)
  SPEED SELECT T.ID INTO out() OF Riga FROM T WHERE T.Cat = "C"
  n = 0 : IF UBOUND(out) >= 0 THEN n = UBOUND(out) + 1
  PRINT "Cat=C righe= " + CONVERSIONS.CSTR(n)
  SPEED SELECT T.ID INTO out() OF Riga FROM T WHERE T.Cat = "ZZ"
  n = 0 : IF UBOUND(out) >= 0 THEN n = UBOUND(out) + 1
  PRINT "Cat=ZZ righe= " + CONVERSIONS.CSTR(n)
  SPEED SELECT T.ID INTO out() OF Riga FROM T WHERE T.ID = 5
  n = 0 : IF UBOUND(out) >= 0 THEN n = UBOUND(out) + 1
  PRINT "ID=5 righe= " + CONVERSIONS.CSTR(n)
  SPEED SELECT T.ID INTO out() OF Riga FROM T WHERE T.Val = 7
  n = 0 : IF UBOUND(out) >= 0 THEN n = UBOUND(out) + 1
  PRINT "Val=7 righe= " + CONVERSIONS.CSTR(n)
  SPEED SELECT T.ID INTO out() OF Riga FROM T WHERE T.Cat = "A" AND T.ID > 0
  n = 0 : IF UBOUND(out) >= 0 THEN n = UBOUND(out) + 1
  PRINT "AND righe= " + CONVERSIONS.CSTR(n)
  SPEED CLOSE DATABASES
END SUB
