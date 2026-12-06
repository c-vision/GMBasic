' MiniTest DBF — lettura di un DBF dBASE III (version byte 0x03) esterno.
' Fixture reale (catalogo upstream, MIT): campi DATA/MEMO/NUMERICI, nomi duplicati.
' Si lavora su una COPIA in /tmp: aprire la fixture crea il WAL e sporcherebbe il repo.
' EXPECT: lastrec= 14|f0=Point_ID|pid=401|type=CMP|dt=20050712|pdop=5.2|feat=Driveway
IMPORT DBF
IMPORT IO

SUB Main()
    COPY "../../samples/Fixtures/Dbf/working/dbase3/dbase_03.dbf" TO "/tmp/gmb_mt_legacy03.dbf"
    DBF USE "/tmp/gmb_mt_legacy03.dbf" ALIAS L
    PRINT "lastrec="; DBF.LASTREC()
    PRINT "f0="; DBF.FIELDNAME(1)
    ' `Point_ID` esiste due volte (C e N): LOOKUP risolve l'ultimo, come il motore C.
    PRINT "pid="; DBF.LOOKUP("Point_ID", "Driveway", "Feat_Name", "L")
    PRINT "type="; DBF.LOOKUP("Type", "Driveway", "Feat_Name", "L")
    PRINT "dt="; DBF.LOOKUP("Date_Visit", "Driveway", "Feat_Name", "L")
    PRINT "pdop="; DBF.LOOKUP("Max_PDOP", "Driveway", "Feat_Name", "L")
    PRINT "feat="; DBF.LOOKUP("Feat_Name", "050712TR2819.cor", "Datafile", "L")
    DBF CLOSE
    KILL "/tmp/gmb_mt_legacy03.dbf"
END SUB
