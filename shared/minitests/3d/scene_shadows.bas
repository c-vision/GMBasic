' EXPECT: h0= 2067089004|flit0= 13948116  fsh0= 13948116|fh1= 1338741032|flit1= 13948116  fsh1= 2631720|n0= 2801957303|nlit0= 14013909  nsh0= 14013909|nh1= 1025540823|nlit1= 14013909  nsh1= 3026478|nh2= 1024319970|nmid= 2  nmidpx= 8553090  nmid0= 14013909  nmidsh= 3026478|keep= 2631720|err= 2  errkeep= 1338741032|hz= 2801957303
' scene_shadows — `SCENE SHADOWS 0..2` (M-SHADOWS): ombre della luce direzionale.
'
' La mappa d'ombra è una profondità ortografica 64×64 vista dalla direzione di
' `SCENE LIGHT`, ricostruita a ogni RENDER sull'AABB della geometria disegnata.
' Il sole è (0, 0.6, -0.8) a livello 255; il ricevente è un quad bianco nel
' piano z=0 (normale verso -z) e l'occludente un quad a z=-3, y 0.7..1.7: la
' sua ombra cade sul ricevente in y -1.55..-0.55 (righe 18..22 del target).
'
' Proprietà verificate (deterministiche):
'   1. face-lit: senza ombre il ricevente è 212 (0xD4D4D4 = 13948116); con
'      SHADOWS 1 la riga 12 resta 212 e la riga 20 scende all'ambiente 40
'      (0x282828 = 2631720), e l'hash del frame cambia (fh1 <> h0);
'   2. normali di vertice: luce per pixel 213 (0xD5D5D5 = 14013909) in luce,
'      46 (0x2E2E2E = 3026478) in ombra: il solo termine direzionale cede,
'      l'ambiente del 18% resta;
'   3. PCF 2×2: il bordo dell'ombra diventa morbido (almeno un pixel
'      intermedio fra 46 e 213) e l'hash cambia rispetto alla mappa dura;
'   4. SHADOWS 0 riporta l'hash esattamente a quello senza ombre (hz = n0);
'   5. la modalità sopravvive a SCENE RESET (stato del modulo 3D, come
'      DEBUG/AA/PICK): rimessa SHADOWS 1, il quadro ricostruito è in ombra;
'   6. un modo fuori 0..2 è un errore runtime catturabile (TRY/CATCH) e non
'      cambia la modalità corrente: il frame ri-renderizzato ha lo stesso hash
'      della mappa dura (fh1).
IMPORT SCENE

SUB Build(nrm)
  SCENE RESET
  SCENE VIEW 32, 32, 60
  SCENE OBJECT 255, 255, 255
  IF nrm THEN
    SCENE VERTEX -3, -4, 0, 0, 1, 0, 0, -1
    SCENE VERTEX  3, -4, 0, 1, 1, 0, 0, -1
    SCENE VERTEX  3,  4, 0, 1, 0, 0, 0, -1
    SCENE VERTEX -3,  4, 0, 0, 0, 0, 0, -1
  ELSE
    SCENE VERTEX -3, -4, 0, 0, 1
    SCENE VERTEX  3, -4, 0, 1, 1
    SCENE VERTEX  3,  4, 0, 1, 0
    SCENE VERTEX -3,  4, 0, 0, 0
  END IF
  SCENE QUAD 0, 3, 2, 1
  SCENE OBJECT 255, 255, 255
  IF nrm THEN
    SCENE VERTEX -3, 0.7, -3, 0, 1, 0, 0, -1
    SCENE VERTEX  3, 0.7, -3, 1, 1, 0, 0, -1
    SCENE VERTEX  3, 1.7, -3, 1, 0, 0, 0, -1
    SCENE VERTEX -3, 1.7, -3, 0, 0, 0, 0, -1
  ELSE
    SCENE VERTEX -3, 0.7, -3, 0, 1
    SCENE VERTEX  3, 0.7, -3, 1, 1
    SCENE VERTEX  3, 1.7, -3, 1, 0
    SCENE VERTEX -3, 1.7, -3, 0, 0
  END IF
  SCENE QUAD 0, 3, 2, 1
  SCENE CAMERA 0, 0, -6, 0, 0
  SCENE LIGHT 0, 0.6, -0.8, 255
END SUB

SUB Main()
  DIM y AS INTEGER
  DIM c AS LONG
  DIM nmid AS INTEGER
  DIM nmidpx AS LONG
  DIM r AS INTEGER

  ' ── 1. ombre spente: frame di riferimento (per faccia) ──────────────────
  Build(0)
  SCENE RENDER
  PRINT "h0="; SCENE.HASH()
  PRINT "flit0="; SCENE.PIXEL(16, 12); " fsh0="; SCENE.PIXEL(16, 20)

  ' ── 2. mappa dura (1): faccia in ombra = solo ambiente 40 ───────────────
  SCENE SHADOWS 1
  Build(0)
  SCENE RENDER
  PRINT "fh1="; SCENE.HASH()
  PRINT "flit1="; SCENE.PIXEL(16, 12); " fsh1="; SCENE.PIXEL(16, 20)

  ' ── 3. normali di vertice: luce per pixel 213 / ombra 46 ────────────────
  SCENE SHADOWS 0
  Build(1)
  SCENE RENDER
  PRINT "n0="; SCENE.HASH()
  PRINT "nlit0="; SCENE.PIXEL(16, 12); " nsh0="; SCENE.PIXEL(16, 20)

  SCENE SHADOWS 1
  Build(1)
  SCENE RENDER
  PRINT "nh1="; SCENE.HASH()
  PRINT "nlit1="; SCENE.PIXEL(16, 12); " nsh1="; SCENE.PIXEL(16, 20)

  ' ── 4. PCF 2×2: bordo morbido di un texel, hash diverso dalla dura ──────
  SCENE SHADOWS 2
  Build(1)
  SCENE RENDER
  PRINT "nh2="; SCENE.HASH()
  nmid = 0
  nmidpx = 0
  FOR y = 17 TO 23
    c = SCENE.PIXEL(16, y)
    IF c > 3026478 THEN
      IF c < 14013909 THEN
        nmid = nmid + 1
        nmidpx = c
      END IF
    END IF
  NEXT y
  PRINT "nmid="; nmid; " nmidpx="; nmidpx; " nmid0="; SCENE.PIXEL(16, 12);
  PRINT " nmidsh="; SCENE.PIXEL(16, 20)

  ' ── 5. sopravvive a RESET (stato del modulo 3D) ─────────────────────────
  SCENE SHADOWS 1
  Build(0)
  SCENE RENDER
  PRINT "keep="; SCENE.PIXEL(16, 20)

  ' ── 6. modo fuori 0..2: errore catturabile, modalità invariata ─────────
  r = 0
  TRY
    SCENE SHADOWS 3
    r = 1
  CATCH
    r = 2
  END TRY
  SCENE RENDER
  PRINT "err="; r; " errkeep="; SCENE.HASH()

  ' ── 7. ritorno a spento: stesso frame di partenza ───────────────────────
  SCENE SHADOWS 0
  Build(1)
  SCENE RENDER
  PRINT "hz="; SCENE.HASH()
END SUB
