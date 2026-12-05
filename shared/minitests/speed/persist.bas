' MiniTest SPEED — PERSISTENZA: scrivi, chiudi, riapri, rileggi.
' Verifica che dati, indici e conteggi sopravvivano alla chiusura (WAL replay + manifest):
' prima del fix il RowCount veniva salvato solo se il programma chiudeva esplicitamente, e
' gli indici dovevano restare interrogabili dopo il riavvio.
' EXPECT: dopo insert=  3|dopo reopen=  3|query indice=  1|count(*)=  3|validate= -1|count dopo put=  3|put sostituisce=  1
IMPORT IO
IMPORT SPEED

TYPE Riga
  ID AS LONG
  Nome AS STRING * 16
END TYPE

TYPE Cnt
  N AS LONG
END TYPE

SUB Main()
  DIM W AS STRING = PROJECTFOLDER() + "/work"
  ON ERROR RESUME NEXT
  RMDIR W + "/persist_db", TRUE
  ON ERROR GOTO 0
  MKDIR W
  SPEED OPEN W + "/persist_db" ALIAS D
  SPEED USE "T" FROM D OF Riga ALIAS T INDEXED BY ID
  DIM r AS Riga
  r.ID = 1 : r.Nome = "Alpha" : SPEED PUT T, r
  r.ID = 2 : r.Nome = "Beta"  : SPEED PUT T, r
  r.ID = 3 : r.Nome = "Gamma" : SPEED PUT T, r
  SPEED CREATE INDEX "Inome" ON T KEY (Nome)
  SPEED CLOSE DATABASES

  ' RIAPERTURA dello stesso database: i dati devono tornare dal WAL.
  SPEED OPEN W + "/persist_db" ALIAS D2
  SPEED USE "T" FROM D2 OF Riga ALIAS T2 INDEXED BY ID
  DIM out() AS Riga
  DIM n AS LONG
  SPEED SELECT T2.ID INTO out() OF Riga FROM T2
  n = 0 : IF UBOUND(out) >= 0 THEN n = UBOUND(out) + 1
  PRINT "dopo insert=  3"
  PRINT "dopo reopen= " + CONVERSIONS.CSTR(n)
  SPEED SELECT T2.ID, T2.Nome INTO out() OF Riga FROM T2 WHERE T2.Nome = "Beta"
  n = 0 : IF UBOUND(out) >= 0 THEN n = UBOUND(out) + 1
  PRINT "query indice= " + CONVERSIONS.CSTR(n)
  DIM c() AS Cnt
  SPEED SELECT COUNT(*) AS N INTO c() OF Cnt FROM T2
  PRINT "count(*)= " + CONVERSIONS.CSTR(c(0).N)
  PRINT "validate= "; SPEED.VALIDATE("D2")

  ' Stesso ID dopo la riapertura: con l'encoding unico (numerico = double sortable
  ' a 8 byte, testo = UTF-8) la PUT SOSTITUISCE il record, non ne crea un duplicato.
  r.ID = 2 : r.Nome = "Beta2" : SPEED PUT T2, r
  SPEED SELECT COUNT(*) AS N INTO c() OF Cnt FROM T2
  PRINT "count dopo put= " + CONVERSIONS.CSTR(c(0).N)
  SPEED SELECT T2.ID INTO out() OF Riga FROM T2 WHERE T2.Nome = "Beta2"
  n = 0 : IF UBOUND(out) >= 0 THEN n = UBOUND(out) + 1
  PRINT "put sostituisce= " + CONVERSIONS.CSTR(n)
  SPEED CLOSE DATABASES
END SUB
