' EXPECT: x= 4.5|y= 6|s=4.5
' Indice ANNIDATO su lista-di-liste: `a(i)(j)` con `DIM a AS ARRAY` popolato a liste
' (`a = {{...},{...}}`). Su C99Native il base `a(i)` era letto con la variante NUMERICA
' `gmb_list_get_or_nan` (double) e poi passato a `gmb_val_index` (che vuole un gmb_val_t):
' "passing 'gmb_double_t' to 'gmb_val_t'" → C non compilabile. IL/PCode/VM-C danno
' l'elemento annidato. Ora il base di una lista e' letto con `gmb_list_get` (val nudo).
SUB Main()
  DIM a AS ARRAY
  a = {{1.5, 2.5}, {3.5, 4.5}}
  PRINT "x="; a(1)(1)
  PRINT "y="; a(0)(0) + a(1)(1)
  DIM s AS STRING
  s = a(1)(1)
  PRINT "s="; s
END SUB
