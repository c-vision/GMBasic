' TAG: none
' EXPECT: ctod-iso=20240615|ctod-us=20201225|ctod-dmy=20200101|tn-today1=DATETIME|tn-dim-dt=DATETIME|tn-dim-time=DATETIME|tn-dim-date=DATETIME|fn-isdate=-1|fn-int= 0|fn-dtos=20240615|fn-match=isdate|any-isdate=-1|any-int= 0|any-dtos=20240615|any-tn=DATETIME|arr-isdate=-1|arr-int= 0|arr-dtos=20240615|sel-empty-isdt=notdate|sel-empty-int=notint|num-isdate= 0|num-isint=-1|date-vs-date=-1|date-minus= 0
SUB Main()
    ' Parità DATE sul KIND fra IL / PCodeVM / VM-C / C99Native — canone §3.1.1 di
    ' `Canone-SELECT-MATCH-IS.md`. Copre: CTOD (3 forme), TYPENAME di DATE/DATETIME/TIME,
    ' TYPENAME(TODAY()+1), funzione utente AS DATE (valore scalare e in un ANY), elemento
    ' di array ANY, DATE vuota, numero nudo e confronto data-vs-data.

    ' --- CTOD: dd/MM/yyyy con disambiguazione per valore, più la forma ISO.
    PRINT "ctod-iso=" + DTOS(CTOD("2024-06-15"))
    PRINT "ctod-us=" + DTOS(CTOD("12/25/2020"))
    PRINT "ctod-dmy=" + DTOS(CTOD("01/01/2020"))

    ' --- TYPENAME: DATE / DATETIME / TIME hanno tutti KIND DATETIME.
    PRINT "tn-today1=" + TYPENAME(TODAY() + 1)
    DIM dt AS DATETIME
    DIM tm AS TIME
    DIM d AS DATE
    d = CTOD("2026-11-30")
    PRINT "tn-dim-dt=" + TYPENAME(dt)
    PRINT "tn-dim-time=" + TYPENAME(tm)
    PRINT "tn-dim-date=" + TYPENAME(d)

    ' --- Funzione utente AS DATE: il valore scalare NON va ridotto al tipo statico.
    PRINT "fn-isdate=" + STR(mkdate() IS DATE)
    DIM r AS DATE
    r = mkdate()
    PRINT "fn-int=" + STR(r IS INTEGER)
    PRINT "fn-dtos=" + DTOS(r)
    MATCH r
        CASE IS DATE
            PRINT "fn-match=isdate"
        CASE ELSE
            PRINT "fn-match=notdate"
    END MATCH

    ' --- Valore ANY: va boxato col KIND reale.
    DIM x AS ANY
    x = CTOD("2024-06-15")
    PRINT "any-isdate=" + STR(x IS DATE)
    PRINT "any-int=" + STR(x IS INTEGER)
    PRINT "any-dtos=" + DTOS(x)
    PRINT "any-tn=" + TYPENAME(x)

    ' --- Elemento di array ANY: stesso boxing della variabile scalare.
    DIM a(2) AS ANY
    a(0) = CTOD("2024-06-15")
    PRINT "arr-isdate=" + STR(a(0) IS DATE)
    PRINT "arr-int=" + STR(a(0) IS INTEGER)
    PRINT "arr-dtos=" + DTOS(a(0))

    ' --- DATE vuota: né data né numero.
    DIM e AS DATE
    SELECT CASE e
        CASE IS DATE
            PRINT "sel-empty-isdt=isdate"
        CASE ELSE
            PRINT "sel-empty-isdt=notdate"
    END SELECT
    SELECT CASE e
        CASE IS INTEGER
            PRINT "sel-empty-int=isint"
        CASE ELSE
            PRINT "sel-empty-int=notint"
    END SELECT

    ' --- Un numero nudo non è mai data.
    DIM n AS DOUBLE
    n = 45000
    PRINT "num-isdate=" + STR(n IS DATE)
    PRINT "num-isint=" + STR(n IS INTEGER)

    ' --- Confronto fra due date: uguaglianza e differenza numerica in giorni.
    PRINT "date-vs-date=" + STR(d = CTOD("2026-11-30"))
    PRINT "date-minus=" + STR(d - CTOD("2026-11-29") - 1)
END SUB

FUNCTION mkdate AS DATE
    RETURN CTOD("2024-06-15")
END FUNCTION