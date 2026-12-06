' MiniTest DBF — Visual FoxPro 0x42 (Varchar/Varbinary/Blob): campi V, Q, W + NULL + AUTOINCREMENT.
' Fixture generata (readonly/vfp-varchar/vfp_42.dbf/.fpt): ID autoincrement next 52,
' VC V 20, VN V 20 nullable, QV Q 12 (binario inline), BL W (blob nel .fpt),
' _NullFlags con i bit varlength di VC/VN/QV e il bit NULL di VN.
' EXPECT: lastrec= 2|f5=BL|vc_len= 5|vn_nil=-1|qv=abc|bl=BLB1|vc2_len= 20|vn2=world|qv2=ABCDEFGHIJKL|app_id_ok=-1|app_vc_len= 15|app_vn_nil=-1|app_qv=xyz|app_bl=NEWBLOB|vc_len2= 2|vn_nil2= 0|vn=noworld|p_vc_len= 2|p_vn=noworld|p_bl=NEWBLOB|copy_vc=hello|copy_vn_nil=-1|copy_bl=BLB1|copy_f5=BL|af_vc=hello|af_vn_nil=-1|af_bl=BLB1|af_id=-1
IMPORT DBF
IMPORT IO

SUB Main()
    COPY "../../samples/Fixtures/Dbf/readonly/vfp-varchar/vfp_42.dbf" TO "/tmp/gmb_mt_vfp42.dbf"
    COPY "../../samples/Fixtures/Dbf/readonly/vfp-varchar/vfp_42.fpt" TO "/tmp/gmb_mt_vfp42.fpt"
    DBF USE "/tmp/gmb_mt_vfp42.dbf" ALIAS V EXCLUSIVE NEW
    PRINT "lastrec="; DBF.LASTREC()
    PRINT "f5="; DBF.FIELDNAME(5)
    DBF GO TOP
    PRINT "vc_len="; LEN(VC)
    PRINT "vn_nil="; (VN = NIL)
    PRINT "qv="; QV
    PRINT "bl="; BL
    DBF SKIP 1
    PRINT "vc2_len="; LEN(VC)
    PRINT "vn2="; VN
    PRINT "qv2="; QV
    ' ID fornito (999) ignorato: vale il contatore 52.
    DBF APPEND RECORD {ID: 999, VC: "long value here", VN: NIL, QV: "xyz", BL: "NEWBLOB"}
    PRINT "app_id_ok="; (DBF.LOOKUP("ID", "long value here", "VC", "V") = 52)
    DBF GO 3
    PRINT "app_vc_len="; LEN(VC)
    PRINT "app_vn_nil="; (VN = NIL)
    PRINT "app_qv="; QV
    PRINT "app_bl="; BL
    DBF REPLACE VC WITH "hi"
    DBF REPLACE VN WITH "noworld"
    PRINT "vc_len2="; LEN(VC)
    PRINT "vn_nil2="; (VN = NIL)
    PRINT "vn="; VN
    DBF CLOSE
    DBF USE "/tmp/gmb_mt_vfp42.dbf" ALIAS V
    DBF GO 3
    PRINT "p_vc_len="; LEN(VC)
    PRINT "p_vn="; VN
    PRINT "p_bl="; BL
    ' COPY TO: copia struttura + .fpt + bitmap NULL + campi V/Q/W (ID autoincrement incluso).
    DBF COPY TO "/tmp/gmb_mt_vfp42_copy.dbf"
    DBF CLOSE
    DBF USE "/tmp/gmb_mt_vfp42_copy.dbf" ALIAS C
    DBF GO TOP
    PRINT "copy_vc="; VC
    PRINT "copy_vn_nil="; (VN = NIL)
    PRINT "copy_bl="; BL
    PRINT "copy_f5="; DBF.FIELDNAME(5)
    ' APPEND FROM: i puntatori memo NON valgono tra file; si copia il contenuto (e il NULL).
    DBF COPY STRUCTURE TO "/tmp/gmb_mt_vfp42_af.dbf"
    DBF CLOSE
    DBF USE "/tmp/gmb_mt_vfp42_af.dbf" ALIAS A EXCLUSIVE NEW
    DBF APPEND FROM "/tmp/gmb_mt_vfp42_copy.dbf"
    DBF GO TOP
    PRINT "af_vc="; VC
    PRINT "af_vn_nil="; (VN = NIL)
    PRINT "af_bl="; BL
    PRINT "af_id="; (ID = 50)
    DBF CLOSE
    KILL "/tmp/gmb_mt_vfp42.dbf"
    KILL "/tmp/gmb_mt_vfp42.fpt"
    KILL "/tmp/gmb_mt_vfp42_copy.dbf"
    KILL "/tmp/gmb_mt_vfp42_copy.fpt"
    KILL "/tmp/gmb_mt_vfp42_af.dbf"
    KILL "/tmp/gmb_mt_vfp42_af.fpt"
END SUB
