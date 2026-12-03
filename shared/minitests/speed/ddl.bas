' MiniTest SPEED — DDL: CREATE/DROP INDEX su dati esistenti, SET ORDER con indice
' inesistente (no-op) e viste (CREATE / REFRESH / DROP).
' L'indice creato DOPO i dati deve essere riempito (backfill) e usato dalle query; il suo
' DROP non deve cambiare i risultati; la vista è una tabella MATERIALIZZATA: REFRESH dopo
' un inserimento nella base la aggiorna, DROP la elimina.
' EXPECT: pre-indice=  2|con indice=  2|drop indice=  2|set-order invalido=  1|vista=  2|vista refresh=  3|dopo drop vista=  0
IMPORT IO
IMPORT SPEED

TYPE Riga
  ID AS LONG
  Val AS LONG
END TYPE

SUB Main()
  DIM W AS STRING = PROJECTFOLDER() + "/work"
  ON ERROR RESUME NEXT
  RMDIR W + "/ddl_db", TRUE
  ON ERROR GOTO 0
  MKDIR W
  SPEED OPEN W + "/ddl_db" ALIAS D
  SPEED USE "T" FROM D OF Riga ALIAS T INDEXED BY ID
  DIM r AS Riga
  DIM i AS LONG
  DIM n AS LONG
  DIM out() AS Riga
  FOR i = 1 TO 5
    r.ID = i : r.Val = i * 2 : SPEED PUT T, r
  NEXT i

  ' Query PRIMA dell'indice (scansione).
  SPEED SELECT T.ID INTO out() OF Riga FROM T WHERE T.Val >= 8
  n = 0 : IF UBOUND(out) >= 0 THEN n = UBOUND(out) + 1
  PRINT "pre-indice= " + CONVERSIONS.CSTR(n)

  ' CREATE INDEX su tabella POPOLATA: backfill + uso nelle query.
  SPEED CREATE INDEX "Ival" ON T KEY (Val)
  SPEED SELECT T.ID INTO out() OF Riga FROM T WHERE T.Val >= 8
  n = 0 : IF UBOUND(out) >= 0 THEN n = UBOUND(out) + 1
  PRINT "con indice= " + CONVERSIONS.CSTR(n)

  ' DROP INDEX: i risultati non cambiano (torna allo scan).
  SPEED DROP INDEX "Ival" ON T
  SPEED SELECT T.ID INTO out() OF Riga FROM T WHERE T.Val >= 8
  n = 0 : IF UBOUND(out) >= 0 THEN n = UBOUND(out) + 1
  PRINT "drop indice= " + CONVERSIONS.CSTR(n)

  ' SET ORDER su un indice che NON esiste: no-op (nessuna eccezione), ordine naturale.
  SPEED SET ORDER TO "Inesistente" ON T
  SPEED GO T, TOP
  r.ID = 0
  SPEED GET T, r
  PRINT "set-order invalido= " + CONVERSIONS.CSTR(r.ID)
  SPEED SET ORDER TO "" ON T

  ' VISTA materializzata con filtro.
  DIM v() AS Riga
  SPEED CREATE VIEW V OF Riga AS SELECT ID, Val INTO v() OF Riga FROM T WHERE T.Val > 6
  SPEED USE "V" FROM D OF Riga ALIAS V2 INDEXED BY ID
  SPEED SELECT V2.ID INTO out() OF Riga FROM V2
  n = 0 : IF UBOUND(out) >= 0 THEN n = UBOUND(out) + 1
  PRINT "vista= " + CONVERSIONS.CSTR(n)

  ' Una nuova riga nella BASE non entra nella vista finché non si fa REFRESH.
  SPEED USE "T" FROM D OF Riga ALIAS T INDEXED BY ID
  r.ID = 6 : r.Val = 12 : SPEED PUT T, r
  SPEED REFRESH VIEW V
  SPEED USE "V" FROM D OF Riga ALIAS V2 INDEXED BY ID
  SPEED SELECT V2.ID INTO out() OF Riga FROM V2
  n = 0 : IF UBOUND(out) >= 0 THEN n = UBOUND(out) + 1
  PRINT "vista refresh= " + CONVERSIONS.CSTR(n)

  ' DROP della vista: ricreata al successivo USE come tabella vuota.
  SPEED DROP VIEW V
  SPEED USE "V" FROM D OF Riga ALIAS V2 INDEXED BY ID
  SPEED SELECT V2.ID INTO out() OF Riga FROM V2
  n = 0 : IF UBOUND(out) >= 0 THEN n = UBOUND(out) + 1
  PRINT "dopo drop vista= " + CONVERSIONS.CSTR(n)

  SPEED CLOSE DATABASES
END SUB
