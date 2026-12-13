' EXPECT: d=-1|da=-1|ia=-1|rd=-1|ri=-1|dcmp=-1|dacmp=-1|dtrue=-1|dafalse= 0|df= 0|abs= 1|b+0=-1
' BIT/BOOLEAN → NUMERICO: una variabile BIT vive come int32 BASIC -1/0, mentre
' letterali TRUE/FALSE e i confronti producono un bool CLR 0/1. Lo store su un target
' numerico (scalare, elemento di array, campo di UDT) deve dare -1 per vero in
' ENTRAMBE le forme. Su IL `EmitConvert(BitType→numerico)` applicava `neg` assumendo
' la forma 0/1 e una variabile già -1 diventava +1 (le altre 3 gambe danno -1).
TYPE R
  d AS DOUBLE
  i AS INTEGER
  b AS BIT
END TYPE
SUB Main()
  DIM b AS BIT
  DIM d AS DOUBLE
  DIM da(2) AS DOUBLE
  DIM ia(2) AS INTEGER
  DIM r AS R
  b = TRUE
  d = b
  PRINT "d="; d
  da(0) = b
  PRINT "da="; da(0)
  ia(0) = b
  PRINT "ia="; ia(0)
  r.d = b
  PRINT "rd="; r.d
  r.i = b
  PRINT "ri="; r.i
  d = (2 > 1)
  PRINT "dcmp="; d
  da(1) = (2 > 1)
  PRINT "dacmp="; da(1)
  d = TRUE
  PRINT "dtrue="; d
  da(2) = FALSE
  PRINT "dafalse="; da(2)
  b = FALSE
  d = b
  PRINT "df="; d
  b = TRUE
  PRINT "abs="; ABS(b)
  PRINT "b+0="; b + 0
END SUB
