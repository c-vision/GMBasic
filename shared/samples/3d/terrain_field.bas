' Terreno georeferenziato — SCENE TERRAIN (piano 3D, P10).
'
' Un DEM 17×17 con una collina al centro, su un extent che copre DUE tile adiacenti
' del profilo geodetico (lod 14, tile 8704 e 8705 sulla riga 4608: ~1,9 km di lato
' ciascuno, a cavallo del 45° parallelo). Il campo è in GRADI e in quote WGS84: la
' stessa struttura che `GEO.TERRAIN*` espone al BASIC.
'
' Il sample mostra il giro completo:
'   * GRID dichiara il campo, NODE scrive le quote (un DEM costruito a mano, così
'     il file non dipende da un asset esterno);
'   * ORIGIN ancora il frame ENU della scena sul nodo centrale;
'   * TILE campiona il campo su 33×33 nodi e accoda un oggetto mesh per tile: il
'     disegno è quello di sempre (clip, z-buffer, luce, STATS);
'   * TERRAINZ / TERRAINVALID / TERRAINTILES leggono lo stato geografico.
' La seconda parte mostra la SELEZIONE automatica (P10.3): con SSE e RESIDENT
' dichiarati, UPDATE (e RENDER da sé) sceglie i tile che servono alla camera, e i
' due TILE di sopra restano pinnati.
' Nessuna finestra: RENDER lavora nel target e si leggono conteggi e hash, quindi
' il risultato è identico su C99Native, IL, PCode e VM/C.
IMPORT SCENE
IMPORT HTTP

CONST EXT_LON = 0.0439453125        ' due tile lod 14 (0,02197265625 ciascuno)
CONST EXT_LAT = 0.010986328125      ' un tile lod 14 in latitudine
CONST LON_OVEST = 11.25
CONST LAT_NORD = 39.375

