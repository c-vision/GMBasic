' MiniTest — LINE INPUT # su un target numerico: la riga passa per VAL (parser a
' PREFISSO numerico) su tutte e quattro le gambe. Prima IL usava double.TryParse:
' con "12abc" dava 0, mentre VM/C e C99Native davano 12 (VAL si ferma al primo
' carattere non numerico).
' TRUE/FALSE NON sono numeri per VAL: valgono 0 (non -1 come nella mappatura
' booleana di gmb_string_to_double, che prima usava solo C99Native).
' EXPECT: n=[ 12 ]|m=[-3.5 ]|b=[ 0 ]
IMPORT IO

SUB Main()
  DIM n AS INTEGER
  DIM m AS DOUBLE
  DIM b AS INTEGER

  OPEN "/tmp/gmb_mt_livalp.txt" FOR OUTPUT AS #1
  PRINT #1, "12abc"
  PRINT #1, "-3.5xyz"
  PRINT #1, "TRUE"
  CLOSE #1

  OPEN "/tmp/gmb_mt_livalp.txt" FOR INPUT AS #1
  LINE INPUT #1, n
  LINE INPUT #1, m
  LINE INPUT #1, b
  CLOSE #1

  PRINT "n=["; n; "]|m=["; m; "]|b=["; b; "]"
  KILL "/tmp/gmb_mt_livalp.txt"
END SUB
