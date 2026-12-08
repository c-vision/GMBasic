' EXPECT: aa_off= 6316128|aa_on= 3685445|pick_on= 1|pick_off=-2|show_on= 4|show_off= 2|show_back= 4|smooth= 1|alpha_on= 988969|alpha_off= 65280|two_off= 0|two_on= 2|trans_on= 1|trans_back= 1|morph_on= 180|morph_off= 220|offline_on= 1|offline_off= 2
' scene_flags_onoff — TUTTI i verbi `SCENE` con argomento `on|off`, uno per uno.
'
' Perché un MiniTest a parte. Nel parser C (gmb_parser_stmt_domain.c) la lista che
' converte le keyword `ON`/`OFF` nel letterale 1/0 è scritta a mano, verbo per
' verbo: se un TokenKind resta fuori, `on` diventa la VAR `on` (0) e il flag non si
' accende MAI — senza errore, in silenzio. È il difetto trovato da P10.7 su
' `SCENE TERRAIN OFFLINE`. I test esistenti provano la SEMANTICA di ciascun flag, ma
' quasi tutti partono dal default o spengono il flag: `OFF` vale 0 anche quando la
' conversione manca, quindi il buco non si vede. Qui ogni sezione accende il flag
' con `on` e mostra un numero che con `off` è DIVERSO: se `on` tornasse 0, il valore
' sarebbe quello di `off` e il test cadrebbe.
'
' La lista completa (le nove coppie ON|OFF di SCENE, la stessa del parser C#):
'   SMOOTH · ALPHA · TWOSIDED · AA · PICK · OBJSHOW o, on|off · THING TRANS n, on|off
'   TERRAIN MORPH · TERRAIN OFFLINE
' `SCENE LAMP` (6 o 10 argomenti numerici), `SCENE FOG d`, `SCENE FAR d` e
' `SCENE PRESENT` (nessun argomento) NON hanno un flag: non c'è nulla da convertire.
'
' Ogni sezione ha la sua scena minima: cull di una faccia girata (TWOSIDED),
' campionamento di una scacchiera (SMOOTH), bordo alpha 0 (ALPHA), bordo obliquo
' (AA), buffer di id (PICK), due oggetti (OBJSHOW), thing traslucido (TRANS),
' tile con genitore (MORPH) e una porta chiusa (OFFLINE: `on` non deve nemmeno
' provare a connettersi).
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
  DIM h AS DOUBLE
  DIM h0 AS DOUBLE
  DIM r AS LONG

  ' ── AA on|off: bordo obliquo, quattro campioni per pixel ───────────────────
  ' Stessa geometria di scene_aa: area piatta (pixel 3) bianca in entrambi i casi,
  ' bordo (pixel 6) netto a un campione e misto a quattro. Il flag è additivo e
  ' spento di default, quindi `off` non deve cambiare nulla.
  SCENE RESET
  SCENE VIEW 16, 16, 60
  ' Texture UNIFORME (1 cella), non «nessuna texture»: RESET non azzera la texture
  ' corrente, e sulle gambe gestite IL/PCode/VM-C girano nello STESSO processo —
  ' senza questa riga la sezione eredita il PNG della sezione precedente.
  SCENE TEXTURE 1, 1
  SCENE OBJECT 255, 255, 255
  SCENE VERTEX 0.2, -2, 0, 0, 1
  SCENE VERTEX 4,   -2, 0, 1, 1
  SCENE VERTEX 4,    2, 0, 1, 0
  SCENE VERTEX 0.2,  2, 0, 0, 0
  SCENE QUAD 0, 3, 2, 1
  SCENE CAMERA 0, 0, -3, 0, 0
  SCENE AA off
  SCENE RENDER
  PRINT "aa_off="; SCENE.PIXEL(6, 8)
  SCENE AA on
  SCENE RENDER
  PRINT "aa_on="; SCENE.PIXEL(6, 8)

  ' ── PICK on|off: buffer di id per pixel ────────────────────────────────────
  ' Acceso, il pixel del quad porta l'id dell'oggetto (1); spento il buffer non
  ' esiste e la lettura risponde -2 (sentinella "flag spento"), non 0.
  SCENE RESET
  SCENE VIEW 16, 16, 60
  SCENE TEXTURE 1, 1
  SCENE OBJECT 255, 0, 0
  SCENE VERTEX -2, -2, 0, 0, 0
  SCENE VERTEX  2, -2, 0, 1, 0
  SCENE VERTEX  2,  2, 0, 1, 1
  SCENE VERTEX -2,  2, 0, 0, 1
  SCENE QUAD 0, 3, 2, 1
  SCENE CAMERA 0, 0, -3, 0, 0
  SCENE PICK on
  SCENE RENDER
  PRINT "pick_on="; SCENE.PICK(4, 8)
  SCENE PICK off
  SCENE RENDER
  PRINT "pick_off="; SCENE.PICK(4, 8)

  ' ── OBJSHOW o, on|off: visibilità di un oggetto ────────────────────────────
  ' Due quad (2 + 2 triangoli): spento l'oggetto 1 restano i 2 del secondo,
  ' riacceso torna 4. Il conteggio è la prova che il flag arriva al RENDER.
  SCENE RESET
  SCENE VIEW 16, 16, 60
  SCENE TEXTURE 1, 1
  SCENE OBJECT 255, 255, 255
  SCENE VERTEX -2, -2, 0, 0, 0
  SCENE VERTEX  2, -2, 0, 1, 0
  SCENE VERTEX  2,  2, 0, 1, 1
  SCENE VERTEX -2,  2, 0, 0, 1
  SCENE QUAD 0, 3, 2, 1
  SCENE OBJECT 0, 255, 0
  SCENE VERTEX -1, -1, 2, 0, 0
  SCENE VERTEX  1, -1, 2, 1, 0
  SCENE VERTEX  1,  1, 2, 1, 1
  SCENE VERTEX -1,  1, 2, 0, 1
  SCENE QUAD 0, 3, 2, 1
  SCENE CAMERA 0, 0, -5, 0, 0
  SCENE RENDER
  PRINT "show_on="; SCENE.DRAWN()
  SCENE OBJSHOW 1, off
  SCENE RENDER
  PRINT "show_off="; SCENE.DRAWN()
  SCENE OBJSHOW 1, on
  SCENE RENDER
  PRINT "show_back="; SCENE.DRAWN()

  ' ── SMOOTH on|off: bilineare contro nearest ────────────────────────────────
  ' Scacchiera procedurale (SCENE TEXTURE 4) molto ingrandita: i due hash del
  ' frame devono essere diversi, cioè il flag cambia il campionamento.
  SCENE RESET
  SCENE VIEW 32, 32, 60
  SCENE TEXTURE 4
  SCENE OBJECT 255, 255, 255
  SCENE VERTEX -2, -2, 0, 0, 1
  SCENE VERTEX  2, -2, 0, 1, 1
  SCENE VERTEX  2,  2, 0, 1, 0
  SCENE VERTEX -2,  2, 0, 0, 0
  SCENE QUAD 0, 3, 2, 1
  SCENE CAMERA 0, 0, -2, 0, 0
  SCENE SMOOTH on
  SCENE RENDER
  h = SCENE.HASH()
  SCENE SMOOTH off
  SCENE RENDER
  h0 = SCENE.HASH()
  r = 0
  IF h <> h0 THEN r = 1
  PRINT "smooth="; r

  ' ── ALPHA on|off: alpha-test sul bordo trasparente ─────────────────────────
  ' `scene_alpha.png`: bordo 2px alpha 0 (verde), centro 4x4 rosso opaco. Con il
  ' test acceso il pixel d'angolo resta il fondo (988969); spento è disegnato col
  ' suo rgb (verde 65280). SMOOTH off perché il pixel è un texel puro.
  SCENE RESET
  SCENE VIEW 16, 16, 60
  SCENE TEXTURE "scene_alpha.png"
  SCENE OBJECT 255, 255, 255
  SCENE VERTEX -2, -2, 0, 0, 1
  SCENE VERTEX  2, -2, 0, 1, 1
  SCENE VERTEX  2,  2, 0, 1, 0
  SCENE VERTEX -2,  2, 0, 0, 0
  SCENE QUAD 0, 3, 2, 1
  SCENE CAMERA 0, 0, -3, 0, 0
  SCENE SMOOTH off
  SCENE ALPHA on
  SCENE RENDER
  PRINT "alpha_on="; SCENE.PIXEL(0, 0)
  SCENE ALPHA off
  SCENE RENDER
  PRINT "alpha_off="; SCENE.PIXEL(0, 0)

  ' ── TWOSIDED on|off: una faccia girata al contrario ────────────────────────
  ' Winding opposto alla camera: col cull attivo non si disegna (0), con il flag
  ' acceso viene rasterizzata (2 triangoli).
  SCENE RESET
  SCENE VIEW 16, 16, 60
  SCENE TEXTURE 1, 1
  SCENE OBJECT 255, 255, 255
  SCENE VERTEX -2, -2, 0, 0, 1
  SCENE VERTEX  2, -2, 0, 1, 1
  SCENE VERTEX  2,  2, 0, 1, 0
  SCENE VERTEX -2,  2, 0, 0, 0
  SCENE QUAD 0, 1, 2, 3
  SCENE CAMERA 0, 0, -3, 0, 0
  SCENE TWOSIDED off
  SCENE RENDER
  PRINT "two_off="; SCENE.DRAWN()
  SCENE TWOSIDED on
  SCENE RENDER
  PRINT "two_on="; SCENE.DRAWN()

  ' ── THING TRANS n, on|off: billboard traslucido ────────────────────────────
  ' Acceso il thing si fonde al 50% col fondo: l'hash cambia. Spento torna
  ' esattamente all'hash di partenza (andata e ritorno).
  SCENE RESET
  SCENE VIEW 64, 32, 60
  SCENE CAMERA 0, 0, -6, 0, 0
  SCENE TEXTURE 1, 4
  SCENE THING 1, 0, 0, 0, 2, 2
  SCENE RENDER
  h = SCENE.HASH()
  SCENE THING TRANS 1, on
  SCENE RENDER
  h0 = SCENE.HASH()
  r = 0
  IF h0 <> h THEN r = 1
  PRINT "trans_on="; r
  SCENE THING TRANS 1, off
  SCENE RENDER
  h0 = SCENE.HASH()
  r = 0
  IF h0 = h THEN r = 1
  PRINT "trans_back="; r

  ' ── TERRAIN MORPH on|off: quota del genitore contro quota propria ──────────
  ' Campo 33×33 sui nodi del tile lod 14 con quote 100 + 10·j + 40·(i MOD 2):
  ' il nodo (9,8) vale 220 (propria) e 180 (genitore, indici pari). Con il morph
  ' acceso e fattore 0 si disegna la forma del GENITORE (180); spento resta la
  ' quota propria (220) anche col fattore forzato a 0.
  SCENE RESET
  SCENE VIEW 96, 64, 60, 8000
  SCENE CAMERA 0, 5000, 0, 0, 85
  SCENE TERRAIN GRID 33, LON_W, LAT_N - DLAT, LON_W + DLON, LAT_N
  FOR j = 0 TO 32
    FOR i = 0 TO 32
      SCENE TERRAIN NODE i, j, 100 + 10 * j + 40 * (i MOD 2)
    NEXT i
  NEXT j
  SCENE TERRAIN ORIGIN LON_W + DLON / 2, LAT_N - DLAT / 2, 0
  lon = LON_W + NODELON * 9
  lat = LAT_N - DLAT + NODELAT * 8
  SCENE TERRAIN TILE 14, 8704, 4608
  SCENE TERRAIN MORPHFACTOR 0
  SCENE TERRAIN MORPH on
  SCENE TERRAIN UPDATE
  PRINT "morph_on="; SCENE.TERRAINMORPHZ(lon, lat)
  SCENE TERRAIN MORPH off
  SCENE TERRAIN UPDATE
  PRINT "morph_off="; SCENE.TERRAINMORPHZ(lon, lat)

  ' ── TERRAIN OFFLINE on|off: nessuna connessione / errore di rete ───────────
  ' Sorgente su una porta CHIUSA: con OFFLINE acceso non si deve nemmeno provare
  ' a connettersi, quindi il TILE resta senza quote e NON alza errori (r = 1).
  ' Con OFFLINE spento la lettura ci prova e il guasto arriva come errore BASIC
  ' catturabile (r = 2). Se `on` collassasse a 0, il primo caso diventerebbe 2.
  r = 0
  TRY
    SCENE TERRAIN RESET
    SCENE TERRAIN CACHE "bin/flags_cache", 0
    SCENE TERRAIN SOURCE "xyz", "http://127.0.0.1:9/{z}/{x}/{y}.png"
    ' Senza campo serve l'ancora ENU (il TILE non ha un extent da cui ricavarla).
    SCENE TERRAIN ORIGIN LON_W + DLON / 2, LAT_N - DLAT / 2, 0
    SCENE TERRAIN OFFLINE on
    SCENE TERRAIN TILE 12, 2176, 1152
    r = 1
  CATCH
    r = 2
  END TRY
  PRINT "offline_on="; r

  r = 0
  TRY
    SCENE TERRAIN RESET
    SCENE TERRAIN CACHE "bin/flags_cache", 0
    SCENE TERRAIN SOURCE "xyz", "http://127.0.0.1:9/{z}/{x}/{y}.png"
    SCENE TERRAIN ORIGIN LON_W + DLON / 2, LAT_N - DLAT / 2, 0
    SCENE TERRAIN OFFLINE off
    SCENE TERRAIN TILE 12, 2176, 1152
    r = 1
  CATCH
    r = 2
  END TRY
  PRINT "offline_off="; r

  ' Pulizia per le gambe in-process (IL, PCode, VM-C): girano nello stesso
  ' processo, quindi la sorgente su porta chiusa resterebbe viva per il file
  ' successivo e il suo primo RENDER fallirebbe con «SCENE: comando fallito».
  SCENE TERRAIN RESET
END SUB
