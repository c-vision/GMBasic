' EXPECT: STRING|DOUBLE|DOUBLE|DOUBLE|DOUBLE|STRING
SUB Main()
  PRINT TYPENAME("abc")
  PRINT TYPENAME(42)
  PRINT TYPENAME(3.5)
  ' Variabile IMPLICITA (variante): il numero è DOUBLE come le altre gambe
  ' (prima l'IL, statico, rispondeva LONG per il risultato di LEN/INSTR).
  Q = LEN("ab")
  PRINT TYPENAME(Q)
  Q = INSTR("abc", "b")
  PRINT TYPENAME(Q)
  Q = CHR(65)
  PRINT TYPENAME(Q)
END SUB
