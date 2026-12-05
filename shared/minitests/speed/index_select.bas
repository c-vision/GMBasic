' MiniTest SPEED — SELECT con indice secondario (uguaglianza, range) su campo NON unico.
' `Cat` ha duplicati (3 "A", 2 "B", 4 "C", 2 "D") e `Val` è numerico con duplicati
' (7,7,7, 8,8, 9,9,9,9, 10, 2): serve a verificare che
'   · la chiave d'indice sia MULTI-ENTRY (valore + pk, non una entry per valore);
'   · un range su un campo numerico usi l'ORDINE NUMERICO e non quello testuale
'     ("10" < "2" < "9" con le chiavi testuali: `Val >= 9` deve includere 10);
'   · il pianificatore usi l'indice su uguaglianza e range, e riapplichi il WHERE.
' Verifica anche SEEK su indice attivo/USING, SEEK su chiave primaria numerica, SEEK
' senza risultato e PUT dopo GET con ordine attivo.
' EXPECT: Cat=A righe=  3|Cat=B righe=  2|Cat=C righe=  4|Cat=ZZ righe=  0|ID=5 righe=  1|Val=7 righe=  3|AND righe=  3|Val>=9 righe=  5|Val>8 righe=  5|Val<=8 righe=  6|Cat>"B" righe=  6|ORDER BY Val: primo=  11 ultimo=  10|ORDER BY Val DESC: primo=  10 ultimo=  11|ORDER BY Cat DESC, Val: primo=  11 secondo=  10|agg HAVING N>3 gruppi=  1 N=  4|min/max Cat= A/D|order-first Val=  2|seek B id=  4|after skip id=  5|seek C using id=  6|seek pk 6 id=  6|seek mancante: nessuna eccezione|dopo update righe=   11|Cat=D righe=   3
IMPORT IO
IMPORT SPEED

TYPE Riga
  ID AS LONG
  Cat AS STRING * 8
  Val AS LONG
END TYPE

TYPE Agg
  Cat AS STRING * 8
  N AS LONG
END TYPE

