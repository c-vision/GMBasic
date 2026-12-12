' MiniTest: FOR con INIZIO da valore intero e contatore Double/non tipizzato.
' Bug 2026-12-10 sulla gamba IL: EmitCoerceToCounterType non emetteva Conv_R8 per un
' contatore double, quindi i bit Int64 della variabile di partenza restavano grezzi in
' un local Double (FOR i = L1 TO 3 con L1 AS LONG = 2 partiva da 0: 4 giri invece di 2).
' Copre variabile LONG, elemento di array LONG e contatore DIM AS DOUBLE.
' EXPECT: for-start-int-var-ok
SUB Main()
  DIM L1 AS LONG
  L1 = 2
  s = 0
  first = -1
  FOR i = L1 TO 3
    IF first < 0 THEN first = i
    s = s + 1
  NEXT i
  DIM j AS DOUBLE
  t = 0
  FOR j = L1 TO 3
    t = t + 1
  NEXT j
  DIM a(3) AS LONG
  a(0) = 2
  u = 0
  FOR k = a(0) TO 3
    u = u + 1
  NEXT k
  IF s = 2 AND t = 2 AND u = 2 AND first = 2 THEN PRINT "for-start-int-var-ok"
END SUB
