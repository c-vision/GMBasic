' MiniTest DBF — LOCATE con SCOPE e WHILE (Clipper).
' LOCATE [ALL|NEXT n|REST|RECORD n] FOR <cond> [WHILE <cond>]: ALL (default) parte dal
' primo record, NEXT/REST dal record CORRENTE, RECORD esamina solo quel record fisico.
' WHILE ferma la scansione al primo record che non soddisfa. CONTINUE ignora scope e
' WHILE (solo il FOR resta attivo), come documentato da CA-Clipper.
' EXPECT: a= 7 / 0 /-1|b= 5 /-1 / 0|c= 2 /-1 / 0|d= 7 / 0 /-1|e= 6 /-1 / 0|f= 6 / 0 / 0|g= 2 /-1 / 0|h= 3 /-1 / 0|i= 4 /-1 / 0|j= 7 / 0 /-1
IMPORT DBF
IMPORT IO

TYPE TL
  N AS LONG
END TYPE

SUB Main()
    DIM p AS STRING
    p = "/tmp/gmb_mt_locsc.dbf"
    KILL p
    DBF CREATE p FROM TYPE TL
    DBF USE p ALIAS L EXCLUSIVE NEW
    DBF APPEND RECORD {N: 1}
    DBF APPEND RECORD {N: 2}
    DBF APPEND RECORD {N: 3}
    DBF APPEND RECORD {N: 4}
    DBF APPEND RECORD {N: 5}
    DBF APPEND RECORD {N: 6}

    ' --- NEXT n: conta i RECORD ESAMINATI dal corrente, non i match
    DBF GO 3
    DBF LOCATE NEXT 2 FOR N = 5
    PRINT "a="; DBF.RECNO(); "/"; DBF.FOUND(); "/"; DBF.EOF()
    DBF GO 4
    DBF LOCATE NEXT 2 FOR N = 5
    PRINT "b="; DBF.RECNO(); "/"; DBF.FOUND(); "/"; DBF.EOF()

    ' --- REST: dal corrente a EOF
    DBF GO TOP
    DBF LOCATE REST FOR N = 2
    PRINT "c="; DBF.RECNO(); "/"; DBF.FOUND(); "/"; DBF.EOF()
    DBF GO 5
    DBF LOCATE REST FOR N = 2
    PRINT "d="; DBF.RECNO(); "/"; DBF.FOUND(); "/"; DBF.EOF()

    ' --- RECORD n: solo quel record; su fallimento il cursore RESTA li'
    DBF LOCATE RECORD 6 FOR N = 6
    PRINT "e="; DBF.RECNO(); "/"; DBF.FOUND(); "/"; DBF.EOF()
    DBF LOCATE RECORD 6 FOR N = 5
    PRINT "f="; DBF.RECNO(); "/"; DBF.FOUND(); "/"; DBF.EOF()

    ' --- ALL (default) riparte dal PRIMO record anche se il cursore e' avanti
    DBF GO 5
    DBF LOCATE FOR N = 2
    PRINT "g="; DBF.RECNO(); "/"; DBF.FOUND(); "/"; DBF.EOF()

    ' --- WHILE ferma la scansione; CONTINUE lo IGNORA (solo FOR)
    DBF LOCATE FOR N >= 3 WHILE N < 5
    PRINT "h="; DBF.RECNO(); "/"; DBF.FOUND(); "/"; DBF.EOF()
    DBF CONTINUE
    PRINT "i="; DBF.RECNO(); "/"; DBF.FOUND(); "/"; DBF.EOF()

    ' --- NEXT esaurito senza match -> EOF
    DBF GO TOP
    DBF LOCATE NEXT 3 FOR N = 99
    PRINT "j="; DBF.RECNO(); "/"; DBF.FOUND(); "/"; DBF.EOF()

    DBF CLOSE
    KILL p
END SUB
