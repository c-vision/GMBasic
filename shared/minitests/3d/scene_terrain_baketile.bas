' EXPECT: z1= 260|z2= 220|file= 1|hit= 1|miss= 0|z3= 300|hits2= 1|miss2= 0|crchit= 1|same= 1|tms= 300|tmsflip= 1|expl= 300|gray= 300|gray2= 220|terr= 300|terr2= 220|bad= 2|bad= 4|bad= 6|bad= 8
' P11.7 — `SCENE TERRAIN BAKETILE lod, x, y [, path$]`: scrittura delle quote
' nella sorgente (tile XYZ/TMS) con l'encoding corrente, atomica e con la cache
' aggiornata (CRC nuovo).
'
' Il campo 33×33 copre esattamente il tile lod 14 (8704, 4608), con quote
' `100 + 10·j + 40·(i MOD 2)`: il nodo (8,16) vale 260, il nodo (9,8) vale 220.
'   * BAKETILE senza path usa il percorso della sorgente XYZ/TMS configurata
'     (`bin/bake_xyz/{z}/{x}/{y}.png`), con l'estensione del profilo;
'   * TILE riletto con `SOURCE` nello stesso test restituisce le quote scritte
'     (z1 = 260, z2 = 220) e la cache è un hit (miss = 0);
'   * dopo un `NODE` a 300 e un secondo BAKETILE, la cache serve il tile NUOVO
'     senza passare dalla sorgente: il CRC del sidecar è stato aggiornato
'     (hits2 = 1 rispetto alla prima lettura, miss2 = 0, crchit = 1);
'   * TMS scrive nel percorso con la riga dal basso (`flipY = 11775`):
'     `tmsflip = 1` verifica il file nella cartella TMS;
'   * path$ esplicito scrive dove indicato (expl = 300);
'   * encoding 0 (grigio × 10) e 1 (terrarium) rileggono 300 e 220 identici;
'   * errori catturabili: BAKETILE senza campo (2), coordinate fuori range (4),
'     senza SOURCE né path (6), file troncato in lettura (8).
' Gli stessi valori su C99Native, IL, PCode e VM/C.
IMPORT SCENE
IMPORT IO

CONST LON_W = 11.25
CONST LAT_N = 39.375
CONST DLON = 0.02197265625
CONST DLAT = 0.010986328125
CONST NODELON = 0.0006866455078125
CONST NODELAT = 0.00034332275390625

SUB Field()
  DIM i AS LONG
  DIM j AS LONG
  SCENE TERRAIN GRID 33, LON_W, LAT_N - DLAT, LON_W + DLON, LAT_N
  FOR j = 0 TO 32
    FOR i = 0 TO 32
      SCENE TERRAIN NODE i, j, 100 + 10 * j + 40 * (i MOD 2)
    NEXT i
  NEXT j
  SCENE TERRAIN ORIGIN LON_W + DLON / 2, LAT_N - DLAT / 2, 0
END SUB

