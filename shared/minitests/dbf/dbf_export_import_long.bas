' MiniTest DBF — EXPORT/IMPORT CSV e JSON senza tetti: memo oltre i 511 byte.
' Prima ogni cella era copiata in char[512]: l'export troncava il MEMO e l'import
' perdeva la coda (round-trip non fedele). Fixture dbase_83.dbf (ID + DESC memo):
' COPY STRUCTURE crea una tabella vuota, si aggiunge un memo di 3005 caratteri che
' termina con "ZZEND", si esporta, si reimporta in un'altra tabella vuota e si
' rilegge il valore per intero.
' EXPECT: csv_len_ok=-1|csv_tail_ok=-1|json_tail_ok=-1|imp_len= 3005|imp_tail=ZZEND|imp_id=-1
IMPORT DBF
IMPORT IO

SUB Main()
    DIM big AS STRING
    DIM chunk AS STRING
    DIM t AS STRING
    DIM v AS STRING
    chunk = "xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx"
    big = ""
    FOR i = 1 TO 60
        big = big + chunk
    NEXT
    big = big + "ZZEND"
    COPY "../../samples/Fixtures/Dbf/readonly/dbase3-memo/dbase_83.dbf" TO "/tmp/gmb_mt_exil_src.dbf"
    COPY "../../samples/Fixtures/Dbf/readonly/dbase3-memo/dbase_83.dbt" TO "/tmp/gmb_mt_exil_src.dbt"
    KILL "/tmp/gmb_mt_exil.dbf"
    KILL "/tmp/gmb_mt_exil.dbt"
    KILL "/tmp/gmb_mt_exil2.dbf"
    KILL "/tmp/gmb_mt_exil2.dbt"
    KILL "/tmp/gmb_mt_exil.csv"
    KILL "/tmp/gmb_mt_exil.json"
    DBF USE "/tmp/gmb_mt_exil_src.dbf" ALIAS S EXCLUSIVE NEW
    DBF COPY STRUCTURE TO "/tmp/gmb_mt_exil.dbf"
    DBF COPY STRUCTURE TO "/tmp/gmb_mt_exil2.dbf"
    DBF CLOSE
    DBF USE "/tmp/gmb_mt_exil.dbf" ALIAS E EXCLUSIVE NEW
    DBF APPEND RECORD {ID: 4242, DESC: big}
    DBF EXPORT TO "/tmp/gmb_mt_exil.csv" AS CSV
    DBF EXPORT TO "/tmp/gmb_mt_exil.json" AS JSON
    DBF CLOSE
    t = IO.READFILE("/tmp/gmb_mt_exil.csv")
    PRINT "csv_len_ok="; (LEN(t) > 3000)
    PRINT "csv_tail_ok="; (INSTR(t, "ZZEND") > 0)
    t = IO.READFILE("/tmp/gmb_mt_exil.json")
    PRINT "json_tail_ok="; (INSTR(t, "ZZEND") > 0)
    DBF USE "/tmp/gmb_mt_exil2.dbf" ALIAS D EXCLUSIVE NEW
    DBF IMPORT D FROM "/tmp/gmb_mt_exil.csv" AS CSV
    DBF GO TOP
    v = DESC
    PRINT "imp_len="; LEN(v)
    PRINT "imp_tail="; RIGHT$(v, 5)
    PRINT "imp_id="; (ID = 4242)
    DBF CLOSE
    KILL "/tmp/gmb_mt_exil_src.dbf"
    KILL "/tmp/gmb_mt_exil_src.dbt"
    KILL "/tmp/gmb_mt_exil.dbf"
    KILL "/tmp/gmb_mt_exil.dbt"
    KILL "/tmp/gmb_mt_exil2.dbf"
    KILL "/tmp/gmb_mt_exil2.dbt"
    KILL "/tmp/gmb_mt_exil.csv"
    KILL "/tmp/gmb_mt_exil.json"
END SUB
