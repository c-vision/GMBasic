' P7 blocco 9 — INPUT a campi: il campo VERO di `@GET TYPE "masked"/"currency"`, pilotato
' headless (nessuna finestra) dai tasti iniettati con SENDKEY. Verifica la catena completa:
' tasto → buffer di editing del loop READ → regola applicata alla conferma → variabile.
'
' Primo READ: la maschera rifiuta "12A" (una lettera dove serve una cifra), quindi il campo
' NON si conferma e resta aperto; i tre backspace correggono e "123456" diventa "123.456".
' L'importo "1.234,5" diventa la forma canonica "1234.50".
' Secondo READ: campo lasciato VUOTO -> conferma senza regola (0 caratteri).
' EXPECT: mask=123.456 money=1234.50|empty=0/0
IMPORT CONTROLS

SUB Main()
  DIM m AS STRING
  DIM c AS STRING
  DIM r1 AS STRING
  DIM r2 AS STRING

  ' campo 1 (masked): testo fuori regola -> rifiuto, poi correzione, poi conferma
  SENDKEY "12A" + CHR(13)
  SENDKEY CHR(8) + CHR(8) + CHR(8)
  SENDKEY "123456" + CHR(13)
  ' campo 2 (currency): separatore di gruppo + virgola decimale
  SENDKEY "1.234,5" + CHR(13)
  @ 1, 1 GET m TYPE "masked" PICTURE "999.999" SIZE 10
  @ 2, 1 GET c TYPE "currency" PICTURE "2" SIZE 10
  READ
  r1 = "mask=" + m + " money=" + c

  ' campi VUOTI: il campo vuoto conferma, nessuna regola da applicare
  m = ""
  c = ""
  SENDKEY CHR(13) + CHR(13)
  @ 1, 1 GET m TYPE "masked" PICTURE "999.999" SIZE 10
  @ 2, 1 GET c TYPE "currency" PICTURE "2" SIZE 10
  READ
  r2 = "empty=" + LTRIM(STR(LEN(m))) + "/" + LTRIM(STR(LEN(c)))

  PRINT r1
  PRINT r2
END SUB
