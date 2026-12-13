' MiniTest TYPES — collezioni con elemento/valore BIT/BOOLEAN: TYPENAME "BIT" e valore
' booleano (-1/0) come una variabile BIT scalare (parità IL/PCode/VM-C).
' Difetto corretto (C99Native, gmb_c99_emit.c): dopo aver reso BIT/BOOLEAN primitivi
' (gm_parser_prim_len), `DICT OF STRING, BIT` non era più "boxed" e l'emitter non marcava
' il valore come booleano → TYPENAME dell'elemento d(k) dava "DOUBLE" invece di "BIT".
' Ora elem_bit si propaga a liste E dict (DIM + FOR EACH + TYPENAME/VALTYPE di x(i)/d(k)).
' EXPECT: ltn=BIT|a=-1 :BIT|b= 0|cnt= 2|x=-1 :BIT
SUB Main()
  DIM lb AS LIST OF BOOLEAN
  lb.Add(TRUE)
  FOR EACH v IN lb
    PRINT "ltn="; TYPENAME(v)
  NEXT

  DIM d AS DICT OF STRING, BIT
  d("a") = TRUE
  d("b") = FALSE
  PRINT "a="; d("a"); ":"; TYPENAME(d("a"))
  PRINT "b="; d("b")
  PRINT "cnt="; d.Count

  DIM db AS DICT OF STRING, BOOLEAN
  db("x") = TRUE
  PRINT "x="; db("x"); ":"; TYPENAME(db("x"))
END SUB
