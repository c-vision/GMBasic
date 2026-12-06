' MiniTest DBF — `INDEX ON <key> TAG <nome> OF <file.mdx|cdx>` (indice compound).
' Verifica creazione del TAG, secondo TAG sullo stesso file MDX, SET ORDER per NOME TAG,
' GO TOP/BOTTOM/SKIP e SEEK in ordine di indice. Record: B(1), C(2), A(3) → ordine A,B,C.
' EXPECT: cdx_top= 3|cdx_seekC= 2 /-1|cdx_bottom= 2|mdx_top= 3|mdx_seekA= 3 /-1|mdx_skip= 1|reopen_top= 3|reopen_id= 2 /-1
IMPORT DBF
IMPORT IO

TYPE TRec
    ID AS INTEGER
    Nome AS STRING * 10
END TYPE

SUB Main()
    DIM p AS STRING
    DIM cdx AS STRING
    DIM mdx AS STRING
    p = "/tmp/gmb_mt_index_tag.dbf"
    cdx = "/tmp/gmb_mt_index_tag.cdx"
    mdx = "/tmp/gmb_mt_index_tag.mdx"
    KILL p
    KILL cdx
    KILL mdx
    DBF CREATE p FROM TYPE TRec
    DBF USE p ALIAS D EXCLUSIVE NEW
    DBF APPEND RECORD {ID: 1, Nome: "B"}
    DBF APPEND RECORD {ID: 2, Nome: "C"}
    DBF APPEND RECORD {ID: 3, Nome: "A"}
    DBF INDEX ON Nome TAG "BY_NOME" OF cdx
    DBF SET ORDER TO "BY_NOME"
    DBF GO TOP
    PRINT "cdx_top="; DBF.RECNO()
    DBF SEEK "C"
    PRINT "cdx_seekC="; DBF.RECNO(); "/"; DBF.FOUND()
    DBF GO BOTTOM
    PRINT "cdx_bottom="; DBF.RECNO()
    ' Secondo tag sullo STESSO file CDX (append, non sostituzione).
    DBF INDEX ON ID TAG "BY_ID" OF cdx
    DBF SET ORDER TO "BY_ID"
    DBF GO TOP
    DBF SET ORDER TO "BY_NOME"
    DBF INDEX ON Nome TAG "BY_NOME2" OF mdx
    DBF SET ORDER TO "BY_NOME2"
    DBF GO TOP
    PRINT "mdx_top="; DBF.RECNO()
    DBF SEEK "A"
    PRINT "mdx_seekA="; DBF.RECNO(); "/"; DBF.FOUND()
    DBF SKIP 1
    PRINT "mdx_skip="; DBF.RECNO()
    DBF CLOSE DATABASES
    ' Riapertura col COMPOUND: il factory apre UN HANDLE PER TAG (multi-slot) e i leaf CDX
    ' con chiavi a prefisso lungo devono decodificarsi correttamente.
    DBF USE p ALIAS D EXCLUSIVE INDEX cdx
    DBF SET ORDER TO "BY_NOME"
    DBF GO TOP
    PRINT "reopen_top="; DBF.RECNO()
    DBF SET ORDER TO "BY_ID"
    DBF SEEK 2
    PRINT "reopen_id="; DBF.RECNO(); "/"; DBF.FOUND()
    DBF CLOSE DATABASES
    KILL p
    KILL cdx
    KILL mdx
END SUB
