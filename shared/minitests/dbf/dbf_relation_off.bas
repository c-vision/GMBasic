' MiniTest DBF — SET RELATION OFF INTO <figlio> (Clipper).
' Rimuove SOLO la relazione padre->figlio indicata: il figlio non segue piu' il padre,
' mentre le altre relazioni dello stesso padre restano attive.
' EXPECT: a1=c1a|a2=c2a|stay=c1b|f2=c2b|relp=-1
IMPORT DBF
IMPORT IO

TYPE TPAR
  K AS STRING * 5
END TYPE

TYPE TCH
  K AS STRING * 5
  D AS STRING * 10
END TYPE

SUB Main()
    DIM pp AS STRING
    DIM p1 AS STRING
    DIM p2 AS STRING
    DIM i1 AS STRING
    DIM i2 AS STRING
    pp = "/tmp/gmb_mt_roff_p.dbf"
    p1 = "/tmp/gmb_mt_roff_c1.dbf"
    p2 = "/tmp/gmb_mt_roff_c2.dbf"
    i1 = "/tmp/gmb_mt_roff_c1.ntx"
    i2 = "/tmp/gmb_mt_roff_c2.ntx"
    KILL pp
    KILL p1
    KILL p2
    KILL i1
    KILL i2
    DBF CREATE p1 FROM TYPE TCH
    DBF USE p1 ALIAS C1 EXCLUSIVE NEW
    DBF APPEND RECORD {K: "A", D: "c1a"}
    DBF APPEND RECORD {K: "B", D: "c1b"}
    DBF INDEX ON K TO i1
    DBF SET ORDER TO 1
    DBF CREATE p2 FROM TYPE TCH
    DBF USE p2 ALIAS C2 EXCLUSIVE NEW
    DBF APPEND RECORD {K: "A", D: "c2a"}
    DBF APPEND RECORD {K: "B", D: "c2b"}
    DBF INDEX ON K TO i2
    DBF SET ORDER TO 1
    DBF CREATE pp FROM TYPE TPAR
    DBF USE pp ALIAS P EXCLUSIVE NEW
    DBF APPEND RECORD {K: "A"}
    DBF APPEND RECORD {K: "B"}

    ' --- due figli in relazione con lo stesso padre (ADDITIVE)
    DBF SELECT P
    DBF SET RELATION TO K INTO C1
    DBF SET RELATION TO K INTO C2 ADDITIVE
    DBF GO TOP
    DBF SELECT C1
    PRINT "a1="; D
    DBF SELECT C2
    PRINT "a2="; D

    ' --- OFF per C1: lo portiamo su c1b e verifichiamo che NON segua il padre
    DBF SELECT C1
    DBF GO BOTTOM
    DBF SELECT P
    DBF SET RELATION OFF INTO C1
    DBF SKIP 1
    DBF SELECT C1
    PRINT "stay="; D
    DBF SELECT C2
    PRINT "f2="; D
    DBF SELECT P
    PRINT "relp="; (LEN(DBF.DBRELATION()) > 0)
    DBF CLOSE DATABASES
    KILL pp
    KILL p1
    KILL p2
    KILL i1
    KILL i2
END SUB
