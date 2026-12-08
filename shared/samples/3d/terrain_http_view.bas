' Terreno su HTTP — un DEM scaricato da un server LOCALE e renderizzato (P10.7).
'
' Il caso d'uso vero della lettura HTTP: una heightmap che vive su un server
' (qui 127.0.0.1, nessuna rete esterna) invece che su disco. `SOURCE` con un URL
' scarica il tile con il trasporto di `gmb_fetch` (`gmb_fetch_curl`), poi la
' strada è quella di sempre — cache su disco, `png_decode`, quote — e il terreno
' entra nella scena come qualsiasi altro: selezione, morph, RENDER, SAVE.
'
' Il DEM è `terrain_http/12/2176/1152.png`: un PNG 512×512 in scala di grigio con
' due rilievi e una cresta, un tile lod 12 (7,5 km × 4,9 km a cavallo del 39°N).
' `ENCODING 0, 10` lo legge come grigio × 10 m: da ~600 a ~2400 m.
'
' `SCENE LIGHT` accende il sole direzionale: la superficie ha le normali di
' vertice, quindi il rilievo si legge per pixel (niente wireframe).
'
' `SCENE SAVE` scrive il frame in `bin/terrain_http_view.png` (bin/ è l'uscita del
' runner, gitignored): il sample è la dimostrazione visiva del passo P10.7.
IMPORT SCENE
IMPORT HTTP

CONST LON0 = 11.25                   ' tile lod 12, x 2176
CONST LAT0 = 39.3310546875           ' riga 1152
CONST DLON = 0.087890625             ' 360 / 2^12
CONST DLAT = 0.0439453125            ' 180 / 2^12

SUB Main()
  DIM cfg AS HTTPCONFIG = NEW HTTPCONFIG

  ' La cartella del sample come radice statica: `/t/12/2176/1152.png` serve
  ' `terrain_http/12/2176/1152.png`.
  HTTP STATIC "/t", "terrain_http"
  cfg.Port = 8803
  HTTP CONFIG cfg
  HTTP SERVER 8803
  SLEEP 400

  SCENE RESET
  ' Far 20000: il tile è largo 7,5 km e la camera lo guarda di traverso.
  SCENE VIEW 800, 500, 60, 20000
  SCENE TERRAIN RESET
  ' Niente GRID: le quote vengono TUTTE dalla sorgente, quindi si pinna il tile
  ' che il server ha e non si lascia alla selezione automatica il compito di
  ' indovinare i lod (sul server c'è un solo tile, il lod 12).
  SCENE TERRAIN ORIGIN LON0 + DLON / 2, LAT0 + DLAT / 2, 0
  SCENE TERRAIN MORPH off
  SCENE TERRAIN ENCODING 0, 10
  ' Cache spenta: il primo (e unico) tile arriva per forza dalla rete locale.
  SCENE TERRAIN CACHE "bin/http_cache", 0
  SCENE TERRAIN SOURCE "xyz", "http://127.0.0.1:8803/t/{z}/{x}/{y}.png"
  SCENE TERRAIN TILE 12, 2176, 1152
  ' Sole BASSO da sud-est (0,28 di verticale): le pendici verso la camera si
  ' accendono e i versanti opposti restano in ombra. I tile del terreno portano
  ' le normali di VERTICE (M-LIGHT-D), quindi la direzionale si legge per pixel:
  ' il rilievo si ombreggia senza bisogno del wireframe.
  SCENE LIGHT 0.62, 0.28, -0.73, 255
  SCENE SMOOTH on

  ' Camera a sud-ovest, sopra la cresta, che guarda il rilievo di traverso.
  SCENE CAMERA -2600, 2600, -6200, 20, -13
  SCENE RENDER
  PRINT "z="; SCENE.TERRAINMORPHZ(LON0 + DLON / 2, LAT0 + DLAT / 2)
  PRINT "tris="; SCENE.TERRAINTRIS()
  PRINT "drawn="; SCENE.DRAWN()
  PRINT "hash="; SCENE.HASH()
  SCENE SAVE "bin/terrain_http_view.png"
  HTTP SERVER STOP
END SUB
