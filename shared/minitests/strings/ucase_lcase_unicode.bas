' MiniTest: UCASE/LCASE (alias di UPPER/LOWER) con lettere accentate UTF-8.
' Bug 2026-12-12: sulle gambe C (VM/C e C99Native) gmb_str_case era un toupper/tolower
' byte-per-byte (solo ASCII): UCASE("café") dava "CAFé" mentre IL (canone .NET
' ToUpperInvariant/ToLowerInvariant) dava "CAFÉ". Ora il runtime condiviso fa case folding
' UTF-8 consapevole (gmb_unicode_case.c, tabella generata da .NET). Copre Latin-1
' Supplement, Latin Extended-A, e verifica che simboli/ideogrammi restino invariati.
' EXPECT: uc1:CAFÉ|lc1:café|uc2:ÀÉÎÕÜ|lc2:àéîõü|mix:café|nop:123中|eq:-1
SUB Main()
  PRINT "uc1:"; UCASE("café")
  PRINT "lc1:"; LCASE("CAFÉ")
  PRINT "uc2:"; UCASE("àéîõü")
  PRINT "lc2:"; LCASE("ÀÉÎÕÜ")
  PRINT "mix:"; LCASE("Café")
  PRINT "nop:"; UCASE("123中")
  PRINT "eq:"; (UCASE("café") = "CAFÉ")
END SUB