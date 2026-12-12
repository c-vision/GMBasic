' MiniTest: CSTR numerico — G15 con 'E' maiuscola, spazio per i non negativi, -0.0 -> "0".
' Bug 2026-12-12: CSTR(1.5e30) perdeva lo spazio iniziale su IL (segno via
' decimal.TryParse falliva oltre il range Decimal) e CSTR(-0.0) dava "-0" su IL/PCode
' (mancata normalizzazione). Canone: PRINT/VM-C/C99Native.
' EXPECT: c1:[ 1.23456789012346E+15]|c2:[ 1.5E+30]|c3:[-7]|c4:[ 2500]|c5:[ 0]|c6:[-1.5E+30]|c7:[ 0.1]|c8:[ 5]
SUB Main()
  PRINT "c1:["; CSTR(1.23456789012346e15); "]"
  PRINT "c2:["; CSTR(1.5e30); "]"
  PRINT "c3:["; CSTR(-7); "]"
  PRINT "c4:["; CSTR(2500); "]"
  PRINT "c5:["; CSTR(-0.0); "]"
  PRINT "c6:["; CSTR(-1.5e30); "]"
  PRINT "c7:["; CSTR(0.1); "]"
  PRINT "c8:["; CSTR(5); "]"
END SUB
