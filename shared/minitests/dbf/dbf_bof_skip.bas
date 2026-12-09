' MiniTest DBF — BOF()/EOF() e SKIP oltre i limiti.
' GO 99 (fuori range) non muove il cursore; GO 0 va in cima; da BOTTOM, SKIP 1 va a EOF;
' SKIP -5 da li' porta il cursore a 0 (prima del primo record) con BOF() VERO.
' Prima su PCode BOF() senza argomenti tornava sempre 0 (falso) mentre C99/IL/VM-C
' davano vero (il cursore e' a record 0).
' EXPECT: g= 3 / 0 / 0|s= 4 /-1 / 0|z= 1 / 0 / 0|e= 4 /-1 / 0|b= 0 / 0 /-1
IMPORT DBF
IMPORT IO

TYPE TG
    N AS LONG
END TYPE

SUB Main()
    DIM p AS STRING
    p = "/tmp/gmb_p_goto2.dbf"
    KILL p
    DBF CREATE p FROM TYPE TG
    DBF USE p ALIAS D EXCLUSIVE NEW
    DBF APPEND RECORD {N: 1}
    DBF APPEND RECORD {N: 2}
    DBF APPEND RECORD {N: 3}
    DBF GO 99
    PRINT "g="; DBF.RECNO(); "/"; DBF.EOF(); "/"; DBF.BOF()
    DBF SKIP 1
    PRINT "s="; DBF.RECNO(); "/"; DBF.EOF(); "/"; DBF.BOF()
    DBF GO TOP
    DBF GO 0
    PRINT "z="; DBF.RECNO(); "/"; DBF.EOF(); "/"; DBF.BOF()
    DBF GO BOTTOM
    DBF SKIP 1
    PRINT "e="; DBF.RECNO(); "/"; DBF.EOF(); "/"; DBF.BOF()
    DBF SKIP -5
    PRINT "b="; DBF.RECNO(); "/"; DBF.EOF(); "/"; DBF.BOF()
    DBF CLOSE DATABASES
    KILL p
END SUB
