' MiniTest DBF — COPY TO ... SDF | DELIMITED [WITH <char>|TAB|BLANK].
' Esporta in TESTO (una riga per record visibile): SDF = campi a larghezza fissa dello
' schema (default tutti; FIELDS proietta per nome), numerici allineati a destra;
' DELIMITED = separatore (default ','), valori quotati se WITH specifica un carattere
' ("" = quote interno). FOR applica il filtro.
' EXPECT: sdf_eq=1|delim_q_eq=1|delim_eq=1|fields_for_eq=1
IMPORT DBF
IMPORT IO

TYPE TSdf
  Nome AS STRING * 5
  Citta AS STRING * 4
END TYPE

TYPE TDel
  Nome AS STRING * 20
  Note AS STRING * 30
END TYPE

SUB Main()
    DIM ps AS STRING
    DIM pd AS STRING
    DIM fs AS STRING
    DIM fq AS STRING
    DIM fd AS STRING
    DIM ff AS STRING
    DIM q AS STRING
    DIM t AS STRING
    q = CHR(34)
    ps = "/tmp/gmb_mt_cttext_src.dbf"
    pd = "/tmp/gmb_mt_cttext_del.dbf"
    fs = "/tmp/gmb_mt_cttext_sdf.txt"
    fq = "/tmp/gmb_mt_cttext_q.txt"
    fd = "/tmp/gmb_mt_cttext_d.txt"
    ff = "/tmp/gmb_mt_cttext_f.txt"
    KILL ps
    KILL pd
    KILL fs
    KILL fq
    KILL fd
    KILL ff

    ' --- SDF: larghezza fissa 5 + 4, valori corti riempiti di spazi
    DBF CREATE ps FROM TYPE TSdf
    DBF USE ps ALIAS S EXCLUSIVE NEW
    DBF APPEND RECORD {Nome: "ALFA", Citta: "ROMA"}
    DBF APPEND RECORD {Nome: "BETA", Citta: "MILA"}
    DBF APPEND RECORD {Nome: "CI", Citta: "NA"}
    DBF COPY TO fs SDF
    t = IO.READFILE(fs)
    IF t = "ALFA ROMA" + CHR(10) + "BETA MILA" + CHR(10) + "CI   NA  " + CHR(10) THEN
        PRINT "sdf_eq=1"
    ELSE
        PRINT "sdf_eq=0"
    END IF
    DBF CLOSE

    ' --- DELIMITED WITH "|": valori quotati, virgole e quote DENTRO il valore
    DBF CREATE pd FROM TYPE TDel
    DBF USE pd ALIAS D EXCLUSIVE NEW
    DBF APPEND RECORD {Nome: "Rossi, Mario", Note: "via " + q + "Roma" + q + ", 1"}
    DBF APPEND RECORD {Nome: "Anna", Note: "Via Verdi 2"}
    DBF COPY TO fq DELIMITED WITH "|"
    t = IO.READFILE(fq)
    IF t = q + "Rossi, Mario" + q + "|" + q + "via " + q + q + "Roma" + q + q + ", 1" + q + CHR(10) + q + "Anna" + q + "|" + q + "Via Verdi 2" + q + CHR(10) THEN
        PRINT "delim_q_eq=1"
    ELSE
        PRINT "delim_q_eq=0"
    END IF

    ' --- DELIMITED: virgola di default, valori NON quotati
    DBF COPY TO fd DELIMITED
    t = IO.READFILE(fd)
    IF t = "Rossi, Mario,via " + q + "Roma" + q + ", 1" + CHR(10) + "Anna,Via Verdi 2" + CHR(10) THEN
        PRINT "delim_eq=1"
    ELSE
        PRINT "delim_eq=0"
    END IF

    ' --- FIELDS + FOR: proiezione di un campo e filtro sul record
    DBF COPY TO ff FIELDS Nome FOR Nome = "Anna" DELIMITED
    t = IO.READFILE(ff)
    IF t = "Anna" + CHR(10) THEN
        PRINT "fields_for_eq=1"
    ELSE
        PRINT "fields_for_eq=0"
    END IF
    DBF CLOSE
    KILL ps
    KILL pd
    KILL fs
    KILL fq
    KILL fd
    KILL ff
END SUB
