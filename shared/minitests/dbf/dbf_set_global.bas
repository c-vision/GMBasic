' MiniTest DBF — SET DELETED / SET UNIQUE sono impostazioni GLOBALI di sessione (Clipper).
' Impostate su UNA area valgono per TUTTE le aree (anche quelle aperte dopo): la navigazione
' di un'altra area deve nascondere i cancellati, e un INDEX ON creato su un'altra area deve
' rispettare SET UNIQUE.
' EXPECT: a_del= 2|b_del= 2|b_off= 3|u_on= 2|u_off= 3
IMPORT DBF
IMPORT IO

TYPE TG
  K AS STRING * 5
END TYPE

FUNCTION CountRows() AS LONG
    DIM c AS LONG
    c = 0
    DBF GO TOP
    DO WHILE NOT DBF.EOF()
        c = c + 1
        DBF SKIP
    LOOP
    RETURN c
END FUNCTION

SUB Main()
    DIM pa AS STRING
    DIM pb AS STRING
    DIM n AS LONG
    pa = "/tmp/gmb_mt_global_a.dbf"
    pb = "/tmp/gmb_mt_global_b.dbf"
    KILL pa
    KILL pb
    KILL "/tmp/gmb_mt_global_u1.ntx"
    KILL "/tmp/gmb_mt_global_u2.ntx"
    DBF CREATE pa FROM TYPE TG
    DBF USE pa ALIAS AA EXCLUSIVE NEW
    DBF APPEND RECORD {K: "A"}
    DBF APPEND RECORD {K: "A"}
    DBF APPEND RECORD {K: "B"}
    DBF GO 2
    DBF DELETE
    DBF CREATE pb FROM TYPE TG
    DBF USE pb ALIAS BB EXCLUSIVE NEW
    DBF APPEND RECORD {K: "A"}
    DBF APPEND RECORD {K: "A"}
    DBF APPEND RECORD {K: "B"}
    DBF GO 2
    DBF DELETE

    ' --- SET DELETED ON su AA: deve valere anche su BB
    DBF SELECT AA
    DBF SET DELETED ON
    n = CountRows()
    PRINT "a_del="; n
    DBF SELECT BB
    n = CountRows()
    PRINT "b_del="; n
    ' --- OFF globale: BB torna a vedere il cancellato
    DBF SELECT AA
    DBF SET DELETED OFF
    DBF SELECT BB
    n = CountRows()
    PRINT "b_off="; n

    ' --- SET UNIQUE ON globale: indice creato su BB con una voce per chiave (2)
    DBF SET UNIQUE ON
    DBF INDEX ON K TO "/tmp/gmb_mt_global_u1.ntx"
    n = CountRows()
    PRINT "u_on="; n
    ' --- OFF: l'indice successivo ha tutte le voci (A,A,B = 3)
    DBF SET UNIQUE OFF
    DBF INDEX ON K TO "/tmp/gmb_mt_global_u2.ntx"
    DBF SET ORDER TO 2
    n = CountRows()
    PRINT "u_off="; n
    DBF CLOSE DATABASES
    KILL pa
    KILL pb
    KILL "/tmp/gmb_mt_global_u1.ntx"
    KILL "/tmp/gmb_mt_global_u2.ntx"
END SUB
