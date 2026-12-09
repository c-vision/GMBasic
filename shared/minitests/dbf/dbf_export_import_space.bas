' MiniTest DBF — EXPORT/IMPORT CSV e JSON: valori con virgola, apici e SPAZIO INIZIALE.
' Lo spazio iniziale di un campo carattere e' DATO (solo il padding finale va tolto);
' prima l'export usava un trim a due lati e `" spaced "` diventava `"spaced"` (perdita di
' dato nel round-trip). Inoltre IL/PCode facevano EXPORT/IMPORT con implementazioni
' gestite (CoreDb/JsonSerializer) diverse dal motore C usato da VM/C e C99: ora le aree
' DBF passano SEMPRE dal motore C (una sola fonte).
' EXPECT: c1=a,b/ 1|c2=he said "hi"/ 2|c3= spaced/ 3|c4=/ 4|j1=a,b/ 1|j2=he said "hi"/ 2|j3= spaced/ 3|j4=/ 4
IMPORT DBF
IMPORT IO

TYPE TX
    K AS STRING * 20
    N AS LONG
END TYPE

SUB Main()
    DIM p AS STRING
    DIM q AS STRING
    p = "/tmp/gmb_p_exim.dbf"
    q = "/tmp/gmb_p_exim2.dbf"
    KILL p
    KILL q
    KILL "/tmp/gmb_p_exim.csv"
    KILL "/tmp/gmb_p_exim.json"
    DBF CREATE p FROM TYPE TX
    DBF USE p ALIAS S EXCLUSIVE NEW
    DBF APPEND RECORD {K: "a,b", N: 1}
    DBF APPEND RECORD {K: "he said ""hi""", N: 2}
    DBF APPEND RECORD {K: " spaced ", N: 3}
    DBF APPEND RECORD {K: "", N: 4}
    DBF EXPORT TO "/tmp/gmb_p_exim.csv" AS CSV
    DBF CREATE q FROM TYPE TX
    DBF USE q ALIAS D EXCLUSIVE NEW
    DBF IMPORT D FROM "/tmp/gmb_p_exim.csv" AS CSV
    DBF GO TOP
    PRINT "c1="; K; "/"; STR(N)
    DBF SKIP 1
    PRINT "c2="; K; "/"; STR(N)
    DBF SKIP 1
    PRINT "c3="; K; "/"; STR(N)
    DBF SKIP 1
    PRINT "c4="; K; "/"; STR(N)
    ' JSON round-trip su un secondo file
    DBF SELECT S
    DBF EXPORT TO "/tmp/gmb_p_exim.json" AS JSON
    DBF CREATE "/tmp/gmb_p_exim3.dbf" FROM TYPE TX
    DBF USE "/tmp/gmb_p_exim3.dbf" ALIAS J EXCLUSIVE NEW
    DBF IMPORT J FROM "/tmp/gmb_p_exim.json" AS JSON
    DBF GO TOP
    PRINT "j1="; K; "/"; STR(N)
    DBF SKIP 1
    PRINT "j2="; K; "/"; STR(N)
    DBF SKIP 1
    PRINT "j3="; K; "/"; STR(N)
    DBF SKIP 1
    PRINT "j4="; K; "/"; STR(N)
    DBF CLOSE DATABASES
    KILL p
    KILL q
    KILL "/tmp/gmb_p_exim3.dbf"
    KILL "/tmp/gmb_p_exim.csv"
    KILL "/tmp/gmb_p_exim.json"
END SUB
