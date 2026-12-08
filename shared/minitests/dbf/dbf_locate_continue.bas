' MiniTest DBF — LOCATE FOR <cond> / CONTINUE (Clipper).
' LOCATE posiziona sul PRIMO record che soddisfa la condizione (dall'inizio del file);
' CONTINUE riprende dal record SUCCESSIVO usando la stessa condizione. FOUND()/EOF()
' riflettono l'esito. Il filtro utente e' ripristinato dopo la scansione e SET DELETED
' ON esclude i cancellati dalla ricerca (OFF li rende di nuovo visibili).
' EXPECT: l1=-1 r1= 1|l2=-1 r2= 3|l3=-1 r3= 5|l4= 0 e4=-1|lnone= 0 enone=-1|ln30=-1 rn30= 3|lc1= 4|lc2= 5|lc3= 0 le3=-1|filter_ok=-1|don1=-1 rdon1= 1|don2=-1 rdon2= 5|don3= 0|doff1=-1 rdoff1= 1|doff2=-1 rdoff2= 3|doff3=-1 rdoff3= 5
IMPORT DBF
IMPORT IO

TYPE TLoc
  K AS STRING * 5
  N AS LONG
  D AS STRING * 10
END TYPE

SUB Main()
    DIM p AS STRING
    p = "/tmp/gmb_mt_locate.dbf"
    KILL p
    DBF CREATE p FROM TYPE TLoc
    DBF USE p ALIAS L EXCLUSIVE NEW
    DBF APPEND RECORD {K: "A", N: 10, D: "alpha"}
    DBF APPEND RECORD {K: "B", N: 20, D: "beta"}
    DBF APPEND RECORD {K: "A", N: 30, D: "gamma"}
    DBF APPEND RECORD {K: "C", N: 40, D: "delta"}
    DBF APPEND RECORD {K: "A", N: 50, D: "epsilon"}

    ' --- LOCATE/CONTINUE sullo stesso valore (3 record con K = "A")
    DBF LOCATE FOR K = "A"
    PRINT "l1="; DBF.FOUND(); "r1="; DBF.RECNO()
    DBF CONTINUE
    PRINT "l2="; DBF.FOUND(); "r2="; DBF.RECNO()
    DBF CONTINUE
    PRINT "l3="; DBF.FOUND(); "r3="; DBF.RECNO()
    DBF CONTINUE
    PRINT "l4="; DBF.FOUND(); "e4="; DBF.EOF()

    ' --- nessun match: FOUND()=false ed EOF()=true
    DBF LOCATE FOR N > 100
    PRINT "lnone="; DBF.FOUND(); "enone="; DBF.EOF()

    ' --- condizione numerica: N >= 30 → record 3,4,5
    DBF GO TOP
    DBF LOCATE FOR N >= 30
    PRINT "ln30="; DBF.FOUND(); "rn30="; DBF.RECNO()
    DBF CONTINUE
    PRINT "lc1="; DBF.RECNO()
    DBF CONTINUE
    PRINT "lc2="; DBF.RECNO()
    DBF CONTINUE
    PRINT "lc3="; DBF.FOUND(); "le3="; DBF.EOF()

    ' --- il filtro utente sopravvive al LOCATE (usato come scansione temporanea)
    DBF SET FILTER TO K <> "B"
    DBF LOCATE FOR K = "A"
    PRINT "filter_ok="; (LEN(DBF.DBFILTER()) > 0)
    DBF SET FILTER TO ""

    ' --- SET DELETED ON: il record 3 (A) cancellato NON viene trovato da CONTINUE
    DBF GO 3
    DBF DELETE
    DBF SET DELETED ON
    DBF LOCATE FOR K = "A"
    PRINT "don1="; DBF.FOUND(); "rdon1="; DBF.RECNO()
    DBF CONTINUE
    PRINT "don2="; DBF.FOUND(); "rdon2="; DBF.RECNO()
    DBF CONTINUE
    PRINT "don3="; DBF.FOUND()
    ' --- SET DELETED OFF: il cancellato torna visibile
    DBF SET DELETED OFF
    DBF LOCATE FOR K = "A"
    PRINT "doff1="; DBF.FOUND(); "rdoff1="; DBF.RECNO()
    DBF CONTINUE
    PRINT "doff2="; DBF.FOUND(); "rdoff2="; DBF.RECNO()
    DBF CONTINUE
    PRINT "doff3="; DBF.FOUND(); "rdoff3="; DBF.RECNO()
    DBF CLOSE
    KILL p
END SUB
