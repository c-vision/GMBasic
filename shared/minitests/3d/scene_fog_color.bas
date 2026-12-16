' EXPECT: black= 8421504|red= 16744576|clamp= 16744640|explicit= 16744640|full= 660510|zero= 16777215|frac= 726047|big= 16711935|back= 8421504|neutral= 16777215|err= 2  errkeep= 16744576|derr= 2|derrkeep= 16744576
' scene_fog_color — `SCENE FOG d [, r, g, b]` (M-FOG/M-FOG-COLOR).
'
' Stesso quad di scene_fog (z = 0, camera a z = -3): al centro k = 0.5.
'   1. black=: `SCENE FOG 6` (1 argomento) resta la nebbia nera di sempre → 128
'      per canale = 0x808080 = 8421504;
'   2. red=: `SCENE FOG 6, 255, 0, 0` fonde ogni canale verso il colore:
'      lv_c = round(lv_c*k + fog_c*(1-k)) → (255,128,128) = 0xFF8080 = 16744576;
'   3. clamp=: `SCENE FOG 6, 300, -5, 128` → colori clampati a (255, 0, 128);
'   4. explicit=: stessa scena con (255, 0, 128) → (255,128,192) = 0xFF80C0
'      = 16744640 e clamp = explicit;
'   5. full=: `SCENE FOG 3, 10, 20, 30` oltre la distanza (k = 0) → colore pieno
'      0x0A141E = 660510;
'   6. zero=: `SCENE FOG 0, 255, 0, 0` spegne la nebbia → scena bianca 16777215;
'   7. frac=: colori frazionari `10.6, 20.4, 30.5` arrotondati a (11, 20, 31) →
'      0x0B141F = 726047;
'   8. big=: colori finiti enormi `1e30, -1e30, 1e30` limitati a (255, 0, 255) →
'      0xFF00FF = 16711935;
'   9. back=: un `SCENE FOG 6` a 1 argomento riporta il colore a nero → 8421504;
'  10. neutral=: dopo `RESET` la nebbia è spenta e la scena torna bianca 16777215;
'  11. err=: colore non finito catturabile con TRY/CATCH;
'      errkeep=: il comando fallito non cambia la nebbia precedente (16744576);
'  12. derr=: distanza negativa con 4 argomenti catturabile con TRY/CATCH;
'      derrkeep=: anche questo comando fallito non cambia la nebbia (16744576).
IMPORT SCENE

SUB Build()
  SCENE VIEW 16, 16, 60
  SCENE OBJECT 255, 255, 255
  SCENE VERTEX -2, -2, 0, 0, 1
  SCENE VERTEX  2, -2, 0, 1, 1
  SCENE VERTEX  2,  2, 0, 1, 0
  SCENE VERTEX -2,  2, 0, 0, 0
  SCENE QUAD 0, 3, 2, 1
  SCENE CAMERA 0, 0, -3, 0, 0
END SUB

SUB Main()
  DIM black AS LONG
  DIM red AS LONG
  DIM clamp AS LONG
  DIM explicit AS LONG
  DIM full AS LONG
  DIM zero AS LONG
  DIM frac AS LONG
  DIM big AS LONG
  DIM back AS LONG
  DIM neutral AS LONG
  DIM r AS LONG
  DIM errkeep AS LONG
  DIM derr AS LONG
  DIM derrkeep AS LONG

  Build()
  SCENE FOG 6
  SCENE RENDER
  black = SCENE.PIXEL(8, 8)

  Build()
  SCENE FOG 6, 255, 0, 0
  SCENE RENDER
  red = SCENE.PIXEL(8, 8)

  SCENE FOG 6, 300, -5, 128
  SCENE RENDER
  clamp = SCENE.PIXEL(8, 8)

  SCENE FOG 6, 255, 0, 128
  SCENE RENDER
  explicit = SCENE.PIXEL(8, 8)

  SCENE FOG 3, 10, 20, 30
  SCENE RENDER
  full = SCENE.PIXEL(8, 8)

  SCENE FOG 0, 255, 0, 0
  SCENE RENDER
  zero = SCENE.PIXEL(8, 8)

  SCENE FOG 3, 10.6, 20.4, 30.5
  SCENE RENDER
  frac = SCENE.PIXEL(8, 8)

  SCENE FOG 3, 1e30, -1e30, 1e30
  SCENE RENDER
  big = SCENE.PIXEL(8, 8)

  SCENE FOG 6
  SCENE RENDER
  back = SCENE.PIXEL(8, 8)

  SCENE RESET
  Build()
  SCENE RENDER
  neutral = SCENE.PIXEL(8, 8)

  SCENE FOG 6, 255, 0, 0
  r = 0
  TRY
    SCENE FOG 6, 255, (1e308*10 - 1e308*10), 0
    r = 1
  CATCH
    r = 2
  END TRY
  SCENE RENDER
  errkeep = SCENE.PIXEL(8, 8)

  SCENE FOG 6, 255, 0, 0
  derr = 0
  TRY
    SCENE FOG -1, 0, 255, 0
    derr = 1
  CATCH
    derr = 2
  END TRY
  SCENE RENDER
  derrkeep = SCENE.PIXEL(8, 8)

  PRINT "black="; black
  PRINT "red="; red
  PRINT "clamp="; clamp
  PRINT "explicit="; explicit
  PRINT "full="; full
  PRINT "zero="; zero
  PRINT "frac="; frac
  PRINT "big="; big
  PRINT "back="; back
  PRINT "neutral="; neutral
  PRINT "err="; r; " errkeep="; errkeep
  PRINT "derr="; derr
  PRINT "derrkeep="; derrkeep
END SUB
