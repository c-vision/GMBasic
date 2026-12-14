' EXPECT: tiles= 2|drawn= 4096|west= 1|across= 0
' P11.1 — UV GEOREFERENZIATE del terreno: una immagine veste l'INTERO rilievo.
'
' L'immagine è l'asset `terrain_drape_halves.png` (16×8): metà di un colore e metà di
' un altro. Non si costruisce con `SCENE SAVE` dentro il test perché il SAVE, sulle
' gambe gestite, lascia l'immagine salvata come texture CORRENTE della scena — una
' divergenza nota e non di questo passo, che falserebbe il confronto.
'
' Il campo copre ESATTAMENTE due tile adiacenti del profilo geodetico a lod 18
' (lon 11.25..11.25274658203125, lat 39.3743133544921875..39.375, ~300 × 150 m) e i
' due tile sono PINNATI. La camera guarda a nord dall'ancora, quindi il tile di
' OVEST sta a sinistra dello schermo.
'
' Le UV di un nodo sono (lon, lat) relative all'extent del CAMPO — non 0..1 del tile —
' perciò ogni tile campiona la sua metà dell'immagine. Il test legge UNA sola scena e
' confronta i pixel FRA LORO (le quattro gambe non danno gli stessi byte sotto la
' luce, quindi un colore contro una costante non sarebbe parità):
'   * across = 0: i due tile hanno colori DIVERSI, quindi un'immagine è applicata e
'     ognuno campiona la sua parte. Senza texture i due tile hanno la stessa tinta
'     (across = 1), e con le UV locali di prima erano uguali lo stesso (l'immagine si
'     ripeteva identica su ogni tile);
'   * west = 1: i due punti dentro il tile OVEST hanno lo stesso colore, perché il
'     tile cade per intero in una metà dell'immagine — l'immagine non si ripete al
'     suo interno.
'
' Gli stessi valori su C99Native, IL, PCode e VM/C.
IMPORT SCENE

SUB Main()
  DIM i AS LONG
  DIM j AS LONG
  DIM a AS LONG
  DIM b AS LONG
  DIM e1 AS LONG

  SCENE RESET
  SCENE VIEW 96, 64, 60
  SCENE FAR 8000
  SCENE TEXTURE "terrain_drape_halves.png"
  SCENE TERRAIN RESET
  SCENE TERRAIN GRID 3, 11.25, 39.3743133544921875, 11.25274658203125, 39.375
  FOR j = 0 TO 2
    FOR i = 0 TO 2
      SCENE TERRAIN NODE i, j, 100
    NEXT i
  NEXT j
  SCENE TERRAIN ORIGIN 11.251373291015625, 39.37465667724609375, 0
  SCENE TERRAIN TILE 18, 139264, 73728
  SCENE TERRAIN TILE 18, 139265, 73728
  PRINT "tiles="; SCENE.TERRAINTILES()
  SCENE CAMERA 0, 250, 0, 0, -80
  SCENE RENDER
  PRINT "drawn="; SCENE.DRAWN()
  a = SCENE.PIXEL(26, 32)      ' tile ovest, dentro la prima metà
  b = SCENE.PIXEL(40, 32)      ' tile ovest, dentro la prima metà
  e1 = SCENE.PIXEL(62, 32)     ' tile est, dentro la seconda metà
  PRINT "west="; ABS(a = b)
  PRINT "across="; ABS(a = e1)
END SUB
