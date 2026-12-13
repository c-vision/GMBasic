' MiniTest TYPES — LIST OF DATETIME: l'elemento è reso come DATA in FOR EACH, indicizzazione,
' TYPENAME e assegnazione a una variabile DATE (parità 4/4).
' Difetti corretti:
'   - C99Native (gmb_c99_emit.c): `DIM l AS LIST OF DATETIME` marcava l'elemento come
'     elem_class="DATETIME" → FOR EACH emetteva il ramo BOXED (gmb_val_t) e `PRINT d`
'     produceva `gmb_print_double(gmb_val_t)` (C non compilabile); l'indicizzazione `l(i)`
'     non era riconosciuta come data.
'   - VM/C (gmb_builtin.c gmb_bf_275 DATEVALUE): la coercizione emessa dal codice P-Code per
'     `x AS DATETIME = <num|date>` trattava un argomento NUMERICO come stringa VUOTA →
'     gmb_dt_datevalue("") = 0 (30/12/1899). Ora un argomento numerico è identità (seriale OADate).
' EXPECT: len= 2|tn=LIST`1|e=02/01/2024 00:00:00:DATETIME|e=04/03/2024 00:00:00:DATETIME|idx=02/01/2024 00:00:00|tn0=DATETIME|x=02/01/2024 00:00:00|z=04/03/2024 00:00:00
SUB Main()
  DIM l AS LIST OF DATETIME
  l.Add(DATETIME.CTOD("2024-01-02"))
  l.Add(DATETIME.CTOD("2024-03-04"))
  PRINT "len="; LEN(l)
  PRINT "tn="; TYPENAME(l)
  FOR EACH d IN l
    PRINT "e="; d; ":"; TYPENAME(d)
  NEXT
  PRINT "idx="; l(0)
  PRINT "tn0="; TYPENAME(l(0))
  DIM x AS DATETIME = l(0)
  PRINT "x="; x
  DIM z AS DATETIME
  z = l(1)
  PRINT "z="; z
END SUB
