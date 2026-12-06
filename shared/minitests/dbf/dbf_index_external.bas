' MiniTest DBF — legge indici COMPOUND esterni (già presenti su disco): tags.cdx (tag PRIMARY)
' e tags.mdx (tag BY_RECNO/BY_TYPE), scritti dal vecchio motore gestito. Verifica la
' compatibilità dei lettori CDX/MDX: apertura, SET ORDER per NOME TAG, navigazione, SEEK.
' EXPECT: cdx_top= 1|cdx_next= 10|mdx_top= 11|mdx_seek= 5 /-1
IMPORT DBF
IMPORT IO

SUB Main()
    DBF USE "../../samples/Fixtures/Dbf/working/index-formats/dbase_03.dbf" EXCLUSIVE INDEX "../../samples/Fixtures/Dbf/working/index-formats/tags.cdx"
    DBF SET ORDER TO "PRIMARY"
    DBF GO TOP
    PRINT "cdx_top="; DBF.RECNO()
    DBF SKIP 1
    PRINT "cdx_next="; DBF.RECNO()
    DBF CLOSE
    DBF USE "../../samples/Fixtures/Dbf/working/index-formats/dbase_03.dbf" EXCLUSIVE INDEX "../../samples/Fixtures/Dbf/working/index-formats/tags.mdx"
    DBF SET ORDER TO "BY_TYPE"
    DBF GO TOP
    PRINT "mdx_top="; DBF.RECNO()
    DBF SEEK "CMP"
    PRINT "mdx_seek="; DBF.RECNO(); "/"; DBF.FOUND()
    DBF CLOSE
END SUB
