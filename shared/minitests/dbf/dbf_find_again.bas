' MiniTest DBF — FIND (alias Clipper di SEEK) e USE ... AGAIN (stesso file in altra area).
' FIND cerca il valore dato sull'ordine attivo (qui una stringa; in Clipper e' un letterale
' non quotato). AGAIN riapre lo STESSO file in un'altra work area (nel nostro modello USE
' apre sempre una nuova area), lasciando intatta l'area precedente.
' EXPECT: ff=-1|fr= 2|fk=B|zf= 0|ze=-1|b_alias=B|b_last= 3|a_alias=A|a_last= 3
IMPORT DBF
IMPORT IO

TYPE TF
  K AS STRING * 5
END TYPE

SUB Main()
    DIM p AS STRING
    p = "/tmp/gmb_mt_findagain.dbf"
    KILL p
    KILL "/tmp/gmb_mt_findagain.ntx"
    DBF CREATE p FROM TYPE TF
    DBF USE p ALIAS A EXCLUSIVE NEW
    DBF APPEND RECORD {K: "A"}
    DBF APPEND RECORD {K: "B"}
    DBF APPEND RECORD {K: "C"}
    DBF INDEX ON K TO "/tmp/gmb_mt_findagain.ntx"
    DBF SET ORDER TO 1

    ' --- FIND trovato / non trovato
    DBF FIND "B"
    PRINT "ff="; DBF.FOUND()
    PRINT "fr="; DBF.RECNO()
    PRINT "fk="; K
    DBF FIND "ZZ"
    PRINT "zf="; DBF.FOUND()
    PRINT "ze="; DBF.EOF()

    ' --- AGAIN: stesso file in un'altra area, l'area A resta aperta
    DBF USE p ALIAS B AGAIN
    PRINT "b_alias="; ALIAS()
    PRINT "b_last="; DBF.LASTREC()
    DBF SELECT A
    PRINT "a_alias="; ALIAS()
    PRINT "a_last="; DBF.LASTREC()
    DBF CLOSE DATABASES
    KILL p
    KILL "/tmp/gmb_mt_findagain.ntx"
END SUB
