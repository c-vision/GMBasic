' EXPECT: 1|1|2|1
' MiniTest — VectorDB INDEXTEXT: codici IndexTextOutcome (fonte unica runtime C).
' Contratto della funzione (enum IndexTextOutcome): 0=Indexed (documento nuovo),
' 1=Updated (testo cambiato), 2=Skipped (testo identico), -1=errore.
'
' PERCHÉ NON 0|0|2|1. Il DB vive in <progetto>/work e il runner xUnit esegue le gambe
' PCode e IL NELLO STESSO PROCESSO condividendo la dir: la seconda gamba trova il
' documento già indicizzato. n0/n1 diventano quindi Indexed (0) su DB fresco oppure
' Updated/Skipped (1/2) su DB già popolato: l'oracolo verifica il CONTRATTO, non lo
' stato iniziale. Restano invece esatti: (a) re-index dello stesso testo = 2 (Skipped,
' idempotenza) e (b) testo cambiato = 1 (Updated).
IMPORT AI

SUB Main()
  DIM GMBWORK$ AS STRING = PROJECTFOLDER() + "/work"
    ' Il DB vive in <progetto>/work: la cartella non è nel checkout e l'harness la
    ' ripulisce prima di ogni gamba → senza MKDIR SQLite non apre il path e INDEXTEXT
    ' torna -1 su ogni chiamata.
    MKDIR GMBWORK$
    AI SET ACTIVE %EMBEDDING, "fixture-embedding"
    DIM n0 AS LONG = AI.INDEXTEXT(GMBWORK$ + "/vec.db", "ix", "s1", "il gatto dorme sul divano")
    PRINT IIF(n0 >= 0 AND n0 <= 2, 1, -9)
    DIM n1 AS LONG = AI.INDEXTEXT(GMBWORK$ + "/vec.db", "ix", "s2", "il cane corre nel parco")
    PRINT IIF(n1 >= 0 AND n1 <= 2, 1, -9)
    DIM n2 AS LONG = AI.INDEXTEXT(GMBWORK$ + "/vec.db", "ix", "s1", "il gatto dorme sul divano")
    PRINT IIF(n2 = 2, 2, -9)
    DIM n3 AS LONG = AI.INDEXTEXT(GMBWORK$ + "/vec.db", "ix", "s1", "il gatto dorme sul divano, russo")
    PRINT IIF(n3 = 1, 1, -9)
END SUB
