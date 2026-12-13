' FILE: 3d/TerrainWalk.bas
' =================================================================================================
'       UN GIRO A PIEDI SU UN DEM SINTETICO — SCENE TERRAIN (piano 3D, P10.8)
' =================================================================================================
'
' Il sample mette insieme il terreno georeferenziato di P10 e la superficie interattiva di P5:
' un DEM 33×33 costruito a mano (`GRID` + `NODE`), un tile `lod 14` campionato su quel campo
' (`TILE`), l'ancora ENU sul centro del tile (`ORIGIN`) e un corpo che cammina verso nord con
' `SCENE MOVE`, appoggiandosi alla quota del terreno con `FLOORAT` e `LIFT`.
'
' Perché un campo a mano e non un file: il sample non dipende da un asset esterno e dà gli stessi
' numeri su tutte e quattro le gambe (C99Native, IL, PCode, VM/C). La collina è una piramide
' smussata di 500 m al centro del tile; le colonne dispari hanno 30 m in più, così il rilievo si
' legge anche con il sole alto.
'
' Cosa mostra:
'   * `TERRAIN GRID`/`NODE`, `ORIGIN`, `TILE`, `UPDATE`, `LIGHT`: il terreno è una scena mesh come
'     le altre (clip, z-buffer, luce per pixel con le normali di vertice);
'   * il corpo (`PLAYER`, `MOVE`, `LIFT`) che sale e scende con la superficie: la quota si legge
'     con `FLOORAT` e la geografia con `TERRAINZENU`;
'   * cinque fotogrammi salvati in `bin/` (l'uscita del runner, gitignored) come prova visiva.
'
' Uso:  tools/sh/gmb_c99native_run.sh "$PWD/shared/samples/3d/TerrainWalk.bas" chk ""
IMPORT SCENE

CONST LON_W = 11.25                  ' tile lod 14, x 8704
CONST LAT_N = 39.375                 ' riga 4608
CONST DLON = 0.02197265625           ' 360 / 2^14
CONST DLAT = 0.010986328125          ' 180 / 2^14

CONST EYE = 46                       ' altezza dell'occhio sui piedi (PLAYER)

SUB Main()
  DIM i AS LONG
  DIM j AS LONG
  DIM k AS LONG
  DIM d AS DOUBLE
  DIM di AS DOUBLE
  DIM dj AS DOUBLE
  DIM hill AS DOUBLE
  DIM x AS DOUBLE
  DIM piedi AS DOUBLE

  SCENE RESET
  ' Far 8000: il tile è largo ~1,9 km e la camera lo guarda di traverso.
  SCENE VIEW 320, 180, 60, 8000
  SCENE TERRAIN RESET                  ' il campo sopravvive a SCENE RESET: qui si parte puliti

  ' Campo 33×33 sui nodi del tile: base 100 m, collina di 500 m al centro, 30 m sulle colonne
  ' dispari (la parte che il genitore del morph non ha).
  SCENE TERRAIN GRID 33, LON_W, LAT_N - DLAT, LON_W + DLON, LAT_N
  FOR j = 0 TO 32
    FOR i = 0 TO 32
      di = ABS(i - 16) / 16.0
      dj = ABS(j - 16) / 16.0
      d = di
      IF dj > d THEN d = dj
      hill = 0
      IF d < 1 THEN hill = (1 - d) * (1 - d)
      SCENE TERRAIN NODE i, j, 100 + 500 * hill + 30 * (i MOD 2)
    NEXT i
  NEXT j

  ' Ancora ENU sul centro del tile, poi il tile PINNATO: resta residente a prescindere dalla
  ' selezione automatica. `RESIDENT 1` tiene la selezione a UN tile, così la scena ha due
  ' tile (il pinnato + quello scelto) e i conteggi non dipendono da quanto è fitta la discesa.
  SCENE TERRAIN ORIGIN LON_W + DLON / 2, LAT_N - DLAT / 2, 0
  SCENE TERRAIN MORPH off              ' quota propria: il numero non dipende da un passo di morph
  SCENE TERRAIN SKIRT 2
  SCENE TERRAIN TILE 14, 8704, 4608
  SCENE TERRAIN SSE 8
  SCENE TERRAIN RESIDENT 1
  SCENE TERRAIN UPDATE
  SCENE LIGHT 0.4, 0.9, 0.2, 235       ' sole alto a destra: il rilievo si legge per pixel

  PRINT "tiles="; SCENE.TERRAINTILES()
  PRINT "tris="; SCENE.TERRAINTRIS()
  PRINT "verts="; SCENE.VERTS()
  ' Il punto ENU (0, 0) è l'ancora, cioè il centro del tile: la quota è quella del nodo 16,16
  ' (base 100 + 500 di collina, senza il +30 delle colonne dispari).
  PRINT "cima="; SCENE.TERRAINZENU(0, 0)

  ' Corpo: raggio 14, altezza 56, occhio 46, gradino 24.
  SCENE PLAYER 14, 56, EYE, 24

  ' Cinque posizioni da ovest a est sul fianco della collina, 300 m l'una dall'altra.
  ' La quota dei piedi è quella GEOGRAFICA del punto, letta con `TERRAINZENU`: è la stessa
  ' quota che disegna il tile. `FLOORAT` non serve qui — guarda le facce mesh e un tile
  ' intero è UN oggetto, quindi sul rilievo darebbe il tetto dell'oggetto invece della
  ' pendice sotto i piedi. L'occhio sta `EYE` metri sopra la quota, e la camera guarda a
  ' est (yaw 90) appoggiandosi alla superficie.
  FOR k = 0 TO 4
    x = -600 + 300 * k
    piedi = SCENE.TERRAINZENU(x, -300)
    SCENE CAMERA x, piedi + EYE, -300, 90, -12
    SCENE RENDER
    PRINT "passo="; k; " x="; x; " piedi="; piedi; " drawn="; SCENE.DRAWN()
    PRINT "geo="; SCENE.TERRAINZENU(x, -300); " hash="; SCENE.HASH()
    SCENE SAVE "bin/terrain_walk_f" + TRIM(CSTR(k)) + ".png"
  NEXT k

  ' Alla fine il punto centrale è in un tile residente: la scena del terreno è viva.
  PRINT "fine="; SCENE.TERRAINVALID(LON_W + DLON / 2, LAT_N - DLAT / 2); "/"; SCENE.TERRAINTILES()
END SUB
