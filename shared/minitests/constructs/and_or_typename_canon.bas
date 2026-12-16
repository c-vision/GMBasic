' MiniTest: canone AND/OR e variabili varianti (2026-12-16).
' AND/OR short-circuit produce SEMPRE un DOUBLE (-1/0 o il valore destro): anche il ramo
' di scorciatoia e' un double, e un operando destro TESTO vale la sua verita' -1/0.
' Una variabile VARIANTE (implicita o `DIM` senza `AS`) che riceve un valore logico (bool o
' confronto) e' DOUBLE, non BIT; `DIM ... AS BIT`/`AS ANY` restano BIT (vedi
' bits/typename_valtype_cmp.bas). Il confronto fra BIT (`TRUE = TRUE`) resta BIT.
' EXPECT: a1=DOUBLE:N|a2=DOUBLE|a3=DOUBLE:-1|a4= 3|a5= 5|a6=-1|a7=DOUBLE:-1|a8=DOUBLE:-1|a9=DOUBLE:-1|a10=-1 :DOUBLE|a11= 0 :DOUBLE|be=BIT
SUB Main()
  PRINT "a1="; TYPENAME(TRUE AND TRUE); ":"; VALTYPE(TRUE AND TRUE)
  PRINT "a2="; TYPENAME(FALSE OR TRUE)
  PRINT "a3="; TYPENAME((3 > 2) AND TRUE); ":"; (3 > 2) AND TRUE
  PRINT "a4="; 6 AND 3
  PRINT "a5="; 0 OR 5
  PRINT "a6="; 6 OR 0
  DIM q
  q = TRUE
  PRINT "a7="; TYPENAME(q); ":"; q
  DIM r
  r = (3 > 2)
  PRINT "a8="; TYPENAME(r); ":"; r
  U = TRUE
  PRINT "a9="; TYPENAME(U); ":"; U
  DIM n AS INTEGER
  n = 1
  DIM s AS STRING
  s = "abc"
  PRINT "a10="; n AND s; ":"; TYPENAME(n AND s)
  DIM z AS STRING
  z = ""
  PRINT "a11="; 0 OR z; ":"; TYPENAME(0 OR z)
  PRINT "be="; TYPENAME(TRUE = TRUE)
END SUB
