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

  ' Un tile inesistente (x oltre 2^lod-1) è un errore catturabile: la scena resta.
  TRY
    SCENE TERRAIN TILE 14, 20000, 4608
    PRINT "bad= 1"
  CATCH
    PRINT "bad= 2"
  END TRY
  PRINT "keep="; SCENE.TERRAINTILES(); "/"; SCENE.TRIS()

  ' RESET porta campo e tile a zero: la geometria del terreno esce dalla scena.
  SCENE TERRAIN RESET
  PRINT "zero="; SCENE.TERRAINTILES(); "/"; SCENE.TRIS()
END SUB
