' TAG: none
' EXPECT: is-num5=true|is-num0=false|is-true=true|is-false=false|is-strx=true|is-strempty=false|is-exp5=true|is-typ=true|is-mul=true|is-storebit=true|is-storedbl=true|is-nest1=true|is-nest2=true|is-nest3=true|is-arith=true
SUB Main()
    ' `IS <non-tipo>` è una CONDIZIONE: il risultato è la verità del LATO DESTRO (-1/0),
    ' il sinistro non entra nel calcolo (canone §3.2 di `Canone-SELECT-MATCH-IS.md`).
    ' Parità IL / PCodeVM / VM-C / C99Native su tutte le gambe.
    '
    ' Lo STORE di una condizione su BIT/DOUBLE vale -1/0 su tutte le gambe: su IL il
    ' risultato era già -1/0 ma lo store su BIT applicava una seconda negazione (dava 1).

    DIM a AS DOUBLE
    a = 5
    DIM t AS BIT
    t = 1
    DIM s AS STRING
    s = ""
    DIM c AS DOUBLE
    c = 2
    DIM n AS DOUBLE

    ' --- Lato destro: numero, flag, testo, espressione.
    PRINT "is-num5=" + truthword(a IS 5)
    PRINT "is-num0=" + truthword(a IS 0)
    PRINT "is-true=" + truthword(a IS TRUE)
    PRINT "is-false=" + truthword(a IS FALSE)
    PRINT "is-strx=" + truthword(a IS "x")
    PRINT "is-strempty=" + truthword(a IS "")
    PRINT "is-exp5=" + truthword(a IS (c + 3))

    ' --- Il TIPO a destra resta un test di tipo (non entra nel ramo-condizione).
    PRINT "is-typ=" + truthword(a IS DOUBLE)

    ' --- Il risultato è un numero -1/0 consumabile dall'aritmetica.
    n = (a IS 5) * 2
    PRINT "is-mul=" + truthword(n = -2)

    ' --- Store di una condizione su BIT e DOUBLE: -1/0, come le altre gambe.
    DIM rb AS BIT
    rb = a IS 5
    PRINT "is-storebit=" + truthword(rb = -1)
    DIM rd AS DOUBLE
    rd = a IS 5
    PRINT "is-storedbl=" + truthword(rd = -1)

    ' --- Annidamento con operatori logici e NOT.
    PRINT "is-nest1=" + truthword(t AND (a IS 5))
    PRINT "is-nest2=" + truthword((a IS 5) OR s)
    PRINT "is-nest3=" + truthword(NOT (a = 0))

    PRINT "is-arith=" + truthword(1 + (a IS 0) = 1)
END SUB

FUNCTION truthword(v AS DOUBLE) AS STRING
    IF v <> 0 THEN
        RETURN "true"
    END IF
    RETURN "false"
END FUNCTION