' MiniTest DBF — COPY TO ... FIELDS: lo schema di uscita contiene SOLO i campi elencati,
' nell'ordine dato; i valori si copiano per nome e i MEMO per contenuto.
' Prima la clausola FIELDS non era nemmeno parsata (errore di sintassi).
' EXPECT: recs= 2|f1=A|f2=ID|f3=[]|r1_a=AVAL|r1_id=K1|r2_a=A2|r2_id=K2|mrecs_ok=-1|mf1=DESC|memo_ok=-1
IMPORT DBF
IMPORT IO

TYPE T3
  ID AS STRING * 10
  A AS STRING * 10
  B AS STRING * 10
END TYPE

SUB Main()
    DIM ps AS STRING
    DIM pd AS STRING
    ps = "/tmp/gmb_mt_cfsrc.dbf"
    pd = "/tmp/gmb_mt_cfdst.dbf"
    KILL ps
    KILL pd
    DBF CREATE ps FROM TYPE T3
    DBF USE ps ALIAS S EXCLUSIVE NEW
    DBF APPEND RECORD {ID: "K1", A: "AVAL", B: "BVAL"}
    DBF APPEND RECORD {ID: "K2", A: "A2", B: "B2"}
    DBF COPY TO pd FIELDS A, ID
    DBF CLOSE
    DBF USE pd ALIAS D EXCLUSIVE NEW
    PRINT "recs="; DBF.LASTREC()
    PRINT "f1="; DBF.FIELDNAME(1)
    PRINT "f2="; DBF.FIELDNAME(2)
    PRINT "f3=["; DBF.FIELDNAME(3); "]"
    DBF GO TOP
    PRINT "r1_a="; A
    PRINT "r1_id="; ID
    DBF SKIP 1
    PRINT "r2_a="; A
    PRINT "r2_id="; ID
    DBF CLOSE
    ' --- proiezione di un campo MEMO (contenuto ricopiato, non il puntatore) ---
    COPY "../../samples/Fixtures/Dbf/readonly/dbase3-memo/dbase_83.dbf" TO "/tmp/gmb_mt_cfm.dbf"
    COPY "../../samples/Fixtures/Dbf/readonly/dbase3-memo/dbase_83.dbt" TO "/tmp/gmb_mt_cfm.dbt"
    KILL "/tmp/gmb_mt_cfm2.dbf"
    KILL "/tmp/gmb_mt_cfm2.dbt"
    DIM srec AS INTEGER
    DIM slen AS INTEGER
    DBF USE "/tmp/gmb_mt_cfm.dbf" ALIAS M EXCLUSIVE NEW
    srec = DBF.LASTREC()
    DBF GO TOP
    slen = LEN(DESC)
    DBF COPY TO "/tmp/gmb_mt_cfm2.dbf" FIELDS DESC
    DBF CLOSE
    DBF USE "/tmp/gmb_mt_cfm2.dbf" ALIAS N EXCLUSIVE NEW
    PRINT "mrecs_ok="; (DBF.LASTREC() = srec)
    PRINT "mf1="; DBF.FIELDNAME(1)
    DBF GO TOP
    PRINT "memo_ok="; (LEN(DESC) = slen)
    DBF CLOSE
    KILL ps
    KILL pd
    KILL "/tmp/gmb_mt_cfm.dbf"
    KILL "/tmp/gmb_mt_cfm.dbt"
    KILL "/tmp/gmb_mt_cfm2.dbf"
    KILL "/tmp/gmb_mt_cfm2.dbt"
END SUB
