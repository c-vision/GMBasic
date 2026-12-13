' MiniTest ARRAYS — `SWAP a, b` con ARRAY: parità 4 gambe.
'
' In C l'array è distribuito su più variabili (puntatore + lunghezza/bound/lower-bound):
' il C99Native rifiutava SWAP di array ("SWAP: target non variabile scalare") mentre
' IL/PCode/VM-C scambiano il RIFERIMENTO (lo slot intero). Ora anche il C99Native scambia
' puntatore e TUTTE le compagne: dopo lo SWAP gli elementi e i bound seguono l'array.
'
' EXPECT: s1=xy s2=ab|m1= 91  92  m2= 11  12|ua= 5  ub= 2|a5= 55  b2= 22|np= 1  np0=x|done
IMPORT STRINGS

SUB Main()
  ' array di stringhe
  DIM s1(2) AS STRING
  DIM s2(2) AS STRING
  s1(0) = "a" : s1(1) = "b" : s2(0) = "x" : s2(1) = "y"
  SWAP s1, s2
  PRINT "s1="; s1(0); s1(1); " s2="; s2(0); s2(1)

  ' array 2D: gli elementi seguono lo swap
  DIM m1(1, 1) AS INTEGER
  DIM m2(1, 1) AS INTEGER
  m1(0, 0) = 11 : m1(1, 1) = 12 : m2(0, 0) = 91 : m2(1, 1) = 92
  SWAP m1, m2
  PRINT "m1="; m1(0, 0); m1(1, 1); " m2="; m2(0, 0); m2(1, 1)

  ' array di lunghezza DIVERSA: i bound seguono lo swap
  DIM a(2) AS INTEGER
  DIM b(5) AS INTEGER
  a(2) = 22 : b(5) = 55
  SWAP a, b
  PRINT "ua="; UBOUND(a); " ub="; UBOUND(b)
  PRINT "a5="; a(5); " b2="; b(2)

  ' array a lunghezza dinamica (da SPLIT): anche la lunghezza compagna si scambia
  DIM p$() AS STRING
  DIM q$() AS STRING
  p$ = SPLIT("a,b,c", ",")
  q$ = SPLIT("x,y", ",")
  SWAP p$, q$
  PRINT "np="; UBOUND(p$); " np0="; p$(0)
  PRINT "done"
END SUB
