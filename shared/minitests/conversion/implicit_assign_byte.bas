' MiniTest conversion: assegnazione a una variabile BYTE — TRONCA verso zero e CLAMPA
' 0..255 (canone IL/PCode/VM-C e CBYTE), NON arrotonda. Prima l'emitter C99 includeva
' BYTE fra i tipi "arrotonda half-to-even" e non clampava: 3.5→4 (invece di 3),
' 300.2→300 (invece di 255), -5.9→-6 (invece di 0). Ora usa gmb_cbyte.
' Le costanti fuori range (es. `b = 300.2`) sono un errore di compilazione su tutte le
' gambe (range check), quindi il clamping si verifica con VARIABILI.
' EXPECT: by=3,2,255,0|lit=3|done
SUB Main()
  DIM a AS DOUBLE
  DIM b AS DOUBLE
  DIM c AS DOUBLE
  DIM d AS DOUBLE
  a = 3.5 : b = 2.5 : c = 300.2 : d = -5.9
  DIM by1 AS BYTE
  DIM by2 AS BYTE
  DIM by3 AS BYTE
  DIM by4 AS BYTE
  by1 = a : by2 = b : by3 = c : by4 = d
  PRINT "by=" + LTRIM(STR(by1)) + "," + LTRIM(STR(by2)) + "," + LTRIM(STR(by3)) + "," + LTRIM(STR(by4))
  DIM l1 AS BYTE
  l1 = 3.5
  PRINT "lit=" + LTRIM(STR(l1))
  PRINT "done"
END SUB
