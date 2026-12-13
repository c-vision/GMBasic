' MiniTest: assegnazione diretta al RETURN-SLOT (nome della FUNCTION) con espressioni
' di FAMIGLIA diversa dal tipo dichiarato. Il return-slot NON deve essere promosso ad ANY
' (il local object boxato finiva in `ret` di un metodo int64 → valore spazzatura su IL).
' Canone BASIC: il bool numerico vale -1 (vero) / 0 (falso).
' `Dbl < Double` verifica un return-slot DOUBLE assegnato da un INTEGER.
' EXPECT: odd(5)=-1|odd(4)= 0|gt3(5)=-1|gt3(2)= 0|twice(3)= 6|dbl(4)= 4|gt(5)=-1|gt(2)= 0|done

FUNCTION Odd(n AS INTEGER) AS INTEGER
  Odd = (n MOD 2) <> 0
END FUNCTION

FUNCTION Gt3(n AS INTEGER) AS INTEGER
  Gt3 = n > 3
END FUNCTION

FUNCTION Twice(n AS INTEGER) AS INTEGER
  Twice = n * 2
END FUNCTION

FUNCTION Dbl(n AS INTEGER) AS DOUBLE
  Dbl = n
END FUNCTION

FUNCTION Gt(n AS INTEGER) AS DOUBLE
  Gt = n > 3
END FUNCTION

SUB Main
  PRINT "odd(5)="; Odd(5)
  PRINT "odd(4)="; Odd(4)
  PRINT "gt3(5)="; Gt3(5)
  PRINT "gt3(2)="; Gt3(2)
  PRINT "twice(3)="; Twice(3)
  PRINT "dbl(4)="; Dbl(4)
  PRINT "gt(5)="; Gt(5)
  PRINT "gt(2)="; Gt(2)
  PRINT "done"
END SUB