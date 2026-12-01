' EXPECT: drawn= 2|tris= 0|pos= 1|posback= 1|move= 1|moveback= 1|tex= 1|texback= 1|off= 1|offback= 1|light= 1|lightback= 1|trans= 1|transback= 1|badthing= 2|badtex= 2|badslot= 2
' SCENE v2 — verbi per-thing (piano §4.2): `SCENE THING POS|MOVE|TEX|OFF|LIGHT|TRANS` e
' `SCENE TEXTURE n, <sorgente>` col banco degli otto slot.
'
' Il thing è un billboard dichiarato con `SCENE THING n, x, y, z, w, h`; i sei verbi ne
' cambiano UN aspetto senza ridichiararlo. Le verifiche sono di STATO (hash del frame,
' DRAWN, TRIS) e sono di andata e ritorno: il verbo cambia il disegno, il verbo opposto
' riporta l'hash esattamente a quello di partenza. Nessun confronto sui singoli pixel.
'
' Il banco delle texture: `SCENE TEXTURE n, celle` carica lo slot n (1..8) e lo rende
' corrente; `SCENE THING TEX n, tex` sceglie 0 = corrente, 1..8 = slot per QUEL thing.
' Slot fuori range, thing inesistente e UV fuori scala sono errori BASIC catturabili.
IMPORT SCENE

SUB Main()
  DIM h0 AS DOUBLE
  DIM h1 AS DOUBLE
  DIM r AS LONG

  SCENE RESET
  SCENE VIEW 64, 32, 60
  SCENE CAMERA 0, 0, -6, 0, 0

  ' Due slot distinti: 1 = scacchiera 4x4, 2 = 8x8 (caricarlo lo rende corrente).
  SCENE TEXTURE 1, 4
  SCENE TEXTURE 2, 8
  SCENE THING 1, 0, 0, 0, 2, 2
  SCENE RENDER
  PRINT "drawn="; SCENE.DRAWN()
  PRINT "tris="; SCENE.TRIS()
  h0 = SCENE.HASH()

  ' POS: base assoluta. Andata e ritorno (il MOVE sotto è relativo alla base).
  SCENE THING POS 1, 0, 0, 2
  SCENE RENDER
  h1 = SCENE.HASH()
  r = 0
  IF h1 <> h0 THEN r = 1
  PRINT "pos="; r
  SCENE THING POS 1, 0, 0, 0
  SCENE RENDER
  h1 = SCENE.HASH()
  r = 0
  IF h1 = h0 THEN r = 1
  PRINT "posback="; r

  ' MOVE: base += delta, quindi +1 e -1 tornano al punto di partenza.
  SCENE THING MOVE 1, 1, 0, 0
  SCENE RENDER
  h1 = SCENE.HASH()
  r = 0
  IF h1 <> h0 THEN r = 1
  PRINT "move="; r
  SCENE THING MOVE 1, -1, 0, 0
  SCENE RENDER
  h1 = SCENE.HASH()
  r = 0
  IF h1 = h0 THEN r = 1
  PRINT "moveback="; r

  ' TEX: 1 = primo slot (scacchiera 4), 0 = slot corrente (2 → 8).
  SCENE THING TEX 1, 1
  SCENE RENDER
  h1 = SCENE.HASH()
  r = 0
  IF h1 <> h0 THEN r = 1
  PRINT "tex="; r
  SCENE THING TEX 1, 0
  SCENE RENDER
  h1 = SCENE.HASH()
  r = 0
  IF h1 = h0 THEN r = 1
  PRINT "texback="; r

  ' OFF: scostamento delle UV in unità di texture (0.05 = meno di una cella su 8).
  SCENE THING OFF 1, 0.05, 0
  SCENE RENDER
  h1 = SCENE.HASH()
  r = 0
  IF h1 <> h0 THEN r = 1
  PRINT "off="; r
  SCENE THING OFF 1, 0, 0
  SCENE RENDER
  h1 = SCENE.HASH()
  r = 0
  IF h1 = h0 THEN r = 1
  PRINT "offback="; r

  ' LIGHT: luce base del thing (0 = nero, 255 = piena).
  SCENE THING LIGHT 1, 0
  SCENE RENDER
  h1 = SCENE.HASH()
  r = 0
  IF h1 <> h0 THEN r = 1
  PRINT "light="; r
  SCENE THING LIGHT 1, 255
  SCENE RENDER
  h1 = SCENE.HASH()
  r = 0
  IF h1 = h0 THEN r = 1
  PRINT "lightback="; r

  ' TRANS: fusione al 50% col fondo (M-PALALPHA), spenta di default.
  SCENE THING TRANS 1, on
  SCENE RENDER
  h1 = SCENE.HASH()
  r = 0
  IF h1 <> h0 THEN r = 1
  PRINT "trans="; r
  SCENE THING TRANS 1, off
  SCENE RENDER
  h1 = SCENE.HASH()
  r = 0
  IF h1 = h0 THEN r = 1
  PRINT "transback="; r

  ' Errori: mai un no-op silenzioso. Thing inesistente, slot inesistente.
  r = 0
  TRY
    SCENE THING POS 9, 0, 0, 0
    r = 1
  CATCH
    r = 2
  END TRY
  PRINT "badthing="; r

  r = 0
  TRY
    SCENE THING TEX 1, 99
    r = 1
  CATCH
    r = 2
  END TRY
  PRINT "badtex="; r

  r = 0
  TRY
    SCENE TEXTURE 9, 4
    r = 1
  CATCH
    r = 2
  END TRY
  PRINT "badslot="; r
END SUB
