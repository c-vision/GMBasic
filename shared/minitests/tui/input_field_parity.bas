' P7 blocco 9 — INPUT a campi: le REGOLE dei quattro campi del riferimento.
' Sono letture pure e deterministiche (nessun tasto, nessun display): lo stesso
' motore che @GET/READ usa per convalidare il campo confermato. Rifiuto = "",
' motivo in FIELD.ERROR().
' EXPECT: text=Ada|mask=123.456|money=1234.50|date=25/12/2024|reject= 0  reason=giorno 30 non valido per il mese 2 (max 29)|short= 0  reason=testo di 1 caratteri, minimo 2
IMPORT GRAPHICS

SUB Main()
  DIM t AS STRING
  DIM m AS STRING
  DIM c AS STRING
  DIM d AS STRING
  DIM bad AS STRING
  DIM e AS STRING
  DIM r AS STRING

  ' testo: filtro dei caratteri ammessi + lunghezze
  t = FIELD.TEXT("Ada! 42", "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz", 2, 10)
  ' maschera posizionale: cifre nei segnaposto, letterale inserito
  m = FIELD.MASK("123456", "999.999")
  ' importo: separatore di gruppo rimosso, frazione completata
  c = FIELD.MONEY("1.234,5", 2)
  ' data: anno a 2 cifre espanso dal secolo
  d = FIELD.DATE("25/12/24", 1)

  ' rifiuti: il testo resta vuoto e il motivo e' dichiarato
  bad = FIELD.DATE("30/02/2024", 1)
  e = FIELD.ERROR()
  r = FIELD.TEXT("A", "", 2, 10)

  PRINT "text="; t
  PRINT "mask="; m
  PRINT "money="; c
  PRINT "date="; d
  PRINT "reject="; LEN(bad); " reason="; e
  PRINT "short="; LEN(r); " reason="; FIELD.ERROR()
END SUB
