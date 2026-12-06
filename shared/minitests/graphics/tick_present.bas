' MiniTest: un ciclo TICK presenta il frame senza perdere il controllo.
'
' Perché esiste. `gmb_gfx_present_frame` (emesso dopo ogni corpo TICK) e
' `gmb_tui_screen_flush` chiamano la STESSA faccia, `gmb_tui_present_gfx`: sul nativo è il
' present SDL vero, nel profilo wasm `--ui canvas` è il present che arriva al <canvas> del
' browser. Se quella faccia restasse il no-op headless, un gioco TICK non mostrerebbe MAI
' un frame (misurato: PacMan con `[canvas] frames=0` pur eseguendo 600 tick). Questo test
' esegue ESATTAMENTE quel percorso (SCREEN grafico + 5 tick + EXIT TICK) e verifica che il
' programma completi e prosegua: una regressione si vede come ciclo che non termina,
' crash o output mancante.
'
' L'oracolo non legge pixel (le gambe hanno present diversi, e in headless è il no-op
' dichiarato): la verità è che il confine di frame non interrompe il programma.
' EXPECT: tickframes= 5
IMPORT GRAPHICS

SCREEN 12
CLS 0

DIM i AS LONG
TICK 60
    i = i + 1
    LINE (i * 20, 0)-(i * 20, 479), 14
    IF i >= 5 THEN EXIT TICK
END TICK

SCREEN 0
PRINT "tickframes="; i
