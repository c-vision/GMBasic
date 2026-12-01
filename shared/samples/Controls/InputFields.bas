' P7 blocco 9 — INPUT a campi: la scheda di un cliente arriva da un file
' (o da una lettura) e va NORMALIZZATA e VALIDATA con le regole dei campi del
' riferimento prima di essere usata. Le stesse regole sono quelle che @GET/READ
' applica alla conferma del campo: qui si usano da sole, senza finestra, cosi'
' il controllo gira identico su tutte e quattro le gambe (headless).
IMPORT GRAPHICS

SUB Main()
  DIM nome AS STRING
  DIM codice AS STRING
  DIM saldo AS STRING
  DIM nato AS STRING
  DIM grezzo AS STRING
  DIM motivo AS STRING

  ' ── i valori come sono stati digitati ────────────────────────────────
  grezzo = "  Ada Lovelace!!"
  nome = FIELD.TEXT(grezzo, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz ", 3, 40)

  codice = FIELD.MASK("AB123456", "AA-9999/99")     ' lettere, cifre, letterali
  saldo = FIELD.MONEY(" 12.345,67 ", 2)             ' importo in formato italiano
  nato = FIELD.DATE("10/12/15", 1)                  ' anno a 2 cifre -> 2015

  IF LEN(nome) = 0 THEN
    PRINT "nome rifiutato: "; FIELD.ERROR()
    EXIT SUB
  END IF

  PRINT "Cliente:  "; nome
  PRINT "Codice:   "; codice
  PRINT "Saldo:    "; saldo; " EUR"
  PRINT "Nato il:  "; nato

  ' ── un record sbagliato non passa: il motivo e' esplicito ────────────
  saldo = FIELD.MONEY("1.2.345", 2)
  motivo = FIELD.ERROR()
  PRINT "Saldo errato rifiutato: "; LEN(saldo) = 0
  PRINT "Motivo:   "; motivo

  nato = FIELD.DATE("31/04/2024", 1)
  PRINT "Data errata rifiutata: "; LEN(nato) = 0
  PRINT "Motivo:   "; FIELD.ERROR()

  ' ── la maschera accorcia e completa: "12345678" -> "12-3456/78" ──────
  PRINT "Maschera: "; FIELD.MASK("12345678", "99-9999/99")
END SUB
