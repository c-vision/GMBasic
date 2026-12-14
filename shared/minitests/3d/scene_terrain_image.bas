' EXPECT: tex0= 1|tex= 1|westdiff= 1|eastsame= 1|off= 0|restore= 1|all= 1|restore2= 1
' P11.1b — SCENE TERRAIN IMAGE "file.png" [, west, south, east, north].
'
' L'immagine del terreno NON è la texture corrente della scena: vive in uno slot
' del banco scelto fuori da quello corrente, e la lettura SCENE.TERRAINTEX() dice
' quale (0 = nessuna). Il box dichiarato è l'extent geografico che l'immagine
' copre: con un box più piccolo del campo le parti fuori restano senza immagine.
'
' La scena è quella di P11.1a: due tile adiacenti a lod 18 (lon 11.25..11.2527,
' lat 39.3743..39.375, ~300 × 150 m), entrambi PINNATI, camera sopra l'ancora. Il
' campo è piano a quota 100, così ogni tile è un colore uniforme e i pixel si
' confrontano FRA LORO (le quattro gambe non danno gli stessi byte sotto la luce).
' Misurato: il tile che riceve l'immagine (box a ovest) è quello a DESTRA dello
' schermo (x = 62), quello senza immagine a SINISTRA (x = 26).
'
'   * tex0 = 1: all'inizio nessuna immagine del terreno (TERRAINTEX = 0);
'   * tex  = 1: dopo IMAGE lo slot esiste (TERRAINTEX > 0);
'   * westdiff = 1: il tile dentro il box ha un colore DIVERSO dal tile fuori —
'     l'immagine è applicata solo dove il box la dichiara;
'   * eastsame = 1: il pixel fuori dal box è quello di PRIMA dell'immagine, cioè
'     fuori dal box il rilievo resta senza immagine;
'   * off = 0: `IMAGE ""` toglie l'immagine e libera lo slot;
'   * restore = 1: dopo `IMAGE ""` l'hash del frame è quello di prima;
'   * all = 1: senza box (box = extent del campo) anche il pixel fuori dal box di
'     prima riceve l'immagine — l'immagine copre tutto il rilievo;
'   * restore2 = 1: togliendola di nuovo il frame torna all'hash di partenza.
'
' Gli stessi valori su C99Native, IL, PCode e VM/C.
IMPORT SCENE

SUB Main()
  DIM j AS LONG
  DIM i AS LONG
  DIM h0 AS LONG
  DIM e0 AS LONG

  SCENE RESET
  SCENE VIEW 96, 64, 60
  SCENE FAR 8000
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
  SCENE CAMERA 0, 250, 0, 0, -80

  ' Frame di riferimento: nessuna immagine del terreno.
  SCENE RENDER
  h0 = SCENE.HASH()
  e0 = SCENE.PIXEL(26, 32)       ' tile fuori dal box
  PRINT "tex0="; ABS(SCENE.TERRAINTEX() = 0)

  ' Box = metà OVEST del campo (il tile ovest): le UV dell'immagine coprono il box.
  SCENE TERRAIN IMAGE "terrain_drape_halves.png", 11.25, 39.3743133544921875, 11.251373291015625, 39.375
  PRINT "tex="; ABS(SCENE.TERRAINTEX() > 0)

  SCENE RENDER
  PRINT "westdiff="; ABS(SCENE.PIXEL(62, 32) <> SCENE.PIXEL(26, 32))
  PRINT "eastsame="; ABS(SCENE.PIXEL(26, 32) = e0)

  ' Togliere l'immagine riporta il frame all'hash di prima (stesso rilievo, nessuna
  ' texture del terreno) e libera lo slot.
  SCENE TERRAIN IMAGE ""
  PRINT "off="; SCENE.TERRAINTEX()
  SCENE RENDER
  PRINT "restore="; ABS(SCENE.HASH() = h0)

  ' Box omesso = extent del campo: l'immagine copre TUTTO il rilievo, quindi anche
  ' il pixel che col box restava senza immagine cambia.
  SCENE TERRAIN IMAGE "terrain_drape_halves.png"
  SCENE RENDER
  PRINT "all="; ABS(SCENE.PIXEL(26, 32) <> e0)

  SCENE TERRAIN IMAGE ""
  SCENE RENDER
  PRINT "restore2="; ABS(SCENE.HASH() = h0)
END SUB
