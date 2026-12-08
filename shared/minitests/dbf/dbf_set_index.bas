' MiniTest DBF — SET INDEX TO <lista> (Clipper).
' Chiude gli indici dell'area e apre quelli indicati: il PRIMO della lista e' l'ordine
' controllante (INDEXORD()=1), le altre voci restano aperte per SET ORDER TO <n>.
' Senza lista chiude tutto e si torna all'ordine fisico (INDEXORD()=0).
' EXPECT: ord1= 1|f1=A|ord2= 2|f2=B|ord0= 0|f0=C|orda= 1|fa=A|sf=-1|sr= 3
IMPORT DBF
IMPORT IO

TYPE TSI
  K AS STRING * 5
  V AS LONG
END TYPE

SUB Main()
    DIM p AS STRING
    DIM i1 AS STRING
    DIM i2 AS STRING
    p = "/tmp/gmb_mt_setidx.dbf"
    i1 = "/tmp/gmb_mt_setidx_k.ntx"
    i2 = "/tmp/gmb_mt_setidx_v.ntx"
    KILL p
    KILL i1
    KILL i2
    DBF CREATE p FROM TYPE TSI
    DBF USE p ALIAS S EXCLUSIVE NEW
    DBF APPEND RECORD {K: "C", V: 30}
    DBF APPEND RECORD {K: "A", V: 20}
    DBF APPEND RECORD {K: "B", V: 10}
    DBF INDEX ON K TO i1
    DBF INDEX ON V TO i2

    ' --- riapre la lista: PRIMO indice controllante (ordine per K)
    DBF SET INDEX TO i1, i2
    PRINT "ord1="; DBF.INDEXORD()
    DBF GO TOP
    PRINT "f1="; K
    ' --- secondo indice aperto: SET ORDER TO 2 (ordine per V)
    DBF SET ORDER TO 2
    PRINT "ord2="; DBF.INDEXORD()
    DBF GO TOP
    PRINT "f2="; K
    ' --- senza lista: chiude tutti gli indici (ordine fisico)
    DBF SET INDEX TO
    PRINT "ord0="; DBF.INDEXORD()
    DBF GO TOP
    PRINT "f0="; K
    ' --- riapre il solo indice per K e verifica SEEK
    DBF SET INDEX TO i1
    PRINT "orda="; DBF.INDEXORD()
    DBF GO TOP
    PRINT "fa="; K
    DBF SEEK "B"
    PRINT "sf="; DBF.FOUND()
    PRINT "sr="; DBF.RECNO()
    DBF CLOSE
    KILL p
    KILL i1
    KILL i2
END SUB
