' PortalHole.bas — buchi fra piani sovrapposti: `WORLD PORTALHOLE` e `WORLD.HOLES`.
'
' Il documento stacked.gmbscene ha due stanze sovrapposte in quota: la stanza 0
' (pavimento 0, soffitto 64) e la stanza 1 (pavimento 64, soffitto 128) sullo
' stesso rettangolo 0..128 × 0..128. WORLD PORTALHOLE apre un buco rettangolare
' nel soffitto della stanza bassa e nel pavimento di quella alta; WORLD.HOLES
' dice quanti buchi toccano un settore.
IMPORT WORLD

SUB Main()
  WORLD LOAD "worlds/stacked.gmbscene"
  PRINT "prima: buchi 0="; WORLD.HOLES(0); " 1="; WORLD.HOLES(1)

  ' Buco 48..80 × 48..80 fra la stanza bassa (0) e quella alta (1).
  WORLD PORTALHOLE 0, 48, 48, 80, 80, 1
  PRINT "dopo: buchi 0="; WORLD.HOLES(0); " 1="; WORLD.HOLES(1)

  ' Un secondo buco sovrapposto è rifiutato: il conteggio non cambia.
  WORLD PORTALHOLE 0, 48, 48, 80, 80, 1
  PRINT "sovrapposto: buchi 0="; WORLD.HOLES(0)

  ' Un settore inesistente risponde 0.
  PRINT "settore 2: buchi="; WORLD.HOLES(2)

  WORLD CLOSE
END SUB
