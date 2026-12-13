' MiniTest: GO FUNCTION ... INTO una variabile DIM **TIPIZZATA** (STRING e LONG).
'
' WHY (due regressioni vere, entrambe "silenziose" perche' l'output restava valido):
' 1) STRING — il costruttore del bytecode (Compiler.Assign.cs: CoerceStringValueExpr) applicava
'    la conversione `"" + <expr>` al RHS ALL'ASSEGNAZIONE. Con `GO FUNCTION ... INTO` il RHS non
'    e' un valore ma l'handle del future: la coercizione lo risolveva subito e lo slot stringa
'    finiva con 0 (`DIM R AS STRING : GO FUNCTION Greet(...) INTO R : PRINT R` stampava `R- 0`
'    su PCode e VM-C, con l'errore del callee mai propagato). Fix: nessuna coercizione quando il
'    RHS e' un GoFunctionExpr — l'handle si conserva e si risolve alla LETTURA (implicit await),
'    come su IL/C99.
' 2) IL — `InferType(GoFunctionExpr)` restituiva il segnaposto `FutureType` del Linker, ma in quel
'    backend la GO e' sincrona (EmitFunctionCall): la coercizione verso un target STRING vedeva
'    sorgente != StringType e chiamava EmitConvertToString(FutureType) →
'    NotSupportedIlDataTypeException ("tipo 'FutureType' non ancora mappato a un tipo CLR"),
'    quindi il PROGRAMMA NON COMPILAVA (rc=3). Fix: il tipo del valore e' il ReturnType
'    dichiarato del callee (IlProgramCompiler.TypeSystem.cs, InferGoFunctionValueType).
' 3) LONG — la stessa coercizione emessa (CLNG sul future) faceva andare la gamba VM-C in
'    segmentation fault (rc=139) e lasciava IL/PCode con 0.
' Con la coercizione anticipata il primo blocco stampa `R- 0` (o non compila su IL); con il
' numero si vede F = 0 al posto di 42. L'EXPECT e' quindi il discriminante: nessuna delle due
' regressioni puo' tornare "verde".
'
' EXPECT: R-HELLO-WORLD|F- 42
FUNCTION Greet(Who AS STRING) AS STRING
  SLEEP 5
  RETURN "HELLO-" + Who
END FUNCTION

FUNCTION DoubleIt(N AS LONG) AS LONG
  SLEEP 5
  RETURN N * 2
END FUNCTION

SUB Main()
  DIM R AS STRING
  DIM F AS LONG
  GO FUNCTION Greet("WORLD") INTO R
  GO FUNCTION DoubleIt(21) INTO F
  SLEEP 30
  PRINT "R-"; R
  PRINT "F-"; F
END SUB
