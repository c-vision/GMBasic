' MiniTest conversion: ROUND con cifre di precisione NEGATIVE e fuori dominio.
' Canone del runtime C (`gmb_round`, gmb_math.c) e di VM/C: le cifre negative sono
' CLAMPATE a 0 (non è un errore). Prima IL/PCode passavano il negativo a
' Math.Round((decimal)…), che lanciava ArgumentOutOfRangeException; l'eccesso (>28)
' lanciava per lo stesso motivo (il runtime C restituisce il valore invariato).
' EXPECT: a= 1234|b= 2|c= 1234.57|d= 1.2345|e=-1234|f= 0|done
SUB Main()
  PRINT "a="; ROUND(1234.5, -2)
  PRINT "b="; ROUND(2.5, -1)
  PRINT "c="; ROUND(1234.5678, 2)
  PRINT "d="; ROUND(1.2345, 30)
  PRINT "e="; ROUND(-1234.5, -2)
  PRINT "f="; ROUND(0.5, -3)
  PRINT "done"
END SUB
