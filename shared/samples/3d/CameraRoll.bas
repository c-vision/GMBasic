' CameraRoll.bas — camera con tilt vero: `SCENE CAMERA x, y, z, yaw, pitch [, roll]`.
'
' Tre casse colorate e una particella gialla davanti alla camera. Il roll in
' gradi ruota l'intera vista attorno alla direzione di sguardo: la scena ruota
' in modo rigido (le verticali si inclinano davvero, non è uno shear).
IMPORT SCENE

SUB Build()
  SCENE RESET
  SCENE VIEW 64, 48, 55
  SCENE CAMERA 0, 0, -8, 0, 0
  SCENE OBJECT 255, 80, 80
  SCENE BOX -3, -1, 0, -1, 1, 2
  SCENE OBJECT 80, 255, 120
  SCENE BOX 1, -1, 0, 3, 1, 2
  SCENE OBJECT 90, 160, 255
  SCENE BOX -1, 2, 0, 1, 3, 2
  SCENE PARTICLE 0, 0, -2, 0, 1, 255, 220, 64
END SUB

SUB Dump(tag AS STRING)
  PRINT tag; SCENE.HASH(); " left="; SCENE.PIXEL(22, 24); " right="; SCENE.PIXEL(42, 24);
  PRINT " top="; SCENE.PIXEL(32, 10); " low="; SCENE.PIXEL(32, 34)
END SUB

SUB Main()
  Build()
  SCENE RENDER
  Dump("r0=")

  SCENE CAMERA 0, 0, -8, 0, 0, 25
  SCENE RENDER
  Dump("r25=")

  SCENE CAMERA 0, 0, -8, 0, 0, -25
  SCENE RENDER
  Dump("rm25=")

  SCENE CAMERA 0, 0, -8, 0, 0
  SCENE RENDER
  PRINT "back="; SCENE.HASH(); " left="; SCENE.PIXEL(22, 24)
END SUB
