' MiniTest: FORMAT con segno negativo — il '-' va DAVANTI ai letterali della maschera.
' Bug 2026-12-12: IL/PCode mettevano il segno dentro la parte numerica
' (FORMAT(-1234.5,"$#,##0.00") -> "$-1,234.50" invece di "-$1,234.50"), e il '+' iniziale
' della maschera veniva raddoppiato ("++1,234.50"). Canone: .NET / VM/C / C99Native.
' EXPECT: a:1,234.50|b:-$1,234.50|c:-USD 1,234.50|d:-(1,234.50)|e:+1,234.50|f:-+1,234.50|g:+0.00|h:01234|i:-005|j:-25.00%|k:50.0%|l:--1,234.50
SUB Main()
  PRINT "a:"; FORMAT(1234.5, "#,##0.00")
  PRINT "b:"; FORMAT(-1234.5, "$#,##0.00")
  PRINT "c:"; FORMAT(-1234.5, "USD #,##0.00")
  PRINT "d:"; FORMAT(-1234.5, "(#,##0.00)")
  PRINT "e:"; FORMAT(1234.5, "+#,##0.00")
  PRINT "f:"; FORMAT(-1234.5, "+#,##0.00")
  PRINT "g:"; FORMAT(0, "+#,##0.00")
  PRINT "h:"; FORMAT(1234, "00000")
  PRINT "i:"; FORMAT(-5, "000")
  PRINT "j:"; FORMAT(-0.25, "0.00%")
  PRINT "k:"; FORMAT(0.5, "0.0%")
  PRINT "l:"; FORMAT(-1234.5, "-#,##0.00")
END SUB
