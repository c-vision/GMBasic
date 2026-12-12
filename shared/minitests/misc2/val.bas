' VAL: il parser è a PREFISSO numerico su tutte le gambe (gmb_parse_num su VM/C e
' C99Native, ConversionUtils.Val su IL/PCode). TRUE/FALSE non sono numeri → 0: prima
' C99Native dava -1 perché VAL usava gmb_string_to_double (mappatura booleana).
' EXPECT: 12.5||a=[ 0 ]|b=[ 12 ]|c=[ 0 ]|d=[ 7 ]
SUB Main()
  PRINT VAL("12.5")
  PRINT "|a=["; VAL("TRUE"); "]|b=["; VAL("12abc"); "]|c=["; VAL("FALSE"); "]|d=["; VAL(" 7"); "]"
END SUB
