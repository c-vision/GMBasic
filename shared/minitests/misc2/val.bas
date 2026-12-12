' VAL: il parser è a PREFISSO numerico su tutte le gambe. TRUE non è un numero → 0
' (prima C99Native dava -1: VAL usava gmb_string_to_double). Prefissi e spazi
' iniziali sono già in misc2/strval.bas.
' EXPECT: 12.5|valTRUE=[ 0 ]
SUB Main()
  PRINT VAL("12.5")
  PRINT "valTRUE=["; VAL("TRUE"); "]"
END SUB
