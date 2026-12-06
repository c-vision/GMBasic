' MiniTest conversion: le conversioni IMPLICITE da floating troncano verso zero, come i
' cast C delle gambe native e il P-Code; CLNG/CINT espliciti restano half-to-even.
'
' Sonde:
'  - AFILL start (emesso con EmitInt32Arg -> Int32): 1.9 deve partire dall'indice 1,
'    non dal 2 che dava Convert.ToInt32 (half-to-even).
'  - DATESERIAL/TIMESERIAL/EOMONTH con argomenti Double VARIABILI: i letterali passati a
'    parametri dichiarati INTEGER vengono avvolti dal Linker in CINT esplicito (e
'    arrotondano), le variabili Double no. Mese 3.9 -> marzo, ora 1.9 -> 1,
'    EOMONTH +1.9 mesi -> fine febbraio.
'  - CLNG/CINT espliciti: 3.9 -> 4 (l'arrotondamento esplicito NON cambia).
'  - CBYTE(200.9) -> 200: il ramo Byte di IlConversion (clamp + conv.u1) è già
'    troncante; CBYTE è l'ingresso BASIC che lo attraversa, nessun Convert.ToByte.
' EXPECT: afill=0,9,9,9|ds=3|ts=1|eom=29|exp=4,4|cbyte=200
SUB Main()
  DIM a(3)
  a(0) = 0 : a(1) = 1 : a(2) = 2 : a(3) = 3
  DIM startF AS DOUBLE = 1.9
  AFILL a, 9, startF
  PRINT "afill=" + LTRIM(STR(a(0))) + "," + LTRIM(STR(a(1))) + "," + LTRIM(STR(a(2))) + "," + LTRIM(STR(a(3)))

  DIM monthF AS DOUBLE = 3.9
  PRINT "ds=" + LTRIM(STR(MONTH(DATESERIAL(2024, monthF, 1))))

  DIM hourF AS DOUBLE = 1.9
  PRINT "ts=" + LTRIM(STR(HOUR(TIMESERIAL(hourF, 0, 0))))

  DIM shiftF AS DOUBLE = 1.9
  PRINT "eom=" + LTRIM(STR(DAY(EOMONTH(DATESERIAL(2024, 1, 15), shiftF))))

  PRINT "exp=" + LTRIM(STR(CLNG(3.9))) + "," + LTRIM(STR(CINT(3.9)))
  PRINT "cbyte=" + LTRIM(STR(CBYTE(200.9)))
END SUB
