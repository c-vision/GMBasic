' MiniTest COLLECTIONS — copia di una LIST (`l2 = l` / `DIM l2 AS LIST = l`).
' EXPECT: a= 2 :pq|b= 2 :xy
'
' Difetto corretto (C99Native): `l2 = l` copiava la struct gmb_list_t per valore, ma
' NON propagava `elem_str` dal sorgente al target: se `l` era una lista di STRINGHE
' (es. da array di stringhe), `l2(i)` veniva letto come double → NaN (IL/PCode/VM-C
' stampano "p"/"q"). Inoltre la copia condivideva il buffer `items` (use-after-free se
' poi `l` cresceva con Add): ora la copia e' gmb_list_deep_copy (storage nuovo).
SUB Main()
  DIM sa(1) AS STRING
  sa(0) = "p"
  sa(1) = "q"
  DIM l AS LIST
  l = sa
  DIM l2 AS LIST
  l2 = l
  PRINT "a="; LEN(l2); ":"; l2(0); l2(1)
  DIM n AS LIST OF STRING
  n.Add("x")
  n.Add("y")
  DIM n2 AS LIST OF STRING = n
  PRINT "b="; LEN(n2); ":"; n2(0); n2(1)
END SUB
