' EXPECT: h0= 3060953517  h1= 2550208963  h2= 901905948  h3= 2407340748  ritorno= 3060953517  verdi= 5  drawn= 11|fine
' scene_debug — `SCENE DEBUG 0..3`: overlay diagnostico del rasterizzatore.
'
' I modi sono cumulativi: 0 = spento, 1 = wireframe dei triangoli DISEGNATI (dopo
' clip, far e cull), 2 = 1 + spigoli del tronco di vista, 3 = 2 + normali per vertice.
'
' Proprietà verificate (deterministiche, nessuna ispezione a occhio):
'   1. ogni modo CAMBIA il frame: h1<>h0, h2<>h1, h3<>h2 — quindi l'overlay entra
'      davvero nell'immagine e non è un flag che non disegna;
'   2. `SCENE DEBUG 0` RITORNA al frame di partenza (h == h0): l'overlay non lascia
'      residui e non altera la rasterizzazione normale;
'   3. i contatori non cambiano fra i modi: l'overlay è diagnostica, non geometria;
'   4. il wireframe è VISIBILE: in modo 1 una scansione della riga centrale trova
'      pixel del verde dell'overlay (0x00FF00);
'   5. il modo 3 ha le normali: il piano dichiara le normali (VERTEX a 8 argomenti),
'      e h3<>h2 lo prova (senza normali i due frame sarebbero identici).
IMPORT SCENE

SUB Main()
  DIM h0 AS LONG, h1 AS LONG, h2 AS LONG, h3 AS LONG, hz AS LONG
  DIM drawn0 AS LONG, drawn3 AS LONG
  DIM verdi AS INTEGER
  DIM c AS LONG

  SCENE RESET
  SCENE VIEW 64, 36, 60
  SCENE TEXTURE 8
  SCENE OBJECT 220, 90, 60
  SCENE BOX -1, 0, -1, 1, 2, 1
  ' Il piano ha le normali (0, 1, 0): serve al modo 3.
  SCENE OBJECT 90, 150, 220
  SCENE VERTEX -10, 0, -10, 0, 0, 0, 1, 0
  SCENE VERTEX -10, 0,  10, 0, 8, 0, 1, 0
  SCENE VERTEX  10, 0,  10, 8, 8, 0, 1, 0
  SCENE VERTEX  10, 0, -10, 8, 0, 0, 1, 0
  SCENE QUAD 0, 1, 2, 3
  SCENE CAMERA 6, 4, 10, 200, -12

  ' ── 0 = spento: frame di riferimento ────────────────────────────────────
  SCENE DEBUG 0
  SCENE RENDER
  h0 = SCENE.HASH()
  drawn0 = SCENE.DRAWN()

  ' ── 1 = wireframe ───────────────────────────────────────────────────────
  SCENE DEBUG 1
  SCENE RENDER
  h1 = SCENE.HASH()
  verdi = 0
  ' `x` da solo è un nome riservato al compilatore IL (funzione, non variabile):
  ' la variabile di scansione si chiama qx.
  FOR qx = 0 TO 63
    c = SCENE.PIXEL(qx, 18)
    IF c = 65280 THEN verdi = verdi + 1      ' 0x00FF00
  NEXT qx

  ' ── 2 = wireframe + frustum ─────────────────────────────────────────────
  SCENE DEBUG 2
  SCENE RENDER
  h2 = SCENE.HASH()

  ' ── 3 = + normali ───────────────────────────────────────────────────────
  SCENE DEBUG 3
  SCENE RENDER
  h3 = SCENE.HASH()
  drawn3 = SCENE.DRAWN()

  ' ── ritorno a spento: stesso frame dell'inizio ──────────────────────────
  SCENE DEBUG 0
  SCENE RENDER
  hz = SCENE.HASH()

  PRINT "h0="; h0; " h1="; h1; " h2="; h2; " h3="; h3;
  PRINT " ritorno="; hz; " verdi="; verdi; " drawn="; drawn0
  PRINT "fine"

  IF h1 = h0 THEN
    PRINT "ERRORE: il wireframe non cambia il frame"
  END IF
  IF h2 = h1 THEN
    PRINT "ERRORE: il frustum non cambia il frame"
  END IF
  IF h3 = h2 THEN
    PRINT "ERRORE: le normali non cambiano il frame (mesh senza normali?)"
  END IF
  IF hz <> h0 THEN
    PRINT "ERRORE: DEBUG 0 non riporta al frame di riferimento"
  END IF
  IF verdi <= 0 THEN
    PRINT "ERRORE: nessun pixel di wireframe sulla riga centrale"
  END IF
  IF drawn0 <> drawn3 THEN
    PRINT "ERRORE: i contatori cambiano fra i modi (l'overlay non deve contare)"
  END IF
END SUB
