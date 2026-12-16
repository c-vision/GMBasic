' Particles.bas — particelle billboard: `SCENE PARTICLE n, x, y, z, size, r, g, b`.
'
' Quattro particelle colorate davanti alla camera, senza geometria: ognuna è un
' quadrato rivolto all'osservatore, con depth test. Riscrivere lo slot 0 cambia
' colore e dimensione della particella centrale.
IMPORT SCENE

SUB Build()
  SCENE RESET
  SCENE VIEW 64, 48, 55
  SCENE CAMERA 0, 0, -8, 0, 0
  SCENE PARTICLE 0, 0, 0, 0, 2, 255, 64, 64
  SCENE PARTICLE 1, -2.5, 1.5, 1, 1.2, 64, 200, 255
  SCENE PARTICLE 2, 2.5, -1.5, 2, 1.0, 255, 220, 64
  SCENE PARTICLE 3, 0, 2.5, 3, 0.8, 160, 255, 96
END SUB

SUB Main()
  Build()
  SCENE RENDER
  PRINT "centro="; SCENE.PIXEL(32, 24); " angolo="; SCENE.PIXEL(0, 0);
  PRINT " hash="; SCENE.HASH()

  SCENE PARTICLE 0, 0, 0, 0, 3, 0, 128, 255
  SCENE RENDER
  PRINT "cambio="; SCENE.PIXEL(32, 24); " hash="; SCENE.HASH()
END SUB
