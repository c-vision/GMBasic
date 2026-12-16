' Operatori di shift `<<` e `>>`: NON fanno parte del linguaggio GMBASIC (non esiste alcun
' TokenKind di shift; XOR/bitwise si scrivono `XOR`/`^^`, `BITAND`, `BITOR`, `BITXOR`). Prima
' il front-end C99Native li accettava in SILENZIO: `1 << 10` veniva lessato come `<` `<` e il
' secondo `<` diventava una variabile implicita col nome "<" (emessa come `_3C`), producendo C
' compilabile ma errato (`(1) < (_3C)`), senza alcun errore. Il front-end C# (IL/PCode/VM-C)
' rifiuta con "Expected an expression atom."; C99Native ora fa lo stesso (parità d'errore).
' EXPECT: COMPILE ERROR: carattere inatteso '<'
SUB Main()
  DIM x AS DOUBLE
  x = 1 << 10
  PRINT x
END SUB
