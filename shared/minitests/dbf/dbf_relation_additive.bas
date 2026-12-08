' MiniTest DBF — SET RELATION ... ADDITIVE (Clipper).
' Default: una nuova relazione SOSTITUISCE quelle uscenti dal padre (il figlio
' precedente non segue piu'). Con ADDITIVE le relazioni esistenti restano: piu' figli
' in relazione con lo stesso padre vengono riposizionati insieme.
' EXPECT: rel_c2=-1|stay_c1=c1b|sync_c2=c2a|rel_a=-1|c1a=c1a|c2a=c2a|c1b=c1b|c2b=c2b
IMPORT DBF
IMPORT IO

TYPE TPAR
  K AS STRING * 5
END TYPE

TYPE TCH1
  K1 AS STRING * 5
  D1 AS STRING * 10
END TYPE

TYPE TCH2
  K2 AS STRING * 5
  D2 AS STRING * 10
END TYPE

SUB Main()
    DIM pp AS STRING
    DIM p1 AS STRING
    DIM p2 AS STRING
    DIM i1 AS STRING
    DIM i2 AS STRING
    pp = "/tmp/gmb_mt_radd_p.dbf"
    p1 = "/tmp/gmb_mt_radd_c1.dbf"
    p2 = "/tmp/gmb_mt_radd_c2.dbf"
    i1 = "/tmp/gmb_mt_radd_c1.ntx"
    i2 = "/tmp/gmb_mt_radd_c2.ntx"
    KILL pp
    KILL p1
    KILL p2
    KILL i1
    KILL i2
    DBF CREATE p1 FROM TYPE TCH1
    DBF USE p1 ALIAS C1 EXCLUSIVE NEW
    DBF APPEND RECORD {K1: "A", D1: "c1a"}
    DBF APPEND RECORD {K1: "B", D1: "c1b"}
    DBF INDEX ON K1 TO i1
    DBF SET ORDER TO 1
    DBF CREATE p2 FROM TYPE TCH2
    DBF USE p2 ALIAS C2 EXCLUSIVE NEW
    DBF APPEND RECORD {K2: "A", D2: "c2a"}
    DBF APPEND RECORD {K2: "B", D2: "c2b"}
    DBF INDEX ON K2 TO i2
    DBF SET ORDER TO 1
    DBF CREATE pp FROM TYPE TPAR
    DBF USE pp ALIAS P EXCLUSIVE NEW
    DBF APPEND RECORD {K: "A"}
    DBF APPEND RECORD {K: "B"}

    ' --- DEFAULT: la seconda relazione sostituisce la prima (C1 non segue piu' il padre).
    ' Si porta C1 su c1b: se fosse ancora in relazione, GO TOP del padre lo riporta a c1a.
    DBF SELECT P
    DBF SET RELATION TO K INTO C1
    DBF SET RELATION TO K INTO C2
    DBF SELECT C1
    DBF GO TOP
    DBF SKIP 1
    DBF SELECT C2
    DBF GO BOTTOM
    DBF SELECT P
    PRINT "rel_c2="; (LEN(DBF.DBRELATION()) > 0)
    DBF GO TOP
    DBF SELECT C1
    PRINT "stay_c1="; D1
    DBF SELECT C2
    PRINT "sync_c2="; D2

    ' --- ADDITIVE: entrambe le relazioni restano attive e seguono il padre
    DBF SELECT P
    DBF SET RELATION TO K INTO C1
    DBF SET RELATION TO K INTO C2 ADDITIVE
    PRINT "rel_a="; (LEN(DBF.DBRELATION()) > 0)
    DBF GO TOP
    DBF SELECT C1
    PRINT "c1a="; D1
    DBF SELECT C2
    PRINT "c2a="; D2
    DBF SELECT P
    DBF SKIP 1
    DBF SELECT C1
    PRINT "c1b="; D1
    DBF SELECT C2
    PRINT "c2b="; D2
    DBF CLOSE DATABASES
    KILL pp
    KILL p1
    KILL p2
    KILL i1
    KILL i2
END SUB
