' EXPECT: m1=tre|m2=wild|m3=range|m4=gt|m5=stringa|m6=altro|m7=neg
' MATCH ... END MATCH (pattern matching stile Rust): valore semplice, wildcard `CASE _`,
' range `lo TO hi`, `CASE IS <op> val` e CASE su stringa. Stessi attesi su IL / PCodeVM /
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
END SUB
