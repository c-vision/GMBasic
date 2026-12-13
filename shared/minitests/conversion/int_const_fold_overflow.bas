' MiniTest: constant folding / aritmetica di letterali interi grandi (no overflow a 32 bit).
' `1000000000 * 3` = 3000000000: prima l'emitter C99 emetteva l'operazione su letterali
' C `int` (`(1000000000) * (3)`) → overflow a 32 bit (`-1294967296`), mentre le gambe
' managed calcolano in double. Ora ogni operando di + - * è portato a gmb_double_t.
' Inoltre il CONTROLLO di RANGE ora valuta le espressioni costanti (come il constant
' folding managed): `DIM b AS BYTE : b = 200 + 100` è errore (non 255) e
' `DIM c AS INTEGER : c = 1000000000 * 3` è errore (non 3000000000). Qui i casi IN RANGE.
' EXPECT: mul= 3000000000|add= 3000000000|neg=-3000000000|var= 3000000000|dbl= 3000000000|inr= 2000000000|byte= 255|done
SUB Main()
  PRINT "mul="; 1000000000 * 3
  PRINT "add="; 1500000000 + 1500000000
  PRINT "neg="; -1000000000 * 3
  DIM a AS INTEGER
  DIM b AS INTEGER
  a = 1000000000 : b = 3
  PRINT "var="; a * b
  DIM d AS DOUBLE
  d = 1000000000 * 3
  PRINT "dbl="; d
  DIM c AS INTEGER
  c = 2000000 * 1000
  PRINT "inr="; c
  DIM e AS BYTE
  e = 200 + 55
  PRINT "byte="; e
  PRINT "done"
END SUB
