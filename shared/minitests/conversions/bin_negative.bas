' MiniTest: BIN$ su valore negativo — two's complement a 64 bit (coerente con HEX$/OCT$).
' Bug 2026-12-12: su VM/C BIN$(-1) usciva STRINGA VUOTA (copia inline con `long` e
' `while (v > 0)`); IL/PCode/C99 davano 64 uno, come HEX$(-1)=FFFFFFFFFFFFFFFF.
' EXPECT: m1:1111111111111111111111111111111111111111111111111111111111111111|z:0|five:101|255:11111111|hex:FFFFFFFFFFFFFFFF
SUB Main()
  PRINT "m1:"; BIN$(-1)
  PRINT "z:"; BIN$(0)
  PRINT "five:"; BIN$(5)
  PRINT "255:"; BIN$(255)
  PRINT "hex:"; HEX$(-1)
END SUB
