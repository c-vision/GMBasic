' TAG: none
' EXPECT: true-and0= 0|true-or-else= 0|true-not= 0|true-and1= 1|true-or-else= 1|true-not-else= 1|true-and2= 2|true-or= 2|true-not= 2
SUB Main()
    ' `SELECT CASE TRUE` con una CONDIZIONE composta: il caso è la VERITÀ della condizione
    ' (regola §5.1 del canone `Canone-SELECT-MATCH-IS.md`). `AND`/`OR`/`NOT` producono il
    ' canone -1/0 in DOUBLE, quindi il test `!= 0` dev'essere fatto con uno zero DOUBLE:
    ' con un int32 l'IL è di tipo misto e, in virgola mobile, `-1.0 > 0.0` è FALSO (il caso
    ' non scattava). Parità IL / PCodeVM / VM-C / C99Native.
    DIM nn AS DOUBLE
    DIM ii AS INTEGER

    FOR ii = 0 TO 2
        nn = ii

        SELECT CASE TRUE
            CASE nn <= 0
                PRINT "true-and0="; ii
            CASE nn > 0 AND nn < 2
                PRINT "true-and1="; ii
            CASE ELSE
                PRINT "true-and2="; ii
        END SELECT

        SELECT CASE TRUE
            CASE nn < 0 OR nn > 1
                PRINT "true-or="; ii
            CASE ELSE
                PRINT "true-or-else="; ii
        END SELECT

        SELECT CASE TRUE
            CASE NOT (nn = 1)
                PRINT "true-not="; ii
            CASE ELSE
                PRINT "true-not-else="; ii
        END SELECT
    NEXT ii
END SUB
