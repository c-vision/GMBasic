' GRAPH (FFI) — gli out-param dimensionati dal CONTRATTO hanno sempre valori determinati.
' `graph.inc`/`flow.inc` dimensionano alcuni array a `n` (o `K*n`) mentre l'algoritmo ne
' riempie solo un PREFISSO (BFS/DFS: `cnt`; MAXCLIQUE: `size`; KSHORTEST: righe di `pl[i]`;
' GOMORYHU: `weight[0]` non e' mai scritto; ISOMORPHIC: `mapping()` quando non sono isomorfi).
' Prima del fix la coda restava quella del chiamante (77 qui) o heap riciclato: misurato il
' 2026-12-10 sulle primitive con array pre-caricati a -12345 (`clique=0,1,2,-12345`,
' `paths=0,2,-12345,-12345`, `mapping=-12345,...`). Contratto: «oltre il conteggio, zero».
' EXPECT: mc= 3  :  0  |bfs= 3  :  0  |iso= 0  :  0  0  0  0  |ks= 1  :  4   0  :  0   0   0   0  |gh= 3  : 0.0 1.0 1.0 1.0
IMPORT GRAPH

SUB Main()
  ' 4 nodi: triangolo 0-1-2 + nodo 3 ISOLATO (adiacenza simmetrica 0/1).
  DIM adj(15) AS LONG
  adj(1)=1 : adj(2)=1
  adj(4)=1 : adj(6)=1
  adj(8)=1 : adj(9)=1

  ' MAXCLIQUE: la clique massima ha 3 nodi, ma `clique()` e' dimensionato n = 4.
  DIM q(3) AS LONG
  FOR i = 0 TO 3 : q(i) = 77 : NEXT i
  sz = GRAPH.MAXCLIQUE(adj, 4, q)
  PRINT "mc="; sz; " : "; q(3); " |";

  ' BFS da 0: raggiunge i 3 nodi del triangolo, `order()` e' dimensionato n = 4.
  DIM ord(3) AS LONG
  FOR i = 0 TO 3 : ord(i) = 77 : NEXT i
  cnt = GRAPH.BFS(adj, 4, 0, ord)
  PRINT "bfs="; cnt; " : "; ord(3); " |";

  ' ISOMORPHIC: 4 nodi con archi contro 3 nodi senza archi -> NON isomorfi, r = 0.
  DIM a2(8) AS LONG
  DIM map(3) AS LONG
  FOR i = 0 TO 3 : map(i) = 77 : NEXT i
  iso = GRAPH.ISOMORPHIC(adj, 4, a2, 3, map)
  PRINT "iso="; iso; " : "; map(0); map(1); map(2); map(3); " |";

  ' KSHORTEST sulla catena orientata 0->1->2->3 (peso 1): un solo cammino semplice.
  ' `paths()` = K*n = 8, `plens()` = K = 2: la seconda riga e la coda della prima a zero.
  ' Gli archi assenti NON sono 0 (sarebbe un arco di peso 0): GRAPH.ABSENT().
  DIM w(15) AS DOUBLE
  FOR i = 0 TO 15 : w(i) = GRAPH.ABSENT() : NEXT i
  w(1)=1.0 : w(6)=1.0 : w(11)=1.0
  DIM paths(7) AS LONG
  FOR i = 0 TO 7 : paths(i) = 77 : NEXT i
  DIM plens(1) AS LONG
  plens(0)=77 : plens(1)=77
  ks = GRAPH.KSHORTEST(w, 4, 0, 3, 2, paths, plens)
  PRINT "ks="; ks; " : "; plens(0); " "; plens(1); " : ";
  FOR i = 4 TO 7 : PRINT paths(i); " "; : NEXT i
  PRINT "|";

  ' GOMORYHU sulla catena 0-1-2-3: albero con 3 archi, ma parent()/weight() sono n = 4
  ' e `weight[0]` non e' mai scritto dal callee.
  DIM gw(15) AS DOUBLE
  gw(1)=1.0 : gw(4)=1.0
  gw(6)=1.0 : gw(9)=1.0
  gw(11)=1.0 : gw(14)=1.0
  DIM par(3) AS LONG
  DIM wt(3) AS DOUBLE
  FOR i = 0 TO 3 : wt(i) = 77.0 : NEXT i
  gh = GRAPH.GOMORYHU(gw, 4, par, wt)
  PRINT "gh="; gh; " : ";
  FOR i = 0 TO 3 : PRINT FORMAT(wt(i), "#.0"); " "; : NEXT i
  PRINT ""
END SUB
