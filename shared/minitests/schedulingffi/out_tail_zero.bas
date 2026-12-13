' SCHEDULING (FFI) — gli out-param dimensionati dal CONTRATTO hanno sempre valori
' determinati. `scheduling.inc` dimensiona `paths()` a maxPaths*n e `lens()` a maxPaths,
' ma `ofx_sched_paths_time_window` copiava solo le `r` righe/lunghezze TROVATE: oltre il
' conteggio restava il valore del chiamante (77 qui). Misurato il 2026-12-10 sulle
' primitive con array pre-caricati. Contratto: «oltre il conteggio, zero».
' EXPECT: p= 1  : 4  0  0  : 0  1  2  3  0  0  0  0  0  0  0  0
IMPORT OPTIMIZE

SUB Main()
  ' Catena 0->1->2->3 (nessuna scorciatoia): UN solo cammino s->t.
  DIM adj(15) AS LONG
  adj(1)=1 : adj(6)=1 : adj(11)=1

  ' Finestre {start 0,2,5,8} | {end 1,3,6,9} | minConnect 1: la catena e' ammissibile.
  DIM win(8) AS DOUBLE
  win(0)=0 : win(1)=2 : win(2)=5 : win(3)=8
  win(4)=1 : win(5)=3 : win(6)=6 : win(7)=9
  win(8)=1

  ' Capacita' di contratto: paths() = maxPaths(3) * n(4) = 12, lens() = maxPaths = 3.
  ' Ne sono scritti 1 solo: la coda (righe 1-2 e lens(1..2)) deve essere zero.
  DIM paths(11) AS LONG
  DIM lens(2) AS LONG
  FOR i = 0 TO 11 : paths(i) = 77 : NEXT i
  FOR i = 0 TO 2 : lens(i) = 77 : NEXT i

  r = OPTIMIZE.SCHEDPATHSTIMEWINDOWS(adj, win, 4, 0, 3, paths, lens, 3)
  PRINT "p="; r; " :"; lens(0); lens(1); lens(2); " :";
  FOR i = 0 TO 11 : PRINT paths(i); : NEXT i
  PRINT ""
END SUB
