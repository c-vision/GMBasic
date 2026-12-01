' Sample: TEXTSCREEN — lo schermo di TESTO 80×25 a celle (P7 blocco 4).
'
' - `TEXTSCREEN ON` accende la modalità: griglia 80×25 di celle 8×12 (640×300) e, con uno
'   `SCREEN` aperto, porta la pagina esattamente a 640×300 pixel nativi.
' - `TEXTSCREEN PEN fg, bg` cambia penna e carta delle scritture successive; `LOCATE` muove
'   il cursore; `WRITE` scrive al cursore con a capo automatico, `\n` e scroll in fondo.
' - `TEXTSCREEN RENDER` disegna le 2000 celle sulla pagina attiva: il disegno è ESPLICITO,
'   così chi compone decide l'ordine con sprite e layer.
' - `TEXTSCREENCHAR/FG/BG(col,row)` leggono la cella dal motore (fuori griglia -1): i valori
'   stampati sono quelli memorizzati, non quelli che il programma spera di aver scritto.
' Le letture si fanno a schermo attivo e si stampano dopo SCREEN 0, così il sample resta
' confrontabile sulle quattro gambe.
IMPORT GRAPHICS

SUB Main()
  DIM on0 AS INTEGER
  DIM on1 AS INTEGER
  DIM x AS INTEGER
  DIM y AS INTEGER
  DIM ch AS INTEGER
  DIM fg AS INTEGER
  DIM bg AS INTEGER
  DIM tabch AS INTEGER
  DIM blank AS INTEGER
  DIM oob AS INTEGER

  on0 = TEXTSCREENON()

  SCREEN 12
  TEXTSCREEN ON
  on1 = TEXTSCREENON()

  ' Intestazione su due righe: penna gialla su carta blu
  TEXTSCREEN PEN 1090519039, 1073742079
  TEXTSCREEN LOCATE 0, 0
  TEXTSCREEN WRITE "TEXTSCREEN 80x25" + CHR(10) + "---------------"

  ' Una riga tabulata, con penna bianca su carta nera
  TEXTSCREEN PEN 16777215, 0
  TEXTSCREEN LOCATE 0, 2
  TEXTSCREEN WRITE CHR(9) + "tab a zona di 8"

  ' Disegno esplicito del modello sulla pagina attiva
  TEXTSCREEN RENDER

  x = TEXTSCREENX()
  y = TEXTSCREENY()
  ch = TEXTSCREENCHAR(3, 2)
  fg = TEXTSCREENFG(3, 2)
  bg = TEXTSCREENBG(3, 2)
  tabch = TEXTSCREENCHAR(8, 2)
  blank = TEXTSCREENCHAR(1, 2)
  oob = TEXTSCREENCHAR(80, 2)

  SCREEN 0
  PRINT "acceso prima "; on0
  PRINT "acceso dopo  "; on1
  PRINT "cursore      "; x; ","; y
  PRINT "cella 3,2    "; ch
  PRINT "penna        "; fg
  PRINT "carta        "; bg
  PRINT "tab          "; tabch
  PRINT "spazio tab   "; blank
  PRINT "fuori griglia"; oob
END SUB
