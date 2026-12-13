' EXPECT: ai= 4 , 2 ,-4|al= 4  ab= 3 , 255|ret= 4  slot= 4  byte= 255|brk= 4|done
'
' Assegnazione di un REALE a un tipo INTERO: arrotondamento half-to-even su TUTTE
' le gambe, anche per ELEMENTO di array e valore di RITORNO (non solo lo store
' scalare). BYTE invece tronca+clampa 0..255 (canone IL Convert.To*/CBYTE).
' Prima: IL troncava elemento e RETURN (3 invece di 4), PCode/VM-C e C99
' lasciavano il reale grezzo nell'array tipizzato (3.7 invece di 4).
' SBYTE escluso: divergenza aperta (IL tronca+clampa, le altre arrotondano).
FUNCTION FRet(v AS DOUBLE) AS INTEGER
  RETURN v
END FUNCTION

FUNCTION FSlot(v AS DOUBLE) AS LONG
  FSlot = v
END FUNCTION

FUNCTION FByte(v AS DOUBLE) AS BYTE
  FByte = v
END FUNCTION

SUB Main()
  DIM x AS DOUBLE
  x = 3.7
  DIM ai(3) AS INTEGER
  DIM al(3) AS LONG
  DIM ab(3) AS BYTE
  ai(0) = x
  al(0) = x
  ab(0) = x
  x = 2.5
  ai(1) = x
  x = -3.7
  ai(2) = x
  x = 300.2
  ab(1) = x
  PRINT "ai="; ai(0); ","; ai(1); ","; ai(2)
  PRINT "al="; al(0); " ab="; ab(0); ","; ab(1)
  PRINT "ret="; FRet(3.7); " slot="; FSlot(3.7); " byte="; FByte(300.2)
  x = 3.7
  DIM br(2) AS INTEGER
  br[0] = x
  PRINT "brk="; br[0]
  PRINT "done"
END SUB
