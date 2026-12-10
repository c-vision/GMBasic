' MiniTest: CRYPTOGRAPHY.CTEQ — confronto a tempo costante fra DUE stringhe.
' La lunghezza non e' un parametro: e' quella delle stringhe (variante `_str` del
' pacchetto, `ofx_crypto_timing_safe_equal_str`). Due stringhe di lunghezza diversa
' non sono mai uguali. Prima la DECLARE puntava alla funzione C a TRE argomenti:
' il `len` restava un registro casuale (UB) e su wasm il link falliva per arieta'.
' EXPECT: eq: ok|neq: ok|difflen: ok|empty: ok|one: ok
REQUIRE "crypto"
IMPORT CRYPTOGRAPHY
SUB Main()
  IF CRYPTOGRAPHY.CTEQ("abcdef", "abcdef") THEN PRINT "eq: ok" ELSE PRINT "eq: fail"
  IF NOT CRYPTOGRAPHY.CTEQ("abcdef", "abcdeg") THEN PRINT "neq: ok" ELSE PRINT "neq: fail"
  IF NOT CRYPTOGRAPHY.CTEQ("abc", "abcd") THEN PRINT "difflen: ok" ELSE PRINT "difflen: fail"
  IF CRYPTOGRAPHY.CTEQ("", "") THEN PRINT "empty: ok" ELSE PRINT "empty: fail"
  IF NOT CRYPTOGRAPHY.CTEQ("a", "") THEN PRINT "one: ok" ELSE PRINT "one: fail"
END SUB
