' MiniTest: VAL con notazione scientifica — esponente riconosciuto anche SENZA segno.
' Bug 2026-12-12: IL/PCode (ConversionUtils.Val) richiedevano OBBLIGATORIAMENTE il segno
' dopo la E, quindi VAL("1.5e3") dava 1.5 invece di 1500; le gambe C (gmb_parse_num)
' e lo standard VB6 danno 1500. Canone: Enn, E+nn, E-nn tutte riconosciute; il resto
' del testo e' ignorato (prefisso), nessun numero valido = 0.
' EXPECT: plain: 123|frac:-12.5|e_unsigned: 1500|e_plus: 1500|e_minus: 0.0015|e_neg_unsigned:-250|garbage: 12|none: 0
SUB Main()
  PRINT "plain:"; VAL("123")
  PRINT "frac:"; VAL("  -12.5")
  PRINT "e_unsigned:"; VAL("1.5e3")
  PRINT "e_plus:"; VAL("1.5E+3")
  PRINT "e_minus:"; VAL("1.5E-3")
  PRINT "e_neg_unsigned:"; VAL("-2.5e2")
  PRINT "garbage:"; VAL("12abc")
  PRINT "none:"; VAL("abc")
END SUB