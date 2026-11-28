' DESIGN (riferimento ENGINE1999): immagine definita da righe ASCII, indici di palette in
' base 36, '.' trasparente. Il motore è nel runtime condiviso (gmb_graphics_design.c), non
' nell'emitter: qui si verifica che il COMANDO arrivi al motore. Una DESIGN valida non deve
' sollevare errori; righe di larghezza diversa e un carattere non valido devono dare un
' errore CATTURABILE (mai uno sprite a metà, mai un comando muto).
' EXPECT: [ok]|[caught-righe]|[caught-char]|[done]
SUB Main()
  DESIGN 5, "12" + CHR(10) + "21"
  PRINT "[ok]"
  ON ERROR GOTO H1
  DESIGN 6, "01" + CHR(10) + "1"
  PRINT "no_err-righe"
  GOTO D1
H1:
  PRINT "[caught-righe]"
D1:
  ON ERROR GOTO H2
  DESIGN 7, "0?"
  PRINT "no_err-char"
  GOTO D2
H2:
  PRINT "[caught-char]"
D2:
  PRINT "[done]"
END SUB
