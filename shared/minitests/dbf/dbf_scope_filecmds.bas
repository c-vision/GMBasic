' MiniTest DBF — scope FOR/WHILE sui comandi di file (Clipper).
' FOR salta i record che non soddisfano e continua; WHILE TERMINA al primo che non
' soddisfa. Prima COPY/SORT/TOTAL accettavano solo FOR e APPEND FROM rifiutava WHILE.
' Record fisici: 10, 50, 20  (K: A, B, A per il TOTAL; C=5 aggiunto per distinguere).
' EXPECT: copyw= 1|copyf= 3|sortw= 1|sortf= 3|totw= 1|totf= 2|appw= 1|appf= 3
IMPORT DBF
IMPORT IO

TYPE TF
  N AS LONG
  K AS STRING * 5
END TYPE

SUB Main()
    DIM p AS STRING
    DIM src AS STRING
    p = "/tmp/gmb_mt_scope_cmds.dbf"
    src = "/tmp/gmb_mt_scope_src.dbf"
    DIM copw AS STRING
    DIM copf AS STRING
    DIM sorw AS STRING
    DIM sorf AS STRING
    DIM totw AS STRING
    DIM totf AS STRING
    DIM appw AS STRING
    DIM appf AS STRING
    DIM idx AS STRING
    copw = "/tmp/gmb_mt_scope_copw.dbf"
    copf = "/tmp/gmb_mt_scope_copf.dbf"
    sorw = "/tmp/gmb_mt_scope_sorw.dbf"
    sorf = "/tmp/gmb_mt_scope_sorf.dbf"
    totw = "/tmp/gmb_mt_scope_totw.dbf"
    totf = "/tmp/gmb_mt_scope_totf.dbf"
    appw = "/tmp/gmb_mt_scope_appw.dbf"
    appf = "/tmp/gmb_mt_scope_appf.dbf"
    idx = "/tmp/gmb_mt_scope_k.ntx"
    KILL p
    KILL src
    KILL copw
    KILL copf
    KILL sorw
    KILL sorf
    KILL totw
    KILL totf
    KILL appw
    KILL appf
    KILL idx

    DBF CREATE p FROM TYPE TF
    DBF USE p ALIAS P EXCLUSIVE NEW
    DBF APPEND RECORD {N: 10, K: "A"}
    DBF APPEND RECORD {N: 50, K: "B"}
    DBF APPEND RECORD {N: 20, K: "A"}
    DBF APPEND RECORD {N: 5, K: "C"}

    ' --- COPY TO: WHILE si ferma al 50, FOR copia 10 e 20
    DBF COPY TO copw WHILE N < 30
    DBF COPY TO copf FOR N < 30

    ' --- SORT TO: stesso scope
    DBF SORT TO sorw ON N WHILE N < 30
    DBF SORT TO sorf ON N FOR N < 30

    ' --- TOTAL ON (richiede un indice attivo): ordine A10, A20, B50, C5
    DBF INDEX ON K TO idx
    DBF SET ORDER TO 1
    DBF TOTAL ON K TO totw FIELDS N WHILE N < 30
    DBF TOTAL ON K TO totf FIELDS N FOR N < 30
    DBF SET ORDER TO 0

    ' --- APPEND FROM: lo scope si applica al file SORGENTE
    DBF COPY TO src
    DBF CREATE appw FROM TYPE TF
    DBF USE appw ALIAS W EXCLUSIVE NEW
    DBF APPEND FROM src WHILE N < 30
    DBF CREATE appf FROM TYPE TF
    DBF USE appf ALIAS F EXCLUSIVE NEW
    DBF APPEND FROM src FOR N < 30

    DBF USE copw ALIAS CW NEW
    PRINT "copyw="; STR(DBF.LASTREC())
    DBF USE copf ALIAS CF NEW
    PRINT "copyf="; STR(DBF.LASTREC())
    DBF USE sorw ALIAS SW NEW
    PRINT "sortw="; STR(DBF.LASTREC())
    DBF USE sorf ALIAS SF NEW
    PRINT "sortf="; STR(DBF.LASTREC())
    DBF USE totw ALIAS TW NEW
    PRINT "totw="; STR(DBF.LASTREC())
    DBF USE totf ALIAS TF2 NEW
    PRINT "totf="; STR(DBF.LASTREC())
    DBF USE appw ALIAS AW NEW
    PRINT "appw="; STR(DBF.LASTREC())
    DBF USE appf ALIAS AF NEW
    PRINT "appf="; STR(DBF.LASTREC())

    DBF CLOSE DATABASES
    KILL p
    KILL src
    KILL copw
    KILL copf
    KILL sorw
    KILL sorf
    KILL totw
    KILL totf
    KILL appw
    KILL appf
    KILL idx
END SUB
