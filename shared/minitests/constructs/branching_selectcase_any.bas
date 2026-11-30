' EXPECT: match-any-int=num|match-any-str=str|match-any-range=r0|match-any-range=r1|match-any-range-out=r2|match-any-else=else|select-any-int=num|select-any-str=str|select-any-nil=else|match-nil-any=nil|match-nil-else=notnil|true-is-str=cond|true-is-too=no|true-zero=no2|true-neg=yes|true-cmp=yes|true-range=in|true-range-lit=no2
SUB Main()
    ' SELECT CASE TRUE / MATCH TRUE: il test è una CONDIZIONE (scatta se VERA).
    ' IS: test di KIND runtime, identico su IL / PCodeVM / VM-C / C99Native.
    DIM a AS ANY
    a = 7
    MATCH a
        CASE 1 TO 2
            PRINT "match-any-range=no"
        CASE IS STRING
            PRINT "match-any-str=no"
        CASE IS INTEGER
            PRINT "match-any-int=num"
    END MATCH

    a = "x"
    MATCH a
        CASE IS INTEGER
            PRINT "match-any-int=no"
        CASE IS STRING
            PRINT "match-any-str=str"
    END MATCH

    MATCH a
        CASE IS STRING
            PRINT "match-any-range=r0"
        CASE 9 TO 2
            PRINT "match-any-range=no"
    END MATCH

    DIM n AS DOUBLE
    n = 5
    MATCH n
        CASE 1 TO 10
            PRINT "match-any-range=r1"
        CASE ELSE
            PRINT "match-any-range=no"
    END MATCH
    n = 42
    MATCH n
        CASE 1 TO 10
            PRINT "match-any-range-out=no"
        CASE ELSE
            PRINT "match-any-range-out=r2"
    END MATCH

    a = 3
    MATCH a
        CASE 99
            PRINT "match-any-else=no"
        CASE ELSE
            PRINT "match-any-else=else"
    END MATCH

    a = 7
    SELECT CASE a
        CASE IS STRING
            PRINT "select-any-int=no"
        CASE IS INTEGER
            PRINT "select-any-int=num"
        CASE ELSE
            PRINT "select-any-int=no2"
    END SELECT

    a = "txt"
    SELECT CASE a
        CASE IS INTEGER
            PRINT "select-any-str=no"
        CASE IS STRING
            PRINT "select-any-str=str"
    END SELECT

    a = NOTHING
    SELECT CASE a
        CASE IS INTEGER
            PRINT "select-any-nil=no"
        CASE IS STRING
            PRINT "select-any-nil=no2"
        CASE ELSE
            PRINT "select-any-nil=else"
    END SELECT

    a = NOTHING
    MATCH a
        CASE IS NOTHING
            PRINT "match-nil-any=nil"
        CASE ELSE
            PRINT "match-nil-any=no"
    END MATCH
    a = 4
    MATCH a
        CASE IS NOTHING
            PRINT "match-nil-else=no"
        CASE ELSE
            PRINT "match-nil-else=notnil"
    END MATCH

    a = "y"
    MATCH TRUE
        CASE a IS STRING
            PRINT "true-is-str=cond"
        CASE ELSE
            PRINT "true-is-str=no"
    END MATCH

    SELECT CASE TRUE
        CASE a IS INTEGER
            PRINT "true-is-too=no"
        CASE (1 = 2)
            PRINT "true-is-too=no2"
        CASE ELSE
            PRINT "true-is-too=no"
    END SELECT

    SELECT CASE TRUE
        CASE 0
            PRINT "true-zero=no"
        CASE ELSE
            PRINT "true-zero=no2"
    END SELECT

    SELECT CASE TRUE
        CASE -1
            PRINT "true-neg=yes"
        CASE ELSE
            PRINT "true-neg=no"
    END SELECT

    SELECT CASE TRUE
        CASE 3 > 1
            PRINT "true-cmp=yes"
        CASE ELSE
            PRINT "true-cmp=no"
    END SELECT

    SELECT CASE TRUE
        CASE -5 TO 0
            PRINT "true-range=in"
        CASE ELSE
            PRINT "true-range=no"
    END SELECT

    SELECT CASE TRUE
        CASE 5 TO 10
            PRINT "true-range-lit=no"
        CASE ELSE
            PRINT "true-range-lit=no2"
    END SELECT
END SUB