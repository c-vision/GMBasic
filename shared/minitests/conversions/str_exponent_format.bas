' MiniTest: STR$ formatta un DOUBLE con lo stesso formato di PRINT (G15, 'E' maiuscola).
' Bug 2026-12-12: IL/PCode usavano `ToString()` (formato "G") e `Convert.ToDecimal` —
' STR$(1.23456789012346e15) dava "1234567890123460" e STR$(1.5e30) andava in overflow
' ("too large for a Decimal"); C99Native usava %g con 'e' minuscola. Canone: PRINT/VM-C.
' EXPECT: 1e15: 1E+15|1234e15: 1.23456789012346E+15|1e16: 1E+16|1.234e15: 1.23456789012346E+15|1e20: 1E+20|1.5e30: 1.5E+30|1e-6: 1E-06|1.234e-6: 1.234E-06|0.1: 0.1|eq:-1|negzero: [ 0]|small: [ 3.5]
SUB Main()
  PRINT "1e15:"; STR$(1e15)
  PRINT "1234e15:"; STR$(1234567890123456)
  PRINT "1e16:"; STR$(1e16)
  PRINT "1.234e15:"; STR$(1.23456789012346e15)
  PRINT "1e20:"; STR$(1e20)
  PRINT "1.5e30:"; STR$(1.5e30)
  PRINT "1e-6:"; STR$(0.000001)
  PRINT "1.234e-6:"; STR$(0.000001234)
  PRINT "0.1:"; STR$(0.1)
  PRINT "eq:"; (STR$(1.23456789012346e15) = " 1.23456789012346E+15")
  PRINT "negzero: ["; STR$(-0.0); "]"
  PRINT "small: ["; STR$(3.5); "]"
END SUB
