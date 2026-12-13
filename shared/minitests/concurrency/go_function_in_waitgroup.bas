' MiniTest: GO FUNCTION ... IN wg INTO x + WAIT — il DONE implicito fa scendere il WaitGroup?
'
' WHY. `GO FUNCTION f() IN wg INTO x` registra il task nel WaitGroup e deve eseguire
' `DONE wg` DA SOLO alla fine della goroutine (clausola IN WG, parity Go `wg.Add(1)` +
' `defer wg.Done()`). Oggi questa combinazione e' esercitata solo da
' samples/Concurrency/GoRoutinesWorkers.bas, che e' rosso: nessun MiniTest la copre.
'
' COME MISURA. Se il DONE implicito manca, il contatore del WaitGroup non torna a zero e
' `WAIT wg` NON ritorna: la gamba va in timeout (nessuna riga stampata) invece di stampare
' i controlli. Se il DONE implicito scatta due volte, o non e' legato al future, il WAIT
' ritorna troppo presto e x non e' ancora risolto (STILL-0). Percio' il test verifica
' DUE cose in una: il WAIT ritorna (altrimenti timeout) e i valori dei future sono pronti
' subito dopo il WAIT, cioe' il DONE arriva DOPO il RETURN e non prima.
'
' EXPECT: wait-OK|x1-OK|x2-OK|t2-OK|t1-OK
FUNCTION DoubleIt(N AS LONG) AS LONG
  SLEEP 20
  RETURN N * 2
END FUNCTION

FUNCTION Negate(N AS LONG) AS LONG
  SLEEP 5
  RETURN 0 - N
END FUNCTION

SUB Main()
  DIM wg AS WAITGROUP
  DIM x1 AS LONG
  DIM x2 AS LONG

  ' Due task nello stesso WaitGroup (contatore 2) + DONE implicito a fine goroutine.
  GO FUNCTION DoubleIt(21) IN wg INTO x1
  GO FUNCTION Negate(7) IN wg INTO x2

  ' Il Main e' l'unico lettore del contatore: se i due DONE impliciti non arrivano, questa
  ' riga non ritorna mai (timeout della gamba, zero output).
  WAIT wg
  PRINT "wait-OK"

  ' I future sono gia' risolti: il DONE e' avvenuto dopo il RETURN, non prima.
  IF x1 = 42 THEN
    PRINT "x1-OK"
  ELSE
    PRINT "x1-BAD"
  END IF
  IF x2 = -7 THEN
    PRINT "x2-OK"
  ELSE
    PRINT "x2-BAD"
  END IF

  ' Controprova del contatore: un secondo WaitGroup con UN solo GO FUNCTION deve
  ' scendere a zero allo stesso modo (nessun DONE esplicito nel programma).
  DIM wg2 AS WAITGROUP
  DIM x3 AS LONG
  GO FUNCTION DoubleIt(5) IN wg2 INTO x3
  WAIT wg2
  PRINT "t2-OK"
  IF x3 = 10 THEN
    PRINT "t1-OK"
  ELSE
    PRINT "t1-BAD"
  END IF
END SUB
