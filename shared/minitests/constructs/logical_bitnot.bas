' MiniTest — operatore `!` (BITNOT) su booleani, interi e valori dinamici.
' `!` è BITWISE: BASIC rappresenta TRUE come -1, quindi !TRUE = 0 e !FALSE = -1;
' su un intero vale ~x (!5 = -6). Le variabili non tipate assegnate a .T./.F. hanno
' storage dinamico su IL: conv.i8 su un riferimento era InvalidProgram (`IF !t`).
' EXPECT: tF|fT|b= 0|n=-6|z=-1|a= 0|a2=-6
SUB Main()
    DIM t, f
    t = .T.
    f = .F.
    IF !t THEN PRINT "tT" ELSE PRINT "tF"
    IF !f THEN PRINT "fT" ELSE PRINT "fF"

    DIM b AS BIT
    b = TRUE
    PRINT "b="; !b

    DIM n AS LONG
    n = 5
    PRINT "n="; !n

    DIM z AS DOUBLE
    z = 0
    PRINT "z="; !z

    DIM a AS ANY
    a = TRUE
    PRINT "a="; !a
    a = 5
    PRINT "a2="; !a
END SUB
