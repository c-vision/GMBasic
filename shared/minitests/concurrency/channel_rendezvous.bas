' EXPECT: pong= 1|ping= 2|fine
' Scambio BIDIREZIONALE fra due task su DUE canali unbuffered (uno per verso), con un
' WAITGROUP che rende deterministico "fine" dopo "ping".
' Perche' due canali e non uno: usare lo STESSO canale nei due versi va in deadlock su
' PCode (timeout 20s, processo appeso) e VM/C (exit 6 dopo "ping= 1") — difetto
' PRE-ESISTENTE di quelle gambe, riprodotto con un programma minimo indipendente da
' questo test (vedi Bugs/(open) - GPM-Canale-Bidirezionale-Deadlock-PCode-VMC).
' Cosa esercita, gamba per gamba: su C99Native (e su wasm, che usa lo stesso runtime) il
' canale cap 0 blocca anche il SEND, quindi il rendezvous e' pieno; su IL/PCode/VM-C il
' SEND non blocca (stesso difetto) e il park reale e' quello del RECEIVE su canale vuoto.
' L'output e' identico sulle quattro gambe.
' Ordine: Main riceve per primo (si parcheggia), il figlio invia 1, Main invia 2 sul
' secondo canale e il figlio lo riceve.
SUB Pinger(OUT AS CHANNEL OF INTEGER, IN AS CHANNEL OF INTEGER, WG AS WAITGROUP)
    SEND 1 TO OUT
    DIM v AS INTEGER
    RECEIVE v FROM IN
    PRINT "ping="; v
    DONE WG
END SUB

SUB Main()
    DIM A AS CHANNEL OF INTEGER
    DIM B AS CHANNEL OF INTEGER
    DIM WG AS WAITGROUP
    GO SUB Pinger(A, B, WG) IN WG

    DIM x AS INTEGER
    RECEIVE x FROM A
    PRINT "pong="; x
    SEND 2 TO B
    WAIT WG
    PRINT "fine"
END SUB
