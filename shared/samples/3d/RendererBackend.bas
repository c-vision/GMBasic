' RendererBackend.bas — PH: `SCENE HARDWARE|SOFTWARE` e le letture HWAVAIL/RENDERER.
'
' Lo stesso cubo texturizzato viene disegnato dal renderer software e, dove
' `SCENE.HWAVAIL()` è 1, dal renderer hardware OpenGL (CGL offscreen su macOS).
' `SCENE.RENDERER()` dice quale dei due ha reso l'ultimo frame (0 software, 1 hardware).
' Il verbo `SCENE HARDWARE` senza GPU è un errore catturabile: il sample lo prova solo
' quando la GPU c'è, altrove stampa lo SKIP dichiarato e resta in software.
'
' Deterministico e headless: stesso output su C99Native, IL, PCode e VM/C.
IMPORT SCENE

SUB Main()
  DIM av AS LONG
  DIM hsw AS LONG
  DIM pxsw AS LONG
  DIM pxhw AS LONG

  av = SCENE.HWAVAIL()
  PRINT "hwavail="; av
  PRINT "auto="; SCENE.RENDERER()

  SCENE RESET
  SCENE VIEW 64, 48, 60
  SCENE TEXTURE 4
  SCENE OBJECT 220, 150, 80
  SCENE BOX -1.5, 0, -1, 1.5, 2, 1
  SCENE CAMERA 5, 4, -7, -35, -18

  SCENE SOFTWARE
  SCENE RENDER
  hsw = SCENE.HASH()
  pxsw = SCENE.PIXEL(32, 24)
  PRINT "software: renderer="; SCENE.RENDERER(); " drawn="; SCENE.DRAWN(); " px="; pxsw; " hash="; hsw

  IF av = 1 THEN
    SCENE HARDWARE
    SCENE RENDER
    pxhw = SCENE.PIXEL(32, 24)
    PRINT "hardware: renderer="; SCENE.RENDERER(); " drawn="; SCENE.DRAWN(); " px="; pxhw
    IF pxhw = pxsw THEN
      PRINT "parita: pixel centrale uguale"
    ELSE
      PRINT "parita: pixel centrale diverso (atteso entro 2/255 nel gate)"
    END IF
  ELSE
    PRINT "hardware: non disponibile — SKIP dichiarato"
  END IF

  ' La scelta resta fra i comandi finché non cambia; RESET non la tocca.
  SCENE RESET
  PRINT "dopo-reset="; SCENE.RENDERER()
  SCENE SOFTWARE
  PRINT "ritorno="; SCENE.RENDERER()
END SUB
