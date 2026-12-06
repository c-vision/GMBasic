' EXPECT: 1|2|3|ok
' sound_then_assign — l'assegnazione che segue un SOUND non perde più l'operando.
'
' Bug (solved) - VMC-SOUND-Corrompe-Assegnazione-Successiva: sulla gamba VM/C l'handler di
' OP_AUDIO_CMD parcheggiava il task (durata > 0) ma NON fermava il tick con il `return 0`
' che OP_SYSCALL/OP_CALL_BUILTIN fanno: il task restava BLOCKED e continuava a eseguire
' istruzioni sul worker, quindi `a = 1` subito dopo un SOUND lasciava `a` a nil (e `a = a + 1`
' lasciava il vecchio valore). Con durata 0 il park non scatta e il difetto non si vedeva:
' per questo il test usa 0.002 s (2 ms, muto: freq 0 e device mai aperto).
'
' Il difetto era SOLO della gamba VM/C (IL, PCode e C99Native erano corretti): qui il valore
' atteso è quello giusto, uguale sulle quattro gambe.

DIM a AS LONG, s AS STRING

SOUND 0, 0.002
a = 1
PRINT a

a = a + 1
PRINT a

SOUND 0, 0.002
a = a + 1
PRINT a

s = "ok"
PRINT s
