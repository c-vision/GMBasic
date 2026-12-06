' MiniTest DBF — Visual FoxPro 0x31 REALE (upstream DbfDataReader, MIT): 77 prodotti,
' header con backlink 263 byte, PRODUCTID tipo I con flag autoincrement (0x0C, next 78).
' L'APPEND ignora il valore fornito e scrive il contatore; il next persiste dopo la riapertura.
' EXPECT: lastrec= 77|id1_ok=-1|idlast_ok=-1|new_id_ok=-1|new_name=TestAuto|second_id_ok=-1|copy_first_ok=-1|copy_last_ok=-1|copy_next_ok=-1
IMPORT DBF
IMPORT IO

SUB Main()
    COPY "../../samples/Fixtures/Dbf/readonly/vfp/dbase_31.dbf" TO "/tmp/gmb_mt_vfp31.dbf"
    DBF USE "/tmp/gmb_mt_vfp31.dbf" ALIAS P EXCLUSIVE NEW
    PRINT "lastrec="; DBF.LASTREC()
    DBF GO TOP
    PRINT "id1_ok="; (PRODUCTID = 1)
    DBF GO 77
    PRINT "idlast_ok="; (PRODUCTID = 77)
    DBF APPEND RECORD {PRODUCTID: 999, PRODUCTNAM: "TestAuto"}
    DBF GO 78
    PRINT "new_id_ok="; (PRODUCTID = 78)
    PRINT "new_name="; PRODUCTNAM
    DBF CLOSE
    DBF USE "/tmp/gmb_mt_vfp31.dbf" ALIAS P
    DBF APPEND RECORD {PRODUCTNAM: "Second"}
    DBF GO 79
    PRINT "second_id_ok="; (PRODUCTID = 79)
    ' COPY TO: i record conservano l'ID originale e il contatore autoincrement.
    DBF COPY TO "/tmp/gmb_mt_vfp31_copy.dbf"
    DBF CLOSE
    DBF USE "/tmp/gmb_mt_vfp31_copy.dbf" ALIAS C
    DBF GO TOP
    PRINT "copy_first_ok="; (PRODUCTID = 1)
    DBF GO 79
    PRINT "copy_last_ok="; (PRODUCTID = 79)
    DBF APPEND RECORD {PRODUCTNAM: "CopyNext"}
    DBF GO 80
    PRINT "copy_next_ok="; (PRODUCTID = 80)
    DBF CLOSE
    KILL "/tmp/gmb_mt_vfp31.dbf"
    KILL "/tmp/gmb_mt_vfp31_copy.dbf"
END SUB
