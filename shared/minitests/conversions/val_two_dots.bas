' MiniTest: VAL con DUE punti decimali. Il numero si chiude al SECONDO punto e il resto
' e' sporcizia ignorata ("1.2.3" -> 1.2), come gmb_parse_num delle gambe C. Bug
' 2026-12-13: ConversionUtils.Val (IL/PCode) assorbiva tutti i punti e il TryParse
' dell'intero tratto falliva -> 0, mentre C99Native/VM-C davano 1.2. Contratto usato
' anche da INPUT # (io/input_hash_num_prefix.bas).
' EXPECT: two_dots: 1.2|neg:-4.5|frac_tail: 12.34|int_tail: 7|e_then_dot: 1500
SUB Main()
  PRINT "two_dots:"; VAL("1.2.3")
  PRINT "neg:"; VAL("-4.5.6")
  PRINT "frac_tail:"; VAL("12.34.56")
  PRINT "int_tail:"; VAL("7.")
  PRINT "e_then_dot:"; VAL("1.5e3.4")
END SUB
