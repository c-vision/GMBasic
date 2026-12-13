' MiniTest DBF — legge indici COMPOUND esterni (già presenti su disco): tags.cdx (tag PRIMARY)
' e tags.mdx (tag BY_RECNO/BY_TYPE), scritti dal vecchio motore gestito. Verifica la
' compatibilità dei lettori CDX/MDX: apertura, SET ORDER per NOME TAG, navigazione, SEEK.
' Copie in /tmp (l'apertura crea il WAL e non deve sporcare le fixture).
' NOTA: la fixture BY_TYPE ha TUTTI i 14 record con Type="CMP" (duplicati). Per la regola
' "SEEK su chiavi duplicate → PRIMA voce" (commit a5310618) il SEEK restituisce la voce
' con Recno minore = 1 (prima il binary search ne restituiva una arbitraria, 5).
' EXPECT: cdx_top= 1|cdx_next= 10|mdx_top= 11|mdx_seek= 1 /-1
IMPORT DBF
IMPORT IO

SUB Main()
    COPY "../../samples/Fixtures/Dbf/working/index-formats/dbase_03.dbf" TO "/tmp/gmb_mt_idxfix.dbf"
    COPY "../../samples/Fixtures/Dbf/working/index-formats/tags.cdx" TO "/tmp/gmb_mt_tags.cdx"
    COPY "../../samples/Fixtures/Dbf/working/index-formats/tags.mdx" TO "/tmp/gmb_mt_tags.mdx"
    DBF USE "/tmp/gmb_mt_idxfix.dbf" ALIAS X EXCLUSIVE INDEX "/tmp/gmb_mt_tags.cdx"
    DBF SET ORDER TO "PRIMARY"
    DBF GO TOP
    PRINT "cdx_top="; DBF.RECNO()
    DBF SKIP 1
    PRINT "cdx_next="; DBF.RECNO()
    DBF CLOSE
    DBF USE "/tmp/gmb_mt_idxfix.dbf" ALIAS X EXCLUSIVE INDEX "/tmp/gmb_mt_tags.mdx"
    DBF SET ORDER TO "BY_TYPE"
    DBF GO TOP
    PRINT "mdx_top="; DBF.RECNO()
    DBF SEEK "CMP"
    PRINT "mdx_seek="; DBF.RECNO(); "/"; DBF.FOUND()
    DBF CLOSE
    KILL "/tmp/gmb_mt_idxfix.dbf"
    KILL "/tmp/gmb_mt_tags.cdx"
    KILL "/tmp/gmb_mt_tags.mdx"
END SUB
