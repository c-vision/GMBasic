' EXPECT: pong= 1|ping= 2|fine
' Rendezvous BIDIREZIONALE su canale unbuffered: nessuna delle due parti puo'
' proseguire senza l'altra, quindi il percorso e' un PARK reale (non un yield
' cooperativo) su tutte le gambe, wasm compresa (Asyncify).
' Main riceve per primo (si parcheggia), il figlio invia 1 (si sbloccano
' entrambi), poi Main invia 2 e il figlio lo riceve.
SUB Pinger(C AS CHANNEL OF INTEGER, WG AS WAITGROUP)
    SEND 1 TO C
    DIM v AS INTEGER
    RECEIVE v FROM C
    PRINT "ping="; v
    DONE WG
END SUB

SUB Main()
    DIM C AS CHANNEL OF INTEGER
    DIM WG AS WAITGROUP
    GO SUB Pinger(C, WG) IN WG

    DIM x AS INTEGER
    RECEIVE x FROM C
    PRINT "pong="; x
    SEND 2 TO C
    WAIT WG
    PRINT "fine"
END SUB
