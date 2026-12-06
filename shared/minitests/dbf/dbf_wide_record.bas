' MiniTest DBF — RECORD LARGO (>4096 byte): 20 campi C da 250 = 5001 byte di payload.
' Prima `gmb_db_dbf_get_field`/`append` avevano un record fisso da 4096: un record piu'
' largo non si leggeva ne' si scriveva. Ora il record e' su heap (dimensione reale).
' EXPECT: recsize>4096=-1|len_f01= 250|len_f20= 250|first=yyyy|last=zzzz
IMPORT DBF
IMPORT IO

TYPE TWide
    ID AS LONG
    F01 AS STRING * 250
    F02 AS STRING * 250
    F03 AS STRING * 250
    F04 AS STRING * 250
    F05 AS STRING * 250
    F06 AS STRING * 250
    F07 AS STRING * 250
    F08 AS STRING * 250
    F09 AS STRING * 250
    F10 AS STRING * 250
    F11 AS STRING * 250
    F12 AS STRING * 250
    F13 AS STRING * 250
    F14 AS STRING * 250
    F15 AS STRING * 250
    F16 AS STRING * 250
    F17 AS STRING * 250
    F18 AS STRING * 250
    F19 AS STRING * 250
    F20 AS STRING * 250
END TYPE

SUB Main()
    DIM p AS STRING
    DIM y AS STRING
    DIM z AS STRING
    p = "/tmp/gmb_mt_wide.dbf"
    KILL p
    y = ""
    z = ""
    FOR i = 1 TO 5
        y = y + "yyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyy"
        z = z + "zzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzz"
    NEXT
    DBF CREATE p FROM TYPE TWide
    DBF USE p ALIAS W EXCLUSIVE NEW
    DBF APPEND RECORD {ID: 1, F01: y, F02: y, F03: y, F04: y, F05: y, F06: y, F07: y, F08: y, F09: y, F10: y, F11: y, F12: y, F13: y, F14: y, F15: y, F16: y, F17: y, F18: y, F19: y, F20: z}
    PRINT "recsize>4096="; (DBF.RECSIZE() > 4096)
    PRINT "len_f01="; LEN(DBF.LOOKUP("F01", "1", "ID", "W"))
    PRINT "len_f20="; LEN(DBF.LOOKUP("F20", "1", "ID", "W"))
    PRINT "first="; LEFT$(DBF.LOOKUP("F01", "1", "ID", "W"), 4)
    PRINT "last="; RIGHT$(DBF.LOOKUP("F20", "1", "ID", "W"), 4)
    DBF CLOSE
    KILL p
END SUB
