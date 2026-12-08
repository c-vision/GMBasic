' MiniTest DBF — INDEX ON ... FOR <cond> (indice PARZIALE, Clipper).
' L'indice contiene solo i record che soddisfano la condizione; APPEND/REPLACE mantengono
' il filtro (un record che non lo soddisfa non entra, uno che lo perde esce) e REINDEX
' ricostruisce con la STESSA condizione.
' EXPECT: a=B|ar= 2|b=C|br= 3|eof1=-1|d=D|dr= 5|lastrec= 6|d2=D|eof2=-1|cf=-1|after=D|rr1=B|rr2=D|eof3=-1
IMPORT DBF
IMPORT IO

TYPE TCond
  K AS STRING * 5
  N AS LONG
  D AS STRING * 10
END TYPE

SUB Main()
    DIM p AS STRING
    DIM idx AS STRING
    p = "/tmp/gmb_mt_condidx.dbf"
    idx = "/tmp/gmb_mt_condidx.ntx"
    KILL p
    KILL idx
    DBF CREATE p FROM TYPE TCond
    DBF USE p ALIAS C EXCLUSIVE NEW
    DBF APPEND RECORD {K: "A", N: 10, D: "low"}
    DBF APPEND RECORD {K: "B", N: 20, D: "mid"}
    DBF APPEND RECORD {K: "C", N: 30, D: "high"}
    DBF APPEND RECORD {K: "B", N: 5, D: "lowb"}

    ' --- indice parziale: solo N >= 20 → B(rec2), C(rec3)
    DBF INDEX ON K TO idx FOR N >= 20
    DBF SET ORDER TO 1
    DBF GO TOP
    PRINT "a="; K
    PRINT "ar="; DBF.RECNO()
    DBF SKIP 1
    PRINT "b="; K
    PRINT "br="; DBF.RECNO()
    DBF SKIP 1
    PRINT "eof1="; DBF.EOF()

    ' --- APPEND che soddisfa entra nell'indice (D, rec5)
    DBF APPEND RECORD {K: "D", N: 40, D: "newd"}
    DBF SET ORDER TO 1
    DBF GO TOP
    DBF SKIP 2
    PRINT "d="; K
    PRINT "dr="; DBF.RECNO()

    ' --- APPEND che NON soddisfa resta fuori (E, rec6): il file fisico ha 6 record
    DBF APPEND RECORD {K: "E", N: 1, D: "newe"}
    DBF SET ORDER TO 0
    PRINT "lastrec="; DBF.LASTREC()
    DBF SET ORDER TO 1
    DBF GO TOP
    DBF SKIP 2
    PRINT "d2="; K
    DBF SKIP 1
    PRINT "eof2="; DBF.EOF()

    ' --- REPLACE che fa PERDERE la condizione: C esce dall'indice
    DBF SEEK "C"
    PRINT "cf="; DBF.FOUND()
    DBF REPLACE N WITH 5
    DBF SET ORDER TO 1
    DBF GO TOP
    DBF SKIP 1
    PRINT "after="; K
    DBF SKIP 1
    ' --- REINDEX ricostruisce con la STESSA condizione: B, D (C e E fuori)
    DBF REINDEX
    DBF GO TOP
    PRINT "rr1="; K
    DBF SKIP 1
    PRINT "rr2="; K
    DBF SKIP 1
    PRINT "eof3="; DBF.EOF()
    DBF CLOSE
    KILL p
    KILL idx
END SUB
