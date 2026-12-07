' FILE: Geo/GeoTerrainCamera.bas
' SCENARIO DIDATTICO — sorvolo di una valle: una camera a 300 m dal suolo
' guarda giu' con un cono di 120° una griglia 5x5 di quote DEM, e si decide
' quali vertici della mesh cadono nel campo di vista e quanto e' lontano il
' confine del cono. E' la stessa domanda che si fa un motore 3D prima di
' disegnare un terrain tile: dove sei, quanto e' alto il suolo sotto di te,
' quali vertici stanno nel frustum.
'
' Dati (coerenti e verificabili a mano):
'   griglia    5 nodi per lato, extent (10.000,44.000)-(10.008,44.008)
'              passo 0.002° = 160 m in longitudine, 222 m in latitudine a 44N
'              quota z(i,j) = 1200 + 40i + 25j - 5ij  (rampa + pendenza)
'   camera     sul nodo centrale (10.004, 44.004) a 300 m sopra la quota,
'              cioè 1310 + 300 = 1610 m; il frame ENU è ancorato lì
'   culling    un vertice è in vista se la sua distanza orizzontale è
'              <= tan(60°) * (dislivello sotto la camera)
'
' Il campo di altezza vive in memoria (handle): i nodi valgono esattamente
' le quote caricate, fuori dall'extent non esiste quota e TERRAINVALID lo dice.
' Domini: GEO. Output deterministico.
IMPORT GEO

SUB Main()
  DIM n AS LONG, h AS LONG, st AS LONG, i AS LONG, j AS LONG
  DIM z(24) AS DOUBLE

  ' ── 1) il DEM ───────────────────────────────────────────────────────────
  n = 5
  h = GEO.TERRAINNEW(n, 10, 44, 10.008, 44.008)
  PRINT "handle DEM          = "; h

  ' le 25 quote: i cresce verso est, j verso nord, indice piatto j*n+i
  FOR j = 0 TO n - 1
    FOR i = 0 TO n - 1
      z(j * n + i) = 1200 + 40 * i + 25 * j - 5 * i * j
    NEXT i
  NEXT j
  st = GEO.TERRAINLOAD(h, z)
  PRINT "carico DEM (0=ok)   = "; st

  ' gli angoli riletti DAL campo (non dall'array di input)
  PRINT "angolo SO quota     = "; FORMAT(GEO.TERRAINZ(h, 10, 44), "#.0"); " m"
  PRINT "angolo NE quota     = "; FORMAT(GEO.TERRAINZ(h, 10.008, 44.008), "#.0"); " m"

  ' ── 2) dentro/fuori: la quota esiste solo dove il DEM è definito ────────
  PRINT "dentro extent       = "; GEO.TERRAINVALID(h, 10.001, 44.001)
  PRINT "bordo est           = "; GEO.TERRAINVALID(h, 10.008, 44.004)
  PRINT "fuori extent        = "; GEO.TERRAINVALID(h, 10.02, 44.004)
  PRINT "quota fuori extent  = "; FORMAT(GEO.TERRAINZ(h, 10.02, 44.004), "#.0"); " m"

  ' centro della cella SO: media dei quattro angoli
  ' (1200 + 1240 + 1225 + 1260) / 4 = 1231.25
  PRINT "cella SO (bilin.)   = "; FORMAT(GEO.TERRAINZ(h, 10.001, 44.001), "#.00"); " m"

  ' ── 3) la camera: 300 m sopra il nodo centrale ──────────────────────────
  DIM zc AS DOUBLE, altc AS DOUBLE, p(2) AS DOUBLE
  zc = GEO.TERRAINZ(h, 10.004, 44.004)
  altc = zc + 300
  st = GEO.TERRAINORIGIN(h, 10.004, 44.004, altc)
  PRINT "camera ancorata     = "; FORMAT(zc, "#.0"); " m di suolo, volo a "; FORMAT(altc, "#.0"); " m"

  ' il punto di SUOLO sotto la camera: stessa longitudine/latitudine, quota
  ' bilineare 1310 contro un ancoraggio a 1610 -> 300 m esatti sotto l'origine
  st = GEO.TERRAINPOINTENU(h, 10.004, 44.004, p)
  PRINT "nadir sotto camera  = "; FORMAT(p(0), "#.000"); ","; FORMAT(p(1), "#.000"); ","; FORMAT(p(2), "#.000")

  ' ── 4) i 25 vertici nel frame della camera + culling (nord in alto) ─────
  DIM e AS DOUBLE, nn AS DOUBLE, u AS DOUBLE, d AS DOUBLE, lim AS DOUBLE
  DIM vis AS LONG, hmin AS DOUBLE, hmax AS DOUBLE, dmax AS DOUBLE
  DIM imax AS LONG, jmax AS LONG, cell AS STRING
  vis = 0 : dmax = 0 : hmin = 1.0E+9 : hmax = -1.0E+9
  PRINT "mappa (C camera, ^ in vista, . fuori cono):"
  FOR j = n - 1 TO 0 STEP -1
    PRINT "  ";
    FOR i = 0 TO n - 1
      st = GEO.TERRAINENU(h, i, j, p)
      e = p(0) : nn = p(1) : u = p(2)
      d = SQR(e * e + nn * nn)
      lim = 1.7320508 * (0 - u)
      cell = "."
      IF d <= lim THEN
        vis = vis + 1
        cell = "^"
        IF d > dmax THEN
          dmax = d : imax = i : jmax = j
        END IF
        IF u + altc > hmax THEN hmax = u + altc
        IF u + altc < hmin THEN hmin = u + altc
      END IF
      IF i = 2 AND j = 2 THEN cell = "C"
      PRINT cell;
    NEXT i
    PRINT
  NEXT j

  PRINT "vertici in vista    = "; vis; " su "; n * n
  PRINT "confine del cono    = "; FORMAT(dmax, "#.0"); " m (nodo "; imax; ","; jmax; ")"
  PRINT "quote in vista      = "; FORMAT(hmin, "#.0"); " .. "; FORMAT(hmax, "#.0"); " m"

  ' ── 5) due punti di riferimento visti dalla camera ──────────────────────
  ' angolo NE: 160 m a est per colonna, 222 m a nord per riga, quota 1380
  st = GEO.TERRAINPOINTENU(h, 10.008, 44.008, p)
  PRINT "angolo NE in ENU    = "; FORMAT(p(0), "#.0"); ","; FORMAT(p(1), "#.0"); ","; FORMAT(p(2), "#.0")
  ' angolo SO: la quota più bassa del DEM (1200), dietro e a sinistra
  st = GEO.TERRAINPOINTENU(h, 10, 44, p)
  PRINT "angolo SO in ENU    = "; FORMAT(p(0), "#.0"); ","; FORMAT(p(1), "#.0"); ","; FORMAT(p(2), "#.0")

  PRINT "scarico DEM         = "; GEO.TERRAINFREE(h)
END SUB
