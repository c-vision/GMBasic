' Oracle = golden: profilo G1 (piano C99Native-Wasm32-Wasi, F2). Sulle 4 gambe native e'
' un normale test di concorrenza (GO SUB + CHANNEL + GO SELECT + WAIT). Su wasm32-wasi la
' GPM stackful NON esiste: il programma deve FERMARSI con un errore esplicito e il codice
' d'uscita dedicato (69), non girare su un contesto finto. Lo verifica
' `tools/sh/wasm_test_boot.sh`, che tratta quell'esito come ATTESO (NON SUPPORTATO).
' Sintassi canone: samples/Concurrency/GoSelectSimple.bas
' EXPECT: ricevuto= 7|fine

SUB Produttore(C AS CHANNEL OF INTEGER, WG AS WAITGROUP)
    SEND 7 TO C
    DONE WG
END SUB

SUB Main()
    DIM C AS CHANNEL OF INTEGER
    DIM WG AS WAITGROUP
    GO SUB Produttore(C, WG) IN WG

    DIM Valore AS INTEGER
    GO SELECT
        CASE RECEIVE Valore FROM C:
            PRINT "ricevuto="; Valore
    END SELECT

    WAIT WG
    PRINT "fine"
END SUB
