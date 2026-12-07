' EXPECT: xyz= 117.5|src= 1|tms= 117.5|mbt= 117.5|hit= 1|z2= 117.5|hole= 0|off= 0|bad= 2|bad= 4
' P10.5/P10.6 — lettori MBTiles/TMS/XYZ e cache su disco.
' Lo STESSO PNG (fixture 8×8, grigio, quota 100 + 10·colonna) arriva da tre
' percorsi diversi e deve dare lo stesso heightfield:
'   * cartella XYZ  `terrain_fixtures/xyz/{z}/{x}/{y}.png`   (y dall'alto)
'   * cartella TMS  `terrain_fixtures/tms/{z}/{x}/{flipY}.png` (y dal basso)
'   * file MBTiles  riga (14, 8704, 11775) = tile_row TMS
' Il nodo 8/16 del tile cade a u = 0,25 dell'immagine: bilineare fra i pixel 1 e
' 2 → 117,5 m (encoding 0, grigio × 1). Con `MORPH off` la lettura è la quota
' propria del tile.
' La cache sta in `bin/cache`, relativa alla cwd del caso: in `shared/` la regola
' è `minitests/**/bin/` (gitignored), quindi non entra mai in git né fra le fixture.
IMPORT SCENE

CONST LON_W = 11.25                  ' tile lod 14, x 8704
CONST LAT_N = 39.375                 ' riga 4608
CONST DLON = 0.02197265625           ' 360 / 2^14
CONST DLAT = 0.010986328125          ' 180 / 2^14
CONST NODELON = 0.0006866455078125   ' DLON / 32
CONST NODELAT = 0.00034332275390625  ' DLAT / 32

SUB Main()
  DIM lon AS DOUBLE
  DIM lat AS DOUBLE

  SCENE RESET
  SCENE VIEW 96, 64, 60, 8000
  SCENE CAMERA 0, 5000, 0, 0, 85
  SCENE TERRAIN GRID 33, LON_W, LAT_N - DLAT, LON_W + DLON, LAT_N
  SCENE TERRAIN ORIGIN LON_W + DLON / 2, LAT_N - DLAT / 2, 0
  SCENE TERRAIN MORPH off

  ' Nodo (8,16) del tile: la lettura che i tre percorsi devono pareggiare.
  lon = LON_W + NODELON * 8
  lat = LAT_N - DLAT + NODELAT * 16
  SCENE TERRAIN TILE 14, 8704, 4608

  ' 1) XYZ con la cache SPENTA (MB 0): lettura dalla sorgente, zero scritture.
  SCENE TERRAIN CACHE "bin/cache", 0
  SCENE TERRAIN ENCODING 0
  SCENE TERRAIN SOURCE "xyz", "terrain_fixtures/xyz"
  SCENE TERRAIN UPDATE
  PRINT "xyz="; SCENE.TERRAINMORPHZ(lon, lat)
  PRINT "src="; SCENE.STATS("terrain_miss")

  ' 2) TMS: la stessa immagine con la riga dal basso (11775 = 16383 − 4608).
  SCENE TERRAIN SOURCE "tms", "terrain_fixtures/tms"
  SCENE TERRAIN UPDATE
  PRINT "tms="; SCENE.TERRAINMORPHZ(lon, lat)

  ' 3) MBTiles: il blob è una riga SQLite, il formato lo dice `metadata`.
  SCENE TERRAIN SOURCE "mbtiles", "terrain_fixtures/dem.mbtiles"
  SCENE TERRAIN UPDATE
  PRINT "mbt="; SCENE.TERRAINMORPHZ(lon, lat)

  ' 4) Cache accesa: la stessa sorgente si rilegge dal disco. `ENCODING` con lo
  '    stesso valore invalida la coda e forza un nuovo passaggio sulla sorgente.
  SCENE TERRAIN CACHE "bin/cache", 8
  SCENE TERRAIN SOURCE "xyz", "terrain_fixtures/xyz"
  SCENE TERRAIN UPDATE
  SCENE TERRAIN ENCODING 0
  SCENE TERRAIN UPDATE
  PRINT "hit="; SCENE.STATS("terrain_hit")
  PRINT "z2="; SCENE.TERRAINMORPHZ(lon, lat)

  ' 5) Tile assente: cache negativa, nessun errore, il terreno buca (0).
  SCENE TERRAIN TILE 14, 8705, 4608
  PRINT "hole="; SCENE.TERRAINMORPHZ(lon + DLON, lat)
  SCENE TERRAIN TILE 14, 8704, 4608

  ' 6) OFFLINE su una sorgente mai vista: niente accesso, tile vuoto.
  SCENE TERRAIN OFFLINE on
  SCENE TERRAIN SOURCE "xyz", "terrain_fixtures/missing"
  SCENE TERRAIN UPDATE
  PRINT "off="; SCENE.TERRAINMORPHZ(lon, lat)
  SCENE TERRAIN OFFLINE off

  ' 7) Argomenti rifiutati: errori catturabili, la scena resta quella di prima.
  TRY
    SCENE TERRAIN SOURCE "s3", "x"
    PRINT "bad= 1"
  CATCH
    PRINT "bad= 2"
  END TRY
  TRY
    SCENE TERRAIN ENCODING 3
    PRINT "bad= 3"
  CATCH
    PRINT "bad= 4"
  END TRY
END SUB
