' MiniTest conversion: assegnazione di un REALE a una variabile SHORT — arrotondamento
' half-to-even, come INTEGER (2.5→2, 3.5→4, -2.5→-2, -3.5→-4). Prima l'emitter C99 non
' includeva SHORT nella lista dei tipi interi da arrotondare e conservava il double
' (2.5/3.5), mentre IL/PCode/VM-C arrotondavano. SHORT in questo dialetto NON è
' range-checked (`s = 99999` → 99999 su tutte le gambe): il clamp di range del C99
' non deve applicarsi a SHORT.
' EXPECT: s1= 2|s2= 4|n1=-2|n2=-4|big= 99999|done
SUB Main()
  DIM a AS DOUBLE
  DIM b AS DOUBLE
  a = 2.5 : b = 3.5
  DIM s1 AS SHORT
  DIM s2 AS SHORT
  s1 = a : s2 = b
  PRINT "s1="; s1
  PRINT "s2="; s2
  DIM n1 AS SHORT
  DIM n2 AS SHORT
  n1 = -2.5 : n2 = -3.5
  PRINT "n1="; n1
  PRINT "n2="; n2
  DIM big AS SHORT
  big = 99999
  PRINT "big="; big
  PRINT "done"
END SUB
