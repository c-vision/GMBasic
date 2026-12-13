' MiniTest: GO FUNCTION ... INTO — il deref alla LETTURA vale per ogni consumatore?
'
' WHY. Il modello deciso per `GO FUNCTION ... INTO x` e' "handle nello slot, deref alla
' lettura" (implicit-await). go_function_into_typed.bas lo verifica SOLO con PRINT, che e'
' un consumatore a se' (puo' dereferenziare per conto suo). Qui il target viene consumato da
' quattro famiglie diverse, ognuna con una riga di output distinta:
'   1) CONCATENAZIONE  ("X-" + R)
'   2) ARITMETICA      (F * 2 + 1 = 85)
'   3) CONFRONTO       (R = "...", F > 41, LEN(R) = 11, F + LEN(R) = 53)
'   4) ARGOMENTO       (Pass("X-" + R) stringa, Bigger(F) numerica)
' Un consumatore che non dereferenzia vede l'handle (PCodeFutureValue), quindi la riga
' corrispondente cambia: ogni famiglia ha un EXPECT proprio, non c'e' una riga "sempre vera".
'
' FORME ESCLUSE (e perche'): `(GO FUNCTION f())` e `CSTR(GO FUNCTION f())` non sono
' esprimibili su C99Native (la forma espressione senza INTO e' un parse error), quindi il
' test non sarebbe a 4 gambe. `Pass(R)` — variabile STRING passata DIRETTAMENTE a un
' parametro STRING — e' escluso perche' su C99 e' rotto anche SENZA GO FUNCTION (probe:
' `R = "HELLO-WORLD" : Pass(R) : LEN(R)` da' 1 invece di 11 su C99 e 11 su IL/PCode/VM-C):
' difetto preesistente, non pertinente a questo test.
'
' EXPECT: C-X-HELLO-WORLD|A-OK|E-OK|G-OK|W-[X-HELLO-WORLD]|B-BIG|L-OK|M-OK
FUNCTION Greet(Who AS STRING) AS STRING
  SLEEP 5
  RETURN "HELLO-" + Who
END FUNCTION

FUNCTION DoubleIt(N AS LONG) AS LONG
  SLEEP 5
  RETURN N * 2
END FUNCTION

FUNCTION Pass(S AS STRING) AS STRING
  RETURN S
END FUNCTION

FUNCTION Bigger(N AS LONG) AS STRING
  IF N > 40 THEN
    RETURN "BIG"
  END IF
  RETURN "SMALL"
END FUNCTION

SUB Main()
  DIM R AS STRING
  DIM F AS LONG
  GO FUNCTION Greet("WORLD") INTO R
  GO FUNCTION DoubleIt(21) INTO F
  SLEEP 30

  ' 1) CONCATENAZIONE: il testo del target entra in un'altra espressione stringa.
  PRINT "C-"; "X-" + R

  ' 2) ARITMETICA: F deve valere 42, quindi 42 * 2 + 1 = 85.
  IF F * 2 + 1 = 85 THEN
    PRINT "A-OK"
  ELSE
    PRINT "A-BAD"
  END IF

  ' 3) CONFRONTO: stringa e numero.
  IF R = "HELLO-WORLD" THEN
    PRINT "E-OK"
  ELSE
    PRINT "E-BAD"
  END IF
  IF F > 41 THEN
    PRINT "G-OK"
  ELSE
    PRINT "G-BAD"
  END IF

  ' 4) ARGOMENTO: stringa (in un'espressione) e numerica, a due FUNCTION utente.
  PRINT "W-["; Pass("X-" + R); "]"
  PRINT "B-"; Bigger(F)

  ' 3-bis) CONFRONTO su un builtin che legge il target; 2-bis) aritmetica mista.
  IF LEN(R) = 11 THEN
    PRINT "L-OK"
  ELSE
    PRINT "L-BAD"
  END IF
  IF F + LEN(R) = 53 THEN
    PRINT "M-OK"
  ELSE
    PRINT "M-BAD"
  END IF
END SUB
