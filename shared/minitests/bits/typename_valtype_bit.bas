' EXPECT: vbo=L vbt=L|tbo=BIT tbt=BIT|velem=L|telem=BIT|done
'
' TYPENAME/VALTYPE di una variabile BIT/BOOLEAN e di un ELEMENTO di un array
' `AS BIT/BOOLEAN`. Su C99Native la variabile e l'elemento sono gmb_double_t:
' TYPENAME dava "DOUBLE", VALTYPE "N" (IL/PCode/VM-C: "BIT"/"L"). Fix in
' gmb_c99_emit.c con var_t.is_bit (scalare) e var_t.elem_bit (elemento di array).
SUB Main()
  DIM bo AS BOOLEAN
  DIM bt AS BIT
  bo = TRUE
  bt = FALSE
  PRINT "vbo="; VALTYPE(bo); " vbt="; VALTYPE(bt)
  PRINT "tbo="; TYPENAME(bo); " tbt="; TYPENAME(bt)
  DIM ab(2) AS BOOLEAN
  ab(0) = TRUE
  PRINT "velem="; VALTYPE(ab(0))
  PRINT "telem="; TYPENAME(ab(0))
  PRINT "done"
END SUB
