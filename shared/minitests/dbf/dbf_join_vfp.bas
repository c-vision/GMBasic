' MiniTest DBF — JOIN WITH su Visual FoxPro 0x42 (Varchar/Varbinary/Blob + NULL).
' Due COPIE della fixture readonly/vfp-varchar/vfp_42.dbf/.fpt, self-join su ID = ID:
' 2 record. Il risultato deve avere i campi visibili (senza _NullFlags), i duplicati
' rinominati (ID1/VC1/VN1/QV1/BL1), i V/Q con il byte di lunghezza ricostruito, il
' NULL di VN riproiettato sul bit e il blob W copiato nel nuovo .fpt.
' EXPECT: join= 2|f5=ID1|f6=VC1|f7=VN1|f8=QV1|f9=BL1|id= 50|vc=hello|vn_nil=-1|qv=abc|bl=BLB1|id1= 50|vc1=hello|vn1_nil=-1|qv1=abc|bl1=BLB1|id2= 51|vc2_len= 20|vn2=world|vn2_nil= 0|qv2=ABCDEFGHIJKL|bl2_len= 0
IMPORT DBF
IMPORT IO

SUB Main()
    COPY "../../samples/Fixtures/Dbf/readonly/vfp-varchar/vfp_42.dbf" TO "/tmp/gmb_mt_join_va.dbf"
    COPY "../../samples/Fixtures/Dbf/readonly/vfp-varchar/vfp_42.fpt" TO "/tmp/gmb_mt_join_va.fpt"
    COPY "../../samples/Fixtures/Dbf/readonly/vfp-varchar/vfp_42.dbf" TO "/tmp/gmb_mt_join_vb.dbf"
    COPY "../../samples/Fixtures/Dbf/readonly/vfp-varchar/vfp_42.fpt" TO "/tmp/gmb_mt_join_vb.fpt"
    KILL "/tmp/gmb_mt_join_vout.dbf"
    KILL "/tmp/gmb_mt_join_vout.fpt"
    DBF USE "/tmp/gmb_mt_join_vb.dbf" ALIAS B EXCLUSIVE NEW
    DBF USE "/tmp/gmb_mt_join_va.dbf" ALIAS A EXCLUSIVE NEW
    DBF JOIN WITH B TO "/tmp/gmb_mt_join_vout.dbf" FOR A.ID = B.ID
    DBF CLOSE DATABASES
    DBF USE "/tmp/gmb_mt_join_vout.dbf" ALIAS J EXCLUSIVE NEW
    PRINT "join="; DBF.LASTREC()
    ' _NullFlags e' di sistema e non compare tra i campi visibili.
    PRINT "f5="; DBF.FIELDNAME(6)
    PRINT "f6="; DBF.FIELDNAME(7)
    PRINT "f7="; DBF.FIELDNAME(8)
    PRINT "f8="; DBF.FIELDNAME(9)
    PRINT "f9="; DBF.FIELDNAME(10)
    DBF GO TOP
    PRINT "id="; ID
    PRINT "vc="; VC
    PRINT "vn_nil="; (VN = NIL)
    PRINT "qv="; QV
    PRINT "bl="; BL
    PRINT "id1="; ID1
    PRINT "vc1="; VC1
    PRINT "vn1_nil="; (VN1 = NIL)
    PRINT "qv1="; QV1
    PRINT "bl1="; BL1
    DBF SKIP 1
    PRINT "id2="; ID
    PRINT "vc2_len="; LEN(VC)
    PRINT "vn2="; VN
    PRINT "vn2_nil="; (VN = NIL)
    PRINT "qv2="; QV
    PRINT "bl2_len="; LEN(BL)
    DBF CLOSE
    KILL "/tmp/gmb_mt_join_va.dbf"
    KILL "/tmp/gmb_mt_join_va.fpt"
    KILL "/tmp/gmb_mt_join_vb.dbf"
    KILL "/tmp/gmb_mt_join_vb.fpt"
    KILL "/tmp/gmb_mt_join_vout.dbf"
    KILL "/tmp/gmb_mt_join_vout.fpt"
END SUB
