' EXPECT: p0= 954468504  c= 16711680  k= 988969  e10= 988969  e11= 16711680|p1= 2932350360  c= 65280|p2= 811339544  c= 16711808|occ= 16777215|front= 16711680|reset= 16777215|before= 16711680|clear= 255|err= 2  err2= 2  ec= 16711680
' scene_particle — `SCENE PARTICLE n, x, y, z, size, r, g, b` (M-PARTICLE).
'
' Particella billboard: quadrato colorato di lato `size` centrato in (x, y, z),
' sempre rivolto alla camera, con depth test. Target 32x32, camera 0,0,-6, fov 60,
' fondo 0x0F1729 = 988969.
'
' Proprietà verificate (deterministiche):
'   1. p0: una scena di sole particelle si disegna; centro rosso 16711680,
'      angolo fondo 988969, pixel 10 fondo e pixel 11 rosso (bordo del quadrato);
'   2. p1: riscrivere lo slot 0 cambia colore (verde 65280) e hash;
'   3. p2: colore 300,-5,127.6 clampato e arrotondato a 255,0,128 = 16711808;
'   4. occ/front: un quad bianco a z=-1 copre la particella a z=0; a z=-2 la
'      particella è davanti e vince (depth test);
'   5. reset: SCENE RESET azzera le particelle (centro bianco del quad);
'   6. clear: SCENE CLEAR azzera le particelle (resta solo la blu nuova);
'   7. err/err2: slot 64 e lato 0 sono errori catturabili e non toccano lo slot 0.
IMPORT SCENE

SUB BuildQuad()
  SCENE RESET
  SCENE VIEW 32, 32, 60
  SCENE OBJECT 255, 255, 255
  SCENE VERTEX -2, -2, -1, 0, 0
  SCENE VERTEX  2, -2, -1, 1, 0
  SCENE VERTEX  2,  2, -1, 1, 1
  SCENE VERTEX -2,  2, -1, 0, 1
  SCENE QUAD 0, 3, 2, 1
  SCENE CAMERA 0, 0, -6, 0, 0
END SUB

SUB Main()
  DIM r AS INTEGER, r2 AS INTEGER

  ' 1. solo particella: il render non è "scena vuota"
  SCENE RESET
  SCENE VIEW 32, 32, 60
  SCENE CAMERA 0, 0, -6, 0, 0
  SCENE PARTICLE 0, 0, 0, 0, 2, 255, 0, 0
  SCENE RENDER
  PRINT "p0="; SCENE.HASH(); " c="; SCENE.PIXEL(16, 16); " k="; SCENE.PIXEL(0, 0);
  PRINT " e10="; SCENE.PIXEL(10, 16); " e11="; SCENE.PIXEL(11, 16)

  ' 2. riscrittura dello slot
  SCENE PARTICLE 0, 0, 0, 0, 2, 0, 255, 0
  SCENE RENDER
  PRINT "p1="; SCENE.HASH(); " c="; SCENE.PIXEL(16, 16)

  ' 3. clamp e arrotondamento del colore
  SCENE PARTICLE 0, 0, 0, 0, 2, 300, -5, 127.6
  SCENE RENDER
  PRINT "p2="; SCENE.HASH(); " c="; SCENE.PIXEL(16, 16)

  ' 4. depth test contro un quad bianco
  BuildQuad()
  SCENE PARTICLE 0, 0, 0, 0, 2, 255, 0, 0
  SCENE RENDER
  PRINT "occ="; SCENE.PIXEL(16, 16)
  SCENE PARTICLE 0, 0, 0, -2, 2, 255, 0, 0
  SCENE RENDER
  PRINT "front="; SCENE.PIXEL(16, 16)

  ' 5. RESET azzera le particelle
  BuildQuad()
  SCENE RENDER
  PRINT "reset="; SCENE.PIXEL(16, 16)

  ' 6. CLEAR azzera le particelle (la rossa nello slot 0 non resta)
  SCENE PARTICLE 0, 0, 0, -2, 2, 255, 0, 0
  SCENE RENDER
  PRINT "before="; SCENE.PIXEL(16, 16)
  SCENE CLEAR
  SCENE PARTICLE 1, 0, 0, -2, 2, 0, 0, 255
  SCENE RENDER
  PRINT "clear="; SCENE.PIXEL(16, 16)

  ' 7. errori catturabili: slot fuori 0..63 e lato non positivo
  SCENE RESET
  SCENE VIEW 32, 32, 60
  SCENE CAMERA 0, 0, -6, 0, 0
  SCENE PARTICLE 0, 0, 0, 0, 2, 255, 0, 0
  r = 0
  TRY
    SCENE PARTICLE 64, 0, 0, 0, 2, 0, 255, 0
    r = 1
  CATCH
    r = 2
  END TRY
  r2 = 0
  TRY
    SCENE PARTICLE 0, 0, 0, 0, 0, 0, 255, 0
    r2 = 1
  CATCH
    r2 = 2
  END TRY
  SCENE RENDER
  PRINT "err="; r; " err2="; r2; " ec="; SCENE.PIXEL(16, 16)
END SUB
