' ShadowMap.bas — ombre della luce direzionale (`SCENE SHADOWS 0..2`).
'
' Un pavimento e un cubo bianchi sotto un sole obliquo: il cubo proietta la
' sua ombra sul pavimento con la mappa dura (1) e col bordo morbido del PCF 2×2
' (2); spento (0) il frame torna quello di prima. Deterministico e headless.
IMPORT SCENE

SUB Build()
  SCENE RESET
  SCENE VIEW 64, 48, 55
  SCENE OBJECT 230, 230, 230
  SCENE VERTEX -6, 0, -6, 0, 0
  SCENE VERTEX -6, 0,  6, 0, 4
  SCENE VERTEX  6, 0,  6, 4, 4
  SCENE VERTEX  6, 0, -6, 4, 0
  SCENE QUAD 0, 1, 2, 3
  SCENE OBJECT 255, 255, 255
  SCENE BOX -1, 2.2, -1, 1, 2, 1
  SCENE OBJPOS 0, 0, 0, 25
  SCENE CAMERA 5, 4, -7, -35, -18
  SCENE LIGHT 0.4, 0.9, 0.2, 235
END SUB

SUB Main()
  SCENE SHADOWS 0
  Build()
  SCENE RENDER
  PRINT "spente: px="; SCENE.PIXEL(32, 24); " hash="; SCENE.HASH()

  SCENE SHADOWS 1
  Build()
  SCENE RENDER
  PRINT "dure: px="; SCENE.PIXEL(32, 24); " hash="; SCENE.HASH()

  SCENE SHADOWS 2
  Build()
  SCENE RENDER
  PRINT "pcf: px="; SCENE.PIXEL(32, 24); " hash="; SCENE.HASH()

  SCENE SHADOWS 0
END SUB
