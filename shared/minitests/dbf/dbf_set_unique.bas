' MiniTest DBF — SET UNIQUE ON|OFF (Clipper).
' Con UNIQUE ON il successivo INDEX ON crea un indice UNIQUE: una sola voce per chiave
' (si indicizza il PRIMO record di ogni valore). Con UNIQUE OFF l'indice contiene tutte
' le voci, duplicati compresi. Il flag e' dell'area e si consuma alla creazione.
' EXPECT: u1=A|u1r= 1|u2=B|u2r= 3|u3=C|u3r= 4|uend=-1|n1=A|n1r= 1|n2=A|n2r= 2|n3=B|n3r= 3|n4=C|n4r= 4|n5=C|n5r= 5|nend=-1|sf=-1|sr= 1|sk=B
IMPORT DBF
IMPORT IO

TYPE TUni
  K AS STRING * 5
  V AS LONG
END TYPE

SUB Main()
    DIM p AS STRING
    DIM i1 AS STRING
    DIM i2 AS STRING
    DIM n AS LONG
    p = "/tmp/gmb_mt_setuniq.dbf"
    i1 = "/tmp/gmb_mt_setuniq_1.ntx"
    i2 = "/tmp/gmb_mt_setuniq_2.ntx"
    KILL p
    KILL i1
    KILL i2
    DBF CREATE p FROM TYPE TUni
    DBF USE p ALIAS U EXCLUSIVE NEW
    DBF APPEND RECORD {K: "A", V: 1}
    DBF APPEND RECORD {K: "A", V: 2}
    DBF APPEND RECORD {K: "B", V: 3}
    DBF APPEND RECORD {K: "C", V: 4}
    DBF APPEND RECORD {K: "C", V: 5}

    ' --- UNIQUE ON: una voce per chiave (A del rec 1, B del rec 3, C del rec 4)
    DBF SET UNIQUE ON
    DBF INDEX ON K TO i1
    DBF SET ORDER TO 1
    n = 0
    DBF GO TOP
    DO WHILE NOT DBF.EOF() AND n < 10
        n = n + 1
        IF n = 1 THEN
            PRINT "u1="; K
            PRINT "u1r="; DBF.RECNO()
        ELSEIF n = 2 THEN
            PRINT "u2="; K
            PRINT "u2r="; DBF.RECNO()
        ELSE
            PRINT "u3="; K
            PRINT "u3r="; DBF.RECNO()
        END IF
        DBF SKIP
    LOOP
    PRINT "uend="; DBF.EOF()

    ' --- UNIQUE OFF: tutte le voci, duplicati compresi
    DBF SET UNIQUE OFF
    DBF INDEX ON K TO i2
    DBF SET ORDER TO 2
    n = 0
    DBF GO TOP
    DO WHILE NOT DBF.EOF() AND n < 10
        n = n + 1
        IF n = 1 THEN
            PRINT "n1="; K
            PRINT "n1r="; DBF.RECNO()
        ELSEIF n = 2 THEN
            PRINT "n2="; K
            PRINT "n2r="; DBF.RECNO()
        ELSEIF n = 3 THEN
            PRINT "n3="; K
            PRINT "n3r="; DBF.RECNO()
        ELSEIF n = 4 THEN
            PRINT "n4="; K
            PRINT "n4r="; DBF.RECNO()
        ELSE
            PRINT "n5="; K
            PRINT "n5r="; DBF.RECNO()
        END IF
        DBF SKIP
    LOOP
    PRINT "nend="; DBF.EOF()

    ' --- SEEK sull'indice UNIQUE: A -> record 1; il SKIP successivo salta a B (rec 3)
    DBF SET ORDER TO 1
    DBF SEEK "A"
    PRINT "sf="; DBF.FOUND()
    PRINT "sr="; DBF.RECNO()
    DBF SKIP
    PRINT "sk="; K
    DBF CLOSE
    KILL p
    KILL i1
    KILL i2
END SUB
