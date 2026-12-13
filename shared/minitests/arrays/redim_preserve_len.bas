' MiniTest ARRAYS — REDIM PRESERVE: LEN del contatore e inizializzazione 0 dei nuovi slot.
' EXPECT: f0= 4  ub= 3|f1= 6  a3= 30  a5= 0|g0= 4|g1= 6  b3= 40  b5= 0
'
' Difetti corretti:
'  - C99Native: `REDIM PRESERVE b(5)` su un array FISSO (`DIM b(3)`) ridimensionava il
'    buffer ma NON aggiornava il contatore `<nome>_count` letto da LEN: LEN(b) restava 4
'    invece di 6 (IL/PCode/VM-C davano 6).
'  - VM/C: dopo `DIM a() : REDIM a(3) : a(3)=30 : REDIM PRESERVE a(5)` il nuovo slot
'    era NIL (PRINT vuoto invece di 0) perche' il tipo numerico dell'array veniva dedotto
'    SOLO dall'elemento 0 (che era ancora NIL): ora si cerca il primo elemento NON-NIL.
SUB Main()
  DIM a() AS INTEGER
  REDIM a(3)
  a(3) = 30
  PRINT "f0="; LEN(a); " ub="; UBOUND(a)
  REDIM PRESERVE a(5)
  PRINT "f1="; LEN(a); " a3="; a(3); " a5="; a(5)
  DIM b(3) AS INTEGER
  b(3) = 40
  PRINT "g0="; LEN(b)
  REDIM PRESERVE b(5)
  PRINT "g1="; LEN(b); " b3="; b(3); " b5="; b(5)
END SUB
