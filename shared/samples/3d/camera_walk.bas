' camera_walk.bas — il motore 3D nel ciclo TICK: RENDER + PRESENT a ogni frame.
'
' Perché esiste. `scene_aa`/`present_tear` provano il rasterizzatore e la copia
' target→pagina in modo headless. Questo programma prova la loro COMPOSIZIONE col
' confine di frame: il 3D disegnato dal ciclo `TICK` arriva a schermo — sul nativo
' come finestra SDL, su wasm `--ui canvas` come `<canvas>` 2D del browser — senza
' GPU e senza un secondo percorso di present.
'
' La camera orbita da sola di 0,75° per frame (così due frame consecutivi non sono
' mai identici: un frame stantio si vede subito) e le frecce la spostano di ±2°:
' `INKEY` è l'input reale (DOM → SharedArrayBuffer → poll_key nel browser).
'
' Uscita deterministica (stessi numeri sulle quattro gambe, nessun input):
'   frames=  90
'   orbita=  67.5
'   hash=    <SCENE.HASH() dell'ultimo frame>
'   pixels=  <pixel disegnati nell'ultimo frame>
' Con ArrowRight premuto una volta: `orbita=  69.5` e hash diverso.
'
' Uso:
'   tools/sh/gmb_c99native_run.sh ../shared/samples/3d/camera_walk.bas
'   tools/sh/parity4 shared/samples/3d/camera_walk.bas --gfx   # 4 gambe, stessi numeri
'   bash tools/sh/wasm_test_boot.sh --no-oracle "${TMPDIR:-/tmp}/wasm" \
'        shared/samples/3d/camera_walk.bas                  # headless, stdout identico
'   bash tools/sh/wasm_test_boot.sh --ui canvas --no-oracle "${TMPDIR:-/tmp}/wasm3d" \
'        shared/samples/3d/camera_walk.bas                  # present su <canvas>
'   node tools/sh/wasm_browser/browser_test.mjs --canvas --key ArrowRight \
'        --url "http://127.0.0.1:8787/?wasm=prog.wasm"      # browser vero
'
' Limiti dichiarati: sul wasm il present cade al confine di TICK (una volta per
' frame, 60 fps); l'audio della scena è fuori perimetro (passo D del piano wasm),
' e il testo HUD resta il present a celle di testo.
'
' Gambe managed in headless. `SCENE PRESENT` è una funzione C sola per le quattro
' gambe (`gmb_scene_present` → `gmb_gfx_present_argb_at`): la parità dipende
' dall'esistenza della pagina 2D, non dalla gamba. Il runner IL/PCode la crea col
' motore grafico nativo con `--gfx`; senza, NullGraphicsService non ha pagina 2D e
' PRESENT solleva «nessuna pagina 2D attiva» — l'errore corretto di un host senza
' motore grafico. `INKEY K$` senza timeout è un POLL su tutte le gambe (semantica
' Clipper), quindi nemmeno in headless il TICK si blocca.
' Verifiche: nativo (finestra SDL) == wasm headless == VM/C == C99Native == IL/PCode
' con `--gfx` (frames/orbita/hash/pixels identici); nel browser il canvas con
' `--key ArrowRight`.
IMPORT SCENE
IMPORT GRAPHICS

SUB Main()
  DIM i AS LONG
  DIM orb AS DOUBLE, off AS DOUBLE
  SCREEN 12
  SCENE RESET
  SCENE VIEW 640, 480, 60
  ' Luce quasi frontale: i piani superiori dei box si vedono lo stesso.
  SCENE LIGHT 0.3, 0.8, -1.0, 300
  ' Mondo minimo: pavimento, muro di riferimento, colonna fuori asse.
  SCENE OBJECT 90, 96, 104
  SCENE BOX -12, -1, -12, 12, 0, 12
  SCENE OBJECT 220, 40, 40
  SCENE BOX -3, 0, 8, 3, 4, 9
  SCENE OBJECT 40, 200, 40
  SCENE BOX -8, 0, 4, -6, 6, 6
  orb = 0
  off = 0
  TICK 60
    i = i + 1
    INKEY K$
    IF K$ = CHR$(28) THEN off = off - 2     ' freccia sinistra
    IF K$ = CHR$(29) THEN off = off + 2     ' freccia destra
    orb = i * 0.75
    SCENE CAMERA 0, 2, -10, orb + off, 0
    SCENE RENDER
    SCENE PRESENT
    IF i >= 90 THEN EXIT TICK
  END TICK
  SCREEN 0
  PRINT "frames= "; i
  PRINT "orbita= "; orb + off
  PRINT "hash= "; SCENE.HASH()
  PRINT "pixels= "; SCENE.PIXELS()
END SUB
