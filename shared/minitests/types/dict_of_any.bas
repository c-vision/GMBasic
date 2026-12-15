' DICT OF STRING, ANY: mappa con VALORE dinamico (gmb_val_t). `d("k") = v` e
' `d.Add(k, v)` boxano secondo il TIPO del RHS; lettura d("k") rende il valore a runtime
' (TYPENAME). Parità IL/PCode/VM-C/C99Native.
' `d("k") = <DATA>` deve conservare la DATETIME (non il seriale OADate): l'index-set di un
' elemento ANY inferisce il tipo dell'elemento (ASYMMETRY FIX — prima PCode/VM-C emettevano
' CDBL → DOUBLE), come `.Add(k, <DATA>)`. `d("k") IS DATE` segue il KIND del box.
' EXPECT: n= 5 :DOUBLE|s=hello:STRING|b=-1 :BIT|c= 0 :BIT|z= 99 :DOUBLE|add= 7 :DOUBLE|sum= 104|dt=14/12/2026 00:00:00:DATETIME:isdate=-1|dt2=DATETIME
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
  d("dt") = DATETIME.CTOD("2026-12-14")
  PRINT "dt="; d("dt"); ":"; TYPENAME(d("dt")); ":isdate="; (d("dt") IS DATE)
  d.Add("dt2", DATETIME.CTOD("2026-12-14"))
  PRINT "dt2="; TYPENAME(d("dt2"))
END SUB