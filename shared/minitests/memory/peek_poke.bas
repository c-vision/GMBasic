' PEEK/POKE — memoria VIRTUALE del programma (64 KB, src/gmb_peek.c). POKE maschera il
' valore a 0..255 e rifiuta gli indirizzi fuori area con un errore CATTURABILE; PEEK di un
' indirizzo fuori area vale -1. Nessun accesso fuori dai limiti, nessun clamp silenzioso.
' EXPECT: [ 44 ]|[ 7 ]|[-1 ]|[ 3 ]|caught|done
SUB Main()
  POKE 100, 300
  PRINT "["; PEEK(100); "]"
  POKE 65535, 7
  PRINT "["; PEEK(65535); "]"
  PRINT "["; PEEK(65536); "]"
  POKE 5, 3.9
  PRINT "["; PEEK(5); "]"
  ON ERROR GOTO H
  POKE 65536, 1
  PRINT "no_err"
  GOTO D
H:
  PRINT "caught"
D:
  PRINT "done"
END SUB
