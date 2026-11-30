' MiniTest IO — IO.FCREATE TRONCA il file esistente (FileMode.Create, canone IL).
' Il bug: la gamba C (runtime condiviso) apriva "w+" senza troncare, quindi un contenuto
' nuovo più CORTO lasciava la coda vecchia oltre la fine del file (recon_stdlib --headers
' corrompeva i file StdLib.*.cs con un frammento duplicato in coda).
' Path assoluto: la CWD differisce fra i backend.
'
' EXPECT: [xx]| 2|[z]| 1|residuo: 0
IMPORT IO

SUB Main()
    DIM path AS STRING
    path = "/tmp/gmb_mt_fcreate_truncate.txt"

    DIM h AS LONG, t AS STRING
    h = IO.FCREATE(path)
    IO.FWRITE(h, "AAAABBBBCCCC")
    IO.FCLOSE(h)

    ' riscrittura più CORTA: la coda vecchia non deve restare
    h = IO.FCREATE(path)
    IO.FWRITE(h, "xx")
    IO.FCLOSE(h)
    t = IO.READFILE(path)
    PRINT "["; t; "]|"; LEN(t)

    ' secondo ciclo: contenuto lungo, poi un solo carattere
    h = IO.FCREATE(path)
    IO.FWRITE(h, "DOPO-LUNGO")
    IO.FCLOSE(h)
    h = IO.FCREATE(path)
    IO.FWRITE(h, "z")
    IO.FCLOSE(h)
    t = IO.READFILE(path)
    PRINT "["; t; "]|"; LEN(t)
    IF INSTR(t, "UNGO") = 0 THEN PRINT "residuo: 0" ELSE PRINT "residuo: si"
END SUB
