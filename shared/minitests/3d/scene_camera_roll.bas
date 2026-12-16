' EXPECT: h0= 654979575  L= 988969  R= 16711680  T= 65280  B= 988969|h90= 660948403  L= 988969  R= 65280  T= 255  B= 16711680|hm90= 3078004471  L= 988969  R= 988969  T= 16711680  B= 255|back= 654979575  L= 988969|keep= 660948403|err= 2  eh= 660948403
' scene_camera_roll — `SCENE CAMERA x, y, z, yaw, pitch [, roll]` (M-TILT).
'
' Tilt vero: il roll in gradi ruota la camera attorno alla direzione di vista.
' Tre particelle colorate (rossa a destra, verde in alto, blu a sinistra) su
' fondo 0x0F1729 = 988969, target 32x32, camera 0,0,-6, fov 60.
'
' Proprietà verificate (deterministiche):
'   1. h0: roll assente (= 0) — rossa a destra, verde in alto, blu a sinistra;
'   2. h90: roll +90 — verde a destra, blu in alto, rossa in basso (rotazione
'      rigida del frame, non shear);
'   3. hm90: roll -90 — rossa in alto, blu in basso (verso opposto);
'   4. back: CAMERA a 5 argomenti riporta il roll a 0 (hash e pixel di h0);
'   5. keep: TURN non azzera il roll (stesso hash di h90);
'   6. err: roll non finito = errore catturabile e camera invariata (eh = h90).
IMPORT SCENE

SUB Build()
  SCENE RESET
  SCENE VIEW 32, 32, 60
  SCENE CAMERA 0, 0, -6, 0, 0
  SCENE PARTICLE 0, -2, 0, 0, 1, 255, 0, 0
  SCENE PARTICLE 1, 0, 2, 0, 1, 0, 255, 0
  SCENE PARTICLE 2, 2, 0, 0, 1, 0, 0, 255
END SUB

SUB Dump(tag AS STRING)
  PRINT tag; SCENE.HASH(); " L="; SCENE.PIXEL(10, 16); " R="; SCENE.PIXEL(22, 16);
  PRINT " T="; SCENE.PIXEL(16, 7); " B="; SCENE.PIXEL(16, 25)
END SUB

SUB Main()
  DIM r AS INTEGER

  Build()
  SCENE RENDER
  Dump("h0=")

  SCENE CAMERA 0, 0, -6, 0, 0, 90
  SCENE RENDER
  Dump("h90=")

  SCENE CAMERA 0, 0, -6, 0, 0, -90
  SCENE RENDER
  Dump("hm90=")

  SCENE CAMERA 0, 0, -6, 0, 0
  SCENE RENDER
  PRINT "back="; SCENE.HASH(); " L="; SCENE.PIXEL(10, 16)

  SCENE CAMERA 0, 0, -6, 0, 0, 90
  SCENE TURN 0, 0
  SCENE RENDER
  PRINT "keep="; SCENE.HASH()

  TRY
    SCENE CAMERA 0, 0, -6, 0, 0, 1e308 * 10
    r = 1
  CATCH
    r = 2
  END TRY
  SCENE RENDER
  PRINT "err="; r; " eh="; SCENE.HASH()
END SUB