SUB Main()
  DIM lon AS DOUBLE
  DIM lat AS DOUBLE
  DIM lon2 AS DOUBLE
  DIM lat2 AS DOUBLE
  DIM sig(3) AS BYTE

  lon = LON_W + NODELON * 8
  lat = LAT_N - DLAT + NODELAT * 16
  lon2 = LON_W + NODELON * 9
  lat2 = LAT_N - DLAT + NODELAT * 8

  SCENE RESET
  SCENE TERRAIN RESET
  SCENE VIEW 96, 64, 60, 8000
  SCENE CAMERA 0, 5000, 0, 0, 85
  SCENE TERRAIN MORPH off
  Field()

  ' Cache svuotata e riaccesa; sorgente XYZ nella cartella temporanea.
  SCENE TERRAIN CACHE "bin/bake_cache", 0
  SCENE TERRAIN CACHE "bin/bake_cache", 8
  SCENE TERRAIN ENCODING 2
  SCENE TERRAIN SOURCE "xyz", "bin/bake_xyz"

  ' 1) BAKETILE senza path: scrive nel percorso della sorgente (encoding 2).
  SCENE TERRAIN BAKETILE 14, 8704, 4608
  SCENE TERRAIN TILE 14, 8704, 4608
  PRINT "z1="; SCENE.TERRAINMORPHZ(lon, lat)
  PRINT "z2="; SCENE.TERRAINMORPHZ(lon2, lat2)
  PRINT "file="; ABS(IO.FILEEXISTS("bin/bake_xyz/14/8704/4608.png"))
  PRINT "hit="; SCENE.STATS("terrain_hit")
  PRINT "miss="; SCENE.STATS("terrain_miss")

  ' 2) Modifica del campo + secondo BAKETILE: la cache (blob + sidecar con il
  '    CRC nuovo) serve il tile nuovo, senza una lettura dalla sorgente.
  SCENE TERRAIN NODE 8, 16, 300
  SCENE TERRAIN BAKETILE 14, 8704, 4608
  SCENE TERRAIN TILE 14, 8704, 4608
  PRINT "z3="; SCENE.TERRAINMORPHZ(lon, lat)
  PRINT "hits2="; ABS(SCENE.STATS("terrain_hit") = 2)
  PRINT "miss2="; SCENE.STATS("terrain_miss")
  PRINT "crchit="; ABS(SCENE.TERRAINMORPHZ(lon, lat) = 300)
  PRINT "same="; ABS(SCENE.TERRAINMORPHZ(lon2, lat2) = 220)

  ' 3) TMS: il file va nella riga dal basso (flipY = 16383 − 4608 = 11775).
  SCENE TERRAIN SOURCE "tms", "bin/bake_tms"
  SCENE TERRAIN CACHE "bin/bake_cache", 0
  SCENE TERRAIN CACHE "bin/bake_cache", 8
  SCENE TERRAIN BAKETILE 14, 8704, 4608
  SCENE TERRAIN TILE 14, 8704, 4608
  PRINT "tms="; SCENE.TERRAINMORPHZ(lon, lat)
  PRINT "tmsflip="; ABS(IO.FILEEXISTS("bin/bake_tms/14/8704/11775.png"))

  ' 4) path$ esplicito: la destinazione è quella dichiarata.
  SCENE TERRAIN BAKETILE 14, 8704, 4608, "bin/bake_expl/14/8704/4608.png"
  SCENE TERRAIN SOURCE "xyz", "bin/bake_expl"
  SCENE TERRAIN CACHE "bin/bake_cache", 0
  SCENE TERRAIN TILE 14, 8704, 4608
  PRINT "expl="; SCENE.TERRAINMORPHZ(lon, lat)

  ' 5) Encoding 0 (grigio × 10): 300 e 220 restano esatti.
  SCENE TERRAIN ENCODING 0, 10
  SCENE TERRAIN SOURCE "xyz", "bin/bake_gray"
  SCENE TERRAIN BAKETILE 14, 8704, 4608
  SCENE TERRAIN TILE 14, 8704, 4608
  PRINT "gray="; SCENE.TERRAINMORPHZ(lon, lat)
  PRINT "gray2="; SCENE.TERRAINMORPHZ(lon2, lat2)

  ' 6) Encoding 1 (terrarium): stessa fedeltà al passo 1/256 m.
  SCENE TERRAIN ENCODING 1
  SCENE TERRAIN SOURCE "xyz", "bin/bake_terr"
  SCENE TERRAIN BAKETILE 14, 8704, 4608
  SCENE TERRAIN TILE 14, 8704, 4608
  PRINT "terr="; SCENE.TERRAINMORPHZ(lon, lat)
  PRINT "terr2="; SCENE.TERRAINMORPHZ(lon2, lat2)

  ' 7) Errori catturabili: la scena resta quella di prima.
  SCENE TERRAIN RESET
  TRY
    SCENE TERRAIN BAKETILE 14, 8704, 4608
    PRINT "bad= 1"
  CATCH
    PRINT "bad= 2"
  END TRY
  TRY
    SCENE TERRAIN BAKETILE 14, 999999, 4608
    PRINT "bad= 3"
  CATCH
    PRINT "bad= 4"
  END TRY
  SCENE TERRAIN GRID 33, LON_W, LAT_N - DLAT, LON_W + DLON, LAT_N
  SCENE TERRAIN ORIGIN LON_W + DLON / 2, LAT_N - DLAT / 2, 0
  TRY
    SCENE TERRAIN BAKETILE 14, 8704, 4608
    PRINT "bad= 5"
  CATCH
    PRINT "bad= 6"
  END TRY

  ' 8) File troncato: un PNG di 4 byte presente nella sorgente è un errore
  '    esplicito, non un buco silenzioso.
  SCENE TERRAIN BAKETILE 14, 8704, 4608, "bin/bake_bad/14/8704/4608.png"
  ON ERROR RESUME NEXT
  KILL "bin/bake_bad/14/8704/4608.png"
  ON ERROR GOTO 0
  sig(0) = 1
  sig(1) = 2
  sig(2) = 3
  sig(3) = 4
  OPEN "bin/bake_bad/14/8704/4608.png" FOR BINARY AS #1
  PUT #1, , sig
  CLOSE #1
  SCENE TERRAIN CACHE "bin/bake_cache", 0
  SCENE TERRAIN SOURCE "xyz", "bin/bake_bad"
  SCENE TERRAIN ENCODING 2
  TRY
    SCENE TERRAIN TILE 14, 8704, 4608
    PRINT "bad= 7"
  CATCH
    PRINT "bad= 8"
  END TRY
END SUB
