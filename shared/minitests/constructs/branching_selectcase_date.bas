' EXPECT: sel-date-range=inrange|sel-date-gte=gte|sel-date-eq=eq|sel-date-isdt=isdate|sel-date-notint=notint|sel-date-numrange=nonnum|sel-date-else=else|sel-empty-isdt=notdate|sel-empty-int=notint|sel-empty-range=out|mat-date-range=inrange|mat-date-isdt=isdate|mat-empty-isdt=notdate|is-date-var=yes|is-date-empty=no|is-date-int=no
SUB Main()
    ' SELECT CASE / MATCH su DATE — canone §3.1.1 di `Canone-SELECT-MATCH-IS.md`:
    '  - DATE valorizzata = KIND 7 (il test `IS DATE` è vero);
    '  - DATE vuota (seriale OADate 0) = né data né numero;
    '  - range e comparazioni confrontano il seriale del selettore con quello dell'operando.
    ' CTOD in forma ISO (AAAA-MM-GG): l'unica parsata allo stesso modo dalle 4 gambe.
    DIM d AS DATE
    d = CTOD("2024-06-15")

    SELECT CASE d
        CASE CTOD("2024-01-01") TO CTOD("2024-12-31")
            PRINT "sel-date-range=inrange"
        CASE ELSE
            PRINT "sel-date-range=out"
    END SELECT

    SELECT CASE d
        CASE IS >= CTOD("2024-06-01")
            PRINT "sel-date-gte=gte"
        CASE ELSE
            PRINT "sel-date-gte=lt"
    END SELECT

    SELECT CASE d
        CASE CTOD("2024-06-15")
            PRINT "sel-date-eq=eq"
        CASE ELSE
            PRINT "sel-date-eq=neq"
    END SELECT

    SELECT CASE d
        CASE IS DATE
            PRINT "sel-date-isdt=isdate"
        CASE ELSE
            PRINT "sel-date-isdt=notdate"
    END SELECT

    SELECT CASE d
        CASE IS INTEGER
            PRINT "sel-date-notint=no"
        CASE ELSE
            PRINT "sel-date-notint=notint"
    END SELECT

    ' Un range NUMERICO su un selettore DATA non è un numero: canone §3.1.1.
    SELECT CASE d
        CASE 0 TO 10
            PRINT "sel-date-numrange=numrange"
        CASE ELSE
            PRINT "sel-date-numrange=nonnum"
    END SELECT

    ' CASE ELSE = ramo di default del MATCH.
    MATCH d
        CASE IS STRING
            PRINT "sel-date-else=no"
        CASE ELSE
            PRINT "sel-date-else=else"
    END MATCH

    ' DATE VUOTA: né data né numero, nessun range la contiene.
    DIM e AS DATE
    SELECT CASE e
        CASE IS DATE
            PRINT "sel-empty-isdt=isdate"
        CASE ELSE
            PRINT "sel-empty-isdt=notdate"
    END SELECT
    SELECT CASE e
        CASE IS INTEGER
            PRINT "sel-empty-int=no"
        CASE ELSE
            PRINT "sel-empty-int=notint"
    END SELECT
    SELECT CASE e
        CASE CTOD("2024-01-01") TO CTOD("2024-12-31")
            PRINT "sel-empty-range=inrange"
        CASE ELSE
            PRINT "sel-empty-range=out"
    END SELECT

    MATCH d
        CASE CTOD("2024-01-01") TO CTOD("2024-12-31")
            PRINT "mat-date-range=inrange"
        CASE ELSE
            PRINT "mat-date-range=out"
    END MATCH
    MATCH d
        CASE IS DATE
            PRINT "mat-date-isdt=isdate"
        CASE ELSE
            PRINT "mat-date-isdt=notdate"
    END MATCH
    MATCH e
        CASE IS DATE
            PRINT "mat-empty-isdt=isdate"
        CASE ELSE
            PRINT "mat-empty-isdt=notdate"
    END MATCH

    ' Operatore IS fuori da SELECT/MATCH: stesso KIND del valore.
    PRINT "is-date-var=" + IIF(d IS DATE, "yes", "no")
    PRINT "is-date-empty=" + IIF(e IS DATE, "yes", "no")
    PRINT "is-date-int=" + IIF(d IS INTEGER, "yes", "no")
END SUB