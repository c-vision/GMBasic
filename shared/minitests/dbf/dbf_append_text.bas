' MiniTest DBF — APPEND FROM ... SDF | DELIMITED [WITH <char>|TAB|BLANK].
' Sorgente di TESTO (una riga per record), prima non supportata: SDF = campi a larghezza
' fissa (le lunghezze dello schema di destinazione, in ordine); DELIMITED = campi separati
' da un delimitatore (default ','), con valori quotati quando WITH specifica un carattere
' ("" = quote interno) — così un valore può contenere il delimitatore.
' EXPECT: sdf_recs= 2|s1=ALFA|s1c=ROMA|s2=BETA|s2c=MILA|d_recs= 2|d1=Rossi, Mario|d1n=via Roma, 1|d2=Bianchi|d2n=piazza X|d3=Anna|d3n=Via Verdi 2
IMPORT DBF
IMPORT IO

TYPE TSdf
  Nome AS STRING * 5
  Citta AS STRING * 4
END TYPE

TYPE TDelim
  Nome AS STRING * 20
  Note AS STRING * 20
END TYPE

SUB Main()
    DIM fs AS STRING
    DIM fd AS STRING
    DIM fu AS STRING
    DIM ds AS STRING
    DIM dd AS STRING
    DIM q AS STRING
    DIM h AS LONG
    fs = "/tmp/gmb_mt_aftext_sdf.txt"
    fd = "/tmp/gmb_mt_aftext_delim.txt"
    fu = "/tmp/gmb_mt_aftext_unq.txt"
    ds = "/tmp/gmb_mt_aftext_sdf.dbf"
    dd = "/tmp/gmb_mt_aftext_delim.dbf"
    KILL fs
    KILL fd
    KILL fu
    KILL ds
    KILL dd
    q = CHR(34)

    ' --- SDF: larghezza fissa 5 + 4, nessun separatore
    h = IO.FCREATE(fs)
    IO.FWRITE(h, "ALFA ROMA" + CHR(10) + "BETA MILA" + CHR(10))
    IO.FCLOSE(h)
    DBF CREATE ds FROM TYPE TSdf
    DBF USE ds ALIAS S EXCLUSIVE NEW
    DBF APPEND FROM fs SDF
    PRINT "sdf_recs="; DBF.LASTREC()
    DBF GO TOP
    PRINT "s1="; Nome
    PRINT "s1c="; Citta
    DBF SKIP 1
    PRINT "s2="; Nome
    PRINT "s2c="; Citta
    DBF CLOSE

    ' --- DELIMITED WITH "|": valori quotati, virgole DENTRO il valore
    h = IO.FCREATE(fd)
    IO.FWRITE(h, q + "Rossi, Mario" + q + "|" + q + "via Roma, 1" + q + CHR(10) + q + "Bianchi" + q + "|" + q + "piazza X" + q + CHR(10))
    IO.FCLOSE(h)
    DBF CREATE dd FROM TYPE TDelim
    DBF USE dd ALIAS D EXCLUSIVE NEW
    DBF APPEND FROM fd DELIMITED WITH "|"
    PRINT "d_recs="; DBF.LASTREC()
    DBF GO TOP
    PRINT "d1="; Nome
    PRINT "d1n="; Note
    DBF SKIP 1
    PRINT "d2="; Nome
    PRINT "d2n="; Note

    ' --- DELIMITED (virgola di default, valori non quotati)
    h = IO.FCREATE(fu)
    IO.FWRITE(h, "Anna,Via Verdi 2" + CHR(10))
    IO.FCLOSE(h)
    DBF APPEND FROM fu DELIMITED
    DBF GO BOTTOM
    PRINT "d3="; Nome
    PRINT "d3n="; Note
    DBF CLOSE
    KILL fs
    KILL fd
    KILL fu
    KILL ds
    KILL dd
END SUB
