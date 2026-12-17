' PostFX.bas — post-effect sul frame: `SCENE FX 0..3` (M-FX).
'
' Un pannello bianco su fondo scuro, con la camera ferma: la vignette scurisce
' i bordi e lascia il centro, l'FXAA-lite ammorbidisce il bordo del pannello.
' Ogni modalità ricostruisce la scena con Build() (SCENE RESET): lo stato di FX
' resta. Alla fine FX 0 spegne il post-effect.
IMPORT SCENE

SUB Build()
  SCENE RESET
  SCENE VIEW 64, 48, 55
  SCENE OBJECT 255, 255, 255
  SCENE VERTEX -3, -2, 0, 0, 0
  SCENE VERTEX  3, -2, 0, 1, 0
  SCENE VERTEX  3,  2, 0, 1, 1
  SCENE VERTEX -3,  2, 0, 0, 1
  SCENE QUAD 0, 3, 2, 1
  SCENE CAMERA 0, 0, -6, 0, 0
END SUB

SUB Main()
  SCENE FX 0
  Build()
  SCENE RENDER
  PRINT "spento:  centro="; SCENE.PIXEL(32, 24); " angolo="; SCENE.PIXEL(0, 0);
  PRINT "  hash="; SCENE.HASH()

  SCENE FX 1
  Build()
  SCENE RENDER
  PRINT "vignette: centro="; SCENE.PIXEL(32, 24); " angolo="; SCENE.PIXEL(0, 0);
  PRINT "  hash="; SCENE.HASH()

  SCENE FX 2
  Build()
  SCENE RENDER
  PRINT "fxaa:    centro="; SCENE.PIXEL(32, 24); " angolo="; SCENE.PIXEL(0, 0);
  PRINT "  hash="; SCENE.HASH()

  SCENE FX 3
  Build()
  SCENE RENDER
  PRINT "entrambi: centro="; SCENE.PIXEL(32, 24); " angolo="; SCENE.PIXEL(0, 0);
  PRINT "  hash="; SCENE.HASH()

  SCENE FX 0
END SUB
