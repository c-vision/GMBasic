' MiniTest — coercizione MISTA stringa/numero nelle espressioni (4 gambe).
'
' Canone (parità PCode/C99Native): in un'operazione aritmetica (`*`, `-`, `/`, `\`,
' `MOD`, `^`) o nell'unario `-` un operando STRINGA si PARSA a numero (stringa non
' numerica → 0); il `+` resta CONCATENAZIONE se almeno un operando è stringa. Il
' confronto `<`/`>`/`<=`/`>=` MISTO è NUMERICO con la stringa parsata (come `=`),
' mentre stringa contro stringa è ORDINALE.
'
' Prima di questo fix: IL dava garbage su `"5" * 2` (indirizzo reinterpretato) e
' InvalidProgram su `-"5"`; VM/C dava 0 su `"5" * 2`, 0 su `-"5"` e trattava
' `"10" < 9` come confronto di stringa (VERO); C99Native non compilava `-"5"`
' ("invalid argument type 'gmb_string_t' to unary expression").
' EXPECT: mul|sub|div|intdiv|mod|pow|neg|neg0|concat1|concat2|lt|gt|eq|ss
SUB Main()
  IF "5" * 2 = 10 THEN PRINT "mul"
  IF "10" - 3 = 7 THEN PRINT "sub"
  IF "10" / 4 = 2.5 THEN PRINT "div"
  IF "7" \ 2 = 3 THEN PRINT "intdiv"
  IF "7" MOD 2 = 1 THEN PRINT "mod"
  IF "2" ^ 3 = 8 THEN PRINT "pow"
  IF -"5" = -5 THEN PRINT "neg"
  IF -"xyz" = 0 THEN PRINT "neg0"
  IF "5" + 3 = "53" THEN PRINT "concat1"
  IF 3 + "5" = "35" THEN PRINT "concat2"
  IF "10" < 9 THEN PRINT "BAD-lt" ELSE PRINT "lt"
  IF "10" > 9 THEN PRINT "gt"
  IF "5" = 5 THEN PRINT "eq"
  IF "10" < "9" THEN PRINT "ss"
END SUB
