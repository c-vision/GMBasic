' TAG: none
' EXPECT: plus=01/12/2026 00:00:00|plus-tn=DATETIME|sym=01/12/2026 00:00:00|sym-tn=DATETIME|minus=29/11/2026 00:00:00|minus-tn=DATETIME|num-minus=-46346|num-minus-tn=DOUBLE|days= 10|days-tn=DOUBLE|days-minus1= 9|mul= 92712
IMPORT DATETIME
SUB Main()
    ' Aritmetica della DATA — canone §3.1.2 di `Canone-SELECT-MATCH-IS.md`.
    '   data + numero → DATA      numero + data → DATA (simmetrico)
    '   data - numero → DATA      numero - data → NUMERO (seriale)
    '   data - data   → NUMERO in giorni
    ' Parità IL / PCodeVM / VM-C / C99Native su valore E KIND (TYPENAME).
    ' Prima: `numero + data` crashava su IL (InvalidProgramException), `data - numero`
    ' dava un numero nudo su PCode/VM-C, `numero + data` un numero su C99 e `data - data`
    ' un TimeSpan (PRINT "10.00:00:00") su IL.
    DIM d AS DATE
    d = CTOD("30/11/2026")
    DIM d2 AS DATE
    d2 = CTOD("20/11/2026")

    PRINT "plus="; d + 1
    PRINT "plus-tn="; TYPENAME(d + 1)

    PRINT "sym="; 1 + d
    PRINT "sym-tn="; TYPENAME(1 + d)

    PRINT "minus="; d - 1
    PRINT "minus-tn="; TYPENAME(d - 1)

    PRINT "num-minus="; 10 - d
    PRINT "num-minus-tn="; TYPENAME(10 - d)

    PRINT "days="; STR(d - d2)
    PRINT "days-tn="; TYPENAME(d - d2)
    PRINT "days-minus1="; STR((d - d2) - 1)

    ' La moltiplicazione resta NUMERICA (seriale × fattore): non è un caso data.
    PRINT "mul="; d * 2
END SUB
