' ColorLightTone.bas — luci colorate (`SCENE LIGHT dx, dy, dz, livello, r, g, b`)
' e tonemap Reinhard (`AI SET OPTION "scene.tone", "1"`).
'
' Un pavimento e un cubo bianchi sotto un sole arancione: la tinta dell'oggetto
' resta bianca e il colore arriva dalla direzionale; con il tonemap acceso gli
' alti si comprimono (bianco 255 → 170) e la scena resta confrontabile fra le
' quattro gambe. Deterministico e headless.
IMPORT AI WITH ALIAS
IMPORT SCENE

SUB Build()
  SCENE RESET
  SCENE VIEW 64, 48, 55
  SCENE TEXTURE 4
  SCENE OBJECT 230, 230, 230
  SCENE VERTEX -6, 0, -6, 0, 0
  SCENE VERTEX -6, 0,  6, 0, 4
  SCENE VERTEX  6, 0,  6, 4, 4
  SCENE VERTEX  6, 0, -6, 4, 0
  SCENE QUAD 0, 1, 2, 3
  SCENE OBJECT 255, 255, 255
  SCENE BOX -1, 0, -1, 1, 2, 1
  SCENE OBJPOS 0, 0, 0, 25
  SCENE CAMERA 5, 4, -7, -35, -18
  SCENE LIGHT 0.4, 0.9, 0.2, 235, 255, 180, 90
END SUB

SUB Main()
  AI SET OPTION "scene.tone", ""
  Build()
  SCENE RENDER
  PRINT "luce colorata: px="; SCENE.PIXEL(32, 24); " hash="; SCENE.HASH()

  AI SET OPTION "scene.tone", "1"
  Build()
  SCENE RENDER
  PRINT "tonemap on: px="; SCENE.PIXEL(32, 24); " hash="; SCENE.HASH()

  AI SET OPTION "scene.tone", ""
  Build()
  SCENE LIGHT 0.4, 0.9, 0.2, 235
  SCENE RENDER
  PRINT "luce bianca: px="; SCENE.PIXEL(32, 24); " hash="; SCENE.HASH()
END SUB
