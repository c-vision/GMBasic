' EXPECT: v1=uno|v2=lista|v3=range|v4=gt|v5=altrove|v6=altro|v7=ne-y|v8=ordine
SUB Main()
    DIM r AS STRING
    ' SELECT CASE su STRINGA: valore, lista, range e comparazione sul medesimo selettore
    ' (il locale del selettore deve essere string, non double: conv.r8 su un riferimento e
    ' IL non valido). Stessi attesi su IL / PCodeVM / VM-C / C99Native.
    SELECT CASE "alfa"
        CASE "alfa"
            r = "uno"
        CASE "beta", "gamma"
            r = "lista"
        CASE "delta" TO "epsilon"
            r = "range"
        CASE IS > "y"
            r = "gt"
        CASE ELSE
            r = "altro"
    END SELECT
    PRINT "v1="; r

    SELECT CASE "beta"
        CASE "alfa"
            r = "uno"
        CASE "beta", "gamma"
            r = "lista"
        CASE "delta" TO "epsilon"
            r = "range"
        CASE ELSE
            r = "altro"
    END SELECT
    PRINT "v2="; r

    SELECT CASE "epsilon"
        CASE "alfa"
            r = "uno"
        CASE "delta" TO "epsilon"
            r = "range"
        CASE ELSE
            r = "altro"
    END SELECT
    PRINT "v3="; r

    SELECT CASE "zeta"
        CASE "alfa"
            r = "uno"
        CASE "delta" TO "epsilon"
            r = "range"
        CASE IS > "y"
            r = "gt"
        CASE ELSE
            r = "altro"
    END SELECT
    PRINT "v4="; r

    ' Sotto il limite inferiore del range: NON deve combaciare (ordinale, non solo <= finale)
    SELECT CASE "alfa"
        CASE "delta" TO "epsilon"
            r = "range"
        CASE ELSE
            r = "altrove"
    END SELECT
    PRINT "v5="; r

    SELECT CASE "gamma"
        CASE "alfa"
            r = "uno"
        CASE IS > "y"
            r = "gt"
        CASE ELSE
            r = "altro"
    END SELECT
    PRINT "v6="; r

    ' CASE IS <> su stringa
    SELECT CASE "mu"
        CASE IS <> "mu"
            r = "eq"
        CASE ELSE
            r = "ne-y"
    END SELECT
    PRINT "v7="; r

    ' Il ramo numerico resta invariato
    SELECT CASE 7
        CASE 1, 2
            r = "piccolo"
        CASE 3 TO 10
            r = "ordine"
        CASE ELSE
            r = "altro"
    END SELECT
    PRINT "v8="; r
END SUB