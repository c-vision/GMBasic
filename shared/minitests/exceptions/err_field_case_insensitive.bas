' EXPECT: up= 11|lo= 11|desc=Division by zero|cup= 11|clo= 11|cdesc=Division by zero
' Accesso ai CAMPI di ERR e dell'errore catturato: CASE-INSENSITIVE, come per
' qualunque campo del linguaggio.
'
' Su PCode il dizionario dell'istanza ERR era l'unico creato con comparatore
' case-sensitive (le istanze UDT/CLASSE usano OrdinalIgnoreCase): `ERR.NUMBER`
' (maiuscolo) o `e.number` cadevano su chiave non trovata e davano VUOTO,
' mentre `ERR.Number` funzionava per coincidenza (la chiave canonica e' "Number").
' OP_LOAD_FIELD risolve per nome ESATTO sul dizionario, quindi la forma di lettura
' (nuda, in STR$, in CSTR, concatenata) non contava: contava solo il case del campo.
'
' Copre entrambe le vie: pseudo-variabile `ERR.NUMBER`/`ERR.number` in un handler
' ON ERROR GOTO, e i campi dell'errore catturato `e.Number`/`e.number` in TRY/CATCH.
SUB Main()
  ON ERROR GOTO H
  DIM x AS DOUBLE
  x = 1 / 0
H:
  PRINT "up="; ERR.NUMBER
  PRINT "lo="; ERR.number
  PRINT "desc="; ERR.DESCRIPTION
  ON ERROR GOTO 0
  TRY
    DIM y AS DOUBLE
    y = 1 / 0
  CATCH e AS ERR
    PRINT "cup="; e.Number
    PRINT "clo="; e.number
    PRINT "cdesc="; e.Description
  END TRY
END SUB
