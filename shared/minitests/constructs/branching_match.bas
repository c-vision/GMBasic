' EXPECT: m1=tre|m2=wild|m3=range|m4=gt|m5=stringa|m6=altro|m7=neg|m8=altro|m9=nothing|m10=stringa hello|m11=intero-ok|m12=x x|m13=nan-nothing|m14=any-num|m15=any-str z|m16=any-nil|m17=bool-num
' MATCH ... END MATCH (pattern matching stile Rust): valore semplice, wildcard `CASE _`,
' range `lo TO hi`, `CASE IS <op> val`, CASE su stringa, `CASE <val> AS var`,
' `CASE IS NOTHING/NIL`, `CASE IS <tipo>` e filtro `WHEN`. Stessi attesi su IL / PCodeVM /
' VM-C / C99Native (su C99Native il nodo era ridotto a REM: nessun corpo veniva eseguito).
SUB Main()
    DIM r AS STRING
    MATCH 3
        CASE 1 =>
            r = "uno"
        CASE 3 =>
            r = "tre"
        CASE _ =>
            r = "mai"
    END MATCH
    PRINT "m1="; r
    MATCH 99
        CASE 1 =>
            r = "uno"
        CASE _ =>
            r = "wild"
    END MATCH
    PRINT "m2="; r
    MATCH 50
        CASE 1 TO 10 =>
            r = "uno-dieci"
        CASE 40 TO 60 =>
            r = "range"
        CASE _ =>
            r = "mai"
    END MATCH
    PRINT "m3="; r
    MATCH 150
        CASE IS < 50 =>
            r = "lt"
        CASE IS > 100 =>
            r = "gt"
        CASE _ =>
            r = "mai"
    END MATCH
    PRINT "m4="; r
    MATCH "hello"
        CASE "world" =>
            r = "mondo"
        CASE "hello" =>
            r = "stringa"
        CASE _ =>
            r = "mai"
    END MATCH
    PRINT "m5="; r
    MATCH 7
        CASE 1 =>
            r = "uno"
    END MATCH
    IF r = "stringa" THEN r = "altro"
    PRINT "m6="; r
    MATCH -5
        CASE 0 TO 10 =>
            r = "positivo"
        CASE IS < 0 =>
            r = "neg"
        CASE _ =>
            r = "mai"
    END MATCH
    PRINT "m7="; r
    ' Una stringa VUOTA non è NOTHING (parità IL/PCode/VM-C/C99Native): il test di null
    ' non è il confronto con NIL, che in P-Code considera uguale anche "".
    DIM sv AS STRING
    sv = ""
    MATCH sv
        CASE IS NOTHING =>
            r = "nothing"
        CASE _ =>
            r = "altro"
    END MATCH
    PRINT "m8="; r
    ' Il letterale NIL è NOTHING su tutte le gambe.
    MATCH NIL
        CASE IS NOTHING =>
            r = "nothing"
        CASE _ =>
            r = "altro"
    END MATCH
    PRINT "m9="; r
    ' CASE IS <tipo> = kind RUNTIME (non tipo statico) + binding:
    ' su "hello" il tipo numerico non matcha, STRING sì e la cattura vede la stringa.
    MATCH "hello"
        CASE IS INTEGER =>
            r = "intero"
        CASE IS STRING AS st =>
            r = "stringa " + st
        CASE _ =>
            r = "altro"
    END MATCH
    PRINT "m10="; r
    ' WHEN falso → il MATCH prosegue con la clausola successiva (non chiude il match).
    MATCH 7
        CASE IS INTEGER AS n WHEN n > 10 =>
            r = "grande"
        CASE IS INTEGER AS n =>
            IF n = 7 THEN r = "intero-ok" ELSE r = "intero-no"
        CASE _ =>
            r = "altro"
    END MATCH
    PRINT "m11="; r
    ' Binding su pattern di valore + WHEN.
    MATCH "x"
        CASE "y" AS z WHEN z = "y" =>
            r = "y " + z
        CASE "x" AS z =>
            r = "x " + z
        CASE _ =>
            r = "altro"
    END MATCH
    PRINT "m12="; r
    ' NaN = "niente" numerico: CASE IS NOTHING matcha (come su IL/PCode/VM-C).
    DIM xn AS DOUBLE
    xn = LOG(-1)
    MATCH xn
        CASE IS NOTHING =>
            r = "nan-nothing"
        CASE _ =>
            r = "nan-altro"
    END MATCH
    PRINT "m13="; r
    ' Soggetto DINAMICO (ANY / gmb_val_t): il test di tipo segue il KIND runtime del valore
    ' boxato, e la cattura viene estratta dal val (STRING→stringa, NUMBER→numero).
    DIM oa AS ANY
    oa = 3
    MATCH oa
        CASE IS INTEGER =>
            r = "any-num"
        CASE _ =>
            r = "any-altro"
    END MATCH
    PRINT "m14="; r
    oa = "z"
    MATCH oa
        CASE IS STRING AS t =>
            r = "any-str " + t
        CASE _ =>
            r = "any-altro"
    END MATCH
    PRINT "m15="; r
    oa = NIL
    MATCH oa
        CASE IS NOTHING =>
            r = "any-nil"
        CASE _ =>
            r = "any-altro"
    END MATCH
    PRINT "m16="; r
    ' BOOLEAN è numerico (la VM/C lo tiene come num): CASE IS INTEGER matcha.
    MATCH TRUE
        CASE IS INTEGER =>
            r = "bool-num"
        CASE _ =>
            r = "bool-altro"
    END MATCH
    PRINT "m17="; r
END SUB
