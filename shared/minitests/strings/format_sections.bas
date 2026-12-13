' MiniTest: FORMAT con SEZIONI ';' (custom numeric .NET: positiva;negativa;zero).
' Canone = .NET ToString(format) (verificato con un programma C# di riferimento).
' Bug 2026-12-12 (probe 4 gambe):
'   - IL/PCode: IsBooleanFormat(format) = format.Contains(';') mandava OGNI formato a
'     sezioni nel ramo BOOLEANO, che restituiva il testo della sezione così com'è
'     (FORMAT(1234.5,"#,##0.00;(#,##0.00)") -> "#,##0.00").
'   - VM/C e C99Native: la sezione NEGATIVA riceveva il valore negativo e l'auto-minus
'     produceva un '-' in più (FORMAT(-1234.5,"#,##0.00;(#,##0.00)") -> "-(1,234.50)"
'     invece di "(1,234.50)"; con sezione testuale "\"neg\"" -> "-neg").
' .NET: la sezione negativa si applica al valore ASSOLUTO (il '-' NON è automatico),
' la 3ª sezione vale per lo ZERO, una sola sezione mantiene il '-' automatico.
' EXPECT: a_pos:1,234.50|a_neg:(1,234.50)|b_zero2:0.00|c_zero3:ZERO|d_negtext:neg|e_negnoSign:1234.50|f_negparen:(1234.50)|g_usd_neg:($1,234.50)|h_pct_pos:12.3%|i_pct_neg:-12.3%|j_three_neg:(1,234.50)|k_one_neg:-1,234.50|l_minus_lit:-1234.50|m_pos_used_paren:-(1,234.50)
IMPORT STRINGS
SUB Main()
  PRINT "a_pos:"; FORMAT(1234.5, "#,##0.00;(#,##0.00)")
  PRINT "a_neg:"; FORMAT(-1234.5, "#,##0.00;(#,##0.00)")
  PRINT "b_zero2:"; FORMAT(0, "#,##0.00;(#,##0.00)")
  PRINT "c_zero3:"; FORMAT(0, "#,##0.00;(#,##0.00);ZERO")
  PRINT "d_negtext:"; FORMAT(-1234.5, "#,##0.00;" + CHR(34) + "neg" + CHR(34))
  PRINT "e_negnoSign:"; FORMAT(-1234.5, "0.00;0.00")
  PRINT "f_negparen:"; FORMAT(-1234.5, "0.00;(0.00)")
  PRINT "g_usd_neg:"; FORMAT(-1234.5, "$#,##0.00;($#,##0.00)")
  PRINT "h_pct_pos:"; FORMAT(0.1234, "0.0%;-0.0%")
  PRINT "i_pct_neg:"; FORMAT(-0.1234, "0.0%;-0.0%")
  PRINT "j_three_neg:"; FORMAT(-1234.5, "#,##0.00;(#,##0.00);ZERO")
  PRINT "k_one_neg:"; FORMAT(-1234.5, "#,##0.00")
  PRINT "l_minus_lit:"; FORMAT(-1234.5, "0.00;-0.00")
  PRINT "m_pos_used_paren:"; FORMAT(-1234.5, "(#,##0.00)")
END SUB
