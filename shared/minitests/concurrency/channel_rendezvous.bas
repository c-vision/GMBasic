' EXPECT: pong= 1|ping= 2|fine
' Rendezvous BIDIREZIONALE con DUE canali unbuffered (uno per verso): nessuna delle due
' parti puo' proseguire senza l'altra, quindi il percorso e' un PARK reale (non un yield
' cooperativo) su tutte le gambe, wasm compresa (Asyncify).
' Due canali e non uno: l'uso dello STESSO canale nei due versi va in deadlock su PCode
' (timeout 20s) e VM/C ("all goroutines are asleep") — difetto PRE-ESISTENTE di quelle
' gambe, riprodotto con un programma minimo indipendente da questo test; con due canali
' unidirezionali le quattro gambe danno lo stesso output.
' Ordine: Main riceve per primo (si parcheggia), il figlio invia 1 (si sbloccano
' entrambi), Main invia 2 sul secondo canale e il figlio lo riceve; il WAITGROUP rende
' deterministico "fine" dopo "ping".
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