SUB Main()
  DIM i AS LONG
  DIM j AS LONG
  DIM d AS DOUBLE
  DIM h AS DOUBLE
  DIM r AS LONG
  DIM q(4) AS DOUBLE
  DIM hcfg AS HTTPCONFIG = NEW HTTPCONFIG

  SCENE RESET
  ' Il far del tronco si dichiara sulla VIEW (quarto argomento): il tile è largo ~1,9 km,
  ' quindi 8000 unità coprono il terreno dalla camera. La forma a tre resta 300.
  SCENE VIEW 160, 120, 60, 8000

  ' DEM 17×17: base a 50 m, collina a 300 m al centro del primo tile.
  SCENE TERRAIN GRID 17, LON_OVEST, LAT_NORD - EXT_LAT, LON_OVEST + EXT_LON, LAT_NORD
  FOR j = 0 TO 16
    FOR i = 0 TO 16
      d = ABS(i - 8) / 8.0
      IF ABS(j - 8) / 8.0 > d THEN d = ABS(j - 8) / 8.0
      h = 50.0
      IF d < 0.5 THEN h = 50.0 + 500.0 * (0.5 - d)
      SCENE TERRAIN NODE i, j, h
    NEXT i
  NEXT j

  ' La quota della cima si legge al bit (nodo 8 di 17 è il centro del campo); sul
  ' bordo ovest la quota è quella dei nodi di base.
  PRINT "cima="; SCENE.TERRAINZ(LON_OVEST + EXT_LON / 2.0, LAT_NORD - EXT_LAT / 2.0)
  PRINT "base="; SCENE.TERRAINZ(LON_OVEST, LAT_NORD)

  ' Ancora ENU sul centro del primo tile (nodo 16 del tile 8704/4608).
  SCENE TERRAIN ORIGIN 11.260986328125, 39.3695068359375, 0
  SCENE TERRAIN TILE 14, 8704, 4608
  SCENE TERRAIN TILE 14, 8705, 4608
  PRINT "tile="; SCENE.TERRAINTILES()
  PRINT "v1="; SCENE.TERRAINVALID(11.260986328125, 39.3695068359375)
  PRINT "v2="; SCENE.TERRAINVALID(11.282958984375, 39.3695068359375)
  PRINT "v0="; SCENE.TERRAINVALID(11.260986328125, 39.400000000000000)

  PRINT "v="; SCENE.VERTS()
  PRINT "t="; SCENE.TRIS()

  ' Camera a 900 m sul livello del mare e 1200 m a sud dell'ancora, inclinata sul
  ' terreno: con il far a 8000 della VIEW il tile entra per intero nel frame.
  SCENE CAMERA 0, 900, -1200, 0, -30
  SCENE RENDER
  r = 0
  IF SCENE.DRAWN() > 0 THEN r = 1
  PRINT "draw="; r
  r = 0
  IF SCENE.PIXELS() > 0 THEN r = 1
  PRINT "px="; r

  ' ── selezione automatica (P10.3) ─────────────────────────────────────────
  ' La scena chiede da sé i tile che servono alla camera: i due TILE qui sopra
  ' restano PINNATI, la discesa aggiunge quelli vicini al lod che soddisfa l'SSE.
  ' Con SSE 4 (cella da 4 pixel) e la camera 320 m sopra la cima, le celle vicine
  ' scendono a ~7 m; RESIDENT 32 tiene il set piccolo.
  SCENE TERRAIN SSE 4
  SCENE TERRAIN RESIDENT 32
  SCENE CAMERA 0, 620, 0, 0, -60
  SCENE TERRAIN UPDATE
  PRINT "sel="; SCENE.TERRAINTILES()
  PRINT "lod="; SCENE.TERRAINLOD(LON_OVEST + EXT_LON / 2.0, LAT_NORD - EXT_LAT / 2.0)
  PRINT "terrtris="; SCENE.TERRAINTRIS()
  SCENE RENDER
  r = 0
  IF SCENE.DRAWN() > 0 THEN r = 1
  PRINT "draw2="; r

  ' ── morphing quantizzato e skirts (P10.4) ───────────────────────────────
  ' Un campo 33×33 sul SOLO tile 8704/4608: i nodi del campo cadono sui nodi del
  ' tile, quindi la superficie del genitore (indici pari) è più grossa della
  ' propria e il morph si vede. La camera guarda in su: resta solo il tile
  ' PINNATO e i conteggi sono quelli di un tile.
  SCENE TERRAIN GRID 33, LON_OVEST, LAT_NORD - EXT_LAT, LON_OVEST + EXT_LON / 2, LAT_NORD
  FOR j = 0 TO 32
    FOR i = 0 TO 32
      d = ABS(i - 16) / 16.0
      IF ABS(j - 16) / 16.0 > d THEN d = ABS(j - 16) / 16.0
      IF d > 1.0 THEN d = 1.0
      SCENE TERRAIN NODE i, j, 100.0 + 400.0 * (1.0 - d) * (1.0 - d)
    NEXT i
  NEXT j
  SCENE TERRAIN ORIGIN LON_OVEST + EXT_LON / 4.0, LAT_NORD - EXT_LAT / 2.0, 0
  SCENE CAMERA 0, 5000, 0, 0, 85
  SCENE TERRAIN TILE 14, 8704, 4608
  ' Il punto è il nodo (17,16) del tile: una quota dispari, dove il genitore è la
  ' media dei vicini. t=1 → quota propria, t=0 → genitore, t=0,5 → media.
  h = LON_OVEST + EXT_LON / 64.0 * 17.0
  d = LAT_NORD - EXT_LAT + EXT_LAT / 32.0 * 16.0
  SCENE TERRAIN MORPHFACTOR 1
  SCENE TERRAIN UPDATE
  PRINT "m1="; SCENE.TERRAINMORPHZ(h, d)
  SCENE TERRAIN MORPHFACTOR 0.5
  SCENE TERRAIN UPDATE
  PRINT "mh="; SCENE.TERRAINMORPHZ(h, d)
  SCENE TERRAIN MORPHFACTOR 0
  SCENE TERRAIN UPDATE
  PRINT "m0="; SCENE.TERRAINMORPHZ(h, d)
  SCENE TERRAIN MORPHFACTOR -1

  ' Skirts: 2 m di fascia (128 vertici e 256 triangoli in più), 0 la spegne.
  PRINT "sk2="; SCENE.VERTS(); "/"; SCENE.TRIS()
  SCENE TERRAIN SKIRT 0
  SCENE TERRAIN UPDATE
  PRINT "sk0="; SCENE.VERTS(); "/"; SCENE.TRIS()
  SCENE TERRAIN SKIRT 2
  SCENE TERRAIN UPDATE
  PRINT "skb="; SCENE.VERTS(); "/"; SCENE.TRIS()

  ' ── P10.5/P10.6: lettori MBTiles/TMS/XYZ e cache su disco ──────────────────
  ' Le quote possono venire da un DEM su disco invece che dal campo dichiarato con
  ' NODE: SOURCE dice dove, ENCODING come si legge il pixel, CACHE dove si
  ' conserva ciò che è stato letto (CRC32 + sidecar, scrittura atomica).
  ' Le fixture sono quelle del MiniTest `3d/scene_terrain_source.bas`: lo STESSO
  ' PNG 8×8 grigio (quota 100 + 10·colonna) raggiungibile da tre percorsi —
  ' cartella XYZ, cartella TMS (riga dal basso) e file MBTiles — e nel punto
  ' centrale del tile i tre devono dare la stessa quota (135 m).
  ' (le cartelle sono relative alla cartella del sample, dove girano le 4 gambe;
  ' `bin/` è l'uscita del runner, quindi la cache non sporca il repo)
  ' `MB 0` prima di accenderla: la cache si SVUOTA, quindi i contatori hit/miss di
  ' questo sample non dipendono da cosa ha lasciato l'esecuzione precedente.
  SCENE TERRAIN CACHE "bin/terrain_cache", 0
  SCENE TERRAIN CACHE "bin/terrain_cache", 8
  SCENE TERRAIN ENCODING 0
  h = LON_OVEST + EXT_LON / 4.0
  d = LAT_NORD - EXT_LAT / 2.0
  SCENE TERRAIN SOURCE "xyz", "../../minitests/3d/terrain_fixtures/xyz"
  SCENE TERRAIN UPDATE
  PRINT "src1="; SCENE.TERRAINMORPHZ(h, d)
  SCENE TERRAIN SOURCE "tms", "../../minitests/3d/terrain_fixtures/tms"
  SCENE TERRAIN UPDATE
  PRINT "src2="; SCENE.TERRAINMORPHZ(h, d)
  SCENE TERRAIN SOURCE "mbtiles", "../../minitests/3d/terrain_fixtures/dem.mbtiles"
  SCENE TERRAIN UPDATE
  PRINT "src3="; SCENE.TERRAINMORPHZ(h, d)
  ' Cache: la seconda lettura della stessa sorgente non ritorna al disco della
  ' sorgente (hit), e la quota letta è la stessa.
  SCENE TERRAIN SOURCE "xyz", "../../minitests/3d/terrain_fixtures/xyz"
  SCENE TERRAIN UPDATE
  PRINT "src4="; SCENE.TERRAINMORPHZ(h, d)
  PRINT "cache="; SCENE.STATS("terrain_hit"); "/"; SCENE.STATS("terrain_miss")
  ' OFFLINE: la cache resta, la sorgente non si interroga. Senza un blob in
  ' cache il tile è vuoto (quota 0) e non c'è nessun errore.
  SCENE TERRAIN OFFLINE on
  SCENE TERRAIN SOURCE "xyz", "../../minitests/3d/terrain_fixtures/nonesiste"
  SCENE TERRAIN UPDATE
  PRINT "off="; SCENE.TERRAINMORPHZ(h, d)
  SCENE TERRAIN OFFLINE off
  ' Un `kind$` che non è una sorgente è un errore catturabile: la scena resta.
  TRY
    SCENE TERRAIN SOURCE "wms", "http://example.invalid"
    PRINT "badsrc= 1"
  CATCH
    PRINT "badsrc= 2"
  END TRY

  ' Un tile inesistente (x oltre 2^lod-1) è un errore catturabile: la scena resta.
  TRY
    SCENE TERRAIN TILE 14, 20000, 4608
    PRINT "bad= 1"
  CATCH
    PRINT "bad= 2"
  END TRY
  PRINT "keep="; SCENE.TERRAINTILES(); "/"; SCENE.TRIS()

  ' ── Resti di P10: griglia della piramide, campo in blocco, quota da ENU ─────
  ' HEIGHTFIELD scrive n×n quote in un colpo (riga j dal SUD, colonna i da OVEST,
  ' indice piatto j*n+i) su un campo che esiste già: l'extent lo dichiara GRID,
  ' e il vettore deve avere almeno n*n quote. PROFILE sceglie la GRIGLIA della
  ' piramide (0 geodetico, 1 Web Mercatore) e il tetto della discesa: cambiarla
  ' azzera i residenti — gli extent dei tile sono altri — ma NON il campo, che è
  ' geografia e non dipende dalla proiezione.
  ' TERRAINZENU legge la quota nel punto ENU della scena: è l'inversa esatta della
  ' proiezione che posiziona i vertici (ENU → ECEF → geodetico → bilineare).
  SCENE TERRAIN RESET
  SCENE TERRAIN GRID 2, LON_OVEST, LAT_NORD - EXT_LAT, LON_OVEST + 0.02, LAT_NORD
  q(0) = 0
  q(1) = 10
  q(2) = 20
  q(3) = 30
  SCENE TERRAIN HEIGHTFIELD 2, q()
  h = LON_OVEST + 0.01
  d = LAT_NORD - EXT_LAT / 2.0
  SCENE TERRAIN PROFILE 0, 18
  SCENE TERRAIN ORIGIN h, d, 0
  ' Al centro di un campo bilineare su quattro nodi la quota è la media: 15 m.
  PRINT "hf="; SCENE.TERRAINZ(h, d); "/"; SCENE.TERRAINZENU(0, 0)
  ' Mercatore: residenti a zero subito, il campo resta, il primo UPDATE li rifà.
  SCENE TERRAIN PROFILE 1, 18
  PRINT "prof="; SCENE.TERRAINTILES(); "/"; SCENE.TERRAINZ(h, d)
  SCENE CAMERA 0, 2000, 0, 0, -80
  SCENE TERRAIN SSE 8
  SCENE TERRAIN UPDATE
  PRINT "merc="; SCENE.TERRAINTILES(); "/"; SCENE.TERRAINLOD(h, d)
  ' Un vettore corto (4 quote per 3×3 nodi) è un errore catturabile.
  TRY
    SCENE TERRAIN HEIGHTFIELD 3, q()
    PRINT "badhf= 1"
  CATCH
    PRINT "badhf= 2"
  END TRY

  ' ── P10.7: la stessa lettura XYZ su HTTP ────────────────────────────────────
  ' Con un URL nel `path$`, `SOURCE` legge il tile dalla rete con il trasporto
  ' di `gmb_fetch` (`gmb_fetch_curl`) e poi segue la strada di sempre: cache su
  ' disco, `png_decode`, quote. Il server qui è LOCALE e serve la cartella delle
  ' fixture con `HTTP STATIC`: nessuna rete esterna, nessun handler BASIC (un
  ' file statico lo manda il thread del server, non il GPM — che è fermo nella
  ' lettura HTTP). Cache e `OFFLINE` si comportano come col disco: la cache si
  ' consulta PRIMA della rete, e `OFFLINE` non apre nessuna connessione.
  HTTP STATIC "/xyz", "../../minitests/3d/terrain_fixtures/xyz"
  hcfg.Port = 8792
  HTTP CONFIG hcfg
  HTTP SERVER 8792
  SLEEP 400

  SCENE TERRAIN RESET
  SCENE TERRAIN GRID 33, LON_OVEST, LAT_NORD - EXT_LAT, LON_OVEST + EXT_LON, LAT_NORD
  SCENE TERRAIN MORPH off
  h = LON_OVEST + EXT_LON / 4.0
  d = LAT_NORD - EXT_LAT / 2.0
  SCENE TERRAIN CACHE "bin/terrain_cache", 0
  SCENE TERRAIN ENCODING 0
  SCENE TERRAIN SOURCE "xyz", "http://127.0.0.1:8792/xyz/{z}/{x}/{y}.png"
  SCENE TERRAIN ORIGIN h, d, 0
  SCENE TERRAIN TILE 14, 8704, 4608
  PRINT "http="; SCENE.TERRAINMORPHZ(h, d)
  ' Server fermo e cache accesa: la quota viene dal disco, non dalla rete.
  SCENE TERRAIN CACHE "bin/terrain_cache", 8
  SCENE TERRAIN UPDATE
  HTTP SERVER STOP
  SCENE TERRAIN ENCODING 0
  SCENE TERRAIN UPDATE
  PRINT "httpcache="; SCENE.TERRAINMORPHZ(h, d)

  ' RESET porta campo e tile a zero: la geometria del terreno esce dalla scena.
  SCENE TERRAIN RESET
  PRINT "zero="; SCENE.TERRAINTILES(); "/"; SCENE.TRIS()

  ' ── P11.4: ombra del rilievo ───────────────────────────────────────────────
  ' Una cresta nord-sud alta 300 m sul tile 8704/4608, luce a 45° da est: il
  ' raggio verso il sole scende sul lato ovest e la cresta lo ferma (raggi sul
  ' campo). Accesa l'ombra l'hash del frame cambia; spenta torna a quello di prima.
  SCENE RESET
  SCENE VIEW 96, 64, 30, 8000
  SCENE TERRAIN RESET
  SCENE TERRAIN GRID 33, LON_OVEST, LAT_NORD - EXT_LAT, LON_OVEST + EXT_LON / 2, LAT_NORD
  FOR j = 0 TO 32
    FOR i = 0 TO 32
      IF i = 16 THEN
        SCENE TERRAIN NODE i, j, 300
      ELSE
        SCENE TERRAIN NODE i, j, 0
      END IF
    NEXT i
  NEXT j
  SCENE TERRAIN ORIGIN LON_OVEST + EXT_LON / 4, LAT_NORD - EXT_LAT / 2, 0
  SCENE TERRAIN SKIRT 0
  SCENE LIGHT 0.7071067811865476, 0.7071067811865476, 0, 255
  SCENE TERRAIN SHADOW off
  SCENE TERRAIN TILE 14, 8704, 4608
  SCENE CAMERA 0, 1500, 0, 0, -88
  SCENE RENDER
  h = SCENE.HASH()
  SCENE TERRAIN SHADOW on
  SCENE RENDER
  r = 0
  IF SCENE.HASH() <> h THEN r = 1
  PRINT "shadow_on="; r
  SCENE TERRAIN SHADOW off
  SCENE RENDER
  r = 0
  IF SCENE.HASH() = h THEN r = 1
  PRINT "shadow_back="; r

  ' ── P11.5: acqua ──────────────────────────────────────────────────────────
  ' Piano d'acqua a 150 m (dentro il rilievo 0..300): il frame cambia, la
  ' textura per profondità e l'onda entrano da sole. `WATER 0` lo spegne e
  ' riporta il frame a quello di prima.
  SCENE TERRAIN WATER 150
  SCENE RENDER
  r = 0
  IF SCENE.HASH() <> h THEN r = 1
  PRINT "water_on="; r
  SCENE TERRAIN WATER 0
  SCENE RENDER
  r = 0
  IF SCENE.HASH() = h THEN r = 1
  PRINT "water_off="; r

  ' ── P11.6: normal map / dettaglio ──────────────────────────────────────────
  ' Luce orizzontale da est: la normal map a pendice est inclina la normale verso
  ' la luce (N·L = 0.7071) e il frame cambia. `DETAIL ""` lo riporta all'hash
  ' di prima.
  SCENE LIGHT 1, 0, 0, 255
  SCENE RENDER
  h = SCENE.HASH()
  SCENE TERRAIN DETAIL "terrain_normal_east.png", 64
  SCENE RENDER
  r = 0
  IF SCENE.HASH() <> h THEN r = 1
  PRINT "detail_on="; r
  SCENE TERRAIN DETAIL ""
  SCENE RENDER
  r = 0
  IF SCENE.HASH() = h THEN r = 1
  PRINT "detail_off="; r

  ' ── P11.7: scrittura delle quote nella sorgente ────────────────────────────
  ' Il campo 33×33 copre il tile 8704/4608: `BAKETILE` lo scrive come PNG
  ' terrain-rgb nel percorso della sorgente XYZ e aggiorna la cache (blob e CRC).
  ' La rilettura dallo stesso tile restituisce la quota scritta ed è un hit.
  SCENE TERRAIN RESET
  SCENE VIEW 96, 64, 60, 8000
  SCENE TERRAIN GRID 33, LON_OVEST, LAT_NORD - EXT_LAT, LON_OVEST + EXT_LON / 2, LAT_NORD
  FOR j = 0 TO 32
    FOR i = 0 TO 32
      SCENE TERRAIN NODE i, j, 100 + 10 * j + 40 * (i MOD 2)
    NEXT i
  NEXT j
  SCENE TERRAIN ORIGIN LON_OVEST + EXT_LON / 4, LAT_NORD - EXT_LAT / 2, 0
  SCENE TERRAIN MORPH off
  SCENE TERRAIN CACHE "bin/terrain_bake_cache", 0
  SCENE TERRAIN CACHE "bin/terrain_bake_cache", 8
  SCENE TERRAIN ENCODING 2
  SCENE TERRAIN SOURCE "xyz", "bin/terrain_bake_xyz"
  SCENE TERRAIN BAKETILE 14, 8704, 4608
  SCENE TERRAIN TILE 14, 8704, 4608
  h = LON_OVEST + 0.0006866455078125 * 8
  d = LAT_NORD - EXT_LAT + 0.00034332275390625 * 16
  PRINT "baked="; SCENE.TERRAINMORPHZ(h, d)
  PRINT "bakehit="; SCENE.STATS("terrain_hit")
  PRINT "bakemiss="; SCENE.STATS("terrain_miss")

  ' ── P11.8: ondulazione del geoide ──────────────────────────────────────────
  ' Il campo 33×33 copre il tile 8704/4608, piano a quota 100: con GEOID acceso
  ' il modello EGM96 a griglia 15° somma N (40.4 m al centro del tile; EGM96 di
  ' riferimento 43.4 m, tolleranza ±15 m). `TERRAINZ` resta la quota del campo,
  ' `TERRAINMORPHZ` (la superficie disegnata) cambia di N; `GEOID off` la riporta
  ' a 100.
  SCENE TERRAIN RESET
  SCENE VIEW 96, 64, 60, 8000
  SCENE TERRAIN GRID 33, LON_OVEST, LAT_NORD - EXT_LAT, LON_OVEST + EXT_LON / 2, LAT_NORD
  FOR j = 0 TO 32
    FOR i = 0 TO 32
      SCENE TERRAIN NODE i, j, 100
    NEXT i
  NEXT j
  SCENE TERRAIN ORIGIN LON_OVEST + EXT_LON / 4, LAT_NORD - EXT_LAT / 2, 0
  SCENE TERRAIN MORPH off
  SCENE TERRAIN TILE 14, 8704, 4608
  SCENE TERRAIN UPDATE
  h = SCENE.TERRAINMORPHZ(LON_OVEST + EXT_LON / 4, LAT_NORD - EXT_LAT / 2)
  SCENE TERRAIN GEOID on
  SCENE TERRAIN UPDATE
  d = SCENE.TERRAINMORPHZ(LON_OVEST + EXT_LON / 4, LAT_NORD - EXT_LAT / 2) - h
  PRINT "geoid_diff="; INT(d * 10 + 0.5) / 10
  r = 0
  IF ABS(d - 43.4167) <= 15 THEN r = 1
  PRINT "geoid_known="; r
  SCENE TERRAIN GEOID off
  SCENE TERRAIN UPDATE
  r = 0
  IF ABS(SCENE.TERRAINMORPHZ(LON_OVEST + EXT_LON / 4, LAT_NORD - EXT_LAT / 2) = h) THEN r = 1
  PRINT "geoid_off="; r

  ' ── P11.9: tile vettoriali ────────────────────────────────────────────────
  ' I due GeoJSON dei MiniTest: il primo ha Point + LineString (2 segmenti),
  ' il secondo un Polygon chiuso (3 segmenti). Ogni vertice è proiettato sul
  ' rilievo del campo (quota TERRAINZ) e accodato come `SCENE LINE` in un nuovo
  ' oggetto; un file malformato è un errore catturabile.
  PRINT "vector0="; SCENE.LINES()
  SCENE TERRAIN VECTOR "../../minitests/3d/terrain_vector.geojson"
  PRINT "vector1="; SCENE.LINES()
  SCENE TERRAIN VECTOR "../../minitests/3d/terrain_vector_polygon.geojson"
  PRINT "vector2="; SCENE.LINES()
  SCENE RENDER
  r = 0
  IF SCENE.PIXELS() > 0 THEN r = 1
  PRINT "vector_draw="; r
  TRY
    SCENE TERRAIN VECTOR "../../minitests/3d/terrain_vector_bad.geojson"
    PRINT "vector_bad= 1"
  CATCH
    PRINT "vector_bad= 2"
  END TRY
END SUB
