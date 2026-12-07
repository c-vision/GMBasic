' EXPECT: field= 220|own= 220|v1= 1217|t1= 2304|half= 200|v2= 1217|t2= 2304|par= 180|off= 220|v0= 1089|t0= 2048|back= 1217|bad= 2|bad= 4
' P10.4 — morphing quantizzato e skirts di bordo (§P10.4.6/§P10.4.7).
' L'isteresi di P10.3 decide QUANDO un tile spezzato resta spezzato; il morph
' decide CHE COSA disegna nella banda: `t=0` la forma del genitore, `t=1` la
' quota propria, con 8 passi intermedi. Qui il fattore è FORZATO (MORPHFACTOR),
' così i numeri non dipendono dalla camera:
'   * il campo 33×33 ha i nodi sui nodi del tile lod 14 e la quota alterna
'     100 (colonne pari) e 140 (dispari): la superficie del genitore (indici
'     pari) vale 100, quella del figlio 140, quindi il delta è esatto;
'   * nel nodo (9,8): propria 220, genitore 180, t=0,5 → 200;
'   * la skirt di default (2 m) aggiunge 128 vertici e 256 triangoli per tile;
'     `SKIRT 0` li toglie e la coda si ricostruisce (2048 triangoli);
'   * il cambio di fattore riscrive i vertici IN PLACE: VERTS/TRIS non crescono.
IMPORT SCENE

CONST LON_W = 11.25                  ' tile lod 14, x 8704
CONST LAT_N = 39.375                 ' riga 4608
CONST DLON = 0.02197265625           ' 360 / 2^14
CONST DLAT = 0.010986328125          ' 180 / 2^14
CONST NODELON = 0.0006866455078125   ' DLON / 32: passo dei 33 nodi del tile
CONST NODELAT = 0.00034332275390625  ' DLAT / 32

SUB Main()
  DIM i AS LONG
  DIM j AS LONG
  DIM lon AS DOUBLE
  DIM lat AS DOUBLE

  SCENE RESET
  SCENE VIEW 96, 64, 60, 8000
  ' Camera che guarda IN SU: nessun tile entra nel frustum, quindi l'insieme è il
  ' solo tile PINNATO qui sotto e i conteggi non dipendono dalla selezione.
  SCENE CAMERA 0, 5000, 0, 0, 85

  SCENE TERRAIN GRID 33, LON_W, LAT_N - DLAT, LON_W + DLON, LAT_N
  FOR j = 0 TO 32
    FOR i = 0 TO 32
      SCENE TERRAIN NODE i, j, 100 + 10 * j + 40 * (i MOD 2)
    NEXT i
  NEXT j
  SCENE TERRAIN ORIGIN LON_W + DLON / 2, LAT_N - DLAT / 2, 0

  ' Il campo in (9,8): 100 + 80 + 40 = 220 (la quota «propria» del tile).
  lon = LON_W + NODELON * 9
  lat = LAT_N - DLAT + NODELAT * 8
  PRINT "field="; SCENE.TERRAINZ(lon, lat)

  SCENE TERRAIN TILE 14, 8704, 4608
  SCENE TERRAIN MORPHFACTOR 1
  SCENE TERRAIN UPDATE
  PRINT "own="; SCENE.TERRAINMORPHZ(lon, lat)
  PRINT "v1="; SCENE.VERTS()
  PRINT "t1="; SCENE.TRIS()

  ' t = 0,5 = 4 passi su 8: media fra la quota propria e quella del genitore
  ' (220 e 180 → 200). La riscrittura è in place: i conteggi non cambiano.
  SCENE TERRAIN MORPHFACTOR 0.5
  SCENE TERRAIN UPDATE
  PRINT "half="; SCENE.TERRAINMORPHZ(lon, lat)
  PRINT "v2="; SCENE.VERTS()
  PRINT "t2="; SCENE.TRIS()

  ' t = 0: la forma del GENITORE, cioè il bilineare sui nodi pari (100 + 80).
  SCENE TERRAIN MORPHFACTOR 0
  SCENE TERRAIN UPDATE
  PRINT "par="; SCENE.TERRAINMORPHZ(lon, lat)

  ' Morphing spento: la quota propria anche con un fattore forzato a 0.
  SCENE TERRAIN MORPH off
  SCENE TERRAIN UPDATE
  PRINT "off="; SCENE.TERRAINMORPHZ(lon, lat)

  ' Skirts: 0 spegne la fascia (1089 vertici, 2048 triangoli), 2 la riaccende.
  SCENE TERRAIN SKIRT 0
  SCENE TERRAIN UPDATE
  PRINT "v0="; SCENE.VERTS()
  PRINT "t0="; SCENE.TRIS()
  SCENE TERRAIN SKIRT 2
  SCENE TERRAIN UPDATE
  PRINT "back="; SCENE.VERTS()

  ' Argomenti fuori range: errori catturabili, la scena resta quella di prima.
  TRY
    SCENE TERRAIN MORPHFACTOR 1.5
    PRINT "bad= 1"
  CATCH
    PRINT "bad= 2"
  END TRY
  TRY
    SCENE TERRAIN SKIRT -1
    PRINT "bad= 3"
  CATCH
    PRINT "bad= 4"
  END TRY
END SUB
