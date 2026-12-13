' MiniTest — NIL assegnato a variabili NON dinamiche.
' Canone (IL/PCode/VM-C/C99): un dominio TIPIZZATO non ha un NIL proprio:
'  - numerico/BIT/DATE → 0 (`IS NIL` è sempre falso);
'  - STRING           → "";
'  - ANY              → resta NIL (dinamico: NIL è un valore legittimo).
' Prima PCode/VM-C conservavano il sentinella NIL in una variabile numerica:
' `b = NIL : b = 0` era falso solo su PCode/VM-C (vero su IL/C99).
' EXPECT: u= 0|dn= 0 |d0=-1|an= 0 |a0=-1|bc=-1 |bb=-1|s=[]|sn= 0|on=-1 |o0= 0|bt= 0
SUB Main()
    DIM n AS DOUBLE
    PRINT "u="; (n IS NIL)
    n = NIL
    PRINT "dn="; (n IS NIL); "|d0="; (n = 0)

    DIM a
    a = NIL
    PRINT "an="; (a IS NIL); "|a0="; (a = 0)

    DIM b, c
    b = NIL
    c = 0
    PRINT "bc="; (b = c); "|bb="; (b = b)

    DIM s AS STRING
    s = NIL
    PRINT "s=["; s; "]|sn="; (s IS NIL)

    DIM oa AS ANY
    oa = NIL
    PRINT "on="; (oa IS NIL); "|o0="; (oa = 0)

    DIM bt AS BIT
    bt = NIL
    PRINT "bt="; bt
END SUB
