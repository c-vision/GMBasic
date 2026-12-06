' MiniTest DBF — MEMO LUNGO (30000 caratteri): APPEND RECORD, lettura completa, riapertura.
' Prima i buffer fissi (255 byte per cella CSV, 512/4096 nel LOOKUP) troncavano il valore:
' ora APPEND e LOOKUP passano dai valori dinamici del motore C.
' EXPECT: len_before= 30000|len_after= 30000|tail=xxxx|first=xxxx
IMPORT DBF
IMPORT IO

SUB Main()
    DIM big AS STRING
    DIM v AS STRING
    DIM chunk AS STRING
    ' Costruito per concatenazione: `STRING$` con IMPORT DBF viene risolto come nome di
    ' TIPO (collisione preesistente del linker), non come builtin.
    chunk = "xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx"
    big = ""
    FOR i = 1 TO 600
        big = big + chunk
    NEXT
    COPY "../../samples/Fixtures/Dbf/readonly/dbase3-memo/dbase_83.dbf" TO "/tmp/gmb_mt_bigmemo.dbf"
    COPY "../../samples/Fixtures/Dbf/readonly/dbase3-memo/dbase_83.dbt" TO "/tmp/gmb_mt_bigmemo.dbt"
    DBF USE "/tmp/gmb_mt_bigmemo.dbf" ALIAS M EXCLUSIVE NEW
    DBF APPEND RECORD {ID: 4242, DESC: big}
    PRINT "len_before="; LEN(DBF.LOOKUP("DESC", "4242", "ID", "M"))
    DBF CLOSE
    DBF USE "/tmp/gmb_mt_bigmemo.dbf" ALIAS M
    v = DBF.LOOKUP("DESC", "4242", "ID", "M")
    PRINT "len_after="; LEN(v)
    PRINT "tail="; RIGHT$(v, 4)
    PRINT "first="; LEFT$(v, 4)
    DBF CLOSE
    KILL "/tmp/gmb_mt_bigmemo.dbf"
    KILL "/tmp/gmb_mt_bigmemo.dbt"
END SUB
