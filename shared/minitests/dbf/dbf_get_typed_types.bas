' MiniTest DBF — DBF GET su UDT tipizzata: valori DATE/CURRENCY/BIT/STRING identici sulle 4 gambe.
' Blinda i buchi chiusi il 2026-12-05: data scritta vuota dal VM/C (vm_val_csv senza DATETIME),
' data letta come stringa invece che OADate, CURRENCY che perdeva la scala nel push del membro,
' PRINT di un campo DATE di un TYPE sul C99 (seriale grezzo), STR(<data>) che esplodeva su IL
' e JSON che su IL/C99 perdeva CURRENCY ({}), DATE (seriale) e BIT (-1).
' Path ASSOLUTI (/tmp): la CWD differisce fra i backend. Il MiniTest è il proprio oracolo.
' EXPECT: dlen= 19 |sd= 46361|nlen= 8 |json={"D":"2026-12-05T00:00:00","N":1234.56,"L":true,"C":"abc"}
IMPORT DBF

TYPE TRigaTipi
    D AS DATE
    N AS CURRENCY
    L AS BIT
    C AS STRING * 10
END TYPE

SUB Main()
    DIM p AS STRING
    p = "/tmp/gmb_mt_get_typed_types.dbf"
    KILL p
    DBF CREATE p FROM TYPE TRigaTipi
    DBF USE p ALIAS T EXCLUSIVE NEW
    DBF APPEND RECORD {D: CTOD("05/12/2026"), N: 1234.56, L: TRUE, C: "abc"}
    DBF GO TOP
    DIM r AS TRigaTipi
    DBF GET r
    PRINT "dlen="; LEN(r.D); "|sd="; STR(r.D); "|nlen="; LEN(STR(r.N)); "|json="; JSON.STRINGIFY(r)
    DBF CLOSE DATABASES
END SUB
