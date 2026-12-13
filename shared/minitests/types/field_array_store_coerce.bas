' EXPECT: ua0= 4|ua1= 2|ua2=-4|ud1=-1|ub0= 255|ub1= 0|cm0= 4|cm1= 2|cf0=-1|cf1= 3.7
' Store su un ELEMENTO di un campo-array di UDT/CLASSE: la coercizione è quella
' dello store scalare, non una semplice conversione di rappresentazione.
' Reale -> intero arrotonda half-to-even (3.7->4, 2.5->2, -3.5->-4), BYTE
' tronca+clampa 0..255 (300.7->255, -3.5->0), BIT/BOOLEAN -> numerico dà -1.
' Copre `r.a(i) = x` (UDT), `r.d(i) = BIT`, `r.b(i) = x` (BYTE) e i campi-array
' di CLASSE `o.m(i,j) = x` (INTEGER 2-D) e `o.f(i) = ...`.
' Prima il campo-array non passava da nessuna coercizione: su IL `r.a(0) = 3.7`
' dava 3, su C99 3.7; PCode/VM-C non arrotondavano affatto.
TYPE T
  a(3) AS INTEGER
  d(3) AS DOUBLE
  b(2) AS BYTE
END TYPE
CLASS C
  PUBLIC DIM m(2, 2) AS INTEGER
  PUBLIC DIM f(2) AS DOUBLE
END CLASS
SUB Main()
  DIM r AS T
  DIM o AS C
  DIM x AS DOUBLE
  o = NEW C()
  x = 3.7
  r.a(0) = x
  PRINT "ua0="; r.a(0)
  r.a(1) = 2.5
  PRINT "ua1="; r.a(1)
  r.a(2) = -3.5
  PRINT "ua2="; r.a(2)
  r.d(1) = TRUE
  PRINT "ud1="; r.d(1)
  x = 300.7
  r.b(0) = x
  PRINT "ub0="; r.b(0)
  x = -3.5
  r.b(1) = x
  PRINT "ub1="; r.b(1)
  x = 3.7
  o.m(0, 0) = x
  PRINT "cm0="; o.m(0, 0)
  o.m(1, 1) = 2.5
  PRINT "cm1="; o.m(1, 1)
  o.f(0) = TRUE
  PRINT "cf0="; o.f(0)
  o.f(1) = x
  PRINT "cf1="; o.f(1)
END SUB
