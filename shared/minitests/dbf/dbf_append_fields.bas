' MiniTest DBF — APPEND FROM ... FIELDS: copia solo i campi elencati (per nome).
' Prima la clausola FIELDS non era nemmeno parsata (errore di sintassi). Sorgente
' (ID, A, B) e destinazione (ID, A, C): con FIELDS A si copia solo A; con FIELDS ID, A
' anche ID; C (mai elencato) resta vuoto.
' EXPECT: recs= 4|r1_a=AVAL|r1_id_len= 0|r1_c_len= 0|r2_a=A2|r3_id=K1|r3_a=AVAL|r4_id=K2|r4_a=A2
IMPORT DBF
IMPORT IO

TYPE TSrc
  ID AS STRING * 10
  A AS STRING * 10
  B AS STRING * 10
END TYPE

TYPE TDst
  ID AS STRING * 10
  A AS STRING * 10
  C AS STRING * 10
END TYPE

SUB Main()
    DIM ps AS STRING
    DIM pd AS STRING
    ps = "/tmp/gmb_mt_afsrc.dbf"
    pd = "/tmp/gmb_mt_afdst.dbf"
    KILL ps
    KILL pd
    DBF CREATE ps FROM TYPE TSrc
    DBF USE ps ALIAS S EXCLUSIVE NEW
    DBF APPEND RECORD {ID: "K1", A: "AVAL", B: "BVAL"}
    DBF APPEND RECORD {ID: "K2", A: "A2", B: "B2"}
    DBF CLOSE
    DBF CREATE pd FROM TYPE TDst
    DBF USE pd ALIAS D EXCLUSIVE NEW
    DBF APPEND FROM ps FIELDS A
    DBF APPEND FROM ps FIELDS ID, A
    PRINT "recs="; DBF.LASTREC()
    DBF GO TOP
    PRINT "r1_a="; A
    PRINT "r1_id_len="; LEN(ID)
    PRINT "r1_c_len="; LEN(C)
    DBF SKIP 1
    PRINT "r2_a="; A
    DBF SKIP 1
    PRINT "r3_id="; ID
    PRINT "r3_a="; A
    DBF SKIP 1
    PRINT "r4_id="; ID
    PRINT "r4_a="; A
    DBF CLOSE
    KILL ps
    KILL pd
END SUB
