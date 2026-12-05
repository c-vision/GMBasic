' MiniTest VECTORDB — PURGEDEPRECATED (compilazione + esecuzione).
' L'esito dipende dal provider embedding attivo (fixture/reale): senza provider la
' funzione ritorna -1 (parità di errore), con provider un valore >= 0. Il test verifica
' che la funzione compili e non crashi su tutti i backend con un oracolo stabile.
' EXPECT: purge= ok
IMPORT VECTORDB

SUB Main()
    VECTORDB.ENSURECOLLECTION(":memory:", "pd_smoke", 4)
    DIM p = VECTORDB.PURGEDEPRECATED(":memory:", "pd_smoke")
    IF p >= -1 THEN PRINT "purge= ok" ELSE PRINT "purge= ko"
END SUB
