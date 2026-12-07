' MiniTest DBF — più di 4 indici aperti sulla stessa area (il motore ne regge 32).
' Prima la cache dell'area registrava solo i primi 4 indici: `SET ORDER TO "<nome>"` non
' trovava il 5°/6° e, riaprendo con `USE ... INDEX i1..i6`, INDEXORD restava 0 (cache non
' aggiornata). Qui 6 indici, selezione per NUMERO e per NOME oltre il quarto, riapertura
' con tutti e 6 e verifica dell'ordine effettivo (GO TOP).
' EXPECT: ord_after6= 6|ord1= 1|ord6_name= 6|top6_id=-1|top6_k=a|top5_id=-1|reopen_ord= 6|ro6_id=-1|ro_ord4= 4|ro4_id=-1
IMPORT DBF
IMPORT IO

TYPE TK
    ID AS INTEGER
    K1 AS STRING * 4
    K2 AS STRING * 4
    K3 AS STRING * 4
    K4 AS STRING * 4
    K5 AS STRING * 4
    K6 AS STRING * 4
END TYPE

SUB Main()
    DIM p AS STRING
    DIM i1 AS STRING
    DIM i2 AS STRING
    DIM i3 AS STRING
    DIM i4 AS STRING
    DIM i5 AS STRING
    DIM i6 AS STRING
    p = "/tmp/gmb_mt_im.dbf"
    i1 = "/tmp/gmb_mt_im_i1.ntx"
    i2 = "/tmp/gmb_mt_im_i2.ntx"
    i3 = "/tmp/gmb_mt_im_i3.ntx"
    i4 = "/tmp/gmb_mt_im_i4.ntx"
    i5 = "/tmp/gmb_mt_im_i5.ntx"
    i6 = "/tmp/gmb_mt_im_i6.ntx"
    KILL p
    KILL i1
    KILL i2
    KILL i3
    KILL i4
    KILL i5
    KILL i6
    DBF CREATE p FROM TYPE TK
    DBF USE p ALIAS D EXCLUSIVE NEW
    DBF APPEND RECORD {ID: 1, K1: "a", K2: "c", K3: "b", K4: "a", K5: "c", K6: "b"}
    DBF APPEND RECORD {ID: 2, K1: "b", K2: "a", K3: "c", K4: "b", K5: "a", K6: "c"}
    DBF APPEND RECORD {ID: 3, K1: "c", K2: "b", K3: "a", K4: "c", K5: "b", K6: "a"}
    DBF INDEX ON K1 TO i1
    DBF INDEX ON K2 TO i2
    DBF INDEX ON K3 TO i3
    DBF INDEX ON K4 TO i4
    DBF INDEX ON K5 TO i5
    DBF INDEX ON K6 TO i6
    PRINT "ord_after6="; DBF.INDEXORD()
    DBF SET ORDER TO 1
    PRINT "ord1="; DBF.INDEXORD()
    ' Per NOME, oltre il quarto indice (la cache dell'area deve avere tutti gli slot).
    DBF SET ORDER TO "gmb_mt_im_i6"
    PRINT "ord6_name="; DBF.INDEXORD()
    DBF GO TOP
    PRINT "top6_id="; (ID = 3)
    PRINT "top6_k="; K6
    DBF SET ORDER TO "gmb_mt_im_i5"
    DBF GO TOP
    PRINT "top5_id="; (ID = 2)
    DBF CLOSE
    ' Riapertura con tutti e 6: l'ultimo aperto (i6) e' controllante.
    DBF USE p ALIAS D EXCLUSIVE INDEX i1, i2, i3, i4, i5, i6
    PRINT "reopen_ord="; DBF.INDEXORD()
    DBF GO TOP
    PRINT "ro6_id="; (ID = 3)
    DBF SET ORDER TO "gmb_mt_im_i4"
    PRINT "ro_ord4="; DBF.INDEXORD()
    DBF GO TOP
    PRINT "ro4_id="; (ID = 1)
    DBF CLOSE DATABASES
    KILL p
    KILL i1
    KILL i2
    KILL i3
    KILL i4
    KILL i5
    KILL i6
END SUB
