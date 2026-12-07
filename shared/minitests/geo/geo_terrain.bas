' GEO (FFI) — campo di altezza in memoria: quota bilineare e ancoraggio ENU.
' Griglia 3x3 sull'extent (12,41)-(14,43) con z(i,j) = 100*i + 10*j: i cresce
' verso EST (longitudine), j verso NORD (latitudine), indice piatto j*n+i.
' I numeri dell'ENU non sono "belli": a 82,8 km di distanza il piano tangente
' scende di ~437 m (d^2/2R). Quella discesa E' la curvatura terrestre nella
' geometria, e il test la pretende (alto < -400): una mesh piatta darebbe +90.
' EXPECT: n=3|err=0.000000000|n00=0.000000|n11=110.000000|n22=220.000000|ctr=55.000000|edge=5.000000|q=32.500000|bl=120.000000|vmax=1|zmax=220.000000|out=0|zout=0.000000|noorg=-1|o11=0.000000,0.000000,0.000000|e21=82849.279,483.791,-437.305|d21=0.000000|h21=1|p21=0.000000,0.000000,0.000000|dpt=0.000000|hpt=0|neg=-1|big=0|snap=9|off=1|free=0
IMPORT GEO

SUB Main()
  DIM h AS LONG, n AS LONG
  h = GEO.TERRAINNEW(3, 12, 41, 14, 43)
  n = GEO.TERRAINNODES(h)
  PRINT "n="; FORMAT(n, "#");

  ' ── le nove quote, nodo per nodo: i nodi valgono ESATTAMENTE il loro valore ──
  DIM i AS LONG, j AS LONG, e AS DOUBLE, mx AS DOUBLE, zz AS DOUBLE
  DIM st AS LONG
  mx = 0
  FOR j = 0 TO 2
    FOR i = 0 TO 2
      st = GEO.TERRAINSETNODE(h, i, j, 100 * i + 10 * j)
    NEXT i
  NEXT j
  FOR j = 0 TO 2
    FOR i = 0 TO 2
      zz = GEO.TERRAINNODE(h, i, j)
      e = ABS(zz - (100 * i + 10 * j))
      IF e > mx THEN mx = e
    NEXT i
  NEXT j
  PRINT "|err="; FORMAT(mx, "#.000000000");

  ' ── i quattro angoli e il centro ──
  PRINT "|n00="; FORMAT(GEO.TERRAINZ(h, 12, 41), "#.000000");
  PRINT "|n11="; FORMAT(GEO.TERRAINZ(h, 13, 42), "#.000000");
  PRINT "|n22="; FORMAT(GEO.TERRAINZ(h, 14, 43), "#.000000");

  ' centro della griglia: media dei quattro angoli (0+200+20+220)/4 = 55
  PRINT "|ctr="; FORMAT(GEO.TERRAINZ(h, 12.5, 41.5), "#.000000");

  ' bordo ovest a metà fra 41 e 42 (i = 0, v = 0.5): 0.5*0 + 0.5*10 = 5.
  ' Il bordo cade DENTRO la prima cella, con peso 0 sulla colonna i = 1: un
  ' accesso con i = -1 sarebbe un fuori array, non un valore diverso.
  PRINT "|edge="; FORMAT(GEO.TERRAINZ(h, 12, 41.5), "#.000000");

  ' quarto di cella (u = 0.25, v = 0.75): 0.75*0.25*0 + 0.25*0.25*100
  '                                        + 0.75*0.75*10 + 0.25*0.75*110 = 32.5
  PRINT "|q="; FORMAT(GEO.TERRAINZ(h, 12.25, 41.75), "#.000000");

  ' ── bordo est e nord: valido, e vale l'ultimo nodo (nessun accesso fuori) ──
  ' (13, 43) è il nodo (i = 1, j = 2): 100 + 20 = 120
  PRINT "|bl="; FORMAT(GEO.TERRAINZ(h, 13, 43), "#.000000");
  PRINT "|vmax="; FORMAT(GEO.TERRAINVALID(h, 14, 43), "#");
  PRINT "|zmax="; FORMAT(GEO.TERRAINZ(h, 14, 43), "#.000000");

  ' ── fuori dall'extent: nessuna quota, e TERRAINVALID lo dice ──
  PRINT "|out="; FORMAT(GEO.TERRAINVALID(h, 11.999, 41), "#");
  PRINT "|zout="; FORMAT(GEO.TERRAINZ(h, 11.999, 41), "#.000000");

  ' ── senza origine dichiarata il frame ENU non esiste: -1, non un frame
  '    al (0,0,0) che sembrerebbe valido ──
  DIM o(2) AS DOUBLE
  PRINT "|noorg="; FORMAT(GEO.TERRAINENU(h, 1, 1, o), "#");

  ' ── frame ENU ancorato al nodo centrale (13, 42, quota 110) ──
  st = GEO.TERRAINORIGIN(h, 13, 42, 110)
  st = GEO.TERRAINENU(h, 1, 1, o)
  PRINT "|o11="; FORMAT(o(0), "#.000000"); ","; FORMAT(o(1), "#.000000"); ","; FORMAT(o(2), "#.000000");

  ' un grado di longitudine a 42N: ~82,8 km verso est, e la superficie scende
  st = GEO.TERRAINENU(h, 2, 1, o)
  PRINT "|e21="; FORMAT(o(0), "#.000"); ","; FORMAT(o(1), "#.000"); ","; FORMAT(o(2), "#.000");

  ' ── lo stesso vertice per la via lunga: geodetiche -> ECEF -> ENU ──
  ' Il tile NON ha una seconda geodesia: la catena GEO dà lo stesso punto.
  ' Il nodo (2, 1) ha quota 100*2 + 10*1 = 210, e la catena usa 210.
  DIM p AS GeoPoint3, back AS GeoPoint3
  p = GEO.GEODETICTOECEF(14, 42, 210)
  back = GEO.ECEFTOENU(13, 42, 110, p)
  PRINT "|d21="; FORMAT(ABS(back.X - o(0)) + ABS(back.Y - o(1)) + ABS(back.Z - o(2)), "#.000000");

  ' la curvatura c'è: a 82,8 km il piano tangente è ~537 m sotto (d^2/2R).
  ' Con una mesh piatta l'alto sarebbe +100 (210 - 110).
  DIM hi AS LONG
  hi = 0
  IF o(2) < -400 AND o(2) > -480 THEN hi = 1
  PRINT "|h21="; FORMAT(hi, "#");

  ' punto geodetico sul nodo: identico al nodo (stessa quota, stesso punto)
  DIM pp(2) AS DOUBLE
  st = GEO.TERRAINPOINTENU(h, 13, 42, pp)
  PRINT "|p21="; FORMAT(pp(0), "#.000000"); ","; FORMAT(pp(1), "#.000000"); ","; FORMAT(pp(2), "#.000000");

  ' punto a metà griglia (quota 55): stessa catena, quota bilineare
  st = GEO.TERRAINPOINTENU(h, 12.5, 41.5, pp)
  p = GEO.GEODETICTOECEF(12.5, 41.5, 55)
  back = GEO.ECEFTOENU(13, 42, 110, p)
  PRINT "|dpt="; FORMAT(ABS(back.X - pp(0)) + ABS(back.Y - pp(1)) + ABS(back.Z - pp(2)), "#.000000");
  PRINT "|hpt="; FORMAT(st, "#");

  ' ── argomenti non validi: errore esplicito, mai un valore inventato ──
  PRINT "|neg="; FORMAT(GEO.TERRAINSETNODE(h, -1, 0, 5), "#");
  PRINT "|big="; FORMAT(GEO.TERRAINNEW(1, 12, 41, 14, 43), "#");

  ' ── arrotondamento a 1e-12: la coordinata di un nodo ricavata a ritroso
  '    (min + k*passo) vale ESATTAMENTE il nodo (9 confronti esatti su 9),
  '    e un punto davvero dentro la cella NON viene arrotondato ──
  DIM h2 AS LONG, hit AS LONG, off AS LONG, lon AS DOUBLE, lat AS DOUBLE
  h2 = GEO.TERRAINNEW(3, 12, 42, 12.003, 42.003)
  FOR j = 0 TO 2
    FOR i = 0 TO 2
      st = GEO.TERRAINSETNODE(h2, i, j, 100 * i + 10 * j)
    NEXT i
  NEXT j
  hit = 0
  FOR j = 0 TO 2
    FOR i = 0 TO 2
      lon = 12 + (12.003 - 12) * i / 2
      lat = 42 + (42.003 - 42) * j / 2
      IF GEO.TERRAINZ(h2, lon, lat) = GEO.TERRAINNODE(h2, i, j) THEN hit = hit + 1
    NEXT i
  NEXT j
  ' 1e-9 di grado su una cella di 0.0015 e' ~7e-7 di cella: oltre la soglia,
  ' quindi la quota deve stare FRA i due nodi (su un pendio di 100 m/cella la
  ' differenza attesa e' ~7e-5 m, molto sopra il milionesimo)
  lon = 12 + (12.003 - 12) * 1 / 2 + 0.000000001
  lat = 42 + (42.003 - 42) * 1 / 2
  off = 0
  IF ABS(GEO.TERRAINZ(h2, lon, lat) - GEO.TERRAINNODE(h2, 1, 1)) > 0.0000001 THEN off = 1
  PRINT "|snap="; FORMAT(hit, "#"); "|off="; FORMAT(off, "#");
  st = GEO.TERRAINFREE(h2)

  PRINT "|free="; FORMAT(GEO.TERRAINFREE(h), "#")
END SUB
