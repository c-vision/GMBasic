' MiniTest: ORDINE dell'input — il tasto già in coda va consumato PRIMA dell'uscita a EOF.
' Parità 4 backend sul punto che i fix WAITKEY/GET hanno reso esplicito (PCode e IL GPM v2):
' la typeahead si legge prima del controllo di sorgente, esattamente come in C
' (`gmb_console_readkey`: typeahead → isatty(0)==0 → ""). Con i controlli invertiti WAITKEY
' uscirebbe a EOF lasciando il tasto in coda e il GET successivo lo troverebbe.
'
' 1) SENDKEY "Q" + WAITKEY: WAITKEY consuma Q; il GET che segue è a EOF → stringa vuota. Un
'    GET = "Q" significa che WAITKEY NON ha consumato (controllo di sorgente prima della
'    typeahead). Richiede stdin a EOF: è così nei runner/CI e in `dotnet test`; NON eseguirlo
'    a mano da un terminale interattivo (lì il GET, come in C, aspetta un tasto vero).
' 2) FIFO: con due tasti in coda WAITKEY prende il primo, GET il secondo. Questo blocco non
'    dipende dallo stdin (il tasto c'è) e discrimina lo stesso ordine: se WAITKEY uscisse
'    senza consumare, il GET restituirebbe "A".
'
' EXPECT: g=[]|k=[B]
IMPORT CONSOLE

SUB Main()
  SENDKEY "Q"
  WAITKEY
  DIM w AS STRING
  GET w
  PRINT "g=["; w; "]"

  SENDKEY "AB"
  WAITKEY
  DIM k AS STRING
  GET k
  PRINT "k=["; k; "]"
END SUB
