' MiniTest: NOT su STRINGA (2026-12-16).
' Il canone delle 4 gambe per `NOT <operando>` e' la COERCIZIONE NUMERICA, non la
' verita' testuale: la stringa passa per gmb_string_to_double e poi `==0` (-1/0 DOUBLE).
' Quindi `NOT "abc"` = -1 (stringa non numerica -> 0), `NOT "5"` = 0, `NOT "0"` = -1.
' Su PCode/VM-C/IL era gia' cosi'; C99Native emetteva `(gmb_string_t)==0`, che il C
' rifiuta con "invalid operands to binary expression ('gmb_string_t' and 'int')".
' EXPECT: a=-1 :DOUBLE|b=-1|c= 0|d=-1|e2=-1|f= 0|g= 0
SUB Main()
  DIM s AS STRING
  s = "abc"
  PRINT "a="; NOT s; ":"; TYPENAME(NOT s)
  DIM e AS STRING
  e = ""
  PRINT "b="; NOT e
  DIM n AS STRING
  n = "5"
  PRINT "c="; NOT n
  DIM z AS STRING
  z = "0"
  PRINT "d="; NOT z
  PRINT "e2="; NOT 0
  PRINT "f="; NOT 5
  PRINT "g="; NOT -1
END SUB
