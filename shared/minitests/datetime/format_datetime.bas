' MiniTest DATETIME — formato canonico di data/ora ("dd/MM/yyyy HH:mm:ss").
'
' È il formato che PRINT usa per i valori DATA/ORA (prima la gamba C99 stampava il NUMERO
' SERIALE OADate: "46327.7783564815" invece di "01/11/2026 18:40:53", divergenza trovata sul
' sample Http/HttpRoutes.bas che logga NOW()). Il test usa date FISSE costruite con
' DATESERIAL + TIMESERIAL (DATEVALUE restituisce solo la data, senza ora) per avere un
' oracolo deterministico su tutte e 4 le gambe.
'
' EXPECT: d=02/01/2026 03:04:05|date=02/01/2026|iso=2026-01-02T03:04:05|len= 19|month-end=31/01/2026|dtoc=01-02-2026|serial=46024.000000|pct=4602400.00%|tnum=0.127836|thms=03:04:05|numhms=18:00:00|halfhms=12:00:00|strdmy=15/06/2024|strhms=18:30:00
IMPORT DATETIME

SUB Main()
  DIM d AS DATETIME
  d = DATETIME.DATESERIAL(2026, 1, 2) + DATETIME.TIMESERIAL(3, 4, 5)

  ' (1) formato completo usato dal PRINT dei valori DATA/ORA
  PRINT "d="; FORMAT(d, "dd/MM/yyyy HH:mm:ss")

  ' (2) sola data
  PRINT "date="; FORMAT(d, "dd/MM/yyyy")

  ' (3) forma ISO (canone JSON)
  PRINT "iso="; FORMAT(d, "yyyy-MM-ddTHH:mm:ss")

  ' (4) lunghezza del formato canonico (19 caratteri, niente suffissi/spazi)
  DIM s AS STRING
  s = FORMAT(d, "dd/MM/yyyy HH:mm:ss")
  PRINT "len="; LEN(s)

  ' (5) fine mese (EOMONTH senza secondo argomento: il mese opzionale deve valere 0)
  PRINT "month-end="; FORMAT(DATETIME.EOMONTH(DATETIME.DATEVALUE("2026-01-15")), "dd/MM/yyyy")

  ' (6) forma compatta yyyyMMdd
  PRINT "dtoc="; DATETIME.DTOC(DATETIME.DATEVALUE("2026-01-02"))

  ' (7) maschera NUMERICA ('#'/'0') su un valore DATA/ORA: si formatta il SERIALE OADate,
  '     come le gambe C (gmb_format: il ramo "custom numeric" precede i token data/ora).
  '     Prima su IL FORMAT(d, "0.000000") dava "0.000000" (bug aperto 2026-11-01).
  DIM d2 AS DATE
  d2 = DATETIME.DATESERIAL(2026, 1, 2)
  PRINT "serial="; FORMAT(d2, "0.000000")
  PRINT "pct="; FORMAT(d2, "0.00%")

  ' (8) TIME: seriale = frazione di giornata (0.xxx), come TIMESERIAL delle gambe C
  DIM t AS TIME
  t = DATETIME.TIMESERIAL(3, 4, 5)
  PRINT "tnum="; FORMAT(t, "0.000000")
  PRINT "thms="; FORMAT(t, "HH:mm:ss")

  ' (9) NUMERO con maschera ORA: il numero è un seriale OADate, quindi vale l'ora del
  '     giorno. Prima era l'ultimo residuo di `FORMAT` (§5.1 del canone): IL dava
  '     "00:00:00" e le gambe C "30/12/1899"; ora è identico sulle quattro gambe.
  PRINT "numhms="; FORMAT(45000.75, "HH:mm:ss")
  PRINT "halfhms="; FORMAT(0.5, "HH:mm:ss")

  ' (10) STRINGA con maschera ORA: una stringa NON è un seriale e non si converte in
  '      data — il testo si restituisce com'è (FormatUtils.FormatValue, canone 4 gambe).
  '      Prima VM-C/C99 passavano il solo numero (0.0) e stampavano "00:00:00".
  PRINT "strdmy="; FORMAT("15/06/2024", "HH:mm:ss")
  PRINT "strhms="; FORMAT("18:30:00", "HH:mm:ss")
END SUB
