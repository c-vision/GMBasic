' OPTIMIZE (FFI) — la coda di un out-param dimensionato dal CONTRATTO deve essere deterministica.
' `ortools.inc` dimensiona `chosen()` a `n` (il chiamante alloca n), ma gli algoritmi greedy
' scrivono solo `nChosen` posizioni: le altre restavano quelle che il chiamante aveva prima.
' Su wasm era peggio (heap riciclato): misurato il 2026-12-10 su `ofx_set_cover` nativo con
' l'heap sporcato -> `chosen=2,9187201950435737471,9187201950435737471` (0x7F7F...).
' Qui si pre-carica la coda con 77 e si pretende 0: il contratto e' "oltre nChosen, zero".
' EXPECT: set= 1 : 2 | 0  0  0 |hit= 1 : 2 | 0  0  0 |max= 3 : 2 | 0  0  0 |arc= 7 : 0
IMPORT OPTIMIZE

SUB Main()
  ' 3 elementi, 4 insiemi. set2 = {e0,e1,e2} costa 1: ogni greedy lo sceglie da solo (nc = 1).
  DIM E(11) AS LONG
  E(0)=1 : E(1)=0 : E(2)=1 : E(3)=0
  E(4)=0 : E(5)=1 : E(6)=1 : E(7)=0
  E(8)=0 : E(9)=0 : E(10)=1 : E(11)=1
  DIM C(3) AS DOUBLE
  C(0)=9.0 : C(1)=9.0 : C(2)=1.0 : C(3)=9.0

  ' SETCOVER: chosen() = n = 4, nChosen(0) = quanti sono attivi.
  DIM ch(3) AS LONG
  ch(0)=77 : ch(1)=77 : ch(2)=77 : ch(3)=77
  DIM nch(0) AS LONG
  nch(0)=0
  r = OPTIMIZE.SETCOVER(E, C, 3, 4, ch, nch)
  PRINT "set="; nch(0); ":"; ch(0); "|"; ch(1); ch(2); ch(3);

  ' HITTINGSET: stessa forma, liste di indici.
  DIM hc(3) AS LONG
  hc(0)=77 : hc(1)=77 : hc(2)=77 : hc(3)=77
  DIM nhc(0) AS LONG
  nhc(0)=0
  r = OPTIMIZE.HITTINGSET(E, 3, 4, hc, nhc)
  PRINT "|hit="; nhc(0); ":"; hc(0); "|"; hc(1); hc(2); hc(3);

  ' MAXCOVERAGE k=1: vince set2 (3 elementi coperti).
  DIM mc(3) AS LONG
  mc(0)=77 : mc(1)=77 : mc(2)=77 : mc(3)=77
  DIM nmc(0) AS LONG
  nmc(0)=0
  r = OPTIMIZE.MAXCOVERAGE(E, 3, 4, 1, mc, nmc)
  PRINT "|max="; r; ":"; mc(0); "|"; mc(1); mc(2); mc(3);

  ' ARCROUTING: triangolo con pesi SIMMETRICI (l'ordine del tour non e' oggetto del test:
  ' qui conta solo che la coda, dimensionata n*n+2 = 11 dal contratto, sia a zero e non 77).
  DIM w(8) AS DOUBLE
  w(0)=0 : w(1)=1 : w(2)=1
  w(3)=1 : w(4)=0 : w(5)=1
  w(6)=1 : w(7)=1 : w(8)=0
  DIM eu(10) AS LONG
  FOR i = 0 TO 10 : eu(i) = 77 : NEXT i
  DIM el(0) AS LONG
  el(0)=0
  r = OPTIMIZE.ARCROUTING(w, 3, eu, el)
  ' (la somma della coda si fa con un intervallo LETTERALE: la gamba IL sbaglia l'INIZIO di un
  '  FOR quando e' una variabile/elemento intero — vedi Bugs/(open) - IL-FOR-Inizio-Da-Variabile
  '  -Intera-Zero; qui non vogliamo misurare quel difetto, vogliamo la coda.)
  tail = 0
  FOR i = 0 TO 10
    IF i >= el(0) THEN tail = tail + eu(i)
  NEXT i
  PRINT "|arc="; el(0); ":"; tail
  PRINT ""
END SUB
