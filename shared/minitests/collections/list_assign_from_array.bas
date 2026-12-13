' MiniTest COLLECTIONS — LIST assegnata da un ARRAY nativo (array → lista).
' EXPECT: ls= 2 :pq|li= 3 : 10 , 30|ld= 2 : 2.5|tot= 60|dim= 2 :pq
'
' Difetto corretto (C99Native): `l = sa` (target LIST, RHS array nativo) emetteva
' `l = sa` grezzo → "assigning to 'gmb_list_t' from incompatible type 'gmb_string_t *'"
' (C non compilabile). IL/PCode/VM-C convertono l'array in lista: LEN(l)=LEN(sa),
' l(i)=sa(i). Riguarda anche `DIM l AS LIST OF T = sa` (inizializzatore DIM) e
' FOR EACH sulla lista.
SUB Main()
  DIM sa(1) AS STRING
  sa(0) = "p"
  sa(1) = "q"
  DIM l AS LIST OF STRING
  l = sa
  PRINT "ls="; LEN(l); ":"; l(0); l(1)
  DIM si(2) AS INTEGER
  si(0) = 10
  si(1) = 20
  si(2) = 30
  DIM li AS LIST OF INTEGER
  li = si
  PRINT "li="; LEN(li); ":"; li(0); ","; li(2)
  DIM sd(1) AS DOUBLE
  sd(0) = 1.5
  sd(1) = 2.5
  DIM ld AS LIST OF DOUBLE
  ld = sd
  PRINT "ld="; LEN(ld); ":"; ld(1)
  DIM tot AS DOUBLE
  FOR EACH v IN li
    tot = tot + v
  NEXT
  PRINT "tot="; tot
  DIM l2 AS LIST OF STRING = sa
  PRINT "dim="; LEN(l2); ":"; l2(0); l2(1)
END SUB
