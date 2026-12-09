' MiniTest DBF — SET EXACT governa l'operatore `=` (non solo SEEK).
' OFF (default): `=`/`<>` ignorano gli spazi FINALI (padding, non dati); `==` è sempre esatto.
' ON: `=`/`<>` sono esatti come `==`.
' EXPECT: eq1=-1 |ex1=-1 |eq2=-1 |ex2= 0|eq3= 0 |ex3= 0 |ne1=-1|eq4=-1 |ex4= 0 |eq5=-1 |ne2= 0
IMPORT DBF

TYPE TEx
    N AS LONG
END TYPE

SUB Main()
    DIM p AS STRING
    DIM a AS STRING
    DIM b AS STRING
    p = "/tmp/gmb_mt_exact.dbf"
    KILL p
    DBF CREATE p FROM TYPE TEx
    DBF USE p ALIAS E EXCLUSIVE NEW

    a = "AB"
    b = "AB  "
    PRINT "eq1="; (a = "AB"); "|ex1="; (a == "AB"); "|eq2="; (b = "AB"); "|ex2="; (b == "AB")

    DBF SET EXACT ON
    PRINT "eq3="; (b = "AB"); "|ex3="; (b == "AB"); "|ne1="; (a <> "AC")

    DBF SET EXACT OFF
    PRINT "eq4="; (b = "AB"); "|ex4="; (b == "AB"); "|eq5="; (a = b); "|ne2="; (a <> b)

    DBF CLOSE
    KILL p
END SUB
