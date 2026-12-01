' MiniTest: TEXTSCREEN — lo schermo di TESTO 80×25 a celle 8×12 (P7 blocco 4).
' Il modello e' una griglia di 2000 celle con penna/carta PER CELLA, un cursore con a capo
' automatico, TAB a zone di 8, a capo su \n e scroll in fondo. Le letture TEXTSCREENCHAR/FG/BG
' leggono la cella che il motore ha davvero memorizzato; fuori griglia rendono -1.
' PEN e' in RGB diretto (flag 0x40000000): 1090453504 = 0x40000000 | 0xFF0000 (rosso),
' 1073742079 = 0x40000000 | 0x0000FF (blu), quindi le letture rendono i colori esatti.
' A modo spento WRITE e' un errore BASIC catturabile (ERR 5), mai un no-op silenzioso.
' EXPECT: on0= 0|on1= 1|cols= 80|rows= 25|x= 4|y= 0|ca= 65|cb= 66|fg= 16711680|bg= 255|oob=-1|oob2=-1|c2= 67|d2= 68|x2= 1|y2= 2|tab= 69|sp= 32|z= 90|dopo= 90|y= 89|vuota= 32|w= 87|on2= 0|keep= 87|err= 5|on3= 1|pulita= 32|r= 82|svuota= 32|cl= 0|cl2= 0
IMPORT GRAPHICS

SUB Main()
  DIM on0 AS INTEGER
  DIM on1 AS INTEGER
  DIM on2 AS INTEGER
  DIM on3 AS INTEGER
  DIM cols AS INTEGER
  DIM rows AS INTEGER
  DIM cx AS INTEGER
  DIM cy AS INTEGER
  DIM ca AS INTEGER
  DIM cb AS INTEGER
  DIM fg AS INTEGER
  DIM bg AS INTEGER
  DIM oob AS INTEGER
  DIM oob2 AS INTEGER
  DIM c2 AS INTEGER
  DIM d2 AS INTEGER
  DIM x2 AS INTEGER
  DIM y2 AS INTEGER
  DIM tabc AS INTEGER
  DIM spc AS INTEGER
  DIM zc AS INTEGER
  DIM dopoc AS INTEGER
  DIM yc AS INTEGER
  DIM blank AS INTEGER
  DIM wc AS INTEGER
  DIM keep AS INTEGER
  DIM err AS INTEGER
  DIM pulita AS INTEGER
  DIM rc AS INTEGER
  DIM svuota AS INTEGER
  DIM clx AS INTEGER
  DIM cly AS INTEGER

  ' 1) modalita' spenta all'avvio; ON accende e azzera la griglia 80×25
  on0 = TEXTSCREENON()
  TEXTSCREEN ON
  on1 = TEXTSCREENON()
  cols = TEXTSCREENCOLS()
  rows = TEXTSCREENROWS()

  ' 2) penna rossa su carta blu, scritta al cursore: B in colonna 3
  TEXTSCREEN PEN 1090453504, 1073742079
  TEXTSCREEN LOCATE 2, 0
  TEXTSCREEN WRITE "AB"
  cx = TEXTSCREENX()
  cy = TEXTSCREENY()
  ca = TEXTSCREENCHAR(2, 0)
  cb = TEXTSCREENCHAR(3, 0)
  fg = TEXTSCREENFG(3, 0)
  bg = TEXTSCREENBG(3, 0)

  ' 3) letture fuori griglia: -1, nessun clamp silenzioso
  oob = TEXTSCREENCHAR(80, 0)
  oob2 = TEXTSCREENFG(-1, 0)

  ' 4) \n va a capo in colonna 0 (C riga 1, D riga 2)
  TEXTSCREEN LOCATE 0, 1
  TEXTSCREEN WRITE "C" + CHR(10) + "D"
  c2 = TEXTSCREENCHAR(0, 1)
  d2 = TEXTSCREENCHAR(0, 2)
  x2 = TEXTSCREENX()
  y2 = TEXTSCREENY()

  ' 5) TAB = zona di 8 colonne, riempita di spazi (dalla colonna 1 a "E" in colonna 8)
  TEXTSCREEN LOCATE 1, 3
  TEXTSCREEN WRITE CHR(9) + "E"
  tabc = TEXTSCREENCHAR(8, 3)
  spc = TEXTSCREENCHAR(1, 3)

  ' 6) a capo automatico a fine riga 24: scroll di 1; Z e Y passano in riga 23
  TEXTSCREEN LOCATE 0, 24
  TEXTSCREEN WRITE "Z"
  zc = TEXTSCREENCHAR(0, 24)
  TEXTSCREEN LOCATE 79, 24
  TEXTSCREEN WRITE "Y"
  dopoc = TEXTSCREENCHAR(0, 23)
  yc = TEXTSCREENCHAR(79, 23)
  blank = TEXTSCREENCHAR(0, 24)
  TEXTSCREEN WRITE "W"
  wc = TEXTSCREENCHAR(0, 24)

  ' 7) OFF spegne lasciando il contenuto; WRITE a modo spento e' ERR 5 catturabile
  TEXTSCREEN OFF
  on2 = TEXTSCREENON()
  keep = TEXTSCREENCHAR(0, 24)
  TRY
    TEXTSCREEN WRITE "X"
  CATCH e AS ERR
    err = e.Number
  END TRY

  ' 8) ON riaccende azzerando la griglia (il testo precedente non torna)
  TEXTSCREEN ON
  on3 = TEXTSCREENON()
  pulita = TEXTSCREENCHAR(0, 24)

  ' 9) SCROLL esplicito: R in riga 1 passa in riga 0
  TEXTSCREEN LOCATE 0, 1
  TEXTSCREEN WRITE "R"
  TEXTSCREEN SCROLL 1
  rc = TEXTSCREENCHAR(0, 0)
  svuota = TEXTSCREENCHAR(0, 1)

  ' 10) CLEAR azzera e riporta il cursore in 0,0
  TEXTSCREEN CLEAR
  clx = TEXTSCREENX()
  cly = TEXTSCREENY()

  PRINT "on0="; on0
  PRINT "on1="; on1
  PRINT "cols="; cols
  PRINT "rows="; rows
  PRINT "x="; cx
  PRINT "y="; cy
  PRINT "ca="; ca
  PRINT "cb="; cb
  PRINT "fg="; fg
  PRINT "bg="; bg
  PRINT "oob="; oob
  PRINT "oob2="; oob2
  PRINT "c2="; c2
  PRINT "d2="; d2
  PRINT "x2="; x2
  PRINT "y2="; y2
  PRINT "tab="; tabc
  PRINT "sp="; spc
  PRINT "z="; zc
  PRINT "dopo="; dopoc
  PRINT "y="; yc
  PRINT "vuota="; blank
  PRINT "w="; wc
  PRINT "on2="; on2
  PRINT "keep="; keep
  PRINT "err="; err
  PRINT "on3="; on3
  PRINT "pulita="; pulita
  PRINT "r="; rc
  PRINT "svuota="; svuota
  PRINT "cl="; clx
  PRINT "cl2="; cly
END SUB