TYPE MinMax
  MinC AS STRING * 8
  MaxC AS STRING * 8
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
  r.ID = 10 : r.Cat = "D" : r.Val = 10 : SPEED PUT T, r
  r.ID = 11 : r.Cat = "D" : r.Val = 2 : SPEED PUT T, r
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

  ' RANGE su campo numerico: 9,10 (numerico) — con chiavi testuali sarebbe solo "9".
  SPEED SELECT T.ID INTO out() OF Riga FROM T WHERE T.Val >= 9
  n = 0 : IF UBOUND(out) >= 0 THEN n = UBOUND(out) + 1
  PRINT "Val>=9 righe= " + CONVERSIONS.CSTR(n)
  SPEED SELECT T.ID INTO out() OF Riga FROM T WHERE T.Val > 8
  n = 0 : IF UBOUND(out) >= 0 THEN n = UBOUND(out) + 1
  PRINT "Val>8 righe= " + CONVERSIONS.CSTR(n)
  SPEED SELECT T.ID INTO out() OF Riga FROM T WHERE T.Val <= 8
  n = 0 : IF UBOUND(out) >= 0 THEN n = UBOUND(out) + 1
  PRINT "Val<=8 righe= " + CONVERSIONS.CSTR(n)
  ' RANGE su stringa (ordine lessicografico): "C" e "D" -> 4+2.
  SPEED SELECT T.ID INTO out() OF Riga FROM T WHERE T.Cat > "B"
  n = 0 : IF UBOUND(out) >= 0 THEN n = UBOUND(out) + 1
  PRINT "Cat>""B"" righe= " + CONVERSIONS.CSTR(n)

  ' ORDER BY su campo NON proiettato (`T.Val`): prima era IGNORATO in silenzio —
  ' le chiavi qualificate esistono nel dict completo, non in quello proiettato.
  SPEED SELECT T.ID INTO out() OF Riga FROM T ORDER BY T.Val
  n = 0 : IF UBOUND(out) >= 0 THEN n = UBOUND(out) + 1
  PRINT "ORDER BY Val: primo= " + CONVERSIONS.CSTR(out(0).ID) + " ultimo= " + CONVERSIONS.CSTR(out(n - 1).ID)

  ' ORDER BY DESC e MULTI-CHIAVE (Cat DESC, poi Val ASC): il parser consegna ogni
  ' chiave come argomento separato — prima l'emitter C le CONCATENAVA ("T.CatT.Val").
  SPEED SELECT T.ID INTO out() OF Riga FROM T ORDER BY T.Val DESC
  n = 0 : IF UBOUND(out) >= 0 THEN n = UBOUND(out) + 1
  PRINT "ORDER BY Val DESC: primo= " + CONVERSIONS.CSTR(out(0).ID) + " ultimo= " + CONVERSIONS.CSTR(out(n - 1).ID)
  SPEED SELECT T.ID INTO out() OF Riga FROM T ORDER BY T.Cat DESC, T.Val
  n = 0 : IF UBOUND(out) >= 0 THEN n = UBOUND(out) + 1
  PRINT "ORDER BY Cat DESC, Val: primo= " + CONVERSIONS.CSTR(out(0).ID) + " secondo= " + CONVERSIONS.CSTR(out(1).ID)

  ' AGGREGATI: COUNT(expr) (prima rendeva NIL), MIN/MAX su TESTO (prima 0) e HAVING.
  DIM ag() AS Agg
  SPEED SELECT T.Cat AS Cat, COUNT(T.Val) AS N INTO ag() OF Agg FROM T GROUP BY T.Cat HAVING N > 3 ORDER BY T.Cat
  n = 0 : IF UBOUND(ag) >= 0 THEN n = UBOUND(ag) + 1
  PRINT "agg HAVING N>3 gruppi= " + CONVERSIONS.CSTR(n) + " N= " + CONVERSIONS.CSTR(ag(0).N)
  DIM mm() AS MinMax
  SPEED SELECT MIN(T.Cat) AS MinC, MAX(T.Cat) AS MaxC INTO mm() OF MinMax FROM T
  PRINT "min/max Cat= " + mm(0).MinC + "/" + mm(0).MaxC

  ' SET ORDER su indice NUMERICO: il primo record è Val=2, non "10" (ordine testuale).
  SPEED SET ORDER TO "Ival" ON T
  SPEED GO T, TOP
  r.ID = 0 : r.Val = -1
  SPEED GET T, r
  PRINT "order-first Val= " + CONVERSIONS.CSTR(r.Val)
  SPEED SET ORDER TO "" ON T

  ' SEEK con indice ATTIVO: chiave logica "B" -> prima entry col valore.
  SPEED SET ORDER TO "Icat" ON T
  r.ID = 0
  SPEED SEEK T, "B"
  SPEED GET T, r
  PRINT "seek B id= " + CONVERSIONS.CSTR(r.ID)
  SPEED SKIP T, 1
  SPEED GET T, r
  PRINT "after skip id= " + CONVERSIONS.CSTR(r.ID)
  SPEED SET ORDER TO "" ON T
  ' SEEK con indice ESPLICITO (USING), senza cambiare l'ordine attivo.
  r.ID = 0
  SPEED SEEK T, "C" USING "Icat"
  SPEED GET T, r
  PRINT "seek C using id= " + CONVERSIONS.CSTR(r.ID)
  ' SEEK sulla CHIAVE PRIMARIA numerica (testo -> double sortable).
  r.ID = 0
  SPEED SEEK T, 6
  SPEED GET T, r
  PRINT "seek pk 6 id= " + CONVERSIONS.CSTR(r.ID)
  ' SEEK senza risultato: nessuna eccezione (IL lanciava IndexOutOfRange nel GET).
  r.ID = 0
  SPEED SEEK T, "ZZZ"
  SPEED GET T, r
  PRINT "seek mancante: nessuna eccezione"

  ' PUT dopo GET con un ORDINE ATTIVO: aggiorna il record corrente, non ne crea uno nuovo.
  SPEED SET ORDER TO "Icat" ON T
  SPEED SEEK T, "C" USING "Icat"
  SPEED GET T, r
  r.Cat = "D"
  SPEED PUT T, r
  SPEED SET ORDER TO "" ON T
  DIM tot() AS Riga
  SPEED SELECT T.ID INTO tot() OF Riga FROM T
  n = 0 : IF UBOUND(tot) >= 0 THEN n = UBOUND(tot) + 1
  PRINT "dopo update righe=  " + CONVERSIONS.CSTR(n)
  SPEED SELECT T.ID INTO tot() OF Riga FROM T WHERE T.Cat = "D"
  n = 0 : IF UBOUND(tot) >= 0 THEN n = UBOUND(tot) + 1
  PRINT "Cat=D righe=  " + CONVERSIONS.CSTR(n)

  SPEED CLOSE DATABASES
END SUB
