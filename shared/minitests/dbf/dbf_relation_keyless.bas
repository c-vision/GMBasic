' MiniTest DBF — SET RELATION TO INTO <figlio> (chiave OMESSA, Clipper).
' Senza espressione di chiave si usa quella dell'indice CONTROLLANTE del figlio,
' valutata sui campi del padre. Il figlio segue GO TOP/SKIP del padre; `SET RELATION TO`
' senza nulla azzera la relazione e il figlio non si muove piu'.
' EXPECT: rel=-1|k_a=a-rec|k_b=b-rec|rel0= 0|stay=b-rec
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
    DIM pc AS STRING
    DIM idx AS STRING
    pp = "/tmp/gmb_mt_rmk_p.dbf"
    pc = "/tmp/gmb_mt_rmk_c.dbf"
    idx = "/tmp/gmb_mt_rmk_c.ntx"
    KILL pp
    KILL pc
    KILL idx
    DBF CREATE pc FROM TYPE TCH
    DBF USE pc ALIAS CH EXCLUSIVE NEW
    DBF APPEND RECORD {K: "A", D: "a-rec"}
    DBF APPEND RECORD {K: "B", D: "b-rec"}
    DBF INDEX ON K TO idx
    DBF SET ORDER TO 1
    DBF CREATE pp FROM TYPE TPAR
    DBF USE pp ALIAS P EXCLUSIVE NEW
    DBF APPEND RECORD {K: "A"}
    DBF APPEND RECORD {K: "B"}

    ' --- relazione SENZA chiave: si usa l'indice controllante del figlio
    DBF SELECT P
    DBF SET RELATION TO INTO CH
    PRINT "rel="; (LEN(DBF.DBRELATION()) > 0)
    DBF GO TOP
    DBF SELECT CH
    PRINT "k_a="; D
    DBF SELECT P
    DBF SKIP 1
    DBF SELECT CH
    PRINT "k_b="; D

    ' --- azzera: il figlio resta dov'e' quando il padre si muove
    DBF SELECT P
    DBF SET RELATION TO
    PRINT "rel0="; (LEN(DBF.DBRELATION()) > 0)
    DBF GO TOP
    DBF SELECT CH
    PRINT "stay="; D
    DBF CLOSE DATABASES
    KILL pp
    KILL pc
    KILL idx
END SUB
