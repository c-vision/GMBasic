' EXPECT: r5= 2|r7= 4|r9= 4|rn=-2|d= 2.5|a= 2|done
'
' Divisione reale `/` assegnata a un target INTERO: arrotondamento half-to-even
' (canone IL/C99). `/` produce SEMPRE un reale, quindi `r = n / 2` (r,n INTEGER)
' non è una divisione intera: 5/2=2.5→2, 7/2=3.5→4, 9/2=4.5→4, -5/2=-2.5→-2.
' Prima PCode/VM-C inferivano il tipo dell'operando sinistro (INTEGER) e
' saltavano la coercizione, lasciando 2.5 nell'intero.
SUB Main()
  DIM n AS INTEGER
  DIM r AS INTEGER
  DIM d AS DOUBLE
  DIM a(2) AS INTEGER
  n = 5
  r = n / 2
  PRINT "r5="; r
  n = 7
  r = n / 2
  PRINT "r7="; r
  n = 9
  r = n / 2
  PRINT "r9="; r
  n = -5
  r = n / 2
  PRINT "rn="; r
  n = 5
  d = n / 2
  PRINT "d="; d
  a(0) = n / 2
  PRINT "a="; a(0)
  PRINT "done"
END SUB
