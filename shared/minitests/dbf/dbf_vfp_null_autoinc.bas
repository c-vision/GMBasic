' MiniTest DBF — Visual FoxPro 0x31: campi NULL (bitmap _NullFlags) e AUTOINCREMENT.
' Fixture generata (readonly/vfp-null-autoinc/vfp_na.dbf): ID autoincrement (next 100),
' NOME C, NOTE C nullable, EMAIL C nullable. I NULL si leggono come NIL e si scrivono con
' NIL; l'autoincrement lo genera il motore ignorando il valore fornito.
' EXPECT: lastrec= 3|f0=ID|f3=EMAIL|r1_id_ok=-1|r1_note_nil=-1|r1_email=a@x|r1_note_type=NIL|r2_email_nil=-1|r2_note=hello|app_id=103|app_note_nil=-1|after_repl= 0 /now text|after_nil=-1|persist_id=103|persist_nil=-1|app2_id=104
IMPORT DBF
IMPORT IO

SUB Main()
    COPY "../../samples/Fixtures/Dbf/readonly/vfp-null-autoinc/vfp_na.dbf" TO "/tmp/gmb_mt_vfpna.dbf"
    DBF USE "/tmp/gmb_mt_vfpna.dbf" ALIAS V EXCLUSIVE NEW
    PRINT "lastrec="; DBF.LASTREC()
    PRINT "f0="; DBF.FIELDNAME(1)
    PRINT "f3="; DBF.FIELDNAME(4)
    DBF GO TOP
    PRINT "r1_id_ok="; (ID = 100)
    PRINT "r1_note_nil="; (NOTE = NIL)
    PRINT "r1_email="; EMAIL
    PRINT "r1_note_type="; TYPENAME(NOTE)
    DBF SKIP 1
    PRINT "r2_email_nil="; (EMAIL = NIL)
    PRINT "r2_note="; NOTE
    ' L'ID fornito (999) viene IGNORATO: vale il contatore (103).
    DBF APPEND RECORD {ID: 999, NOME: "Dora", NOTE: NIL, EMAIL: "d@x"}
    PRINT "app_id="; DBF.LOOKUP("ID", "Dora", "NOME", "V")
    DBF GO 4
    PRINT "app_note_nil="; (NOTE = NIL)
    DBF REPLACE NOTE WITH "now text"
    PRINT "after_repl="; (NOTE = NIL); "/"; NOTE
    DBF REPLACE NOTE WITH NIL
    PRINT "after_nil="; (NOTE = NIL)
    DBF CLOSE
    DBF USE "/tmp/gmb_mt_vfpna.dbf" ALIAS V
    PRINT "persist_id="; DBF.LOOKUP("ID", "Dora", "NOME", "V")
    DBF GO 4
    PRINT "persist_nil="; (NOTE = NIL)
    DBF APPEND RECORD {NOME: "Eve", NOTE: "x", EMAIL: "e@x"}
    PRINT "app2_id="; DBF.LOOKUP("ID", "Eve", "NOME", "V")
    DBF CLOSE
    KILL "/tmp/gmb_mt_vfpna.dbf"
END SUB
