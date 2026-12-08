' MiniTest DBF — COPY TO / SORT TO rispettano SET DELETED e SET FILTER.
' SET DELETED OFF (default Clipper): i record cancellati restano VISIBILI e vanno copiati;
' SET DELETED ON: si escludono. COPY TO ... FIELDS e SORT ... FOR devono applicare le stesse
' regole (prima il ramo "ordinato" di SORT ignorava il filtro e il ramo semplice scartava
' sempre i cancellati).
' EXPECT: c1= 4|c2= 4|c3= 3|f4= 2|s5= 2|c6= 3|s7= 3
IMPORT DBF
IMPORT IO

TYPE TVis
  ID AS LONG
  N AS LONG
END TYPE

SUB Main()
    DIM p AS STRING
    p = "/tmp/gmb_mt_vis.dbf"
    KILL p
    KILL "/tmp/gmb_mt_vis_1.dbf"
    KILL "/tmp/gmb_mt_vis_2.dbf"
    KILL "/tmp/gmb_mt_vis_3.dbf"
    KILL "/tmp/gmb_mt_vis_4.dbf"
    KILL "/tmp/gmb_mt_vis_5.dbf"
    KILL "/tmp/gmb_mt_vis_6.dbf"
    KILL "/tmp/gmb_mt_vis_7.dbf"
    DBF CREATE p FROM TYPE TVis
    DBF USE p ALIAS PS EXCLUSIVE NEW
    DBF APPEND RECORD {ID: 1, N: 10}
    DBF APPEND RECORD {ID: 2, N: 2}
    DBF APPEND RECORD {ID: 3, N: 30}
    DBF APPEND RECORD {ID: 4, N: 40}
    DBF GO 2
    DBF DELETE
    DBF SET DELETED OFF

    ' --- DELETED OFF: 4 record (il cancellato e' visibile) su COPY semplice e con FIELDS
    DBF COPY TO "/tmp/gmb_mt_vis_1.dbf"
    DBF USE "/tmp/gmb_mt_vis_1.dbf" NEW ALIAS D1
    PRINT "c1="; DBF.LASTREC()
    DBF SELECT PS
    DBF COPY TO "/tmp/gmb_mt_vis_2.dbf" FIELDS ID
    DBF USE "/tmp/gmb_mt_vis_2.dbf" NEW ALIAS D2
    PRINT "c2="; DBF.LASTREC()
    DBF SELECT PS

    ' --- DELETED ON: il cancellato (ID 2) non viene copiato
    DBF SET DELETED ON
    DBF COPY TO "/tmp/gmb_mt_vis_3.dbf"
    DBF USE "/tmp/gmb_mt_vis_3.dbf" NEW ALIAS D3
    PRINT "c3="; DBF.LASTREC()
    DBF SELECT PS

    ' --- filtro utente: N >= 30 -> ID 3,4 (il cancellato era comunque fuori)
    DBF SET DELETED OFF
    DBF SET FILTER TO N >= 30
    DBF COPY TO "/tmp/gmb_mt_vis_4.dbf"
    DBF USE "/tmp/gmb_mt_vis_4.dbf" NEW ALIAS D4
    PRINT "f4="; DBF.LASTREC()
    DBF SELECT PS
    ' --- SORT ... FOR: il ramo ordinato deve applicare lo stesso filtro
    DBF SORT ON ID TO "/tmp/gmb_mt_vis_5.dbf" FOR N >= 30
    DBF USE "/tmp/gmb_mt_vis_5.dbf" NEW ALIAS D5
    PRINT "s5="; DBF.LASTREC()
    DBF SELECT PS

    ' --- DELETED ON anche con COPY/SORT senza filtro
    DBF SET FILTER TO ""
    DBF SET DELETED ON
    DBF COPY TO "/tmp/gmb_mt_vis_6.dbf"
    DBF USE "/tmp/gmb_mt_vis_6.dbf" NEW ALIAS D6
    PRINT "c6="; DBF.LASTREC()
    DBF SELECT PS
    DBF SORT ON ID TO "/tmp/gmb_mt_vis_7.dbf"
    DBF USE "/tmp/gmb_mt_vis_7.dbf" NEW ALIAS D7
    PRINT "s7="; DBF.LASTREC()
    DBF CLOSE DATABASES
    KILL p
    KILL "/tmp/gmb_mt_vis_1.dbf"
    KILL "/tmp/gmb_mt_vis_2.dbf"
    KILL "/tmp/gmb_mt_vis_3.dbf"
    KILL "/tmp/gmb_mt_vis_4.dbf"
    KILL "/tmp/gmb_mt_vis_5.dbf"
    KILL "/tmp/gmb_mt_vis_6.dbf"
    KILL "/tmp/gmb_mt_vis_7.dbf"
END SUB
