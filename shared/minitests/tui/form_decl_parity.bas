' EXPECT: n= 3  n0=nome t0=text n2=attivo t2=checkbox f= 1  fno=-1  v= 0  v2= 42  txt=Ada maggiorenne= 0  bad=caught dup=caught clear= 0  v3=-1
' FORMDECL (P7 blocco 7): la UI DICHIARATIVA. Una descrizione YAML diventa i controlli
' del form esistente (nessun secondo modello di widget) e i valori restano legati al
' descrittore: SET scrive il double del widget, PUT il testo, le letture rileggono.
' Deterministico e headless: nessuna finestra, gli handle sono quelli del registry form.
' Canone delle letture: descrizione assente, nome o indice ignoto rendono -1 (numeriche)
' o "" (testuali), come LAYER/CANVAS; le scritture e LOAD sollevano un errore catturabile.
IMPORT GRAPHICS

SUB Main()
  DIM y AS STRING
  DIM N AS LONG

  ' ── descrizione: un testo, un intero con intervallo, una casella ────────────────
  y = "title: Anagrafica" + CHR$(10)
  y = y + "fields:" + CHR$(10)
  y = y + "  - type: text" + CHR$(10)
  y = y + "    name: nome" + CHR$(10)
  y = y + "    label: Nome" + CHR$(10)
  y = y + "  - type: int" + CHR$(10)
  y = y + "    name: eta" + CHR$(10)
  y = y + "    min: 0" + CHR$(10)
  y = y + "    max: 120" + CHR$(10)
  y = y + "  - type: checkbox" + CHR$(10)
  y = y + "    name: attivo" + CHR$(10)

  FORMDECL LOAD y
  PRINT "n="; FORMDECL.COUNT();
  PRINT " n0="; FORMDECL.NAME(0); " t0="; FORMDECL.TYPE(0);
  PRINT " n2="; FORMDECL.NAME(2); " t2="; FORMDECL.TYPE(2);
  PRINT " f="; FORMDECL.FIND("eta"); " fno="; FORMDECL.FIND("ignoto");
  PRINT " v="; FORMDECL.VALUE("eta");

  FORMDECL SET "eta", 42
  FORMDECL PUT "nome", "Ada"
  PRINT " v2="; FORMDECL.VALUE("eta"); " txt="; FORMDECL.TEXT("nome");
  PRINT " maggiorenne="; FORMDECL.VALUE("attivo");

  ' ── un nome che non c'e' e' un errore esplicito, non un comando muto ───────────
  PRINT " bad=";
  TRY
    FORMDECL SET "ignoto", 1
    PRINT "no-error";
  CATCH
    PRINT "caught";
  END TRY

  ' ── una descrizione sbagliata e' rifiutata PER INTERO (tipo sconosciuto) ──────
  PRINT " dup=";
  TRY
    FORMDECL LOAD "fields:" + CHR$(10) + "  - type: hologram" + CHR$(10) + "    name: x"
    PRINT "no-error";
  CATCH
    PRINT "caught";
  END TRY

  ' ── CLEAR azzera il form e dimentica la descrizione: le letture tornano a -1 ──
  FORMDECL CLEAR
  PRINT " clear="; FORMDECL.COUNT(); " v3="; FORMDECL.VALUE("eta")
END SUB
