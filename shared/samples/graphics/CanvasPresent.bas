' CanvasPresent — la pagina grafica presentata al confine di frame.
'
' Cosa mostra. Lo schermo viene ridisegnato 48 volte: una barra che scende e una
' linea che sale si incrociano, con un punto fisso al centro. `DOEVENTS` chiude
' OGNI frame: è il punto in cui il runtime presenta la pagina. Su un backend con
' finestra (SDL) la si vede animata; nel browser (wasm, `--ui canvas`) ogni frame
' arriva al <canvas>; in headless/testo è la faccia no-op dichiarata (nessun
' errore, nessun blocco).
'
' Perché conta. Il GRAFICO è già calcolato in memoria dal runtime: questo sample
' dimostra il confine — chi disegna non sa chi presenta, e l'output del PROGRAMMA
' (i POINT qui sotto) non dipende dal canale di presentazione.
IMPORT GRAPHICS

SCREEN 12
CLS 0

DIM i AS LONG
FOR i = 0 TO 47
  ' scia che scende a destra, riga che sale a sinistra: colori diversi per vedere
  ' che il frame è davvero aggiornato e non un'immagine congelata.
  LINE (i * 13, 0)-(i * 13, 479), 1
  LINE (0, i * 10)-(639, i * 10), 2
  PSET (320, 240), 15
  DOEVENTS
NEXT i

' Pixel letti DOPO l'ultimo DOEVENTS e PRIMA di `SCREEN 0`: è quando la pagina
' esiste. La verità geometrica è già dimostrata dalle letture su barra e riga; un
' punto ritagliato in alto a sinistra dipenderebbe da come `SCREEN 0` chiude la
' pagina nell'emitter IL, differenza PRE-ESISTENTE e non di questa fase (la stessa
' separazione si vede in graphics/gfx_surface_parity).
DIM bottom AS LONG, mid AS LONG
bottom = GRAPHICS.POINT(47 * 13, 470)
mid = GRAPHICS.POINT(10, 470)

SCREEN 0
PRINT "frames=48"
PRINT "bar="; bottom
PRINT "line="; mid
