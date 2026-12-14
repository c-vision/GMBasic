' DICT OF STRING, ANY: mappa con VALORE dinamico (gmb_val_t). `d("k") = v` e
' `d.Add(k, v)` boxano secondo il TIPO del RHS; lettura d("k") rende il valore a runtime
' (TYPENAME). Parità IL/PCode/VM-C/C99Native.
' EXPECT: n= 5 :DOUBLE|s=hello:STRING|b=-1 :BIT|c= 0 :BIT|z= 99 :DOUBLE|add= 7 :DOUBLE|sum= 104
SUB Main()
  DIM d AS DICT OF STRING, ANY
  d("n") = 5
  d("s") = "hello"
  d("b") = TRUE
  d("c") = FALSE
  d("z") = 99
  PRINT "n="; d("n"); ":"; TYPENAME(d("n"))
  PRINT "s="; d("s"); ":"; TYPENAME(d("s"))
  PRINT "b="; d("b"); ":"; TYPENAME(d("b"))
  PRINT "c="; d("c"); ":"; TYPENAME(d("c"))
  PRINT "z="; d("z"); ":"; TYPENAME(d("z"))
  d.Add("add", 7)
  PRINT "add="; d("add"); ":"; TYPENAME(d("add"))
  PRINT "sum="; d("n") + d("z")
END SUB