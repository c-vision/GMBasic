' EXPECT: h0= 0|h1= 0|a0= 1|a1= 1|h2= 0|bad= 1|ov= 1|re= 0|up= 1
' world_portalhole — WORLD PORTALHOLE apre un buco fra due settori sovrapposti in quota
' (soffitto del basso = pavimento dell'alto) e WORLD.HOLES(settore) conta i buchi che
' toccano il settore. Il documento stacked.gmbscene ha due stanze sovrapposte (0..64 e
' 64..128) sullo stesso rettangolo 0..128 × 0..128.
'
' Proprietà verificate (deterministiche):
'   1. h0/h1: prima di dichiarare il buco nessun settore ne ha;
'   2. a0/a1: il buco 48..80 × 48..80 fra 0 e 1 tocca entrambi i settori;
'   3. h2: un settore inesistente risponde 0;
'   4. bad: settore uguale (0, 0) è rifiutato, il conteggio resta 1;
'   5. ov: lo stesso rettangolo sovrapposto è rifiutato, il conteggio resta 1;
'   6. re: un nuovo LOAD azzera i buchi del mondo precedente;
'   7. up: l'ordine dei settori è normalizzato (1, 0 vale come 0, 1).
IMPORT WORLD
SUB Main()
  WORLD LOAD "worlds/stacked.gmbscene"
  PRINT "h0="; WORLD.HOLES(0)
  PRINT "h1="; WORLD.HOLES(1)

  WORLD PORTALHOLE 0, 48, 48, 80, 80, 1
  PRINT "a0="; WORLD.HOLES(0)
  PRINT "a1="; WORLD.HOLES(1)
  PRINT "h2="; WORLD.HOLES(2)

  WORLD PORTALHOLE 0, 48, 48, 80, 80, 0
  PRINT "bad="; WORLD.HOLES(0)

  WORLD PORTALHOLE 0, 48, 48, 80, 80, 1
  PRINT "ov="; WORLD.HOLES(0)

  WORLD LOAD "worlds/stacked.gmbscene"
  PRINT "re="; WORLD.HOLES(0)

  WORLD PORTALHOLE 1, 48, 48, 80, 80, 0
  PRINT "up="; WORLD.HOLES(1)
END SUB
