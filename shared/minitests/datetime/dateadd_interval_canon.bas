' EXPECT: add_d=03-20-2024|add_m=04-15-2024|add_y=03-15-2025|add_yy=03-15-2025|add_yyyy=03-15-2025|diff_d= 74|diff_y= 4|diff_yyyy= 4|badadd=caught|baddiff=caught|done
'
' DATEADD/DATEDIFF — canone UNICO degli intervalli: token corti `d`,`h`,`n`,`s`,`m` +
' varianti d'anno `y`/`yy`/`yyy`/`yyyy` (case-insensitive), sia per DATEADD sia per DATEDIFF.
' Un intervallo NON canonico (es. "month"/"minute") è un ERRORE catturabile da ON ERROR su
' TUTTE le gambe.
' Prima: il runtime C (VM-C/C99) accettava il solo PRIMO carattere → `DATEADD("minute",…)`
' aggiungeva un MESE in silenzio (IL/PCode lanciavano); DATEDIFF (IlRuntime) accettava
' "day"/"month" e per un token ignoto restituiva i GIORNI in silenzio. Ora la logica è una
' sola: gmb_dt_interval_code (runtime C) + DateUtils/IlRuntime (C#), con lo stesso set.
SUB TestBadAdd(d AS DATE)
  DIM x AS DATE
  ON ERROR GOTO Bad
  x = DATEADD("minute", 1, d)
  PRINT "badadd=noerr"
  EXIT SUB
Bad:
  PRINT "badadd=caught"
END SUB

SUB TestBadDiff(d AS DATE)
  DIM n AS DOUBLE
  ON ERROR GOTO Bad
  n = DATEDIFF("minute", d, d)
  PRINT "baddiff=noerr"
  EXIT SUB
Bad:
  PRINT "baddiff=caught"
END SUB

SUB Main()
  DIM d AS DATE
  d = DATEVALUE("2024-03-15")
  PRINT "add_d="; DTOC(DATEADD("d", 5, d))
  PRINT "add_m="; DTOC(DATEADD("m", 1, d))
  PRINT "add_y="; DTOC(DATEADD("y", 1, d))
  PRINT "add_yy="; DTOC(DATEADD("yy", 1, d))
  PRINT "add_yyyy="; DTOC(DATEADD("yyyy", 1, d))
  PRINT "diff_d="; DATEDIFF("d", DATEVALUE("2024-01-01"), d)
  PRINT "diff_y="; DATEDIFF("y", DATEVALUE("2020-01-01"), d)
  PRINT "diff_yyyy="; DATEDIFF("yyyy", DATEVALUE("2020-01-01"), d)
  CALL TestBadAdd(d)
  CALL TestBadDiff(d)
  PRINT "done"
END SUB
