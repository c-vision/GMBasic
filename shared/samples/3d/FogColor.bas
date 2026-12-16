' FogColor.bas — nebbia colorata: `SCENE FOG d, r, g, b` (M-FOG-COLOR).
'
' Un pannello bianco lontano: con `FOG d` la luce va verso il nero, con
' `FOG d, r, g, b` i canali si fondono verso il colore scelto. La forma a
' 1 argomento riporta il colore a nero.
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
  Build()
  SCENE FOG 12
  SCENE RENDER
  PRINT "nero:    centro="; SCENE.PIXEL(32, 24)

  SCENE FOG 12, 255, 0, 0
  SCENE RENDER
  PRINT "rosso:   centro="; SCENE.PIXEL(32, 24)

  SCENE FOG 12, 40, 80, 200
  SCENE RENDER
  PRINT "blu:     centro="; SCENE.PIXEL(32, 24)

  SCENE FOG 6, 10, 20, 30
  SCENE RENDER
  PRINT "pieno:   centro="; SCENE.PIXEL(32, 24)

  SCENE FOG 12
  SCENE RENDER
  PRINT "di nuovo nero: centro="; SCENE.PIXEL(32, 24)
END SUB
