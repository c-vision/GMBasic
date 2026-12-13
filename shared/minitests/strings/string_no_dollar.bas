' MiniTest STRINGS — `STRING(n, ch)` SENZA `$`: alias di `STRING$(n, ch)`, parità 4 gambe.
'
' Il linker managed (`Linker.Rewrites.cs`) riscrive a `STRINGS.DUP` SIA `STRING$(n, ch)` SIA
' `STRING(n, ch)` (la forma senza `$` è un alias accettato). Il C99Native gestiva per nome
' solo `STRING$`, quindi `STRING(3, "z")` moriva con "funzione o subroutine 'STRING' non
' definita" mentre IL/PCode/VM-C stampavano "zzz". Ora anche il C99Native accetta l'alias
' (nome + type-inference): stesso dispatch `gmb_dup_str`/`gmb_dup_cp`.
'
' EXPECT: a=[zzz]|b=[aaa]|c=[AAA]|d=[]|e=[]|f=[aaa]|g=[xxYY]|done
IMPORT STRINGS

SUB Main()
  ' (a) stringa di un carattere
  PRINT "a=["; STRING(3, "z"); "]"
  ' (b) stringa multi-carattere: si usa il PRIMO carattere (semantica DUP)
  PRINT "b=["; STRING(3, "ab"); "]"
  ' (c) codice numerico: n copie di CHR(codice)
  PRINT "c=["; STRING(3, 65); "]"
  ' (d) zero copie
  PRINT "d=["; STRING(0, "z"); "]"
  ' (e) conteggio negativo → stringa vuota (nessun errore)
  PRINT "e=["; STRING(-2, "z"); "]"
  ' (f) codice in una VARIABILE numerica
  DIM code AS INTEGER
  code = 97
  PRINT "f=["; STRING(3, code); "]"
  ' (g) in un'ESPRESSIONE STRINGA (verifica la type-inference TY_STR del C99Native)
  DIM s AS STRING
  s = STRING(2, "x") + STRING(2, 89)
  PRINT "g=["; s; "]"
  PRINT "done"
END SUB
