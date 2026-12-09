' MiniTest DBF — SET NEAR / SET SOFTSEEK su SEEK fallito.
' Con SET NEAR ON (o SET SOFTSEEK ON), un SEEK senza match esatto posiziona sul record
' PIU' VICINO (chiave successiva) con FOUND()=.F. e EOF()=.F.; con NEAR OFF va a EOF.
' Prima EXACT ON disattivava il soft-seek e NEAR non aveva alcun effetto su SEEK
' (s4 identico a s3 su tutte le gambe).
' Record: 1="AB"(N=2), 2="ABC"(N=3), 3="B"(N=1); indice su K.
' EXPECT: s1= 1 /-1|s2= 1 /-1|s3= 4 / 0 /-1|s4= 1 / 0 / 0|s5= 2 /-1|s6= 4 / 0 /-1|s7= 1 / 0 / 0|s8= 4 / 0 /-1
IMPORT DBF
IMPORT IO

TYPE TK
    K AS STRING * 4
    N AS LONG
END TYPE

SUB Main()
    DIM p AS STRING
    DIM ik AS STRING
    p = "/tmp/gmb_mt_seeknear.dbf"
    ik = "/tmp/gmb_mt_seeknear.ntx"
    KILL p
    KILL ik
    DBF CREATE p FROM TYPE TK
    DBF USE p ALIAS D EXCLUSIVE NEW
    DBF APPEND RECORD {K: "AB", N: 2}
    DBF APPEND RECORD {K: "ABC", N: 3}
    DBF APPEND RECORD {K: "B", N: 1}
    DBF INDEX ON K TO ik
    DBF SET ORDER TO 1

    DBF SEEK "AB"
    PRINT "s1="; DBF.RECNO(); "/"; DBF.FOUND()
    ' EXACT OFF: "A" e' prefisso di "AB" -> trovato
    DBF SEEK "A"
    PRINT "s2="; DBF.RECNO(); "/"; DBF.FOUND()
    ' EXACT ON, NEAR OFF: nessun match -> EOF
    DBF SET EXACT ON
    DBF SEEK "A"
    PRINT "s3="; DBF.RECNO(); "/"; DBF.FOUND(); "/"; DBF.EOF()
    ' NEAR ON: record piu' vicino, FOUND falso, NON EOF
    DBF SET NEAR ON
    DBF SEEK "A"
    PRINT "s4="; DBF.RECNO(); "/"; DBF.FOUND(); "/"; DBF.EOF()
    DBF SEEK "ABC"
    PRINT "s5="; DBF.RECNO(); "/"; DBF.FOUND()
    ' NEAR OFF: oltre l'ultima chiave -> EOF
    DBF SET NEAR OFF
    DBF SET EXACT OFF
    DBF SEEK "ZZ"
    PRINT "s6="; DBF.RECNO(); "/"; DBF.FOUND(); "/"; DBF.EOF()
    ' SET SOFTSEEK ON e' un alias di NEAR (anche con EXACT ON)
    DBF SET EXACT ON
    DBF SET SOFTSEEK ON
    DBF SEEK "A"
    PRINT "s7="; DBF.RECNO(); "/"; DBF.FOUND(); "/"; DBF.EOF()
    DBF SET SOFTSEEK OFF
    DBF SEEK "A"
    PRINT "s8="; DBF.RECNO(); "/"; DBF.FOUND(); "/"; DBF.EOF()

    DBF CLOSE DATABASES
    KILL p
    KILL ik
END SUB
