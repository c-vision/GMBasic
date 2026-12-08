' EXPECT: m12= 12|off= 0|m13= 13|off2= 0
' MiniTest GRAPHICS — SCREEN() restituisce la modalità grafica corrente (0 = testo).
'
' Era uno STUB `0` fisso su tre gambe su quattro: dopo `SCREEN 12` IL, VM/C e C99Native
' rispondevano 0, mentre PCode leggeva già il runtime C e rispondeva 12. Ora tutte e
' quattro leggono la stessa fonte (gmb_gfx_current_mode): 12 acceso, 0 dopo SCREEN 0.
'
' I valori si leggono in variabili e si stampa DOPO `SCREEN 0`: a schermo acceso il
' PRINT va sulla pagina grafica (semantica BASIC classica), non su stdout — è il motivo
' per cui il test non stampa mentre lo schermo è attivo. Ogni PRINT chiude la riga: la
' diagnostica `[gmb_gfx] …` del motore esce su stderr e, se arrivasse a metà riga,
' finirebbe fusa con l'output del programma (il filtro del rumore lavora per prefisso).
IMPORT GRAPHICS

SUB Main()
  DIM m AS LONG

  SCREEN 12
  m = SCREEN()
  SCREEN 0
  PRINT "m12="; m

  PRINT "off="; SCREEN()

  SCREEN 13, 640, 480
  m = SCREEN()
  SCREEN 0
  PRINT "m13="; m

  PRINT "off2="; SCREEN()
END SUB
