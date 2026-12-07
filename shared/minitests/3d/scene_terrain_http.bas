' EXPECT: http= 117.5|miss= 1|nf= 0|hit= 1|cache= 117.5|nocache= 0|net= 2|off= 0
' P10.7 — lettura dei tile XYZ/TMS su HTTP con `gmb_fetch_curl`.
'
' Una sorgente `xyz`/`tms` può essere un **URL** invece di una cartella: il
' template è lo stesso (`{z}`, `{x}`, `{y}`, `{flipY}`, `{ext}`), il tile si
' scarica in memoria con il trasporto di `gmb_fetch` (`gmb_fetch_curl`: redirect,
' timeout, stallo e messaggi del motore di download) e da lì segue la strada di
' sempre — cache su disco, decodifica PNG, quote.
'
' Il server è LOCALE e serve i file statici con `HTTP STATIC`: nessuna rete
' esterna, nessun handler BASIC. È la forma giusta per la gamba gestita: la
' lettura HTTP blocca il thread che esegue il BASIC, e un file statico lo manda
' il thread del server senza passare dal GPM.
'
' Le fixture sono le stesse del MiniTest P10.5 (`terrain_fixtures/xyz`, PNG 8×8
' grigio 100+10·colonna): il nodo 8/16 del tile lod 14 vale 117,5 m.
'   * sorgente HTTP + cache SPENTA: il tile arriva dalla rete (`miss` 1);
'   * tile che il server non ha → **404 = tile assente**, non un errore: il
'     terreno buca (0) e la scena resta;
'   * cache ACCESA: il secondo passaggio rilegge dal disco, non dalla rete;
'   * server SPENTO + cache accesa: la quota è ancora 117,5 → veniva dalla cache;
'   * `OFFLINE on` con cache spenta e un URL su una porta chiusa: **nessuna
'     richiesta** (se ne partisse una sarebbe un errore di rete), quota 0;
'   * `OFFLINE off` e la stessa porta chiusa: l'errore di rete è ESPLICITO e
'     catturabile da TRY — non un buco silenzioso.
IMPORT SCENE
IMPORT HTTP

CONST PORT = 8791
CONST LON_W = 11.25                  ' tile lod 14, x 8704
CONST LAT_N = 39.375                 ' riga 4608
CONST DLON = 0.02197265625           ' 360 / 2^14
CONST DLAT = 0.010986328125          ' 180 / 2^14
CONST NODELON = 0.0006866455078125   ' DLON / 32
CONST NODELAT = 0.00034332275390625  ' DLAT / 32

SUB Main()
  DIM lon AS DOUBLE
  DIM lat AS DOUBLE
  DIM cfg AS HTTPCONFIG = NEW HTTPCONFIG

  ' La cartella delle fixture come radice statica: `/xyz/14/8704/4608.png`
  ' serve `terrain_fixtures/xyz/14/8704/4608.png`.
  HTTP STATIC "/xyz", "terrain_fixtures/xyz"
  cfg.Port = PORT
  HTTP CONFIG cfg
  HTTP SERVER PORT
  SLEEP 400

  SCENE RESET
  SCENE TERRAIN RESET
  SCENE VIEW 96, 64, 60, 8000
  SCENE CAMERA 0, 5000, 0, 0, 85
  SCENE TERRAIN GRID 33, LON_W, LAT_N - DLAT, LON_W + DLON, LAT_N
  SCENE TERRAIN ORIGIN LON_W + DLON / 2, LAT_N - DLAT / 2, 0
  SCENE TERRAIN MORPH off
  lon = LON_W + NODELON * 8
  lat = LAT_N - DLAT + NODELAT * 16

  ' 1) HTTP, cache spenta: il blob arriva dalla rete e vale come quello su disco.
  SCENE TERRAIN CACHE "bin/http_cache", 0
  SCENE TERRAIN ENCODING 0
  ' L'URL è un template: la porta deve essere quella del server qui sopra.
  SCENE TERRAIN SOURCE "xyz", "http://127.0.0.1:8791/xyz/{z}/{x}/{y}.png"
  SCENE TERRAIN TILE 14, 8704, 4608
  PRINT "http="; SCENE.TERRAINMORPHZ(lon, lat)
  PRINT "miss="; SCENE.STATS("terrain_miss")

  ' 2) 404: il tile non c'è sul server, è «assente» come un file che manca.
  SCENE TERRAIN TILE 14, 8705, 4608
  PRINT "nf="; SCENE.TERRAINMORPHZ(lon + DLON, lat)
  SCENE TERRAIN TILE 14, 8704, 4608

  ' 3) Cache accesa: il secondo passaggio scrive il blob su disco, la quota è la
  '    stessa. `ENCODING` con lo stesso valore invalida la coda e forza il giro.
  SCENE TERRAIN CACHE "bin/http_cache", 8
  SCENE TERRAIN SOURCE "xyz", "http://127.0.0.1:8791/xyz/{z}/{x}/{y}.png"
  SCENE TERRAIN UPDATE
  SCENE TERRAIN ENCODING 0
  SCENE TERRAIN UPDATE
  PRINT "hit="; SCENE.STATS("terrain_hit")

  ' 4) Server SPENTO, cache accesa: la quota viene dal disco (una richiesta
  '    HTTP a un server fermo sarebbe un errore, e qui non ce n'è).
  HTTP SERVER STOP
  SCENE TERRAIN ENCODING 0
  SCENE TERRAIN UPDATE
  PRINT "cache="; SCENE.TERRAINMORPHZ(lon, lat)

  ' 5) OFFLINE e cache spenta: la rete non si tocca. La porta 1 è chiusa, quindi
  '    una richiesta sarebbe un errore: se il programma arriva qui, non è partita.
  SCENE TERRAIN CACHE "bin/http_cache", 0
  SCENE TERRAIN OFFLINE on
  SCENE TERRAIN SOURCE "xyz", "http://127.0.0.1:1/xyz/{z}/{x}/{y}.png"
  SCENE TERRAIN ENCODING 0
  SCENE TERRAIN UPDATE
  PRINT "nocache="; SCENE.TERRAINMORPHZ(lon, lat)

  ' 6) OFFLINE spento: la stessa porta chiusa è un errore di rete, catturabile
  '    (TRATTATO come tale, non come tile assente: un guasto non è un buco).
  SCENE TERRAIN OFFLINE off
  TRY
    SCENE TERRAIN ENCODING 0
    SCENE TERRAIN UPDATE
    PRINT "net= 1"
  CATCH
    PRINT "net= 2"
  END TRY
  ' Dopo l'errore catturato la scena resta leggibile e il tile è senza dati.
  PRINT "off="; SCENE.TERRAINMORPHZ(lon, lat)
END SUB
