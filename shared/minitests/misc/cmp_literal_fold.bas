' EXPECT: -1|-1|0|0|0|-1|-1|1|1|0|1|0
' Confronti fra COSTANTI letterali (`<>`, `<=`, `>=`, `=`) e NEGAZIONE unaria di un
' booleano/confronto. Due bug su IL:
'  1) ILOptim piegava la comparazione interna (es. FOeq(3.0,4.0) -> bool 0) e poi
'     l'esterna Eq(bool 0, int 0) risultava FALSA perche' ConstInt.Equals distingue
'     bool da int -> `3 <> 4` dava 0 invece di -1 (idem `<=`, `>=`).
'  2) `-(<booleano>)` negava il grezzo 0/1 invece del valore BASIC -1/0 -> -TRUE = -1
'     su IL (le altre gambe danno 1).
SUB Main()
  PRINT 3 <> 4
  PRINT 3 <= 4
  PRINT 3 >= 4
  PRINT 3 = 4
  PRINT 4 <> 4
  PRINT 4 <= 4
  PRINT 4 >= 4
  DIM b AS BOOLEAN
  DIM t AS BIT
  b = TRUE
  t = TRUE
  PRINT -(b)
  PRINT -(t)
  PRINT -(b = FALSE)
  PRINT -(3 <> 4)
  PRINT -(3 = 4)
END SUB
