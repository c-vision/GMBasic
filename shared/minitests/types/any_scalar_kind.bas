' Scalar ANY e array ANY: il box del valore conserva il KIND (STRING/DOUBLE/BIT/
' DATETIME/NIL), non solo il numero. Copre il fix C99Native: TRUE/FALSE vanno boxati
' come BOOL (BIT -1/0) e non come numero. Parità IL/PCode/VM-C/C99Native.
' EXPECT: s=hi:STRING|n= 3.5 :DOUBLE|b=-1 :BIT|dt=DATETIME|e=NIL|a0=-1 :BIT|a1= 0 :BIT|a2=z:STRING
SUB Main()
  DIM s AS ANY
  s = "hi"
  DIM n AS ANY
  n = 3.5
  DIM b AS ANY
  b = TRUE
  DIM dt AS ANY
  dt = DATETIME.CTOD("2026-12-14")
  DIM e AS ANY
  e = NIL
  PRINT "s="; s; ":"; TYPENAME(s)
  PRINT "n="; n; ":"; TYPENAME(n)
  PRINT "b="; b; ":"; TYPENAME(b)
  PRINT "dt="; TYPENAME(dt)
  PRINT "e="; TYPENAME(e)
  DIM a(2) AS ANY
  a(0) = TRUE
  a(1) = FALSE
  a(2) = "z"
  PRINT "a0="; a(0); ":"; TYPENAME(a(0))
  PRINT "a1="; a(1); ":"; TYPENAME(a(1))
  PRINT "a2="; a(2); ":"; TYPENAME(a(2))
END SUB
